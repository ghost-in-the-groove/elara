// SPDX-License-Identifier: AGPL-3.0-or-later
// Clearing the layout adjustments of a range, and counting them (ADR-0152).
#include <ghostnote/core/commands.hpp>
#include <ghostnote/core/document.hpp>
#include <ghostnote/core/measure_layout.hpp>
#include <ghostnote/core/song.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

using ghostnote::core::Beat;
using ghostnote::core::Break;
using ghostnote::core::changeBreaks;
using ghostnote::core::changeMeasureSpacing;
using ghostnote::core::Clef;
using ghostnote::core::Document;
using ghostnote::core::Duration;
using ghostnote::core::Instrument;
using ghostnote::core::LayoutAdjustmentCount;
using ghostnote::core::layoutAdjustmentCount;
using ghostnote::core::LayoutParts;
using ghostnote::core::LayoutScope;
using ghostnote::core::MeasureLayout;
using ghostnote::core::NoteValue;
using ghostnote::core::resetLayout;
using ghostnote::core::Song;
using ghostnote::core::Staff;
using ghostnote::core::Track;

namespace {

const LayoutScope kSong = LayoutScope::song();
const LayoutScope kFirst = LayoutScope::ofTrack(0);
constexpr LayoutParts kRoom{.room = true};
constexpr LayoutParts kSpacing{.spacing = true};
constexpr LayoutParts kBreaks{.breaks = true};

// Room before the second of four quarter rests.
std::vector<Beat> roomy() {
    std::vector<Beat> beats(4, Beat{.duration = Duration(NoteValue::Quarter)});
    beats[1].room = 4;
    return beats;
}

// Eight measures of two two-staff tracks: room in measures 1 and 3 of the
// first track's first staff and measure 6 of its second, and in measure 2 of
// the second track; the first track's spacing at 1 and 5 and its breaks at 2
// and 4; the song's break at 3.
Song adjusted() {
    Song song;
    song.appendMeasures(8);
    for (int t = 0; t < 2; ++t) {
        song.addTrack(
            Track("Part", Instrument{.name = "Part"}, {Staff(Clef::Treble), Staff(Clef::Bass)}));
    }
    song.track(0).staff(0).measure(1).voices[0].beats = roomy();
    song.track(0).staff(0).measure(3).voices[0].beats = roomy();
    song.track(0).staff(1).measure(6).voices[0].beats = roomy();
    song.track(1).staff(0).measure(2).voices[0].beats = roomy();
    const std::pair<std::size_t, std::uint8_t> spacings[] = {{1, 150}, {5, 70}};
    changeMeasureSpacing(song, kFirst, spacings)->apply(song);
    const std::pair<std::size_t, Break> breaks[] = {{2, Break::System}, {4, Break::Page}};
    changeBreaks(song, kFirst, breaks)->apply(song);
    const std::pair<std::size_t, Break> songBreaks[] = {{3, Break::Keep}};
    changeBreaks(song, kSong, songBreaks)->apply(song);
    return song;
}

} // namespace

TEST_CASE("The layout adjustments of a range are counted by kind", "[core][reset_layout]") {
    const Song song = adjusted();
    CHECK(layoutAdjustmentCount(song, kFirst, 0, 4, LayoutParts::all()) ==
          LayoutAdjustmentCount{.room = 2, .spacing = 1, .breaks = 1});
    CHECK(layoutAdjustmentCount(song, kFirst, 0, 8, LayoutParts::all()) ==
          LayoutAdjustmentCount{.room = 3, .spacing = 2, .breaks = 2});
    CHECK(layoutAdjustmentCount(song, kFirst, 0, 8, kSpacing) ==
          LayoutAdjustmentCount{.spacing = 2});
    // The song's scope: room in every track, its own breaks.
    CHECK(layoutAdjustmentCount(song, kSong, 0, 8, LayoutParts::all()) ==
          LayoutAdjustmentCount{.room = 4, .breaks = 1});
    CHECK(layoutAdjustmentCount(song, kFirst, 7, 8, LayoutParts::all()).total() == 0);
    CHECK(layoutAdjustmentCount(song, kFirst, 3, 3, LayoutParts::all()).total() == 0);
}

TEST_CASE("Clearing one kind of adjustment in a range is one step that does not change the sound",
          "[core][reset_layout]") {
    Document doc(adjusted());
    const Song before = doc.song();
    const auto clear = [&](LayoutParts parts) {
        auto command = resetLayout(doc.song(), kFirst, 0, 4, parts);
        REQUIRE(command);
        CHECK(command->name() == "Clear layout adjustments");
        doc.execute(std::move(command));
        CHECK(doc.lastChanges().notation);
        CHECK_FALSE(doc.lastChanges().sound);
    };

    clear(kRoom);
    CHECK(layoutAdjustmentCount(doc.song(), kFirst, 0, 8, LayoutParts::all()) ==
          LayoutAdjustmentCount{.room = 1, .spacing = 2, .breaks = 2}); // measure 6 is outside
    CHECK(doc.song().track(1).staff(0).measure(2).voices[0].beats[1].room == 4); // other track
    doc.undo();
    CHECK(doc.song() == before);

    clear(kSpacing);
    CHECK(doc.song().measureLayout(kFirst, 1).spacing == MeasureLayout::kDefaultSpacing);
    CHECK(doc.song().measureLayout(kFirst, 5).spacing == 70);
    CHECK(doc.song().measureLayout(kFirst, 2).breakBefore == Break::System);
    doc.undo();

    clear(kBreaks);
    CHECK(doc.song().measureLayout(kFirst, 2).breakBefore == Break::Auto);
    CHECK(doc.song().measureLayout(kFirst, 4).breakBefore == Break::Page);
    CHECK(doc.song().measureLayout(kFirst, 1).spacing == 150);
    CHECK(doc.song().measureLayout(kSong, 3).breakBefore == Break::Keep); // the song's
    doc.undo();
    CHECK(doc.song() == before);
}

TEST_CASE("Clearing everything of a scope leaves it holding no measure layouts",
          "[core][reset_layout]") {
    Document doc(adjusted());
    const Song before = doc.song();
    auto command = resetLayout(doc.song(), kFirst, 0, 8, LayoutParts::all());
    REQUIRE(command);
    doc.execute(std::move(command));
    CHECK_FALSE(doc.song().measureLayouts(kFirst));
    CHECK(layoutAdjustmentCount(doc.song(), kFirst, 0, 8, LayoutParts::all()).total() == 0);
    CHECK(layoutAdjustmentCount(doc.song(), kSong, 0, 8, LayoutParts::all()) ==
          LayoutAdjustmentCount{.room = 1, .breaks = 1});
    CHECK(doc.undoCount() == 1);
    doc.undo();
    CHECK(doc.song() == before);

    // The song's scope clears room in every track.
    doc.execute(resetLayout(doc.song(), kSong, 0, 8, kRoom));
    CHECK(layoutAdjustmentCount(doc.song(), kSong, 0, 8, kRoom).total() == 0);
}

TEST_CASE("Clearing copies only the measures that hold room", "[core][reset_layout]") {
    Document doc(adjusted());
    const Song before = doc.song();
    doc.execute(resetLayout(doc.song(), kSong, 0, 8, kRoom));
    for (std::size_t t = 0; t < 2; ++t) {
        for (std::size_t s = 0; s < 2; ++s) {
            for (std::size_t m = 0; m < 8; ++m) {
                CAPTURE(t, s, m);
                const bool held =
                    std::ranges::any_of(before.track(t).staff(s).measure(m).voices[0].beats,
                                        [](const Beat& beat) { return beat.room != 0; });
                CHECK(doc.song().track(t).staff(s).sharedMeasure(m).shares(
                          before.track(t).staff(s).sharedMeasure(m)) == !held);
            }
        }
    }
}

TEST_CASE("Nothing to clear is no command, and a bad range is refused", "[core][reset_layout]") {
    const Song song = adjusted();
    CHECK_FALSE(resetLayout(song, kFirst, 6, 8, kSpacing));
    CHECK_FALSE(resetLayout(song, kFirst, 0, 8, LayoutParts{}));
    CHECK_FALSE(resetLayout(Song(), kSong, 0, 0, LayoutParts::all()));
    CHECK_THROWS_AS(resetLayout(song, kFirst, 5, 4, LayoutParts::all()), std::out_of_range);
    CHECK_THROWS_AS(resetLayout(song, kFirst, 0, 9, LayoutParts::all()), std::out_of_range);
    CHECK_THROWS_AS(resetLayout(song, LayoutScope::ofTrack(2), 0, 1, LayoutParts::all()),
                    std::out_of_range);
    CHECK_THROWS_AS(layoutAdjustmentCount(song, kFirst, 0, 9, kRoom), std::out_of_range);
}
