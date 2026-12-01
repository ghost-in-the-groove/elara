// SPDX-License-Identifier: AGPL-3.0-or-later
// Insert mode: typing a note on a beat puts a new beat before it, which pushes
// the rest of the measure on (ADR-0021 lets the voice run long).
#include <ghostnote/core/document.hpp>
#include <ghostnote/core/edit_session.hpp>
#include <ghostnote/core/entry.hpp>
#include <ghostnote/core/instrument.hpp>
#include <ghostnote/core/song.hpp>
#include <ghostnote/core/validation.hpp>

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cstddef>
#include <utility>

using namespace ghostnote::core;

namespace {

const Duration kQuarter(NoteValue::Quarter);
const Duration kHalf(NoteValue::Half);
const Duration kWhole(NoteValue::Whole);

/// A guitar in 4/4 over three measures: two quarter notes in the first, a
/// whole note in the second and nothing in the third.
Song guitarSong() {
    Song song;
    song.appendMeasures(3);
    song.addTrack(Track::fromPreset(*findInstrumentPreset("electric-guitar")));
    Staff& staff = song.track(0).staff(0);
    staff.measure(0).voices[0].beats = {
        Beat{.duration = kQuarter, .notes = {staff.frettedNote(6, 3)}},
        Beat{.duration = kQuarter, .notes = {staff.frettedNote(5, 2)}}};
    staff.measure(1).voices[0].beats = {
        Beat{.duration = kWhole, .notes = {staff.frettedNote(1, 0)}}};
    return song;
}

Caret at(std::size_t measure, std::size_t beat, int string = 1) {
    return Caret{.measure = measure, .beat = beat, .string = string};
}

const Voice& firstVoice(const Song& song, std::size_t measure) {
    return song.track(0).staff(0).measure(measure).voices[0];
}

/// Executes an entry that must change the song and returns its caret.
Caret run(Document& doc, Entry entry) {
    REQUIRE(entry.command != nullptr);
    doc.execute(std::move(entry.command));
    return entry.caret;
}

int fretOf(const Beat& beat) {
    REQUIRE(beat.notes.size() == 1);
    REQUIRE(beat.notes.front().position.has_value());
    return beat.notes.front().position->fret;
}

} // namespace

TEST_CASE("Insert mode: a fret goes on a new beat before the caret's", "[core][entry]") {
    Document doc(guitarSong());
    const Beat second = firstVoice(doc.song(), 0).beats[1];

    // On the second beat: a half holding fret 5 on string 2 goes before it.
    const Caret caret = run(doc, enterFret(doc.song(), at(0, 1, 2), 5, kHalf, TypingMode::Insert));
    CHECK(caret == at(0, 1, 2)); // the caret stays on the new beat
    CHECK(doc.undoName() == "Insert note");
    const Voice& voice = firstVoice(doc.song(), 0);
    REQUIRE(voice.beats.size() == 3);
    CHECK(voice.beats[1].duration == kHalf);
    CHECK(voice.beats[1].notes.front().position->string == 2);
    CHECK(fretOf(voice.beats[1]) == 5);
    CHECK(voice.beats[2] == second); // pushed on, as it was
    const TimeSignature time = doc.song().measureHeader(0).timeSignature;
    CHECK(voiceFill(voice, time) == VoiceFill::Complete);

    // Pushed past the barline, the voice runs long and stays in its measure.
    run(doc, enterFret(doc.song(), at(1, 0), 7, kQuarter, TypingMode::Insert));
    CHECK(firstVoice(doc.song(), 1).beats.size() == 2);
    CHECK(voiceFill(firstVoice(doc.song(), 1), time) == VoiceFill::Overfull);
    CHECK(firstVoice(doc.song(), 2).beats.empty());

    // On the free slot it types as overwriting does: a beat at the end.
    const Entry slot = enterFret(doc.song(), at(2, 0), 3, kQuarter, TypingMode::Insert);
    const Entry over = enterFret(doc.song(), at(2, 0), 3, kQuarter);
    REQUIRE((slot.command && over.command));
    CHECK(slot.command->name() == over.command->name());

    // Refused as overwriting is: off the neck.
    CHECK(enterFret(doc.song(), at(0, 0), 40, kQuarter, TypingMode::Insert).refused ==
          Refusal::OffTheNeck);
}

TEST_CASE("Insert mode: a note name goes on a new beat, its octave from the beat before",
          "[core][entry]") {
    const Song song = guitarSong();

    // The octave overwriting picks on the second beat, after the same beat.
    Document over(song);
    run(over, enterPitch(over.song(), at(0, 1), Step::E, kQuarter));
    const Pitch expected = firstVoice(over.song(), 0).beats[1].notes.front().pitch;

    Document doc(song);
    run(doc, enterPitch(doc.song(), at(0, 1), Step::E, kQuarter, PitchMode::Replace,
                        TypingMode::Insert));
    const Voice& voice = firstVoice(doc.song(), 0);
    REQUIRE(voice.beats.size() == 3);
    CHECK(voice.beats[1].notes.front().pitch == expected);
    CHECK(voice.beats[2] == firstVoice(song, 0).beats[1]);

    // Added to a chord, a note joins the caret's beat as it does now.
    run(doc, enterPitch(doc.song(), at(0, 2), Step::G, kQuarter, PitchMode::AddToChord,
                        TypingMode::Insert));
    CHECK(firstVoice(doc.song(), 0).beats.size() == 3);
    CHECK(firstVoice(doc.song(), 0).beats[2].notes.size() == 2);
}

TEST_CASE("Insert mode: the session types it, two digits making one inserted fret",
          "[core][session]") {
    using namespace std::chrono_literals;
    Document doc(guitarSong());
    EditSession session;
    CHECK(session.typing() == TypingMode::Overwrite);
    session.setTyping(TypingMode::Insert);
    CHECK(session.typing() == TypingMode::Insert);
    session.place(doc.song(), at(0, 1));

    EditSession::Clock::time_point now{};
    CHECK(session.typeDigit(doc, 1, now).changed);
    CHECK(session.typeDigit(doc, 2, now + 100ms).changed);
    const Voice& voice = firstVoice(doc.song(), 0);
    REQUIRE(voice.beats.size() == 3); // one beat inserted, not two
    CHECK(fretOf(voice.beats[1]) == 12);
    CHECK(session.caret().beat == 1);
    CHECK(doc.undoCount() == 1);
    doc.undo();
    CHECK(firstVoice(doc.song(), 0).beats.size() == 2);
}
