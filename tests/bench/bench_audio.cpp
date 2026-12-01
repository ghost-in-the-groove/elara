// SPDX-License-Identifier: AGPL-3.0-or-later
// Micro-benchmarks for ghostnote_audio: the sequencer, the built-in synthesizer and
// offline rendering, the player (also through a SoundFont), the tuner's pitch
// detector, the SFZ sampler and the FLAC decoder. Run optimised builds only:
//   python scripts/ghostnote.py bench -- "[audio]"
// The SoundFont rows play the tests' small SoundFont, or the file the
// environment variable GHOSTNOTE_BENCH_SOUNDFONT names.
#include <ghostnote/audio/flac_reader.hpp>
#include <ghostnote/audio/offline_renderer.hpp>
#include <ghostnote/audio/pitch_detector.hpp>
#include <ghostnote/audio/player.hpp>
#include <ghostnote/audio/sequence.hpp>
#include <ghostnote/audio/sfz_bank.hpp>
#include <ghostnote/audio/sound_bank.hpp>
#include <ghostnote/audio/sound_font.hpp>
#include <ghostnote/audio/synth.hpp>
#include <ghostnote/audio/wav_reader.hpp>
#include <ghostnote/core/instrument.hpp>
#include <ghostnote/core/performance.hpp>
#include <ghostnote/core/song.hpp>

#include "../audio/test_soundfont.hpp"
#include "bench_songs.hpp"
#include <catch2/benchmark/catch_benchmark.hpp>
#include <catch2/catch_test_macros.hpp>
#include <sndfile.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <numbers>
#include <string>
#include <vector>

TEST_CASE("sequencer benchmarks", "[benchmark][audio]") {
    ghostnote::core::Song song = ghostnote::bench::largeSong();
    BENCHMARK("sounding notes of the large song (what the sequencer starts from)") {
        return ghostnote::core::soundingNotes(song).size();
    };
    BENCHMARK("sequence the large song (500 measures, 160k notes)") {
        return ghostnote::audio::Sequence(song).eventCount();
    };
    // Every four measures repeated: 1000 measures and 320k notes played.
    for (std::size_t m = 0; m < song.measureCount(); m += 4) {
        song.measureHeader(m).repeatStart = true;
        song.measureHeader(m + 3).repeatTimes = 2;
    }
    BENCHMARK("sequence the large song with every four measures repeated") {
        return ghostnote::audio::Sequence(song).eventCount();
    };
}

// Not a timing: what a sequence of the large song holds, so that a change to a
// played note's size shows up next to the model's (python scripts/ghostnote.py
// bench -- "[memory]"; ADR-0211).
TEST_CASE("sequence memory footprint", "[benchmark][audio][memory]") {
    using ghostnote::audio::NoteEvent;
    using ghostnote::audio::PlayedMeasure;
    using ghostnote::audio::PlayedNote;
    std::printf("sizeof: PlayedNote %zu, NoteEvent %zu, PlayedMeasure %zu\n", sizeof(PlayedNote),
                sizeof(NoteEvent), sizeof(PlayedMeasure));
    const auto print = [](const char* name, const ghostnote::audio::Sequence& sequence) {
        // Notes and measures by capacity, events by count.
        const double notes =
            static_cast<double>(sequence.notes().capacity() * sizeof(PlayedNote)) / 1e6;
        const double events = static_cast<double>(sequence.eventCount() * sizeof(NoteEvent)) / 1e6;
        const double measures =
            static_cast<double>(sequence.measures().capacity() * sizeof(PlayedMeasure)) / 1e6;
        std::printf("%s: %zu played notes %.1f MB, %zu events %.1f MB, %zu played measures "
                    "%.2f MB: %.1f MB\n",
                    name, sequence.notes().size(), notes, sequence.eventCount(), events,
                    sequence.measures().size(), measures, notes + events + measures);
    };
    ghostnote::core::Song song = ghostnote::bench::largeSong();
    print("large song", ghostnote::audio::Sequence(song));
    for (std::size_t m = 0; m < song.measureCount(); m += 4) {
        song.measureHeader(m).repeatStart = true;
        song.measureHeader(m + 3).repeatTimes = 2;
    }
    print("every four measures repeated", ghostnote::audio::Sequence(song));
    SUCCEED();
}

TEST_CASE("synthesizer benchmarks", "[benchmark][audio]") {
    using ghostnote::audio::Synth;
    using ghostnote::audio::Timbre;
    constexpr double kRate = 48000.0;
    // One second at 48 kHz in 512-frame buffers, all 32 voices sounding.
    const auto second = [&](Timbre timbre, int lowestKey) {
        Synth synth(timbre, kRate);
        for (int v = 0; v < 32; ++v) {
            synth.noteOn(lowestKey + v, 100);
        }
        std::vector<float> buffer(512);
        for (int block = 0; block < 94; ++block) {
            synth.render(buffer);
        }
        return buffer[0];
    };
    BENCHMARK("1 s of 32 plucked strings (guitar)") {
        return second(Timbre::Guitar, 40);
    };
    BENCHMARK("1 s of 32 struck partials (piano)") {
        return second(Timbre::Piano, 40);
    };
    BENCHMARK("1 s of 32 sawtooth voices (bowed)") {
        return second(Timbre::Bowed, 40);
    };
    BENCHMARK("1 s of 32 drum hits") {
        return second(Timbre::Drums, 35);
    };
}

TEST_CASE("offline rendering benchmarks", "[benchmark][audio]") {
    const ghostnote::core::Song song = ghostnote::bench::largeSong();
    const ghostnote::audio::Sequence sequence(song);
    // The first 10 s: 20 guitar tracks, each striking two-note chords.
    const auto tenSeconds = [&](unsigned threads) {
        ghostnote::audio::OfflineRenderer renderer(song, sequence,
                                                   {.sampleRate = 48000.0, .threads = threads});
        std::vector<float> block(2 * 48000);
        for (int s = 0; s < 10; ++s) {
            static_cast<void>(renderer.render(block));
        }
        return block[0];
    };
    BENCHMARK("render 10 s of the large song (20 tracks) on every core") {
        return tenSeconds(0);
    };
    BENCHMARK("render 10 s of the large song on one thread") {
        return tenSeconds(1);
    };
}

namespace {

// One second of `player` in 512-frame blocks, as an audio device asks for it.
float playSecond(ghostnote::audio::Player& player, std::vector<float>& left,
                 std::vector<float>& right) {
    for (int b = 0; b < 94; ++b) {
        player.render(left, right);
    }
    return left[0];
}

// A player of `song` through `bank`, playing its first minute again and
// again: every track heard, or only the first, the others muted.
std::unique_ptr<ghostnote::audio::Player>
playingPlayer(const ghostnote::core::Song& song, const ghostnote::audio::Sequence& sequence,
              std::shared_ptr<const ghostnote::audio::SoundBank> bank, bool onlyFirst) {
    auto player = std::make_unique<ghostnote::audio::Player>(48000.0);
    player->setSoundBank(std::move(bank));
    player->load(song, sequence);
    if (onlyFirst) {
        std::vector<ghostnote::core::TrackMix> mixes(song.trackCount(),
                                                     ghostnote::core::TrackMix{.mute = true});
        mixes.front().mute = false;
        player->updateMix(mixes);
    }
    player->setLoop(0.0, 60.0);
    player->play();
    return player;
}

// One second at 48 kHz in 512-frame buffers of a sound with no voice sounding.
float idleSecond(ghostnote::audio::TrackSound& sound) {
    sound.reset();
    std::vector<float> left(512);
    std::vector<float> right(512);
    for (int block = 0; block < 94; ++block) {
        sound.renderStereo(left, right);
    }
    return left[0];
}

} // namespace

TEST_CASE("player benchmarks", "[benchmark][audio][player]") {
    const ghostnote::core::Song song = ghostnote::bench::largeSong();
    const ghostnote::audio::Sequence sequence(song);
    ghostnote::audio::Player player(48000.0);
    player.load(song, sequence);
    std::vector<float> left(512);
    std::vector<float> right(512);
    // Played for a second, then paused for ten: the notes ring out first.
    player.play();
    for (int b = 0; b < 94; ++b) {
        player.render(left, right);
    }
    player.pause();
    for (int b = 0; b < 940; ++b) {
        player.render(left, right);
    }
    // What the audio device asks of a paused player once nothing rings.
    BENCHMARK("1 s of a paused player of the large song, nothing ringing (512-frame blocks)") {
        for (int b = 0; b < 94; ++b) {
            player.render(left, right);
        }
        return left[0];
    };

    // Playing, every track heard, then all but one muted: the sound of a
    // track that mute or solo keeps quiet does not run (ADR-0222).
    const auto allHeard = playingPlayer(song, sequence, ghostnote::audio::builtinBank(), false);
    BENCHMARK("1 s of the large song playing, all 20 tracks heard (512-frame blocks)") {
        return playSecond(*allHeard, left, right);
    };
    const auto oneHeard = playingPlayer(song, sequence, ghostnote::audio::builtinBank(), true);
    BENCHMARK("1 s of the large song playing, 19 of its 20 tracks muted") {
        return playSecond(*oneHeard, left, right);
    };

    // A track's sound while no voice of it sounds: what a track resting for
    // a while costs as the song plays.
    const auto idle = ghostnote::audio::builtinBank()->sound(song.track(0).instrument(), 48000.0);
    BENCHMARK("1 s of a built-in synthesizer with no voice sounding") {
        return idleSecond(*idle);
    };

    // What adopting a new sequence costs once the sounds are made: the
    // events put on each track, in frames.
    ghostnote::audio::Player loading(48000.0);
    loading.load(song, sequence);
    BENCHMARK("load the large song's sequence into a player, its sounds kept") {
        loading.load(song, sequence);
        return loading.isPlaying();
    };
}

namespace {

// The SoundFont the SoundFont benchmarks play: the file GHOSTNOTE_BENCH_SOUNDFONT
// names (MuseScore General, as the packages hold it), or else the tests' small
// one, a looped sine, written to the temporary folder.
std::filesystem::path benchSoundFont() {
    std::string named;
#ifdef _MSC_VER
    char* value = nullptr;
    std::size_t length = 0;
    if (_dupenv_s(&value, &length, "GHOSTNOTE_BENCH_SOUNDFONT") == 0 && value != nullptr) {
        named = value;
        std::free(value);
    }
#else
    if (const char* value = std::getenv("GHOSTNOTE_BENCH_SOUNDFONT")) {
        named = value;
    }
#endif
    if (!named.empty()) {
        return named;
    }
    const auto path = std::filesystem::temp_directory_path() / "ghostnote-bench-soundfont.sf2";
    ghostnote::audio::test::writeTestSoundFont(path, ghostnote::audio::test::defaultTestPresets());
    return path;
}

} // namespace

// The player through a SoundFont, one FluidSynth for each track (ADR-0146).
TEST_CASE("SoundFont player benchmarks", "[benchmark][audio][player][soundfont]") {
    const std::filesystem::path path = benchSoundFont();
    const auto font = ghostnote::audio::SoundFont::open(path);
    REQUIRE(font.has_value());
    WARN("SoundFont: " << path.string());
    const ghostnote::core::Song song = ghostnote::bench::largeSong();
    const ghostnote::audio::Sequence sequence(song);
    std::vector<float> left(512);
    std::vector<float> right(512);
    {
        const auto allHeard = playingPlayer(song, sequence, *font, false);
        BENCHMARK("1 s of the large song through a SoundFont, all 20 tracks heard") {
            return playSecond(*allHeard, left, right);
        };
    }
    const auto oneHeard = playingPlayer(song, sequence, *font, true);
    BENCHMARK("1 s of the large song through a SoundFont, 19 of its 20 tracks muted") {
        return playSecond(*oneHeard, left, right);
    };
    const auto idle = (*font)->sound(song.track(0).instrument(), 48000.0);
    BENCHMARK("1 s of a SoundFont synthesizer with no voice sounding") {
        return idleSecond(*idle);
    };
}

TEST_CASE("pitch detector benchmarks", "[benchmark][audio][tuner]") {
    // A tuner listening at 48 kHz looks at one window every half window (33 ms).
    ghostnote::audio::PitchDetector detector(48000.0);
    const auto sine = [&](double frequency) {
        std::vector<float> window(detector.frameSize());
        for (std::size_t i = 0; i < window.size(); ++i) {
            window[i] = static_cast<float>(0.5 * std::sin(2.0 * std::numbers::pi * frequency *
                                                          static_cast<double>(i) / 48000.0));
        }
        return window;
    };
    const std::vector<float> lowE = sine(82.41);
    const std::vector<float> highE = sine(329.63);
    std::vector<float> noise(detector.frameSize());
    std::uint32_t state = 12345;
    for (float& sample : noise) {
        state = (state * 1664525U) + 1013904223U;
        sample = (static_cast<float>(state >> 8U) / 8388608.0f) - 1.0f;
    }
    BENCHMARK("detect a guitar's low E in one window (48 kHz, 3201 samples)") {
        return detector.detect(lowE)->frequency;
    };
    BENCHMARK("detect a guitar's high E in one window") {
        return detector.detect(highE)->frequency;
    };
    BENCHMARK("find no pitch in one window of noise (every lag computed)") {
        return detector.detect(noise).has_value();
    };
}

namespace {

// A plucked string, as make_test_sfz writes it: eight harmonics dying away.
std::vector<float> benchPluck(double frequency, double seconds, std::uint32_t rate) {
    std::vector<float> out(static_cast<std::size_t>(seconds * rate));
    for (std::size_t i = 0; i < out.size(); ++i) {
        const double t = static_cast<double>(i) / rate;
        double value = 0.0;
        for (int h = 1; h <= 8; ++h) {
            value +=
                std::sin(2.0 * std::numbers::pi * h * frequency * t) * std::exp(-t * (1.0 + h)) / h;
        }
        out[i] = static_cast<float>(0.4 * value);
    }
    return out;
}

std::vector<std::byte> fileBytes(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::vector<char> chars((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::vector<std::byte> bytes(chars.size());
    std::ranges::transform(chars, bytes.begin(), [](char c) { return static_cast<std::byte>(c); });
    return bytes;
}

// `samples` in each of `channels`, each channel 37 frames later than the one
// before (alike but not equal, as a stereo recording), through libsndfile.
bool writeSndFile(const std::filesystem::path& path, int format, const std::vector<float>& samples,
                  int channels, int rate) {
    SF_INFO info{};
    info.samplerate = rate;
    info.channels = channels;
    info.format = format;
    SNDFILE* file = sf_open(path.string().c_str(), SFM_WRITE, &info);
    if (file == nullptr) {
        return false;
    }
    std::vector<float> frames(samples.size() * static_cast<std::size_t>(channels));
    const auto width = static_cast<std::size_t>(channels);
    for (std::size_t i = 0; i < frames.size(); ++i) {
        frames[i] = samples[(i / width + 37 * (i % width)) % samples.size()];
    }
    const auto count = static_cast<sf_count_t>(samples.size());
    const bool written = sf_writef_float(file, frames.data(), count) == count;
    return sf_close(file) == 0 && written;
}

} // namespace

TEST_CASE("sampler benchmarks", "[benchmark][audio][sfz]") {
    constexpr double kRate = 48000.0;
    const auto folder = std::filesystem::temp_directory_path() / "ghostnote-bench-sfz";
    std::filesystem::create_directories(folder);
    // 64 samples of 2 s at 48 kHz, 16-bit mono: one region per key from 30 on,
    // as a library with a sample for every fret.
    std::string text;
    for (int key = 30; key < 94; ++key) {
        const auto name = std::format("key{}.wav", key);
        REQUIRE(writeSndFile(folder / name, SF_FORMAT_WAV | SF_FORMAT_PCM_16,
                             benchPluck(440.0 * std::exp2((key - 69) / 12.0), 2.0, 48000), 1,
                             48000));
        text += std::format("<region> sample={} key={}\n", name, key);
    }
    std::filesystem::path sfzPath = folder / "bench.sfz";
    {
        std::ofstream out(sfzPath, std::ios::binary);
        out << text;
    }
    BENCHMARK("read an SFZ of 64 samples (12 MB of WAV) on every core") {
        return ghostnote::audio::SfzBank::open(sfzPath).has_value();
    };

    const auto bank = ghostnote::audio::SfzBank::open(sfzPath);
    REQUIRE(bank.has_value());
    const ghostnote::core::Instrument guitar{
        .name = "Guitar", .kind = ghostnote::core::InstrumentKind::Fretted, .midiProgram = 25};
    const auto clean = (*bank)->sound(guitar, kRate);
    // One second at 48 kHz in 512-frame buffers, `voices` voices sounding.
    const auto second = [&](ghostnote::audio::TrackSound& sound, int voices, bool bent) {
        sound.reset();
        for (int v = 0; v < voices; ++v) {
            sound.noteOn(40 + v, 100, ghostnote::audio::Touch::Normal);
            if (bent) {
                sound.glide(40 + v, 200.0, 0.5);
            }
        }
        std::vector<float> buffer(512);
        for (int block = 0; block < 94; ++block) {
            std::ranges::fill(buffer, 0.0f);
            sound.render(buffer);
        }
        return buffer[0];
    };
    BENCHMARK("1 s of 32 sampled voices (SFZ)") {
        return second(*clean, 32, false);
    };
    BENCHMARK("1 s of 32 sampled voices, each bending a whole step") {
        return second(*clean, 32, true);
    };
    // A strummed chord, clean and through the distortion a distortion
    // guitar's track plays through (ADR-0203).
    const ghostnote::core::Instrument distortion{
        .name = "Distortion", .kind = ghostnote::core::InstrumentKind::Fretted, .midiProgram = 30};
    const auto driven = (*bank)->sound(distortion, kRate);
    BENCHMARK("1 s of 6 sampled voices (a chord)") {
        return second(*clean, 6, false);
    };
    BENCHMARK("1 s of 6 sampled voices through a distortion") {
        return second(*driven, 6, false);
    };
    // No voice sounding: a track resting for a while.
    BENCHMARK("1 s of a sampler with no voice sounding") {
        return second(*clean, 0, false);
    };
    BENCHMARK("1 s of a sampler with no voice sounding, through a distortion") {
        return second(*driven, 0, false);
    };
    std::filesystem::remove_all(folder);
}

TEST_CASE("FLAC benchmarks", "[benchmark][audio][flac]") {
    const auto folder = std::filesystem::temp_directory_path() / "ghostnote-bench-flac";
    std::filesystem::create_directories(folder);
    // A minute of a plucked chord, stereo at 44.1 kHz in 16 bits, as libFLAC
    // encodes it at its default level, and the same as WAV.
    std::vector<float> minute;
    for (int i = 0; i < 30; ++i) {
        const auto pluck = benchPluck(110.0 * (1 + i % 4), 2.0, 44100);
        minute.insert(minute.end(), pluck.begin(), pluck.end());
    }
    REQUIRE(
        writeSndFile(folder / "minute.flac", SF_FORMAT_FLAC | SF_FORMAT_PCM_16, minute, 2, 44100));
    REQUIRE(
        writeSndFile(folder / "minute.wav", SF_FORMAT_WAV | SF_FORMAT_PCM_16, minute, 2, 44100));
    const auto flac = fileBytes(folder / "minute.flac");
    const auto wav = fileBytes(folder / "minute.wav");
    std::filesystem::remove_all(folder);
    REQUIRE(ghostnote::audio::decodeFlac(flac).has_value());
    BENCHMARK("decode 1 min of 16-bit stereo FLAC") {
        return ghostnote::audio::decodeFlac(flac)->samples.size();
    };
    BENCHMARK("decode the same minute as WAV") {
        return ghostnote::audio::decodeWav(wav)->samples.size();
    };
}
