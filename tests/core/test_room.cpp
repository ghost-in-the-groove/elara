// SPDX-License-Identifier: AGPL-3.0-or-later
#include <elara/core/commands.hpp>
#include <elara/core/document.hpp>
#include <elara/core/entry.hpp>
#include <elara/core/instrument.hpp>
#include <elara/core/song.hpp>

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace elara::core;

namespace {

// Beat's members as they were before room (ADR-0152): room must fit in the
// padding after the duration, on every compiler CI builds with.
struct BeatWithoutRoom {
    Duration duration{};
    std::vector<Note> notes{};
    BeatEffects effects{};
    std::vector<Grace> graces{};
    SharedOptional<ChordSymbol> chord{};
    SharedOptional<std::string> text{};
    SharedOptional<std::vector<Syllable>> lyrics{};
};
static_assert(sizeof(Beat) == sizeof(BeatWithoutRoom), "room must not make a beat larger");

const Duration kQuarter(NoteValue::Quarter);
const Duration kWhole(NoteValue::Whole);

// A guitar in 4/4: two quarter notes in the first measure, a whole rest in
// the second.
Song guitarSong() {
    Song song;
    song.appendMeasures(2);
    song.addTrack(Track::fromPreset(*findInstrumentPreset("electric-guitar")));
    Staff& staff = song.track(0).staff(0);
    staff.measure(0).voices[0].beats = {
        Beat{.duration = kQuarter, .notes = {staff.frettedNote(6, 3)}},
        Beat{.duration = kQuarter, .notes = {staff.frettedNote(5, 2)}}};
    staff.measure(1).voices[0].beats = {Beat{.duration = kWhole}};
    return song;
}

Caret at(std::size_t measure, std::size_t beat) {
    return Caret{.measure = measure, .beat = beat, .string = 1};
}

const Beat& beatAt(const Song& song, std::size_t measure, std::size_t beat) {
    return song.track(0).staff(0).measure(measure).voices[0].beats[beat];
}

} // namespace

TEST_CASE("Room: a beat holds it in a byte it already had", "[core][room]") {
    CHECK(Beat{}.room == 0);
    CHECK(sizeof(Beat) == sizeof(BeatWithoutRoom));
    // Beats that differ only in room are different beats.
    CHECK(Beat{.duration = kQuarter, .room = 4} != Beat{.duration = kQuarter});
}

TEST_CASE("Room: set at the caret's beat as one undo step that does not sound", "[core][room]") {
    Document doc(guitarSong());
    Entry entry = setRoom(doc.song(), at(0, 1), 6);
    REQUIRE(entry.command != nullptr);
    CHECK(entry.caret.beat == 1); // the caret stays
    doc.execute(std::move(entry.command));
    CHECK(beatAt(doc.song(), 0, 1).room == 6);
    CHECK(roomAt(doc.song(), at(0, 1)) == 6);
    CHECK(beatAt(doc.song(), 0, 0).room == 0);
    CHECK(doc.undoName() == "Set room");
    CHECK(doc.lastChanges().notation);
    CHECK_FALSE(doc.lastChanges().sound); // A12
    CHECK(beatAt(doc.song(), 0, 1).notes.size() == 1);

    // On a rest, and taken away below the ink.
    doc.execute(setRoom(doc.song(), at(1, 0), Beat::kMinRoom).command);
    CHECK(roomAt(doc.song(), at(1, 0)) == Beat::kMinRoom);
    CHECK_FALSE(doc.lastChanges().sound);

    // 0 takes it away.
    doc.execute(setRoom(doc.song(), at(0, 1), 0).command);
    CHECK(doc.undoName() == "Remove room");
    CHECK(roomAt(doc.song(), at(0, 1)) == 0);
    doc.undo();
    CHECK(roomAt(doc.song(), at(0, 1)) == 6);
    doc.undo();
    doc.undo();
    CHECK(roomAt(doc.song(), at(0, 1)) == 0);
    doc.redo();
    CHECK(roomAt(doc.song(), at(0, 1)) == 6);
}

TEST_CASE("Room: nothing changes on the free slot or when the beat has it", "[core][room]") {
    Document doc(guitarSong());
    CHECK(setRoom(doc.song(), at(0, 0), 0).command == nullptr);
    CHECK(setRoom(doc.song(), at(0, 2), 4).command == nullptr); // the free slot
    CHECK(roomAt(doc.song(), at(0, 2)) == 0);
    doc.execute(setRoom(doc.song(), at(0, 0), Beat::kMaxRoom).command);
    CHECK(setRoom(doc.song(), at(0, 0), Beat::kMaxRoom).command == nullptr);
}

TEST_CASE("Room: outside -2 to 10 staff spaces is rejected", "[core][room]") {
    const Song song = guitarSong();
    CHECK_THROWS_AS(setRoom(song, at(0, 0), Beat::kMinRoom - 1), std::out_of_range);
    CHECK_THROWS_AS(setRoom(song, at(0, 0), Beat::kMaxRoom + 1), std::out_of_range);
    CHECK_NOTHROW(setRoom(song, at(0, 0), Beat::kMinRoom));
}

TEST_CASE("Room: a measure that differs only in room does not change the sound", "[core][room]") {
    Document doc(guitarSong());
    Measure roomy = doc.song().track(0).staff(0).measure(0);
    roomy.voices[0].beats[0].room = 3;
    roomy.voices[0].beats[1].text = SharedOptional(std::string("rit."));
    doc.execute(std::make_unique<ReplaceMeasure>(0, 0, 0, roomy));
    CHECK_FALSE(doc.lastChanges().sound);

    Measure louder = roomy;
    louder.voices[0].beats[0].room = 0;
    louder.voices[0].beats[0].notes.front().effects.dynamic = Dynamic::FF;
    doc.execute(std::make_unique<ReplaceMeasure>(0, 0, 0, louder));
    CHECK(doc.lastChanges().sound);
}
