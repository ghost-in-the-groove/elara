// SPDX-License-Identifier: AGPL-3.0-or-later
// Editing subcommands: edit (a script of undoable edits applied to a new song or
// a .ghost file) and fretting (the strings and frets it would choose, ADR-0196).
#include <ghostnote/core/document.hpp>
#include <ghostnote/core/entry.hpp>
#include <ghostnote/core/fretting.hpp>
#include <ghostnote/core/parallel.hpp>
#include <ghostnote/core/validation.hpp>
#include <ghostnote/io/native_format.hpp>

#include "common.hpp"
#include "edit_steps.hpp"
#include "song_report.hpp"
#include <CLI/CLI.hpp>

#include <cstddef>
#include <exception>
#include <expected>
#include <format>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ghostnote::cli {

namespace {

// What the steps argument's help says: every form of step, each quoted when it
// has words after its verb.
std::string stepsHelp() {
    std::string help = "Steps in order, each quoted:";
    std::string_view separator = " ";
    for (const std::string_view form : stepForms()) {
        help += separator;
        separator = ", ";
        if (form.contains(' ')) {
            help += std::format("\"{}\"", form);
        } else {
            help += form;
        }
    }
    return help;
}

using core::Document;
using core::Song;

// `{"count":2,"next":"Add a note"}`, with "next" null when there is none.
void writeHistory(JsonWriter& json, std::size_t count, std::string_view next) {
    json.beginObject().field("count", count).key("next");
    if (next.empty()) {
        json.null();
    } else {
        json.string(next);
    }
    json.endObject();
}

void writeCaret(JsonWriter& json, const Song& song, const core::Caret& caret) {
    if (!hasCaret(song)) {
        json.null();
        return;
    }
    json.beginObject()
        .field("track", caret.track)
        .field("staff", caret.staff)
        .field("measure", caret.measure)
        .field("voice", caret.voice)
        .field("beat", caret.beat)
        .field("string", caret.string)
        .field("freeSlot", core::onFreeSlot(song, caret))
        .endObject();
}

void printJson(const Document& doc, const StepState& state) {
    const core::EditSession& session = state.session;
    const Song& song = doc.song();
    JsonWriter out;
    out.beginObject()
        .field("title", song.info().title)
        .field("tempo", song.tempoAt(0).bpm())
        .key("tracks");
    writeTracks(out, song);
    out.field("measureCount", song.measureCount()).key("measures");
    writeMeasures(out, song);
    if (!song.loops().empty()) { // ADR-0197
        out.key("loops");
        writeLoops(out, song);
    }
    out.key("issues");
    writeIssues(out, song, core::validate(song));
    out.key("caret");
    writeCaret(out, song, session.caret());
    out.field("input", session.input().toString()).key("undo");
    writeHistory(out, doc.undoCount(), doc.undoName());
    out.key("redo");
    writeHistory(out, doc.redoCount(), doc.redoName());
    if (state.cleared) { // what the last reset-layout step cleared
        out.key("cleared")
            .beginObject()
            .field("room", state.cleared->room)
            .field("spacing", state.cleared->spacing)
            .field("breaks", state.cleared->breaks)
            .endObject();
    }
    if (state.restsFilled) { // what the last fill-rests step filled
        out.key("restsFilled")
            .beginObject()
            .field("filled", state.restsFilled->filled)
            .field("left", state.restsFilled->left)
            .endObject();
    }
    if (state.session.typing() == core::TypingMode::Insert) { // typing inserts beats
        out.field("typing", "insert");
    }
    if (state.fretted) { // what the last fretting step moved
        out.key("fretting").beginObject().field("moved", state.fretted->moved).key("before");
        writeHandMoves(out, state.fretted->before);
        out.key("after");
        writeHandMoves(out, state.fretted->after);
        out.endObject();
    }
    out.field("historyBytes", doc.historyBytes()).field("modified", doc.isModified()).endObject();
    std::cout << out.text() << '\n';
}

void printText(const Document& doc, const StepState& state) {
    const core::EditSession& session = state.session;
    printSongText(doc.song());
    if (const core::Caret& caret = session.caret(); hasCaret(doc.song())) {
        std::cout << std::format(
            "caret: track {}, staff {}, measure {}, voice {}, beat {}{}, string {}; input {}\n",
            caret.track, caret.staff, caret.measure, caret.voice, caret.beat,
            core::onFreeSlot(doc.song(), caret) ? " (free slot)" : "", caret.string,
            session.input().toString());
    }
    std::cout << std::format("undo: {} ({} step(s)), redo: {} ({} step(s)){}\n",
                             doc.canUndo() ? doc.undoName() : "-", doc.undoCount(),
                             doc.canRedo() ? doc.redoName() : "-", doc.redoCount(),
                             doc.isModified() ? ", modified" : "");
    if (state.cleared) {
        std::cout << std::format("cleared: room before {} beat(s), the spacing of {} measure(s), "
                                 "{} break(s)\n",
                                 state.cleared->room, state.cleared->spacing,
                                 state.cleared->breaks);
    }
    if (state.restsFilled) {
        std::cout << std::format("rests: {} voice(s) filled, {} left short\n",
                                 state.restsFilled->filled, state.restsFilled->left);
    }
    if (state.fretted) {
        std::cout << std::format("fretting: {} note(s) moved; hand before: {}; after: {}\n",
                                 state.fretted->moved, handMovesText(state.fretted->before),
                                 handMovesText(state.fretted->after));
    }
    if (state.session.typing() == core::TypingMode::Insert) {
        std::cout << "typing: insert\n";
    }
}

struct EditOptions {
    std::string in;                // start from this file instead of a new song
    std::string out;               // save the result here
    std::vector<std::string> from; // songs open beside it, that copy steps copy from
    std::vector<std::string> steps;
};

/// Opens the songs open beside the one edited, all at once on the shared
/// workers (ADR-0160): what opening one says is lost goes to stderr. Returns
/// the message of the first that does not open.
std::expected<std::vector<Song>, std::string> openSources(const std::vector<std::string>& files) {
    std::vector<std::optional<std::expected<io::ImportResult, io::FormatError>>> opened(
        files.size());
    core::forEachIndex(0, files.size(), core::threadsFor(0, files.size(), 2, files.size()),
                       [&](std::size_t i) { opened[i] = io::openNative(files[i]); });
    std::vector<Song> songs;
    songs.reserve(files.size());
    for (std::size_t i = 0; i < files.size(); ++i) {
        auto& result = *opened[i];
        if (!result) {
            return std::unexpected(std::format("{}: {}", files[i], result.error().message));
        }
        for (const std::string& warning : result->warnings) {
            std::cerr << std::format("warning: {}: {}\n", files[i], warning);
        }
        songs.push_back(std::move(result->song));
    }
    return songs;
}

int runEdit(bool json, const EditOptions& options) {
    Document doc;
    if (!options.in.empty()) {
        auto loaded = io::openNative(options.in);
        if (!loaded) {
            return fail(std::format("{}: {}", options.in, loaded.error().message));
        }
        // On stderr, which leaves --json's output alone: what a newer Ghostnote
        // added is lost when the song is saved here (ADR-0139).
        for (const std::string& warning : loaded->warnings) {
            std::cerr << std::format("warning: {}: {}\n", options.in, warning);
        }
        doc = Document(std::move(loaded->song));
    }
    const auto& steps = options.steps;
    StepState state;
    auto sources = openSources(options.from);
    if (!sources) {
        return fail(sources.error());
    }
    state.sources = std::move(*sources);
    state.fontMetadata = defaultFontMetadata();
    for (std::size_t i = 0; i < steps.size(); ++i) {
        try {
            runStep(doc, steps[i], state);
        } catch (const StepSyntaxError& error) {
            return usageError(
                Failure{.message = std::format("step {} ({}): {}", i + 1, steps[i], error.what()),
                        .hint = error.hint(),
                        .valid = error.valid()});
        } catch (const std::exception& error) {
            return fail(std::format("step {} ({}): {}", i + 1, steps[i], error.what()));
        }
    }
    if (!options.out.empty()) {
        try {
            io::saveNative(doc.song(), options.out);
        } catch (const std::exception& error) {
            return fail(error.what());
        }
        doc.markSaved();
    }
    if (json) {
        printJson(doc, state);
    } else {
        printText(doc, state);
    }
    return kExitOk;
}

struct FrettingOptions {
    std::string file;
    std::vector<std::size_t> measures; // first and count
    std::vector<std::size_t> tracks;
};

// The strings and frets fretting would choose for a song, without changing it.
int runFretting(bool json, const FrettingOptions& options) {
    auto song = openSong(options.file);
    if (!song) {
        return fail(song.error());
    }
    core::Fretting what{.tracks = options.tracks};
    if (options.measures.size() == 2) {
        what.first = options.measures[0];
        what.count = options.measures[1];
    }
    core::FrettingResult result;
    try {
        result = core::chooseFrets(*song, what);
    } catch (const std::out_of_range& error) {
        return usageError(error.what());
    }
    if (json) {
        JsonWriter out;
        out.beginObject().field("file", options.file).key("before");
        writeHandMoves(out, result.before);
        out.key("after");
        writeHandMoves(out, result.after);
        out.key("moves").beginArray();
        for (const core::FretMove& move : result.moves) {
            out.beginObject()
                .field("track", move.track)
                .field("staff", move.staff)
                .field("measure", move.measure)
                .field("voice", move.voice)
                .field("beat", move.beat);
            if (move.grace) {
                out.field("grace", *move.grace);
            }
            out.field("note", move.note)
                .key("from")
                .beginObject()
                .field("string", move.from.string)
                .field("fret", move.from.fret)
                .endObject()
                .key("to")
                .beginObject()
                .field("string", move.to.string)
                .field("fret", move.to.fret)
                .endObject()
                .endObject();
        }
        out.endArray().endObject();
        std::cout << out.text() << '\n';
        return kExitOk;
    }
    std::cout << std::format("hand before: {}\nhand after: {}\n{} note(s) moved\n",
                             handMovesText(result.before), handMovesText(result.after),
                             result.moves.size());
    for (const core::FretMove& move : result.moves) {
        std::cout << std::format(
            "track {} measure {} voice {} beat {}{}: string {} fret {} -> string {} fret {}\n",
            move.track + 1, move.measure + 1, move.voice + 1, move.beat + 1,
            move.grace ? " (grace)" : "", move.from.string, move.from.fret, move.to.string,
            move.to.fret);
    }
    return kExitOk;
}

} // namespace

void addEditCommands(CLI::App& app, Context& context) {
    auto options = std::make_shared<EditOptions>();
    auto* editCommand = app.add_subcommand(
        "edit", "Apply undoable edits to a song and print the result and its history");
    editCommand->add_option("--in", options->in, "Start from this .ghost file (default: new song)");
    editCommand->add_option("--out", options->out, "Save the result to this .ghost file");
    // One file each time it is given, so that the steps after it stay steps.
    editCommand
        ->add_option("--from", options->from,
                     "Another .ghost file open beside it, which \"copy ... from <n>\" "
                     "copies from: the first is song 1 (repeat for more)")
        ->allow_extra_args(false);
    editCommand->add_option("steps", options->steps, stepsHelp());
    editCommand->callback(
        [&context, options] { context.exitCode = runEdit(context.json, *options); });

    auto fretting = std::make_shared<FrettingOptions>();
    auto* frettingCommand = app.add_subcommand(
        "fretting",
        "Show the strings and frets that keep the fretting hand from jumping, and how "
        "far it moves before and after (ADR-0196); the edit step fretting applies them");
    frettingCommand->add_option("file", fretting->file, "A song file")->required();
    frettingCommand
        ->add_option("--measures", fretting->measures,
                     "The first measure (0 = first) and how many (default: every measure)")
        ->expected(2);
    frettingCommand->add_option("--track", fretting->tracks,
                                "A track (0 = first; repeat for more; default: every track)");
    frettingCommand->callback(
        [&context, fretting] { context.exitCode = runFretting(context.json, *fretting); });
}

} // namespace ghostnote::cli
