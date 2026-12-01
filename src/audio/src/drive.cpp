// SPDX-License-Identifier: AGPL-3.0-or-later
#include <ghostnote/audio/drive.hpp>
#include <ghostnote/core/instrument.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <utility>

namespace ghostnote::audio {

namespace {

// How each drive sounds: where its input high-pass cuts, its gain into the
// clipper and the clipper's asymmetry, where the cabinet rolls off, and its
// level. Two times the clipper's peak (the DC blocker can double a step) times
// the level stays under 1.
struct Voicing {
    double inputCutoff; // Hz
    float gain;
    float bias;
    double cabinetCutoff; // Hz
    float level;
};

constexpr Voicing kOverdrive{
    .inputCutoff = 120.0, .gain = 8.0f, .bias = 0.25f, .cabinetCutoff = 5000.0, .level = 0.4f};
constexpr Voicing kDistortion{
    .inputCutoff = 160.0, .gain = 40.0f, .bias = 0.05f, .cabinetCutoff = 4000.0, .level = 0.4f};

constexpr double kBlockCutoff = 20.0; // Hz: the DC the asymmetric clipper leaves
constexpr float kTiny = 1e-20f;       // below this a filter's state is silence

const Voicing& voicing(DriveKind kind) noexcept {
    return kind == DriveKind::Overdrive ? kOverdrive : kDistortion;
}

// A one-pole high-pass's coefficient: y = a (y' + x - x').
float highpassCoefficient(double cutoff, double rate) noexcept {
    return static_cast<float>(1.0 / (1.0 + (2.0 * std::numbers::pi * cutoff / rate)));
}

// A one-pole low-pass's coefficient: y += p (x - y).
float lowpassCoefficient(double cutoff, double rate) noexcept {
    return static_cast<float>(1.0 - std::exp(-2.0 * std::numbers::pi * cutoff / rate));
}

// Zero for a state too small to hear, so that a long silence never leaves
// denormal numbers behind (slow on most processors).
float flushed(float value) noexcept {
    return std::abs(value) < kTiny ? 0.0f : value;
}

// The sound of a track through a drive: the sound renders into a block of
// its own, which is driven and added.
class DrivenSound final : public TrackSound {
public:
    DrivenSound(std::unique_ptr<TrackSound> sound, DriveKind kind, double sampleRate) noexcept
        : sound_(std::move(sound)), drive_(kind, sampleRate) {}

    void noteOn(int key, int velocity, Touch touch) noexcept override {
        sound_->noteOn(key, velocity, touch);
    }
    void noteOff(int key) noexcept override { sound_->noteOff(key); }
    void glide(int key, double cents, double seconds) noexcept override {
        sound_->glide(key, cents, seconds);
    }
    void legato(int key, double cents, int velocity) noexcept override {
        sound_->legato(key, cents, velocity);
    }
    void releaseAll() noexcept override { sound_->releaseAll(); }
    void reset() noexcept override {
        sound_->reset();
        drive_.reset();
    }

    void render(std::span<float> out) noexcept override {
        while (!out.empty()) {
            const std::size_t n = std::min(out.size(), block_.size());
            const std::span<float> block(block_.data(), n);
            std::ranges::fill(block, 0.0f);
            sound_->render(block);
            drive_.process(block);
            for (std::size_t i = 0; i < n; ++i) {
                out[i] += block[i];
            }
            out = out.subspan(n);
        }
    }

    // The drive's own tail lasts a few milliseconds after the sound's, too
    // quiet to keep a paused player running.
    [[nodiscard]] std::size_t activeVoices() const noexcept override {
        return sound_->activeVoices();
    }

private:
    std::unique_ptr<TrackSound> sound_;
    Drive drive_;
    std::array<float, 256> block_{};
};

} // namespace

std::optional<DriveKind> driveFor(const core::Instrument& instrument) noexcept {
    if (instrument.kind == core::InstrumentKind::Percussion) {
        return std::nullopt;
    }
    switch (instrument.midiProgram) {
    case 29:
        return DriveKind::Overdrive;
    case 30:
        return DriveKind::Distortion;
    default:
        return std::nullopt;
    }
}

std::string_view driveName(DriveKind kind) noexcept {
    return kind == DriveKind::Overdrive ? "overdrive" : "distortion";
}

bool namesADrive(std::string_view name) noexcept {
    // Lower case, letters and digits only: "Hi-Gain" reads as "higain".
    std::array<char, 128> folded{};
    std::size_t length = 0;
    for (const char c : name) {
        const auto u = static_cast<unsigned char>(c);
        if (std::isalnum(u) != 0 && length < folded.size()) {
            folded[length++] = static_cast<char>(std::tolower(u));
        }
    }
    const std::string_view text(folded.data(), length);
    constexpr std::array<std::string_view, 6> kWords{"drive", "distort", "crunch",
                                                     "fuzz",  "gain",    "dirty"};
    return std::ranges::any_of(kWords, [text](std::string_view word) {
        return text.find(word) != std::string_view::npos;
    });
}

Drive::Drive(DriveKind kind, double sampleRate) noexcept
    : kind_(kind), gain_(voicing(kind).gain), bias_(voicing(kind).bias),
      offset_(std::tanh(voicing(kind).bias)), level_(voicing(kind).level),
      inputPass_(highpassCoefficient(voicing(kind).inputCutoff, sampleRate)),
      blockPass_(highpassCoefficient(kBlockCutoff, 2.0 * sampleRate)),
      cabinetPass_(lowpassCoefficient(voicing(kind).cabinetCutoff, 2.0 * sampleRate)) {}

void Drive::reset() noexcept {
    inputBefore_ = 0.0f;
    inputOut_ = 0.0f;
    clippedBefore_ = 0.0f;
    blockOut_ = 0.0f;
    cabinet1_ = 0.0f;
    cabinet2_ = 0.0f;
    previous_ = 0.0f;
}

// One sample at twice the rate through the clipper, the DC blocker and the
// cabinet: what the cabinet lets out.
float Drive::shape(float x) noexcept {
    const float clipped = std::tanh((gain_ * x) + bias_) - offset_;
    blockOut_ = flushed(blockPass_ * (blockOut_ + clipped - clippedBefore_));
    clippedBefore_ = clipped;
    cabinet1_ = flushed(cabinet1_ + (cabinetPass_ * (blockOut_ - cabinet1_)));
    cabinet2_ = flushed(cabinet2_ + (cabinetPass_ * (cabinet1_ - cabinet2_)));
    return cabinet2_;
}

void Drive::process(std::span<float> samples) noexcept {
    for (float& sample : samples) {
        inputOut_ = flushed(inputPass_ * (inputOut_ + sample - inputBefore_));
        inputBefore_ = sample;
        // Twice the rate: the sample halfway from the last one, then this one;
        // the two out of the cabinet averaged back to one.
        const float halfway = 0.5f * (previous_ + inputOut_);
        previous_ = inputOut_;
        const float first = shape(halfway);
        const float second = shape(inputOut_);
        sample = level_ * 0.5f * (first + second);
    }
}

std::unique_ptr<TrackSound> drivenSound(std::unique_ptr<TrackSound> sound, DriveKind kind,
                                        double sampleRate) {
    return std::make_unique<DrivenSound>(std::move(sound), kind, sampleRate);
}

} // namespace ghostnote::audio
