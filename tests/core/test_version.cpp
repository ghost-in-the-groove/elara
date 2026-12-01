// SPDX-License-Identifier: AGPL-3.0-or-later
#include <ghostnote/core/version.hpp>

#include <catch2/catch_test_macros.hpp>

TEST_CASE("version matches the CMake project version", "[core][version]") {
    REQUIRE(ghostnote::core::version() == GHOSTNOTE_EXPECTED_VERSION);
}
