// SPDX-License-Identifier: AGPL-3.0-or-later
// Choose strings and frets (ADR-0196): the notes of the tracks shown in the
// selected measures, or the caret's, go where the hand jumps least, as one
// undo step, and the window says what moved.
#include <ghostnote/core/song.hpp>
#include <ghostnote/io/native_format.hpp>

#include "score_document.hpp"
#include "songs_to_edit.hpp"
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QUrl>
#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <vector>

namespace {

using ghostnote::app::ScoreDocument;
using ghostnote::app::testing::SongToEdit;
using ghostnote::core::Beat;
using ghostnote::core::Duration;
using ghostnote::core::FretPosition;
using ghostnote::core::NoteValue;
using ghostnote::core::Song;

FretPosition at(int string, int fret) {
    return {.string = static_cast<std::int8_t>(string), .fret = static_cast<std::int8_t>(fret)};
}

// `song` with its first two measures each holding G3 at the 15th fret of the
// low E string, then A3, B3 and C4 in the open position, saved in `dir`.
QString jumping(const QTemporaryDir& dir, Song song) {
    auto& staff = song.track(0).staff(0);
    for (std::size_t m = 0; m < 2; ++m) {
        auto& beats = staff.measure(m).voices[0].beats;
        beats.clear();
        for (const FretPosition& note : {at(6, 15), at(3, 2), at(2, 0), at(2, 1)}) {
            beats.push_back(Beat{.duration = Duration(NoteValue::Quarter),
                                 .notes = {staff.frettedNote(note.string, note.fret)}});
        }
    }
    const QString file = dir.filePath(QStringLiteral("jumping.ghost"));
    ghostnote::io::saveNative(song, std::filesystem::path(file.toStdU16String()));
    return file;
}

// The string and fret of each note of `measure`, as "string/fret ...".
std::string places(const ScoreDocument& score, std::size_t measure) {
    std::string out;
    for (const Beat& beat : score.song()->track(0).staff(0).measure(measure).voices[0].beats) {
        const FretPosition& place = beat.notes.at(0).position.value();
        out += std::format("{}{}/{}", out.empty() ? "" : " ", place.string, place.fret);
    }
    return out;
}

constexpr std::string_view kWritten = "6/15 3/2 2/0 2/1";

} // namespace

TEST_CASE("fretting: the caret's measure or the selection, as one undo step") {
    SongToEdit song("new");
    const QTemporaryDir dir;
    song.score.open(QUrl::fromLocalFile(jumping(dir, *song.score.song())));
    REQUIRE(song.laidOut());
    QStringList said;
    QObject::connect(&song.score, &ScoreDocument::notice,
                     [&said](const QString& message) { said.append(message); });

    // The caret's measure alone joins the next one, which stays: the hand
    // goes up the neck to meet its G3 instead of jumping there.
    song.score.caretToMeasure(0);
    song.score.chooseFrets();
    REQUIRE(song.laidOut());
    CHECK(places(song.score, 0) == "6/15 5/12 2/0 5/15");
    CHECK(places(song.score, 1) == kWritten);
    CHECK(song.score.undoName() == QStringLiteral("Choose strings and frets"));
    REQUIRE(said.size() == 1);
    CHECK(said.back().toStdString() == "2 note(s) moved: the hand's shifts go from 2 to 0.");

    // The selection: both measures, one undo step.
    song.score.undo();
    REQUIRE(song.laidOut());
    CHECK(places(song.score, 0) == kWritten);
    song.score.caretToMeasure(0);
    song.score.extendSelection(1);
    song.score.chooseFrets();
    REQUIRE(song.laidOut());
    CHECK(places(song.score, 0) == "3/0 3/2 2/0 2/1");
    CHECK(places(song.score, 1) == "3/0 3/2 2/0 2/1");
    REQUIRE(said.size() == 2);
    CHECK(said.back().toStdString() == "2 note(s) moved: the hand's shifts go from 3 to 0.");

    // Nothing left to move: the song stays and the window says so.
    const auto before = song.score.song();
    song.score.chooseFrets();
    CHECK(song.score.song() == before);
    REQUIRE(said.size() == 3);
    CHECK(said.back().toStdString() ==
          "These strings and frets already keep the hand from jumping.");
    song.score.undo();
    REQUIRE(song.laidOut());
    CHECK(places(song.score, 0) == kWritten);
    CHECK(places(song.score, 1) == kWritten);
}

TEST_CASE("fretting: a track without strings is refused") {
    ScoreDocument score;
    score.newSong(QStringLiteral("piano"));
    QStringList failed;
    QObject::connect(&score, &ScoreDocument::editFailed,
                     [&failed](const QString& message) { failed.append(message); });
    score.chooseFrets();
    REQUIRE(failed.size() == 1);
    CHECK(failed.front().toStdString() ==
          ScoreDocument::refusalText(ghostnote::core::Refusal::NeedsStrings).toStdString());
}
