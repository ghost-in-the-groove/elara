// SPDX-License-Identifier: AGPL-3.0-or-later
// Insert mode in the document: typing a fret or a note name on a beat puts a
// new beat before it, and turning it off types over beats again.
#include <ghostnote/core/entry.hpp>
#include <ghostnote/core/song.hpp>

#include "score_document.hpp"
#include "songs_to_edit.hpp"
#include <QObject>
#include <QString>
#include <catch2/catch_test_macros.hpp>

namespace {

using ghostnote::app::ScoreDocument;
using ghostnote::app::testing::SongToEdit;

std::size_t beatsOfFirstMeasure(const ScoreDocument& score) {
    return score.song()->track(0).staff(0).measure(0).voices[0].beats.size();
}

} // namespace

TEST_CASE("insert mode: typing goes on a new beat before the caret's, until turned off") {
    SongToEdit song("new");
    CHECK_FALSE(song.score.insertMode());
    song.score.setInputValue(4);
    song.score.typeDigit(5); // a quarter on the free slot
    REQUIRE(song.laidOut());
    REQUIRE(beatsOfFirstMeasure(song.score) == 1);

    int told = 0;
    QObject::connect(&song.score, &ScoreDocument::insertModeChanged, [&told] { ++told; });
    song.score.setInsertMode(true);
    song.score.setInsertMode(true); // already on: nothing said
    CHECK(song.score.insertMode());
    CHECK(song.score.session().typing() == ghostnote::core::TypingMode::Insert);
    CHECK(told == 1);

    // On the quarter: a fret goes on a new beat before it.
    song.score.caretToMeasure(0);
    REQUIRE(song.score.caret().beat == 0);
    song.score.typeDigit(7);
    REQUIRE(song.laidOut());
    CHECK(beatsOfFirstMeasure(song.score) == 2);
    CHECK(song.score.undoName() == QStringLiteral("Insert note"));
    CHECK(song.score.caret().beat == 0); // on the new beat

    // A note name too.
    song.editor.typeNoteName(2, false); // E
    REQUIRE(song.laidOut());
    CHECK(beatsOfFirstMeasure(song.score) == 3);

    // Off: typing changes the caret's beat.
    song.score.setInsertMode(false);
    CHECK(told == 2);
    song.score.typeDigit(3);
    REQUIRE(song.laidOut());
    CHECK(beatsOfFirstMeasure(song.score) == 3);
    CHECK(song.score.undoName() == QStringLiteral("Enter note"));
}
