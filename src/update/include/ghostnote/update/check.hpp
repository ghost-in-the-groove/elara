// SPDX-License-Identifier: AGPL-3.0-or-later
// Whether a newer Ghostnote is out (ADR-0192): what to ask GitHub, and what its
// answers say about this build. Nothing here touches the network: the app
// fetches what a check asks for, the CLI reads it from files.
#pragma once

#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>

namespace ghostnote::update {

/// Where Ghostnote's sources and releases live on GitHub.
inline constexpr std::string_view kRepository = "ghost-in-the-groove/ghostnote";
/// GitHub's API, which a check asks unless given another address (tests).
inline constexpr std::string_view kGitHubApi = "https://api.github.com";

/// A version as releases name it: three numbers.
struct VersionNumber {
    int major = 0;
    int minor = 0;
    int patch = 0;

    friend constexpr auto operator<=>(const VersionNumber&, const VersionNumber&) = default;
};

/// "1.2.3" or "v1.2.3"; std::nullopt for anything else, such as "1.2" or
/// "v1.2.3-rc1".
[[nodiscard]] std::optional<VersionNumber> parseVersion(std::string_view text);

/// What a program was built from.
struct Build {
    /// Its version, such as "0.1.0".
    std::string version{};
    /// The commit its sources were at, 40 hexadecimal digits; empty when it
    /// was built outside a git checkout.
    std::string commit{};
    /// That commit's time, in seconds since 1970 (UTC); 0 without a commit.
    std::int64_t commitTime = 0;
};

/// This program's build, the commit read when it was built.
[[nodiscard]] Build thisBuild();

enum class Status {
    /// Nothing newer than this build.
    upToDate,
    /// A newer version is released.
    newRelease,
    /// No version is released yet, and main has changes this build lacks.
    newOnMain,
    /// No version is released yet, and this build does not know its commit
    /// to compare with main.
    unknownBuild,
};

/// A status as JSON and QML name it: "up-to-date", "new-release",
/// "new-on-main" or "unknown-build".
[[nodiscard]] std::string_view statusName(Status status) noexcept;

/// What a check found.
struct Finding {
    Status status = Status::upToDate;
    /// The newer release's version (newRelease).
    std::string version{};
    /// The newest commit on main (newOnMain).
    std::string head{};
    /// How many commits on main are newer than this build (newOnMain).
    int changes = 0;
    /// The first line of the newest commit's message (newOnMain).
    std::string summary{};
    /// When the release or the newest commit came out, as YYYY-MM-DD.
    std::string date{};
    /// Where to read what is new: the release's page, or main's commits
    /// since this build.
    std::string page{};
    /// Where to get it: the release's page, or the builds of main.
    std::string download{};
};

/// A check, one GitHub answer at a time. It asks for the releases first;
/// while none is published (the alpha), it asks for the commits on main
/// newer than this build.
class Check {
public:
    /// A check of `build` against the GitHub API at `api`.
    explicit Check(Build build, std::string api = std::string(kGitHubApi));

    /// The address to fetch next; empty once the check is over.
    [[nodiscard]] const std::string& next() const noexcept { return next_; }

    /// Gives the check the body fetched from next(), with the response's Link
    /// header if it had one (it counts main's commits).
    void answer(std::string_view body, std::string_view link = {});

    /// What the check found once it is over; why it could not tell otherwise.
    [[nodiscard]] const std::expected<Finding, std::string>& result() const noexcept {
        return result_;
    }

private:
    void answerReleases(std::string_view body);
    void answerMain(std::string_view body, std::string_view link);

    Build build_;
    std::string api_;
    std::string next_;
    bool askedMain_ = false;
    std::expected<Finding, std::string> result_;
};

} // namespace ghostnote::update
