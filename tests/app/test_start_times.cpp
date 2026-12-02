// SPDX-License-Identifier: AGPL-3.0-or-later
#include <catch2/catch_test_macros.hpp>
#include <start_times.hpp>

#include <array>
#include <optional>

using ghostnote::app::StartStamp;

TEST_CASE("The start's moments are told in milliseconds and from what they count",
          "[app][measuring]") {
    const std::array stamps{StartStamp{"main", 12.34}, StartStamp{"application", 80.0},
                            StartStamp{"first frame", 1520.06}};
    CHECK(
        ghostnote::app::startLine(stamps, true) ==
        QStringLiteral(
            "start: main 12.3 ms, application 80.0 ms, first frame 1520.1 ms (from the process)"));
    CHECK(ghostnote::app::startLine(std::span(stamps).first(1), false) ==
          QStringLiteral("start: main 12.3 ms (from main)"));
}

TEST_CASE("A moment of the start is stamped once", "[app][measuring]") {
    CHECK(ghostnote::app::stampStart(ghostnote::app::StartPoint::SoundRestored));
    CHECK_FALSE(ghostnote::app::stampStart(ghostnote::app::StartPoint::SoundRestored));
}

TEST_CASE("The process's age is known where the system tells it", "[app][measuring]") {
    const std::optional<double> age = ghostnote::app::processAgeMilliseconds();
#if defined(_WIN32) || defined(__linux__) || defined(__APPLE__)
    REQUIRE(age.has_value());
    // This test runs in a process started a moment ago, not before the clock.
    CHECK(*age >= 0.0);
    CHECK(*age < 24.0 * 3600.0 * 1000.0);
    const std::optional<double> later = ghostnote::app::processAgeMilliseconds();
    REQUIRE(later.has_value());
    CHECK(*later >= *age);
#else
    CHECK_FALSE(age.has_value());
#endif
}
