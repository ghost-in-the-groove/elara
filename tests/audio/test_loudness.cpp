// SPDX-License-Identifier: AGPL-3.0-or-later
// Loudness (ADR-0252): the integrated loudness of EBU Tech 3341's test
// signals, within the 0.1 LU it allows, at 48 and 44.1 kHz; and the gains an
// export is normalised by.
#include <ghostnote/audio/loudness.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <numbers>
#include <utility>
#include <vector>

using ghostnote::audio::loudnessGain;
using ghostnote::audio::LoudnessMeter;
using ghostnote::audio::peakGain;

namespace {

// A stereo sine of 1 kHz, the same in both channels, a part at each level in
// dBFS for so many seconds, fed to `meter` a tenth of a second at a time
// (odd lengths, to cross the meter's steps).
void feed(LoudnessMeter& meter, double rate,
          std::initializer_list<std::pair<double, double>> parts) {
    std::size_t frame = 0;
    for (const auto& [dbfs, seconds] : parts) {
        const double amplitude = std::pow(10.0, dbfs / 20.0);
        const auto frames = static_cast<std::size_t>(seconds * rate);
        std::vector<float> block;
        for (std::size_t done = 0; done < frames;) {
            const std::size_t count = std::min<std::size_t>(4411, frames - done);
            block.resize(2 * count);
            for (std::size_t i = 0; i < count; ++i, ++frame) {
                const auto sample =
                    static_cast<float>(amplitude * std::sin(2.0 * std::numbers::pi * 1000.0 *
                                                            static_cast<double>(frame) / rate));
                block[2 * i] = sample;
                block[(2 * i) + 1] = sample;
            }
            meter.add(block);
            done += count;
        }
    }
}

} // namespace

TEST_CASE("loudness: EBU Tech 3341's test signals measure what it says, within 0.1 LU") {
    const double rate = GENERATE(48000.0, 44100.0);
    INFO("rate " << rate);
    SECTION("a sine at -23 dBFS is -23 LUFS") {
        LoudnessMeter meter(rate);
        feed(meter, rate, {{-23.0, 20.0}});
        CHECK(meter.integrated() == Catch::Approx(-23.0).margin(0.1));
    }
    SECTION("a sine at -33 dBFS is -33 LUFS") {
        LoudnessMeter meter(rate);
        feed(meter, rate, {{-33.0, 20.0}});
        CHECK(meter.integrated() == Catch::Approx(-33.0).margin(0.1));
    }
    SECTION("the relative gate leaves out what is 13 dB quieter") {
        LoudnessMeter meter(rate);
        feed(meter, rate, {{-36.0, 10.0}, {-23.0, 60.0}, {-36.0, 10.0}});
        CHECK(meter.integrated() == Catch::Approx(-23.0).margin(0.1));
    }
    SECTION("the absolute gate leaves out what is under -70 LUFS") {
        LoudnessMeter meter(rate);
        feed(meter, rate,
             {{-72.0, 10.0}, {-36.0, 10.0}, {-23.0, 60.0}, {-36.0, 10.0}, {-72.0, 10.0}});
        CHECK(meter.integrated() == Catch::Approx(-23.0).margin(0.1));
    }
}

TEST_CASE("loudness: silence and less than a block have none") {
    LoudnessMeter meter(48000.0);
    CHECK(std::isinf(meter.integrated()));
    feed(meter, 48000.0, {{-20.0, 0.3}});
    CHECK(std::isinf(meter.integrated())); // under 400 ms
    LoudnessMeter quiet(48000.0);
    feed(quiet, 48000.0, {{-80.0, 5.0}});
    CHECK(std::isinf(quiet.integrated())); // all under the absolute gate
}

TEST_CASE("loudness: the gains that normalise to a peak or a loudness") {
    CHECK(peakGain(0.5f, 0.0) == Catch::Approx(2.0));
    CHECK(peakGain(1.0f, -6.0) == Catch::Approx(0.501187).epsilon(1e-5));
    CHECK(peakGain(0.0f, -1.0) == 1.0);
    // 9 LU up, the peak staying under -1 dBFS.
    CHECK(loudnessGain(-23.0, 0.1f, -14.0, -1.0) == Catch::Approx(std::pow(10.0, 9.0 / 20.0)));
    // A peak of 0.5 may rise 5 dB at most to -1 dBFS: the loudness falls short.
    CHECK(loudnessGain(-23.0, 0.5f, -14.0, -1.0) ==
          Catch::Approx(std::pow(10.0, -1.0 / 20.0) / 0.5));
    // Too loud: brought down.
    CHECK(loudnessGain(-8.0, 0.99f, -14.0, -1.0) == Catch::Approx(std::pow(10.0, -6.0 / 20.0)));
    CHECK(loudnessGain(-std::numeric_limits<double>::infinity(), 0.0f, -14.0, -1.0) == 1.0);
}
