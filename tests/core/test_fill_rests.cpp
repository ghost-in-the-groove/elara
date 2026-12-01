// SPDX-License-Identifier: AGPL-3.0-or-later
// Filling the short voices of a range of measures with rests.
#include <ghostnote/core/commands.hpp>
#include <ghostnote/core/document.hpp>
#include <ghostnote/core/song.hpp>
#include <ghostnote/core/validation.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

using ghostnote::core::Beat;
using ghostnote::core::Clef;
using ghostnote::core::Document;
using ghostnote::core::Duration;
using ghostnote::core::fillRests;
using ghostnote::core::Instrument;
using ghostnote::core::IssueKind;
using ghostnote::core::Note;
using ghostnote::core::NoteValue;
using ghostnote::core::Song;
using ghostnote::core::Staff;
using ghostnote::core::Track;
using ghostnote::core::Tuplet;
using ghostnote::core::validate;
using ghostnote::core::Voice;
using ghostnote::core::VoiceFill;
using ghostnote::core::voiceFill;

namespace {

Beat note(Duration duration) {
    return Beat{.duration = duration, .notes = {Note{}}};
}

// Two two-staff tracks of five 4/4 measures. The first track: a quarter in
// measure 0 (short), a half and an eighth on its second staff in measure 1
// (short) with a quarter in the first staff's second voice there (short), a
// whole and a quarter in measure 2 (long), an eighth of a 5:3 tuplet in
// measure 3 (short, but no rests write its gap) and measure 4 a measure rest.
// The second track: a quarter in measure 0.
Song uneven() {
    Song song;
    song.appendMeasures(5);
    for (int t = 0; t < 2; ++t) {
        song.addTrack(
            Track("Part", Instrument{.name = "Part"}, {Staff(Clef::Treble), Staff(Clef::Bass)}));
    }
    auto& first = song.track(0);
    first.staff(0).measure(0).voices[0].beats = {note(Duration(NoteValue::Quarter))};
    first.staff(1).measure(1).voices[0].beats = {note(Duration(NoteValue::Half)),
                                                 note(Duration(NoteValue::Eighth))};
    first.staff(0).measure(1).voices[1].beats = {note(Duration(NoteValue::Quarter))};
    first.staff(0).measure(2).voices[0].beats = {note(Duration(NoteValue::Whole)),
                                                 note(Duration(NoteValue::Quarter))};
    first.staff(0).measure(3).voices[0].beats = {
        note(Duration(NoteValue::Eighth, 0, Tuplet(5, 3)))};
    song.track(1).staff(0).measure(0).voices[0].beats = {note(Duration(NoteValue::Quarter))};
    return song;
}

VoiceFill fillOf(const Song& song, std::size_t track, std::size_t staff, std::size_t measure,
                 std::size_t voice = 0) {
    return voiceFill(song.track(track).staff(staff).measure(measure).voices[voice],
                     song.measureHeader(measure).timeSignature);
}

} // namespace

TEST_CASE("Rests fill the short voices of a track's measures as one undo step",
          "[core][fill_rests]") {
    Document doc(uneven());
    auto fill = fillRests(doc.song(), 0, 0, 5);
    REQUIRE(fill.command != nullptr);
    CHECK(fill.filled == 3);
    CHECK(fill.left == 1); // the 5:3 tuplet's gap
    CHECK(fill.command->name() == "Fill with rests");
    doc.execute(std::move(fill.command));

    CHECK(fillOf(doc.song(), 0, 0, 0) == VoiceFill::Complete);
    CHECK(fillOf(doc.song(), 0, 1, 1) == VoiceFill::Complete);
    CHECK(fillOf(doc.song(), 0, 0, 1, 1) == VoiceFill::Complete);
    CHECK(fillOf(doc.song(), 0, 0, 2) == VoiceFill::Overfull);   // long: left alone
    CHECK(fillOf(doc.song(), 0, 0, 3) == VoiceFill::Incomplete); // no rests write it
    CHECK(fillOf(doc.song(), 0, 0, 4) == VoiceFill::Empty);      // a measure rest stays
    CHECK(fillOf(doc.song(), 1, 0, 0) == VoiceFill::Incomplete); // another track
    // The rests follow the notes: a quarter, then a quarter rest and a half rest.
    const auto& beats = doc.song().track(0).staff(0).measure(0).voices[0].beats;
    REQUIRE(beats.size() == 3);
    CHECK((beats[1].isRest() && beats[1].duration == Duration(NoteValue::Quarter)));
    CHECK((beats[2].isRest() && beats[2].duration == Duration(NoteValue::Half)));

    doc.undo();
    CHECK(fillOf(doc.song(), 0, 0, 0) == VoiceFill::Incomplete);
    CHECK(fillOf(doc.song(), 0, 1, 1) == VoiceFill::Incomplete);
    CHECK(doc.song() == uneven());
}

TEST_CASE("Filling rests: a range, nothing to fill, and a range outside the song",
          "[core][fill_rests]") {
    const Song song = uneven();
    // Measure 1 alone: its two short voices.
    const auto one = fillRests(song, 0, 1, 2);
    REQUIRE(one.command != nullptr);
    CHECK((one.filled == 2 && one.left == 0));

    // Nothing short, or only a gap no rests write: no command.
    const auto none = fillRests(song, 0, 4, 5);
    CHECK((none.command == nullptr && none.filled == 0 && none.left == 0));
    const auto stuck = fillRests(song, 0, 2, 4);
    CHECK((stuck.command == nullptr && stuck.filled == 0 && stuck.left == 1));
    CHECK(fillRests(song, 0, 3, 3).command == nullptr); // an empty range

    CHECK_THROWS_AS(fillRests(song, 2, 0, 1), std::out_of_range);
    CHECK_THROWS_AS(fillRests(song, 0, 4, 6), std::out_of_range);
    CHECK_THROWS_AS(fillRests(song, 0, 3, 2), std::out_of_range);

    // After filling, only the long voice and the tuplet's gap are reported in
    // the first track.
    Song filled = song;
    fillRests(song, 0, 0, 5).command->apply(filled);
    std::vector<IssueKind> kinds;
    for (const auto& issue : validate(filled)) {
        if (issue.track == 0) {
            kinds.push_back(issue.kind);
        }
    }
    CHECK(kinds == std::vector{IssueKind::VoiceOverfull, IssueKind::VoiceIncomplete});
}
