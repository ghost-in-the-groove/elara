// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

// Paths in the system's temporary folder that a test process does not share
// (CONTRIBUTING, rule 5): tests run in parallel, one per core, and the tests
// of other checkouts may run on the same machine at the same time.

#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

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

/// Removes `path`, with all it holds, when it goes, so that a test stopped by
/// a failed check leaves nothing of its own behind.
class RemovedAfter {
public:
    explicit RemovedAfter(std::filesystem::path path) : path_(std::move(path)) {}
    ~RemovedAfter() {
        std::error_code ignored;
        std::filesystem::remove_all(path_, ignored);
    }
    RemovedAfter(const RemovedAfter&) = delete;
    RemovedAfter& operator=(const RemovedAfter&) = delete;
    RemovedAfter(RemovedAfter&&) = delete;
    RemovedAfter& operator=(RemovedAfter&&) = delete;

private:
    std::filesystem::path path_;
};

} // namespace ghostnote::testing
