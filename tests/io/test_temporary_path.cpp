// SPDX-License-Identifier: AGPL-3.0-or-later
#include "../temporary_path.hpp"
#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string>

// Tests run in parallel, and in other checkouts at the same time: a file a
// test writes to the system's temporary folder is named for its process.
TEST_CASE("Test files: a temporary path is this process's, its extension kept", "[io][tests]") {
    using ghostnote::testing::processId;
    using ghostnote::testing::temporaryPath;
    const std::filesystem::path folder = std::filesystem::temp_directory_path();
    const std::string id = std::to_string(processId());
    CHECK(processId() > 0);
    CHECK(temporaryPath("ghostnote-a.wav") == folder / ("ghostnote-a-" + id + ".wav"));
    CHECK(temporaryPath("ghostnote-a.GHOST") == folder / ("ghostnote-a-" + id + ".GHOST"));
    // A folder's name, without an extension, ends with the id.
    CHECK(temporaryPath("ghostnote-folder") == folder / ("ghostnote-folder-" + id));
    CHECK(temporaryPath("ghostnote-a.wav") != folder / "ghostnote-a.wav");
}
