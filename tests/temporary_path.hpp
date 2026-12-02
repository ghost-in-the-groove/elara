// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

// Paths in the system's temporary folder that a test process does not share
// (CONTRIBUTING, rule 5): tests run in parallel, one per core, and the tests
// of other checkouts may run on the same machine at the same time.

#include <filesystem>
#include <string>
#include <string_view>

#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

namespace ghostnote::testing {

/// The id of this process, which no other process running now has.
[[nodiscard]] inline long processId() {
#ifdef _WIN32
    return static_cast<long>(_getpid());
#else
    return static_cast<long>(getpid());
#endif
}

/// `name` in the system's temporary folder, made this process's: the id goes
/// before the extension ("song.wav" is "song-<id>.wav"), or at the end of a
/// name without one, as a folder's.
[[nodiscard]] inline std::filesystem::path temporaryPath(std::string_view name) {
    const std::filesystem::path given{std::string(name)};
    return std::filesystem::temp_directory_path() /
           (given.stem().string() + "-" + std::to_string(processId()) + given.extension().string());
}

} // namespace ghostnote::testing
