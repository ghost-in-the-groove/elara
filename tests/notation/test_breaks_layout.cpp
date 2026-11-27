// SPDX-License-Identifier: AGPL-3.0-or-later
// Stored system and page breaks in the page layout (ADR-0152).
#include <elara/core/measure_layout.hpp>
#include <elara/core/song.hpp>
#include <elara/notation/display_list.hpp>
#include <elara/notation/layout_issues.hpp>
#include <elara/notation/page_layout.hpp>
#include <elara/notation/smufl.hpp>
#include <elara/notation/staff_layout.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <initializer_list>
#include <memory>
#include <random>
#include <span>
#include <utility>
#include <vector>

using elara::core::Beat;
using elara::core::Break;
using elara::core::Clef;
using elara::core::Duration;
using elara::core::Instrument;
using elara::core::LayoutScope;
using elara::core::MeasureLayout;
using elara::core::MeasureLayouts;
using elara::core::Note;
using elara::core::NoteValue;
using elara::core::Pitch;
using elara::core::Song;
using elara::core::Staff;
using elara::core::Track;
using elara::notation::DisplayList;
using elara::notation::EngravingFont;
using elara::notation::LayoutIssueKind;
using elara::notation::layoutIssues;
using elara::notation::layoutPages;
using elara::notation::layoutScope;
using elara::notation::PageLayoutCache;
using elara::notation::PageLayoutOptions;
using elara::notation::StaffSelection;
using elara::notation::SystemBox;

namespace {

const EngravingFont& bravura() {
    static const EngravingFont font = [] {
        auto loaded =
            EngravingFont::fromMetadataFile(std::filesystem::path(ELARA_FONT_DIR) / "Bravura.json");
        REQUIRE(loaded.has_value());
        return *std::move(loaded);
    }();
    return font;
}

std::vector<Beat> quarters(int from) {
    std::vector<Beat> beats;
    for (int i = 0; i < 4; ++i) {
        beats.push_back(Beat{.duration = Duration(NoteValue::Quarter),
                             .notes = {Note{.pitch = Pitch::fromMidi(60 + (from + i) % 12)}}});
    }
    return beats;
}

// `count` measures of quarter notes on each of `tracks` one-staff tracks.
Song song(std::size_t count, std::size_t tracks = 1) {
    Song made;
    made.appendMeasures(count);
    for (std::size_t t = 0; t < tracks; ++t) {
        made.addTrack(Track("Part", Instrument{.name = "Part"}, {Staff(Clef::Treble)}));
        for (std::size_t m = 0; m < count; ++m) {
            made.track(t).staff(0).measure(m).voices[0].beats = quarters(static_cast<int>(m));
        }
    }
    return made;
}

// `song` with `kind` before each of `measures` in `scope`.
Song withBreaks(Song song, LayoutScope scope, std::initializer_list<std::size_t> measures,
                Break kind = Break::System) {
    const MeasureLayouts& stored = song.measureLayouts(scope);
    std::vector<MeasureLayout> layouts =
        stored ? *stored : std::vector<MeasureLayout>(song.measureCount());
    for (const std::size_t m : measures) {
        layouts[m].breakBefore = kind;
    }
    song.setMeasureLayouts(scope, MeasureLayouts(std::move(layouts)));
    return song;
}

std::vector<StaffSelection> firstTrack() {
    return {StaffSelection{.track = 0}};
}

std::vector<StaffSelection> bothTracks() {
    return {StaffSelection{.track = 0}, StaffSelection{.track = 1}};
}

PageLayoutOptions plainOptions() {
    PageLayoutOptions options;
    options.credits = false;
    return options;
}

std::vector<SystemBox> systemsOf(const std::vector<DisplayList>& pages) {
    std::vector<SystemBox> systems;
    for (const DisplayList& page : pages) {
        systems.insert(systems.end(), page.systems.begin(), page.systems.end());
    }
    return systems;
}

std::vector<std::size_t> startsOf(const std::vector<DisplayList>& pages) {
    std::vector<std::size_t> starts;
    for (const SystemBox& system : systemsOf(pages)) {
        starts.push_back(system.firstMeasure);
    }
    return starts;
}

bool startsAt(const std::vector<DisplayList>& pages, std::size_t measure) {
    const std::vector<std::size_t> starts = startsOf(pages);
    return std::ranges::find(starts, measure) != starts.end();
}

// The first measure from `from` on that no system starts at.
std::size_t notAStart(const std::vector<DisplayList>& pages, std::size_t from = 2) {
    std::size_t m = from;
    while (startsAt(pages, m)) {
        ++m;
    }
    return m;
}

std::vector<DisplayList> laidOut(const Song& song, std::span<const StaffSelection> staves,
                                 const PageLayoutOptions& options = plainOptions()) {
    return layoutPages(song, staves, bravura(), options);
}

} // namespace

TEST_CASE("The layout scope is the track's when one track is shown", "[notation][breaks]") {
    const std::vector<StaffSelection> grand{StaffSelection{.track = 2, .staff = 0},
                                            StaffSelection{.track = 2, .staff = 1}};
    CHECK(layoutScope(grand) == LayoutScope::ofTrack(2));
    CHECK(layoutScope(bothTracks()) == LayoutScope::song());
    CHECK(layoutScope({}) == LayoutScope::song());
}

TEST_CASE("A stored system break starts a system", "[notation][breaks]") {
    const Song plain = song(40);
    const auto before = laidOut(plain, firstTrack());
    const std::size_t m = notAStart(before);
    REQUIRE(m < 30);
    const auto after = laidOut(withBreaks(plain, LayoutScope::ofTrack(0), {m}), firstTrack());
    CHECK(startsAt(after, m));
    // The systems before it end there, and the one ending at the break is not
    // stretched when short, as a short last system is not.
    const auto systems = systemsOf(after);
    const auto ending = std::ranges::find_if(
        systems, [&](const SystemBox& box) { return box.firstMeasure + box.measureCount == m; });
    REQUIRE(ending != systems.end());
    CHECK(ending->width <= systems.front().width + 1e-9);
}

TEST_CASE("A forced short system keeps its natural width", "[notation][breaks]") {
    const Song plain = song(20);
    const auto after = laidOut(withBreaks(plain, LayoutScope::ofTrack(0), {2}), firstTrack());
    const auto systems = systemsOf(after);
    REQUIRE(systems.size() >= 3);
    CHECK(systems[0].measureCount == 2);
    CHECK(systems[0].width < systems[1].width * 0.6);
}

TEST_CASE("A stored page break starts a page, and a system on an endless page",
          "[notation][breaks]") {
    const Song plain = song(30);
    const auto before = laidOut(plain, firstTrack());
    REQUIRE(before.size() == 1);
    const std::size_t m = systemsOf(before)[2].firstMeasure;
    const Song paged = withBreaks(plain, LayoutScope::ofTrack(0), {m}, Break::Page);
    const auto after = laidOut(paged, firstTrack());
    REQUIRE(after.size() == 2);
    CHECK(after[1].systems.front().firstMeasure == m);
    CHECK(after[0].systems.size() == 2);

    PageLayoutOptions endless = plainOptions();
    endless.height = 0.0;
    const auto scroll = laidOut(paged, firstTrack(), endless);
    REQUIRE(scroll.size() == 1);
    CHECK(startsAt(scroll, m));
}

TEST_CASE("Measures per system win over stored breaks", "[notation][breaks]") {
    PageLayoutOptions options = plainOptions();
    options.measuresPerSystem = 4;
    const auto pages =
        laidOut(withBreaks(song(16), LayoutScope::ofTrack(0), {5}), firstTrack(), options);
    CHECK(startsOf(pages) == std::vector<std::size_t>{0, 4, 8, 12});
}

TEST_CASE("A track's breaks apply when it is shown alone, the song's when tracks are together",
          "[notation][breaks]") {
    // A8.
    const Song plain = song(40, 2);
    const std::size_t alone = notAStart(laidOut(plain, firstTrack()));
    const std::size_t together = notAStart(laidOut(plain, bothTracks()), alone + 3);
    Song marked = withBreaks(plain, LayoutScope::ofTrack(0), {alone});
    marked = withBreaks(std::move(marked), LayoutScope::song(), {together});
    CHECK(startsAt(laidOut(marked, firstTrack()), alone));
    CHECK(startsAt(laidOut(marked, bothTracks()), together));
    const bool trackBreakShown = startsAt(laidOut(marked, bothTracks()), alone) &&
                                 !startsAt(laidOut(plain, bothTracks()), alone);
    CHECK_FALSE(trackBreakShown);
    // The second track alone reads its own, which hold nothing.
    const std::vector<StaffSelection> second{StaffSelection{.track = 1}};
    CHECK(laidOut(marked, second) == laidOut(plain, second));
}

TEST_CASE("Between stored breaks the systems depend only on the measures between them",
          "[notation][breaks]") {
    // A6: edits between two system breaks leave every system outside them as
    // it was.
    const Song base = withBreaks(song(48), LayoutScope::ofTrack(0), {12, 30});
    const auto outside = [](const std::vector<DisplayList>& pages) {
        std::vector<SystemBox> kept;
        for (const SystemBox& system : systemsOf(pages)) {
            if (system.firstMeasure < 12 || system.firstMeasure >= 30) {
                kept.push_back(system);
            }
        }
        return kept;
    };
    PageLayoutOptions endless = plainOptions();
    endless.height = 0.0; // pages do not move the systems after the edits
    const auto before = outside(laidOut(base, firstTrack(), endless));
    std::mt19937 random(11);
    Song edited = base;
    for (int step = 0; step < 20; ++step) {
        CAPTURE(step);
        const std::size_t m = 12 + std::uniform_int_distribution<std::size_t>(0, 17)(random);
        auto& beats = edited.track(0).staff(0).measure(m).voices[0].beats;
        switch (std::uniform_int_distribution<int>(0, 2)(random)) {
        case 0: // eighths: a wider measure
            beats.clear();
            for (int i = 0; i < 8; ++i) {
                beats.push_back(Beat{.duration = Duration(NoteValue::Eighth),
                                     .notes = {Note{.pitch = Pitch::fromMidi(61 + i)}}});
            }
            break;
        case 1: // a whole note: a narrower one
            beats = {Beat{.duration = Duration(NoteValue::Whole),
                          .notes = {Note{.pitch = Pitch::fromMidi(64)}}}};
            break;
        default:
            beats = quarters(static_cast<int>(m));
            break;
        }
        const auto after = outside(laidOut(edited, firstTrack(), endless));
        REQUIRE(after.size() == before.size());
        for (std::size_t s = 0; s < after.size(); ++s) {
            CHECK(after[s].firstMeasure == before[s].firstMeasure);
            CHECK(after[s].measureCount == before[s].measureCount);
            CHECK(after[s].width == before[s].width);
        }
    }
}

TEST_CASE("A kept measure starts a system only when keeping it would overfill one",
          "[notation][breaks]") {
    // A7.
    const Song plain = song(40);
    const auto before = laidOut(plain, firstTrack());
    const std::size_t m = systemsOf(before)[1].firstMeasure;
    const Song kept = withBreaks(plain, LayoutScope::ofTrack(0), {m}, Break::Keep);
    const auto after = laidOut(kept, firstTrack());
    CHECK_FALSE(startsAt(after, m));
    const auto& layouts = *kept.measureLayouts(LayoutScope::ofTrack(0));
    for (const auto& issue : layoutIssues(after, bravura(), plainOptions(), layouts)) {
        CHECK(issue.kind != LayoutIssueKind::KeepBroken);
    }

    // Every measure kept: as few systems as fit, and each start but the first
    // is a broken keep, named by its measure.
    Song everywhere = plain;
    std::vector<MeasureLayout> keepAll(40, MeasureLayout{.breakBefore = Break::Keep});
    everywhere.setMeasureLayouts(LayoutScope::ofTrack(0), MeasureLayouts(keepAll));
    const auto packed = laidOut(everywhere, firstTrack());
    CHECK(systemsOf(packed).size() <= systemsOf(before).size());
    std::vector<std::size_t> broken;
    for (const auto& issue : layoutIssues(packed, bravura(), plainOptions(), keepAll)) {
        if (issue.kind == LayoutIssueKind::KeepBroken) {
            broken.push_back(issue.measure);
        }
    }
    std::vector<std::size_t> starts = startsOf(packed);
    starts.erase(starts.begin());
    CHECK(broken == starts);
}

TEST_CASE("A change of breaks measures nothing again", "[notation][breaks][incremental]") {
    const auto plain = std::make_shared<const Song>(song(60));
    const std::vector<StaffSelection> staves = firstTrack();
    const PageLayoutOptions options = plainOptions();
    PageLayoutCache cache;
    (void)cache.layout(plain, staves, bravura(), options);
    const std::size_t m = notAStart(layoutPages(*plain, staves, bravura(), options));
    auto broken = std::make_shared<const Song>(withBreaks(*plain, LayoutScope::ofTrack(0), {m}));
    CHECK(cache.layout(broken, staves, bravura(), options) ==
          layoutPages(*broken, staves, bravura(), options));
    CHECK(cache.lastReuse().measured == 0);
    CHECK(cache.layout(plain, staves, bravura(), options) ==
          layoutPages(*plain, staves, bravura(), options));
    CHECK(cache.lastReuse().measured == 0);
}
