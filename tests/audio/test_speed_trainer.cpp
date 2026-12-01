// SPDX-License-Identifier: AGPL-3.0-or-later
// The speed trainer's passes (ADR-0195).
#include <ghostnote/audio/speed_trainer.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <limits>
#include <vector>

using ghostnote::audio::SpeedTrainer;
using ghostnote::audio::trainerLength;
using ghostnote::audio::trainerSpeed;

namespace {

std::vector<int> speeds(const SpeedTrainer& trainer, std::uint64_t passes) {
    std::vector<int> result;
    for (std::uint64_t pass = 0; pass < passes; ++pass) {
        result.push_back(trainerSpeed(trainer, pass));
    }
    return result;
}

} // namespace

TEST_CASE("Speed trainer: steps up pass after pass and stays at its speed",
          "[audio][practice][trainer]") {
    const SpeedTrainer trainer{.from = 60, .to = 80, .step = 5, .every = 1};
    CHECK(speeds(trainer, 7) == std::vector{60, 65, 70, 75, 80, 80, 80});
    CHECK(trainerLength(trainer) == 4);
}

TEST_CASE("Speed trainer: plays each speed for as many passes as it is told",
          "[audio][practice][trainer]") {
    const SpeedTrainer trainer{.from = 90, .to = 100, .step = 5, .every = 3};
    CHECK(speeds(trainer, 8) == std::vector{90, 90, 90, 95, 95, 95, 100, 100});
    CHECK(trainerLength(trainer) == 6);
}

TEST_CASE("Speed trainer: slows down when its speed is below the first",
          "[audio][practice][trainer]") {
    const SpeedTrainer trainer{.from = 100, .to = 85, .step = 4, .every = 2};
    CHECK(speeds(trainer, 10) == std::vector{100, 100, 96, 96, 92, 92, 88, 88, 85, 85});
    CHECK(trainerLength(trainer) == 8);
}

TEST_CASE("Speed trainer: the last step stops at its speed", "[audio][practice][trainer]") {
    const SpeedTrainer trainer{.from = 50, .to = 62, .step = 10, .every = 1};
    CHECK(speeds(trainer, 4) == std::vector{50, 60, 62, 62});
    CHECK(trainerLength(trainer) == 2);
}

TEST_CASE("Speed trainer: odd settings still give speeds a sequence plays at",
          "[audio][practice][trainer]") {
    SECTION("one speed: no change") {
        const SpeedTrainer trainer{.from = 75, .to = 75, .step = 5, .every = 1};
        CHECK(speeds(trainer, 3) == std::vector{75, 75, 75});
        CHECK(trainerLength(trainer) == 0);
    }
    SECTION("speeds outside 25 to 200 % are taken inside") {
        const SpeedTrainer trainer{.from = 10, .to = 500, .step = 100, .every = 1};
        CHECK(speeds(trainer, 4) == std::vector{25, 125, 200, 200});
    }
    SECTION("a step and an every below 1 are 1") {
        const SpeedTrainer trainer{.from = 50, .to = 53, .step = 0, .every = -2};
        CHECK(speeds(trainer, 5) == std::vector{50, 51, 52, 53, 53});
        CHECK(trainerLength(trainer) == 3);
    }
    SECTION("the longest session does not overflow") {
        const SpeedTrainer trainer{.from = 25, .to = 200, .step = 1000000, .every = 1};
        CHECK(trainerSpeed(trainer, std::numeric_limits<std::uint64_t>::max()) == 200);
    }
}
