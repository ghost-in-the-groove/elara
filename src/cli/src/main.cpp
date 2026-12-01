// SPDX-License-Identifier: AGPL-3.0-or-later
// ghostnote-cli: headless access to Ghostnote for tests and scripts (ADR-0003).
//
// Subcommands live in *_commands.cpp; each registers itself with a callback that
// stores its exit code in the shared Context.
#include <ghostnote/core/version.hpp>
#include <ghostnote/update/check.hpp>

#include "common.hpp"
#include <CLI/CLI.hpp>

#include <exception>
#include <iostream>

#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace {

int runVersion(bool json) {
    if (json) {
        // The commit the sources were at, empty outside a git checkout (ADR-0192).
        const ghostnote::update::Build build = ghostnote::update::thisBuild();
        ghostnote::cli::JsonWriter out;
        out.beginObject()
            .field("name", "ghostnote")
            .field("version", ghostnote::core::version())
            .field("commit", build.commit)
            .field("commitTime", build.commitTime)
            .endObject();
        std::cout << out.text() << '\n';
    } else {
        std::cout << "ghostnote " << ghostnote::core::version() << '\n';
    }
    return ghostnote::cli::kExitOk;
}

} // namespace

int main(int argc, char** argv) {
    using namespace ghostnote::cli;
#ifdef _WIN32
    // Output is UTF-8 (as are arguments, through the manifest): show it so.
    SetConsoleOutputCP(CP_UTF8);
#endif

    CLI::App app{"Ghostnote command-line tools (headless)", "ghostnote-cli"};
    app.require_subcommand(1);
    app.fallthrough();

    Context context;
    app.add_flag("--json", context.json, "Print one machine-readable JSON object on stdout");

    app.add_subcommand("version", "Print the Ghostnote version")->callback([&context] {
        context.exitCode = runVersion(context.json);
    });
    addAudioCommands(app, context);
    addTheoryCommands(app, context);
    addEditCommands(app, context);
    addFileCommands(app, context);
    addFontCommands(app, context);
    addRenderCommands(app, context);
    addPedalCommands(app, context);
    addUpdateCommands(app, context);

    try {
        app.parse(argc, argv);
    } catch (const CLI::ParseError& error) {
        const int code = app.exit(error);
        return code == 0 ? kExitOk : kExitUsage;
    } catch (const std::exception& error) {
        return fail(error.what());
    }
    return context.exitCode;
}
