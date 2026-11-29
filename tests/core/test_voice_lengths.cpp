// SPDX-License-Identifier: AGPL-3.0-or-later
// The voices of the tracks shown that do not fill their measure, found again
// only where an edit replaced a measure.
#include <elara/core/commands.hpp>
#include <elara/core/song.hpp>
#include <elara/core/validation.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

using elara::core::Beat;
using elara::core::changeTimeSignature;
using elara::core::Clef;
using elara::core::Duration;
using elara::core::Instrument;
using elara::core::Issue;
using elara::core::IssueKind;
using elara::core::Note;
using elara::core::NoteValue;
using elara::core::Song;
using elara::core::Staff;
using elara::core::TimeSignature;
using elara::core::Track;
using elara::core::validate;
using elara::core::voiceLengthIssues;

namespace {

Beat note(NoteValue value) {
    return Beat{.duration = Duration(value), .notes = {Note{}}};
}

// Two two-staff tracks of four 4/4 measures: in the first, a quarter in
// measure 1 (short) and a whole and a quarter in measure 3's second voice of
// its second staff (long); in the second, a half in measure 0 (short).
Song uneven() {
    Song song;
    song.appendMeasures(4);
    for (int t = 0; t < 2; ++t) {
        song.addTrack(
            Track("Part", Instrument{.name = "Part"}, {Staff(Clef::Treble), Staff(Clef::Bass)}));
    }
    song.track(0).staff(0).measure(1).voices[0].beats = {note(NoteValue::Quarter)};
    song.track(0).staff(1).measure(3).voices[1].beats = {note(NoteValue::Whole),
                                                         note(NoteValue::Quarter)};
    song.track(1).staff(0).measure(0).voices[0].beats = {note(NoteValue::Half)};
    return song;
}

// What validate() says of the voices' lengths in `tracks`.
std::vector<Issue> lengthsOf(const Song& song, const std::vector<std::size_t>& tracks) {
    std::vector<Issue> out;
    for (const Issue& issue : validate(song)) {
        const bool shown = std::find(tracks.begin(), tracks.end(), issue.track) != tracks.end();
        if (shown &&
            (issue.kind == IssueKind::VoiceIncomplete || issue.kind == IssueKind::VoiceOverfull)) {
            out.push_back(issue);
        }
    }
    return out;
}

} // namespace

TEST_CASE("Voice lengths: the short and long voices of the tracks shown, as validate() says",
          "[core][validation]") {
    const Song song = uneven();
    const std::array first{std::size_t{0}};
    const auto found = voiceLengthIssues(song, first);
    REQUIRE(found.size() == 2);
    CHECK((found[0].kind == IssueKind::VoiceIncomplete && found[0].measure == 1));
    CHECK((found[1].kind == IssueKind::VoiceOverfull && found[1].staff == 1 &&
           found[1].measure == 3 && found[1].voice == 1));
    CHECK(found == lengthsOf(song, {0}));
    const std::array both{std::size_t{0}, std::size_t{1}};
    CHECK(voiceLengthIssues(song, both) == lengthsOf(song, {0, 1}));
    CHECK(voiceLengthIssues(Song{}, std::array<std::size_t, 0>{}).empty());
}

TEST_CASE("Voice lengths: after an edit, what the measures kept is kept", "[core][validation]") {
    const Song before = uneven();
    const std::array both{std::size_t{0}, std::size_t{1}};
    const auto found = voiceLengthIssues(before, both);

    // A copy shares every measure (ADR-0051): the same answer, none of it
    // summed again (told nothing was found before, it finds nothing).
    Song after = before;
    CHECK(voiceLengthIssues(after, both, &before, found) == found);
    CHECK(voiceLengthIssues(after, both, &before, {}).empty());

    // Measure 1 filled, measure 2 made short: found again there only.
    after.track(0).staff(0).measure(1).voices[0].beats.push_back(
        Beat{.duration = Duration(NoteValue::Quarter, 1)});
    after.track(0).staff(0).measure(1).voices[0].beats.push_back(
        Beat{.duration = Duration(NoteValue::Quarter)});
    after.track(0).staff(0).measure(2).voices[0].beats = {note(NoteValue::Eighth)};
    CHECK(voiceLengthIssues(after, both, &before, found) == lengthsOf(after, {0, 1}));

    // What was found reused under a measure whose time signature changed
    // would be wrong: 3/4 from measure 1 makes the whole and quarter of
    // measure 3 longer still, and the quarter of measure 1 shorter.
    Song threeFour = before;
    changeTimeSignature(before, 1, TimeSignature(3, 4))->apply(threeFour);
    CHECK(voiceLengthIssues(threeFour, both, &before, found) == lengthsOf(threeFour, {0, 1}));

    // Songs whose measures do not line up are checked whole.
    Song longer = before;
    longer.appendMeasures(1);
    longer.track(1).staff(0).measure(4).voices[0].beats = {note(NoteValue::Quarter)};
    CHECK(voiceLengthIssues(longer, both, &before, found) == lengthsOf(longer, {0, 1}));
}
