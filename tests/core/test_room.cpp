// SPDX-License-Identifier: AGPL-3.0-or-later
#include <ghostnote/core/commands.hpp>
#include <ghostnote/core/document.hpp>
#include <ghostnote/core/entry.hpp>
#include <ghostnote/core/instrument.hpp>
#include <ghostnote/core/song.hpp>

#include <catch2/catch_test_macros.hpp>

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace ghostnote::core;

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

namespace {

const Duration kHalf(NoteValue::Half);

// guitarSong() with a second voice of two half notes in its first measure,
// and a bass under it playing four quarter notes there.
Song bandSong() {
    Song song = guitarSong();
    Staff& guitar = song.track(0).staff(0);
    guitar.measure(0).voices[1].beats = {
        Beat{.duration = kHalf, .notes = {guitar.frettedNote(1, 0)}},
        Beat{.duration = kHalf, .notes = {guitar.frettedNote(1, 3)}}};
    song.addTrack(Track::fromPreset(*findInstrumentPreset("electric-bass")));
    Staff& bass = song.track(1).staff(0);
    for (int fret = 0; fret < 4; ++fret) {
        bass.measure(0).voices[0].beats.push_back(
            Beat{.duration = kQuarter, .notes = {bass.frettedNote(4, fret)}});
    }
    bass.measure(1).voices[0].beats = {Beat{.duration = kWhole}};
    return song;
}

Caret on(std::size_t track, std::size_t voice, std::size_t beat) {
    return Caret{.track = track, .measure = 0, .voice = voice, .beat = beat, .string = 1};
}

const Beat& beatOf(const Song& song, std::size_t track, std::size_t voice, std::size_t beat) {
    return song.track(track).staff(0).measure(0).voices[voice].beats[beat];
}

const std::vector<std::size_t> kBoth{0, 1};

} // namespace

TEST_CASE("Room: a column has one room, on the caret's beat", "[core][room]") {
    Document doc(bandSong());
    // The bass's second beat holds room before the column at a quarter.
    doc.execute(setRoom(doc.song(), on(1, 0, 1), 4).command);
    CHECK(columnRoomAt(doc.song(), on(0, 0, 1), kBoth) == 4);

    Entry entry = setColumnRoom(doc.song(), on(0, 0, 1), kBoth, 6);
    REQUIRE(entry.command != nullptr);
    CHECK(entry.caret == on(0, 0, 1));
    doc.execute(std::move(entry.command));
    CHECK(beatOf(doc.song(), 0, 0, 1).room == 6);
    CHECK(beatOf(doc.song(), 1, 0, 1).room == 0);
    CHECK(columnRoomAt(doc.song(), on(1, 0, 1), kBoth) == 6);
    CHECK(doc.undoName() == "Set room");
    CHECK_FALSE(doc.lastChanges().sound);
    doc.undo();
    CHECK(beatOf(doc.song(), 0, 0, 1).room == 0);
    CHECK(beatOf(doc.song(), 1, 0, 1).room == 4);
}

TEST_CASE("Room: on the free slot it goes to a beat starting there", "[core][room]") {
    Document doc(bandSong());
    // The guitar's first voice ends at a half: its second voice starts a beat
    // there, which comes before the bass's.
    doc.execute(setColumnRoom(doc.song(), on(0, 0, 2), kBoth, 4).command);
    CHECK(beatOf(doc.song(), 0, 1, 1).room == 4);
    CHECK(beatOf(doc.song(), 1, 0, 2).room == 0);
    doc.undo();

    // Without one in the caret's staff, the first of the staves shown.
    Song noSecondVoice = bandSong();
    noSecondVoice.track(0).staff(0).measure(0).voices[1].beats.clear();
    Document alone(std::move(noSecondVoice));
    alone.execute(setColumnRoom(alone.song(), on(0, 0, 2), kBoth, 4).command);
    CHECK(beatOf(alone.song(), 1, 0, 2).room == 4);
    // Where no beat of the staves shown starts, nothing changes.
    CHECK(setColumnRoom(alone.song(), on(0, 0, 2), std::vector<std::size_t>{0}, 4).command ==
          nullptr);
}

TEST_CASE("Room: none clears the column; tracks not shown keep theirs", "[core][room]") {
    Document doc(bandSong());
    doc.execute(setRoom(doc.song(), on(0, 0, 0), 2).command);
    doc.execute(setRoom(doc.song(), on(0, 1, 0), -3).command);
    doc.execute(setRoom(doc.song(), on(1, 0, 0), 5).command);
    // The largest positive room, or the most negative when none is positive.
    CHECK(columnRoomAt(doc.song(), on(0, 0, 0), kBoth) == 5);
    CHECK(columnRoomAt(doc.song(), on(0, 0, 0), std::vector<std::size_t>{0}) == 2);

    doc.execute(setColumnRoom(doc.song(), on(0, 0, 0), std::vector<std::size_t>{0}, 0).command);
    CHECK(doc.undoName() == "Remove room");
    CHECK(beatOf(doc.song(), 0, 0, 0).room == 0);
    CHECK(beatOf(doc.song(), 0, 1, 0).room == 0);
    CHECK(beatOf(doc.song(), 1, 0, 0).room == 5);
    CHECK(columnRoomAt(doc.song(), on(0, 0, 0), std::vector<std::size_t>{0}) == 0);

    // Nothing to do: the column has that room on that beat alone.
    CHECK(setColumnRoom(doc.song(), on(1, 0, 0), kBoth, 5).command == nullptr);
    doc.execute(setRoom(doc.song(), on(1, 0, 0), -3).command);
    CHECK(columnRoomAt(doc.song(), on(0, 0, 0), kBoth) == -3);
    CHECK_THROWS_AS(setColumnRoom(doc.song(), on(0, 0, 0), kBoth, Beat::kMaxRoom + 1),
                    std::out_of_range);
    CHECK_THROWS_AS(setColumnRoom(doc.song(), on(0, 0, 0), std::vector<std::size_t>{2}, 1),
                    std::out_of_range);
}

TEST_CASE("Room: any column of the caret's measure, the caret staying", "[core][room]") {
    Document doc(bandSong());
    // The caret on the guitar's first beat; the column at three quarters has
    // the bass's fourth beat only.
    const Fraction threeQuarters(3, 4);
    Entry entry = setColumnRoom(doc.song(), on(0, 0, 0), threeQuarters, kBoth, 4);
    REQUIRE(entry.command != nullptr);
    CHECK(entry.caret == on(0, 0, 0));
    doc.execute(std::move(entry.command));
    CHECK(beatOf(doc.song(), 1, 0, 3).room == 4);
    CHECK(columnRoomAt(doc.song(), on(0, 0, 0), threeQuarters, kBoth) == 4);
    CHECK(columnRoomAt(doc.song(), on(0, 0, 0), kBoth) == 0);

    // At a half the guitar's second voice starts a beat, before the bass's;
    // the caret's own beat wins only where it starts.
    doc.execute(setRoom(doc.song(), on(1, 0, 2), 2).command);
    doc.execute(setColumnRoom(doc.song(), on(0, 0, 0), Fraction(1, 2), kBoth, -2).command);
    CHECK(beatOf(doc.song(), 0, 1, 1).room == -2);
    CHECK(beatOf(doc.song(), 1, 0, 2).room == 0);
    doc.execute(setColumnRoom(doc.song(), on(0, 0, 1), Fraction(1, 4), kBoth, 3).command);
    CHECK(beatOf(doc.song(), 0, 0, 1).room == 3);

    // Where no beat starts, nothing changes.
    CHECK(setColumnRoom(doc.song(), on(0, 0, 0), Fraction(1, 8), kBoth, 4).command == nullptr);
    CHECK(columnRoomAt(doc.song(), on(0, 0, 0), Fraction(1, 8), kBoth) == 0);
}
