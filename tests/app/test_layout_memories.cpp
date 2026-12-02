// SPDX-License-Identifier: AGPL-3.0-or-later
// The views kept laid out (ADR-0175) are bounded by the bytes their geometry
// holds, besides their number (ADR-0242), a page shared by a view's layout and
// its pages counted once (ADR-0244).
#include <ghostnote/core/song.hpp>
#include <ghostnote/notation/display_list.hpp>
#include <ghostnote/notation/smufl.hpp>
#include <ghostnote/notation/staff_layout.hpp>
#include <ghostnote/notation/staff_size.hpp>

#include "layout_memories.hpp"
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <span>
#include <utility>
#include <vector>

using ghostnote::app::LayoutMemories;
using ghostnote::app::LayoutMemory;
using ghostnote::notation::DisplayList;
using ghostnote::notation::GlyphItem;
using View = LayoutMemories::View;

namespace {

constexpr std::size_t kMiB = std::size_t{1} << 20U;

// The memory of `view` given pages that hold about `bytes`, as a layout of
// that view would, then trimmed as after one.
void layOut(LayoutMemories& memories, const View& view, std::size_t bytes) {
    LayoutMemory& memory = memories.of(view);
    DisplayList page;
    page.glyphs.reserve(bytes / sizeof(GlyphItem));
    memory.pages = std::make_shared<const ghostnote::notation::SharedPages>(
        ghostnote::notation::SharedPages{std::make_shared<const DisplayList>(std::move(page))});
    memories.trim();
}

} // namespace

TEST_CASE("layout memories: the views used longest ago go once those kept hold more than the "
          "budget") {
    LayoutMemories memories(10 * kMiB);
    const View a{.track = 0};
    const View b{.track = 1};
    const View c{.track = 2};
    const View d{.track = 3};
    layOut(memories, a, 3 * kMiB);
    layOut(memories, b, 3 * kMiB);
    layOut(memories, c, 3 * kMiB);
    CHECK(memories.size() == 3);
    CHECK(memories.heldBytes() >= 9 * kMiB);
    CHECK(memories.heldBytes() <= 10 * kMiB);

    // A fourth view of as much: the one used longest ago goes.
    layOut(memories, d, 3 * kMiB);
    CHECK(memories.size() == 3);
    CHECK_FALSE(memories.keeps(a));
    CHECK(memories.keeps(b));
    CHECK(memories.heldBytes() <= 10 * kMiB);

    // A view kept and shown again is the one used last, so the next to go is
    // the one after it.
    (void)memories.of(b);
    layOut(memories, a, 3 * kMiB);
    CHECK(memories.keeps(b));
    CHECK_FALSE(memories.keeps(c));
    CHECK(memories.keeps(d));
}

TEST_CASE("layout memories: the view shown last stays, however large") {
    LayoutMemories memories(10 * kMiB);
    const View pages{.track = 0};
    const View score{.track = -1, .view = ghostnote::notation::TrackView::Standard};
    layOut(memories, pages, 3 * kMiB);
    layOut(memories, score, 30 * kMiB);
    CHECK(memories.size() == 1);
    CHECK(memories.keeps(score));
    CHECK(memories.heldBytes() >= 30 * kMiB);

    // Back to the smaller view: the large one goes, laid out again if shown.
    layOut(memories, pages, 3 * kMiB);
    CHECK(memories.size() == 1);
    CHECK(memories.keeps(pages));
}

TEST_CASE("layout memories: no more than six views are kept, however small") {
    LayoutMemories memories;
    for (int track = 0; track < 8; ++track) {
        layOut(memories, {.track = track}, 1024);
    }
    CHECK(memories.size() == LayoutMemories::kMost);
    CHECK_FALSE(memories.keeps({.track = 0}));
    CHECK_FALSE(memories.keeps({.track = 1}));
    CHECK(memories.keeps({.track = 2}));
    CHECK(memories.keeps({.track = 7}));

    memories.clear();
    CHECK(memories.size() == 0);
    CHECK(memories.heldBytes() == 0);
}

TEST_CASE("layout memories: a memory holds its pages once, its layout keeping them") {
    using ghostnote::core::Song;
    auto loaded = ghostnote::notation::EngravingFont::fromMetadataFile(
        std::filesystem::path(GHOSTNOTE_FONT_DIR) / "Bravura.json");
    REQUIRE(loaded.has_value());
    Song song;
    song.addTrack(ghostnote::core::Track("Lead", {}, {ghostnote::core::Staff{}}));
    song.appendMeasures(24);
    const auto shared = std::make_shared<const Song>(std::move(song));
    const std::array<std::size_t, 1> tracks{0};
    const auto staves =
        ghostnote::notation::selectTracks(*shared, tracks, ghostnote::notation::TrackView::Both);

    LayoutMemories memories;
    LayoutMemory& memory = memories.of({});
    const std::size_t empty = memory.heldBytes();
    CHECK(empty == sizeof(LayoutMemory));
    ghostnote::notation::ViewPages laidOut =
        memory.layout.layout(shared, staves, *loaded, ghostnote::core::LayoutSettings{});
    memory.pages =
        std::make_shared<const ghostnote::notation::SharedPages>(std::move(laidOut.pages));
    // The layout keeps the pages shown for the next edit: they count once.
    CHECK(memory.layout.heldBytes() > ghostnote::notation::heldBytes(std::span(*memory.pages)));
    CHECK(memory.heldBytes() == empty + memory.layout.heldBytes());
    memories.trim();
    CHECK(memories.heldBytes() == memory.heldBytes());
}
