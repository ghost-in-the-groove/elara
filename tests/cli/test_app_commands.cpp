// SPDX-License-Identifier: AGPL-3.0-or-later
// The app's commands and how ghostnote-cli reaches each (ADR-0233). That the
// table holds every command the window has is held by the case
// cli.app_commands_match_the_window, which reads the window's QML.
#include "app_commands.hpp"
#include "edit_steps.hpp"
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <set>
#include <string_view>

using ghostnote::cli::AppCommand;
using ghostnote::cli::appCommands;

TEST_CASE("App commands: each by steps there are, or in the window for a reason",
          "[cli][commands]") {
    const auto verbs = ghostnote::cli::stepVerbs();
    const auto reasons = ghostnote::cli::windowReasons();
    std::set<std::string_view> ids;
    for (const AppCommand& command : appCommands()) {
        CAPTURE(command.id);
        CHECK(ids.insert(command.id).second); // listed once
        CHECK(command.steps.empty() != command.window.empty());
        if (!command.window.empty()) {
            CHECK(std::ranges::find(reasons, command.window) != reasons.end());
        }
        // "time <m> <N/D>, key <m> <key>": each starts with a step's verb.
        std::string_view steps = command.steps;
        while (!steps.empty()) {
            const std::size_t comma = std::min(steps.find(", "), steps.size());
            const std::string_view step = steps.substr(0, comma);
            const std::string_view verb = step.substr(0, step.find(' '));
            CAPTURE(step);
            CHECK(std::ranges::find(verbs, verb) != verbs.end());
            steps.remove_prefix(std::min(comma + 2, steps.size()));
        }
    }
    CHECK(appCommands().size() > 150);
}
