// SPDX-License-Identifier: AGPL-3.0-or-later
// Audio files through libsndfile (ADR-0251): a render written as FLAC holds
// the very samples the WAV file holds; as MP3 or Ogg Vorbis, the render as
// closely as a lossy encoder keeps it; each written a block at a time; and
// every format the program reads decodes.
#include <ghostnote/audio/audio_export.hpp>
#include <ghostnote/audio/audio_files.hpp>
#include <ghostnote/audio/offline_renderer.hpp>
#include <ghostnote/audio/sequence.hpp>
#include <ghostnote/audio/wav_reader.hpp>
#include <ghostnote/core/song.hpp>

#include "../temporary_path.hpp"
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <numbers>
#include <span>
#include <string>
#include <vector>

using ghostnote::audio::AudioFileFormat;
using ghostnote::audio::AudioFileSettings;
using ghostnote::audio::createAudioFile;
using ghostnote::audio::Dither;
using ghostnote::audio::readRecording;
using ghostnote::audio::WavAudio;
using ghostnote::audio::WavEncoding;

namespace {

constexpr std::uint32_t kRate = 48000;

// A scratch file of this test's own, removed first, in a folder of this
// process's that goes when the tests end, however they end (CONTRIBUTING,
// rule 5).
std::filesystem::path scratch(const std::string& name) {
    static const std::filesystem::path folder =
        ghostnote::testing::temporaryPath("ghostnote-audio-files");
    static const ghostnote::testing::RemovedAfter removed(folder);
    std::filesystem::create_directories(folder);
    auto path = folder / name;
    std::filesystem::remove(path);
    return path;
}

// Two seconds of stereo: a chord of three tones that swells and fades, the
// right channel a fifth above the left, so that each channel and each moment
// differs.
std::vector<float> music(std::uint32_t rate = kRate, double seconds = 2.0) {
    const auto frames = static_cast<std::size_t>(seconds * rate);
    std::vector<float> samples(frames * 2);
    for (std::size_t i = 0; i < frames; ++i) {
        const double t = static_cast<double>(i) / rate;
        const double envelope = std::sin(std::numbers::pi * t / seconds);
        double left = 0.0;
        double right = 0.0;
        for (const double hz : {220.0, 277.18, 329.63}) {
            left += std::sin(2.0 * std::numbers::pi * hz * t);
            right += std::sin(2.0 * std::numbers::pi * hz * 1.5 * t);
        }
        samples[2 * i] = static_cast<float>(0.25 * envelope * left);
        samples[(2 * i) + 1] = static_cast<float>(0.25 * envelope * right);
    }
    return samples;
}

// Writes `samples` to `path` as `settings` say, 4800 frames at a time.
void write(const std::filesystem::path& path, const AudioFileSettings& settings,
           std::span<const float> samples) {
    const std::size_t frames = samples.size() / settings.channels;
    auto sink = createAudioFile(path, settings, frames);
    REQUIRE(sink);
    for (std::size_t at = 0; at < samples.size(); at += 4800 * settings.channels) {
        const std::size_t count =
            std::min<std::size_t>(4800 * settings.channels, samples.size() - at);
        REQUIRE((*sink)->write(samples.subspan(at, count)));
    }
    REQUIRE((*sink)->finish());
}

WavAudio decoded(const std::filesystem::path& path) {
    auto audio = readRecording(path);
    REQUIRE(audio);
    return *audio;
}

// How far below `original` the difference between it and `decoded` lies, in
// dB, sample by sample.
double signalToNoise(std::span<const float> original, std::span<const float> decoded) {
    double signal = 0.0;
    double noise = 0.0;
    for (std::size_t i = 0; i < original.size(); ++i) {
        const double difference =
            static_cast<double>(decoded[i]) - static_cast<double>(original[i]);
        signal += static_cast<double>(original[i]) * static_cast<double>(original[i]);
        noise += difference * difference;
    }
    return 10.0 * std::log10(signal / std::max(noise, 1e-30));
}

} // namespace

TEST_CASE("audio files: FLAC holds the very samples the WAV file holds") {
    const WavEncoding encoding = GENERATE(WavEncoding::Pcm16, WavEncoding::Pcm24);
    const Dither dither = GENERATE(Dither::Off, Dither::Triangular);
    const auto samples = music();
    const auto wav = scratch("same.wav");
    const auto flac = scratch("same.flac");
    write(wav, {.format = AudioFileFormat::Wav, .encoding = encoding, .dither = dither}, samples);
    write(flac, {.format = AudioFileFormat::Flac, .encoding = encoding, .dither = dither}, samples);

    const WavAudio fromWav = decoded(wav);
    const WavAudio fromFlac = decoded(flac);
    CHECK(fromFlac.format.sampleRate == kRate);
    CHECK(fromFlac.format.channels == 2);
    CHECK(fromFlac.samples == fromWav.samples);
    // Lossless and smaller.
    CHECK(std::filesystem::file_size(flac) < std::filesystem::file_size(wav) * 3 / 4);
    std::filesystem::remove(wav);
    std::filesystem::remove(flac);
}

TEST_CASE("audio files: MP3 and Ogg Vorbis keep the render as a lossy encoder does") {
    const AudioFileFormat format = GENERATE(AudioFileFormat::Mp3, AudioFileFormat::OggVorbis);
    const bool mp3 = format == AudioFileFormat::Mp3;
    const auto samples = music();
    const auto path = scratch(mp3 ? "lossy.mp3" : "lossy.ogg");
    write(path, {.format = format}, samples);

    const WavAudio audio = decoded(path);
    CHECK(audio.format.sampleRate == kRate);
    CHECK(audio.format.channels == 2);
    // LAME's delay and padding are in the file, and mpg123 takes them off.
    REQUIRE(audio.frames() == samples.size() / 2);
    const double snr = signalToNoise(samples, audio.samples);
    INFO("signal to noise " << snr << " dB");
    CHECK(snr > 20.0);
    // About a tenth of the 16-bit WAV file's bytes, or less.
    const std::uintmax_t wavBytes = 44 + samples.size() * 2;
    CHECK(std::filesystem::file_size(path) < wavBytes / 5);

    // A lower quality, a smaller file.
    const auto small = scratch(mp3 ? "small.mp3" : "small.ogg");
    write(small, {.format = format, .quality = 0.1}, samples);
    CHECK(std::filesystem::file_size(small) < std::filesystem::file_size(path));
    std::filesystem::remove(path);
    std::filesystem::remove(small);
}

TEST_CASE("audio files: a render goes into FLAC a block at a time, as into WAV") {
    using namespace ghostnote;
    core::Song song;
    song.addTrack(core::Track(
        "Lead",
        core::Instrument{.name = "Lead", .kind = core::InstrumentKind::Fretted, .midiProgram = 27},
        {core::Staff{}}));
    song.appendMeasures(2);
    core::Beat beat{.duration = core::Duration(core::NoteValue::Quarter)};
    beat.notes.push_back(core::Note{.pitch = core::Pitch::fromMidi(64)});
    song.track(0).staff(0).measure(0).voices.at(0).beats.assign(4, beat);
    const audio::Sequence sequence(song);
    const auto render = [&](const std::filesystem::path& path, AudioFileFormat format) {
        audio::OfflineRenderer renderer(song, sequence, {.sampleRate = kRate});
        auto sink = createAudioFile(path, {.format = format},
                                    static_cast<std::uint64_t>(renderer.length()));
        REQUIRE(sink);
        REQUIRE(audio::renderInto(renderer, sink->get()));
        REQUIRE((*sink)->finish());
    };
    const auto wav = scratch("render.wav");
    const auto flac = scratch("render.flac");
    render(wav, AudioFileFormat::Wav);
    render(flac, AudioFileFormat::Flac);
    CHECK(decoded(flac).samples == decoded(wav).samples);
    std::filesystem::remove(wav);
    std::filesystem::remove(flac);
}

TEST_CASE("audio files: the format is the extension's; what a format cannot hold is refused") {
    using ghostnote::audio::audioFileFormat;
    using ghostnote::audio::extensionOf;
    CHECK(audioFileFormat("song.wav") == AudioFileFormat::Wav);
    CHECK(audioFileFormat("Song.FLAC") == AudioFileFormat::Flac);
    CHECK(audioFileFormat("a/b/song.mp3") == AudioFileFormat::Mp3);
    CHECK(audioFileFormat("song.ogg") == AudioFileFormat::OggVorbis);
    CHECK_FALSE(audioFileFormat("song.aiff"));
    CHECK_FALSE(audioFileFormat("song"));
    for (const auto format : {AudioFileFormat::Wav, AudioFileFormat::Flac, AudioFileFormat::Mp3,
                              AudioFileFormat::OggVorbis}) {
        CHECK(audioFileFormat("x" + std::string(extensionOf(format))) == format);
    }

    // MP3 tops out at 48 kHz; FLAC holds integers.
    const auto mp3 = scratch("fast.mp3");
    const auto fast =
        createAudioFile(mp3, {.format = AudioFileFormat::Mp3, .sampleRate = 96000}, 10);
    REQUIRE_FALSE(fast);
    CHECK(fast.error().find("96000 Hz") != std::string::npos);
    CHECK_FALSE(
        createAudioFile(scratch("six.mp3"), {.format = AudioFileFormat::Mp3, .channels = 6}, 10));
    CHECK_FALSE(std::filesystem::exists(mp3));
    const auto floats =
        createAudioFile(scratch("floats.flac"),
                        {.format = AudioFileFormat::Flac, .encoding = WavEncoding::Float32}, 10);
    REQUIRE_FALSE(floats);
    // A folder that does not exist.
    const auto missing =
        std::filesystem::temp_directory_path() / "ghostnote-no-such-folder" / "a.ogg";
    CHECK_FALSE(createAudioFile(missing, {.format = AudioFileFormat::OggVorbis}, 10));
    // Fewer frames than announced: finish() says so.
    const auto shortFile = scratch("short.flac");
    auto sink = createAudioFile(shortFile, {.format = AudioFileFormat::Flac}, 100);
    REQUIRE(sink);
    const std::vector<float> some(100, 0.0f);
    REQUIRE((*sink)->write(some));
    CHECK_FALSE((*sink)->finish());
    CHECK_FALSE((*sink)->write(std::vector<float>(400, 0.0f)));
    sink->reset();
    std::filesystem::remove(shortFile);
}

TEST_CASE("audio files: what readRecording reads of a WAV file is what readWav reads") {
    const auto samples = music(44100, 0.5);
    const auto wav = scratch("read.wav");
    write(wav, {.format = AudioFileFormat::Wav, .sampleRate = 44100, .dither = Dither::Off},
          samples);
    const WavAudio audio = decoded(wav);
    const auto own = ghostnote::audio::readWav(wav);
    REQUIRE(own);
    CHECK(audio.format.sampleRate == 44100);
    CHECK(own->format.sampleRate == 44100);
    CHECK(audio.samples.size() == own->samples.size());
    CHECK(audio.samples == own->samples);
    CHECK_FALSE(readRecording(scratch("nothing.flac")));
    std::filesystem::remove(wav);
}
