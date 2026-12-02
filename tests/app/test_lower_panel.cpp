// SPDX-License-Identifier: AGPL-3.0-or-later
// The lower panel (ADR-0265): the marks of its ruler and grid, worked out from
// the sequence playback holds, and its lanes, kept as they were.
#include <ghostnote/audio/sequence.hpp>
#include <ghostnote/core/instrument.hpp>
#include <ghostnote/core/song.hpp>

#include <QObject>
#include <QString>
#include <catch2/catch_test_macros.hpp>
#include <lower_panel.hpp>

#include <cstddef>
#include <string>
#include <vector>

using ghostnote::app::LowerLanes;
using ghostnote::app::TimeMark;
using ghostnote::app::timeMarks;
using ghostnote::app::TimeWindow;
using ghostnote::audio::Sequence;
using ghostnote::audio::SequenceOptions;
using ghostnote::core::Instrument;
using ghostnote::core::InstrumentKind;
using ghostnote::core::Song;
using ghostnote::core::Staff;
using ghostnote::core::TimeSignature;
using ghostnote::core::Track;

namespace {

// Four measures of 4/4 at quarter = 120, two seconds each; the first two
// repeated, so that they play 1 2 1 2 3 4; "Intro" at the first, "Verse" at
// the third.
Song repeatedSong() {
    Song song;
    song.addTrack(
        Track("Piano", Instrument{.name = "Piano", .kind = InstrumentKind::Keyboard}, {Staff{}}));
    song.appendMeasures(4);
    song.measureHeader(0).repeatStart = true;
    song.measureHeader(1).repeatTimes = 2;
    song.measureHeader(0).section = "Intro";
    song.measureHeader(2).section = "Verse";
    return song;
}

// The marks as text: "m1" for the start of written measure 1 (numbered "M1"),
// "b" for a beat, "|Intro" after a section's start.
std::string marks(const std::vector<TimeMark>& found, const Song& song) {
    std::string out;
    for (const TimeMark& mark : found) {
        out += out.empty() ? "" : " ";
        if (mark.beat != 0) {
            out += "b";
            continue;
        }
        out += (mark.numbered ? "M" : "m") + std::to_string(mark.measure + 1);
        if (mark.section) {
            out += "|" + song.measureHeader(mark.measure).section;
        }
    }
    return out;
}

std::vector<float> xs(const std::vector<TimeMark>& found) {
    std::vector<float> out;
    for (const TimeMark& mark : found) {
        out.push_back(mark.x);
    }
    return out;
}

} // namespace

TEST_CASE("Lower panel: the ruler marks the measures as they play, their beats and sections",
          "[app][lower]") {
    const Song song = repeatedSong();
    const Sequence sequence(song);
    REQUIRE(sequence.measures().size() == 6);

    // 20 pixels a second: a measure 40 pixels, a beat 10.
    const TimeWindow window{.start = 0.0, .pixelsPerSecond = 20.0, .width = 1000.0};
    SECTION("every measure numbered, the beats while they stand 8 pixels apart") {
        const auto found = timeMarks(sequence, song, window, 8.0, 30.0);
        CHECK(marks(found, song) ==
              "M1|Intro b b b M2 b b b M1|Intro b b b M2 b b b M3|Verse b b b "
              "M4 b b b");
        CHECK(found.front().x == 0.0f);
        CHECK(found[4].x == 40.0f);
        CHECK(found[5].x == 50.0f);
    }
    SECTION("numbers every two measures, from the first, and no beats when they crowd") {
        const auto found = timeMarks(sequence, song, window, 12.0, 50.0);
        CHECK(marks(found, song) == "M1|Intro m2 M1|Intro m2 M3|Verse m4");
    }
    SECTION("only what the window shows, a measure begun before it by its beats") {
        // 3 to 8 seconds: the second half of measure 2, measures 1 and 2 again.
        const TimeWindow part{.start = 3.0, .pixelsPerSecond = 20.0, .width = 100.0};
        const auto found = timeMarks(sequence, song, part, 8.0, 30.0);
        CHECK(marks(found, song) == "b b M1|Intro b b b M2 b b b");
        CHECK(xs(found) == std::vector<float>{0.0f, 10.0f, 20.0f, 30.0f, 40.0f, 50.0f, 60.0f, 70.0f,
                                              80.0f, 90.0f});
    }
    SECTION("the practice speed does not stretch it: times are at the written tempo") {
        const Sequence slower(song, SequenceOptions{.speed = 0.5});
        CHECK(timeMarks(slower, song, window, 8.0, 30.0) ==
              timeMarks(sequence, song, window, 8.0, 30.0));
    }
    SECTION("a compound meter's beats are its pulses") {
        Song compound = repeatedSong();
        for (std::size_t measure = 0; measure < compound.measureCount(); ++measure) {
            compound.measureHeader(measure).timeSignature = TimeSignature(6, 8);
        }
        const Sequence played(compound);
        const TimeWindow first{.start = 0.0, .pixelsPerSecond = 20.0, .width = 31.0};
        // A measure of 6/8 at quarter = 120 is 1.5 seconds, two pulses.
        CHECK(marks(timeMarks(played, compound, first, 8.0, 30.0), compound) == "M1|Intro b M2");
    }
    SECTION("nothing before a song plays or in an empty window") {
        const Song empty;
        CHECK(timeMarks(Sequence(empty), empty, window, 8.0, 30.0).empty());
        CHECK(
            timeMarks(sequence, song, TimeWindow{.start = 0.0, .pixelsPerSecond = 20.0}, 8.0, 30.0)
                .empty());
    }
}

TEST_CASE("Lower panel: a time window turns seconds into pixels and back", "[app][lower]") {
    const TimeWindow window{.start = 2.0, .pixelsPerSecond = 50.0, .width = 400.0};
    CHECK(window.x(3.0) == 50.0);
    CHECK(window.seconds(100.0) == 4.0);
    CHECK(window.end() == 10.0);
}

TEST_CASE("Lower panel: the lanes, named, shown or hidden and resized, come back as they were",
          "[app][lower]") {
    LowerLanes lanes;
    REQUIRE(lanes.rowCount() == 4);
    // In their order, the notes and the dynamics shown at first.
    CHECK(lanes.lanes() == QStringList{QStringLiteral("notes"), QStringLiteral("dynamics"),
                                       QStringLiteral("volume"), QStringLiteral("pan")});
    CHECK(lanes.isShown(QStringLiteral("notes")));
    CHECK(lanes.isShown(QStringLiteral("dynamics")));
    CHECK_FALSE(lanes.isShown(QStringLiteral("volume")));
    CHECK_FALSE(lanes.isShown(QStringLiteral("pan")));
    CHECK(lanes.shownHeight() == LowerLanes::kNotesHeight + LowerLanes::kLaneHeight);
    const QString first = lanes.state();

    int changed = 0;
    QObject::connect(&lanes, &LowerLanes::changed, [&changed] { ++changed; });
    lanes.show(QStringLiteral("volume"), true);
    lanes.show(QStringLiteral("dynamics"), false);
    lanes.resize(QStringLiteral("volume"), 90);
    lanes.resize(QStringLiteral("notes"), 10);  // no shorter than a notes lane can be
    lanes.resize(QStringLiteral("pan"), 5000);  // no taller than a lane can be
    lanes.resize(QStringLiteral("tempo"), 90);  // a lane there is not
    lanes.show(QStringLiteral("volume"), true); // as it is: nothing changes
    CHECK(changed == 5);
    CHECK(lanes.height(QStringLiteral("volume")) == 90);
    CHECK(lanes.height(QStringLiteral("notes")) == LowerLanes::kSmallestNotes);
    CHECK(lanes.height(QStringLiteral("pan")) == LowerLanes::kTallest);
    CHECK(lanes.shownHeight() == LowerLanes::kSmallestNotes + 90);
    CHECK(lanes.shownLanes() == QStringList{QStringLiteral("notes"), QStringLiteral("volume")});
    CHECK(lanes.data(lanes.index(2), LowerLanes::ShownRole).toBool());
    CHECK(lanes.data(lanes.index(2), LowerLanes::SizeRole).toInt() == 90);
    CHECK(lanes.data(lanes.index(2), LowerLanes::NameRole).toString() == LowerLanes::tr("Volume"));

    // Kept as one text, read back as it was.
    LowerLanes next;
    next.setState(lanes.state());
    CHECK(next.state() == lanes.state());
    CHECK(next.isShown(QStringLiteral("volume")));
    CHECK_FALSE(next.isShown(QStringLiteral("dynamics")));
    CHECK(next.height(QStringLiteral("volume")) == 90);

    // What it cannot read leaves a lane as it first is; a lane it does not
    // know is left out, the heights kept within bounds.
    LowerLanes read;
    read.setState(QStringLiteral("pan 1 70,ghost 1 50,volume x 2,notes 0 9999"));
    CHECK(read.isShown(QStringLiteral("pan")));
    CHECK(read.height(QStringLiteral("pan")) == 70);
    CHECK_FALSE(read.isShown(QStringLiteral("volume")));
    CHECK(read.height(QStringLiteral("volume")) == LowerLanes::kLaneHeight);
    CHECK_FALSE(read.isShown(QStringLiteral("notes")));
    CHECK(read.height(QStringLiteral("notes")) == LowerLanes::kTallest);
    CHECK(read.isShown(QStringLiteral("dynamics"))); // not in the text: as at first
    read.setState(QString());
    CHECK(read.state() == first);
}
