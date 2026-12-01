// SPDX-License-Identifier: AGPL-3.0-or-later
// An amplifier's drive for a clean sampled guitar (ADR-0203).
#pragma once

#include <ghostnote/audio/sound_bank.hpp>

#include <memory>
#include <optional>
#include <span>
#include <string_view>

namespace ghostnote::core {
struct Instrument;
}

namespace ghostnote::audio {

/// How hard the amplifier is driven: General MIDI's overdriven guitar
/// (program 29, counting from 0) or distortion guitar (program 30).
enum class DriveKind { Overdrive, Distortion };

/// The drive a track of `instrument` is played through: its program's, for a
/// pitched track; none for any other program or for percussion.
[[nodiscard]] std::optional<DriveKind> driveFor(const core::Instrument& instrument) noexcept;

/// The drive's name as `ghostnote-cli` prints it: "overdrive" or "distortion".
[[nodiscard]] std::string_view driveName(DriveKind kind) noexcept;

/// Whether a library's name says it is already driven ("Crunch", "Hi-Gain
/// Lead", "Distortion"...), so that a drive would drive it twice.
[[nodiscard]] bool namesADrive(std::string_view name) noexcept;

/// An amplifier driven hard, for a sound that has no drive of its own: a
/// high-pass that keeps the low strings from muddying the clipping, gain into
/// a soft clipper (asymmetric for overdrive, which adds the even harmonics of
/// a valve; symmetric for distortion), then the low-pass of a guitar cabinet,
/// which takes the fizz off. The clipper runs at twice the rate, the cabinet
/// filtering what it folds back. Its output never goes past ±1.
///
/// Real-time safe: process() and reset() never allocate, lock, log, throw or
/// do I/O; the output depends only on the samples, not on how they are split.
class Drive {
public:
    Drive(DriveKind kind, double sampleRate) noexcept;

    /// Drives `samples` in place.
    void process(std::span<float> samples) noexcept;

    /// Forgets the samples before: the next ones are driven as after silence.
    void reset() noexcept;

    [[nodiscard]] DriveKind kind() const noexcept { return kind_; }

private:
    [[nodiscard]] float shape(float x) noexcept;

    DriveKind kind_;
    float gain_;        // into the clipper
    float bias_;        // the clipper's asymmetry
    float offset_;      // its output for silence, taken off
    float level_;       // out of the cabinet
    float inputPass_;   // one-pole high-pass before the clipper
    float blockPass_;   // one-pole high-pass after it, at twice the rate (DC)
    float cabinetPass_; // two one-pole low-passes at twice the rate
    float inputBefore_ = 0.0f;
    float inputOut_ = 0.0f;
    float clippedBefore_ = 0.0f;
    float blockOut_ = 0.0f;
    float cabinet1_ = 0.0f;
    float cabinet2_ = 0.0f;
    float previous_ = 0.0f; // the last high-passed sample, to interpolate from
};

/// `sound` played through a Drive of `kind`: every call goes to `sound`, and
/// what it renders is driven before it is added. Real-time safe as TrackSound.
[[nodiscard]] std::unique_ptr<TrackSound> drivenSound(std::unique_ptr<TrackSound> sound,
                                                      DriveKind kind, double sampleRate);

} // namespace ghostnote::audio
