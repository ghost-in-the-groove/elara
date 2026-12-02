// SPDX-License-Identifier: AGPL-3.0-or-later
#include <catch2/catch_test_macros.hpp>
#include <spread.hpp>

#include <vector>

using ghostnote::app::spreadOf;

TEST_CASE("A set of timings spreads as its median, its 95th percentile and its worst",
          "[app][measuring]") {
    SECTION("none gives zeros") {
        std::vector<double> none;
        const auto spread = spreadOf(none);
        CHECK(spread.median == 0.0);
        CHECK(spread.p95 == 0.0);
        CHECK(spread.worst == 0.0);
    }
    SECTION("one value is all three") {
        std::vector<double> one{7.5};
        const auto spread = spreadOf(one);
        CHECK(spread.median == 7.5);
        CHECK(spread.p95 == 7.5);
        CHECK(spread.worst == 7.5);
    }
    SECTION("an even count takes the middle two for the median, in any order") {
        std::vector<double> four{4.0, 1.0, 3.0, 2.0};
        const auto spread = spreadOf(four);
        CHECK(spread.median == 2.5);
        CHECK(spread.p95 == 4.0);
        CHECK(spread.worst == 4.0);
    }
    SECTION("the 95th percentile is the nearest rank: the 19th of 20, the 95th of 100") {
        std::vector<double> twenty;
        for (int i = 20; i >= 1; --i) {
            twenty.push_back(static_cast<double>(i));
        }
        const auto spread = spreadOf(twenty);
        CHECK(spread.median == 10.5);
        CHECK(spread.p95 == 19.0);
        CHECK(spread.worst == 20.0);
        std::vector<double> hundred;
        for (int i = 1; i <= 100; ++i) {
            hundred.push_back(static_cast<double>(i));
        }
        CHECK(spreadOf(hundred).p95 == 95.0);
    }
}
