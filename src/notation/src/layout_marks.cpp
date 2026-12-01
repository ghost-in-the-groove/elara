// SPDX-License-Identifier: AGPL-3.0-or-later
#include <ghostnote/notation/layout_marks.hpp>
#include <ghostnote/notation/page_layout.hpp>

#include "layout_common.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace ghostnote::notation {

namespace {

// A beat's room and where in its measure it starts.
struct BeatRoom {
    core::Fraction start;
    std::int8_t room = 0;
};

// The beats of measure `measure` with room before them, in the staves `read`.
void roomsOf(const core::Song& song, std::span<const std::pair<std::size_t, std::size_t>> read,
             std::size_t measure, std::vector<BeatRoom>& rooms) {
    rooms.clear();
    for (const auto& [track, staff] : read) {
        for (const core::Voice& voice : song.track(track).staff(staff).measure(measure).voices) {
            core::Fraction at;
            for (const core::Beat& beat : voice.beats) {
                if (beat.room != 0) {
                    rooms.push_back(BeatRoom{.start = at, .room = beat.room});
                }
                at += beat.duration.length();
            }
        }
    }
}

std::optional<LayoutMarkKind> breakMark(core::Break kind) {
    switch (kind) {
    case core::Break::System:
        return LayoutMarkKind::SystemBreak;
    case core::Break::Page:
        return LayoutMarkKind::PageBreak;
    case core::Break::Keep:
        return LayoutMarkKind::Keep;
    case core::Break::Auto:
        break;
    }
    return std::nullopt;
}

} // namespace

std::string_view markKindName(LayoutMarkKind kind) noexcept {
    switch (kind) {
    case LayoutMarkKind::Room:
        return "room";
    case LayoutMarkKind::Spacing:
        return "spacing";
    case LayoutMarkKind::SystemBreak:
        return "systemBreak";
    case LayoutMarkKind::PageBreak:
        return "pageBreak";
    case LayoutMarkKind::Keep:
        return "keep";
    }
    return "room";
}

std::vector<LayoutMark> layoutMarks(const DisplayList& page, const core::Song& song,
                                    std::span<const StaffSelection> staves) {
    std::vector<LayoutMark> marks;
    // A staff shown as notation and as tablature is read once.
    std::vector<std::pair<std::size_t, std::size_t>> read;
    read.reserve(staves.size());
    for (const StaffSelection& staff : staves) {
        const std::pair at{staff.track, staff.staff};
        if (std::ranges::find(read, at) == read.end()) {
            read.push_back(at);
        }
    }
    const core::MeasureLayouts& stored = song.measureLayouts(layoutScope(staves));
    std::vector<BeatRoom> rooms;
    // Measures and columns are in order, system after system.
    auto measure = page.measures.begin();
    auto column = page.columns.begin();
    for (const SystemBox& system : page.systems) {
        const std::size_t end = system.firstMeasure + system.measureCount;
        for (; measure != page.measures.end() && measure->index < end; ++measure) {
            const std::size_t m = measure->index;
            while (column != page.columns.end() && column->measure < m) {
                ++column;
            }
            if (m >= song.measureCount()) {
                continue;
            }
            const core::MeasureLayout layout =
                stored && m < stored->size() ? (*stored)[m] : core::MeasureLayout{};
            if (const auto kind = breakMark(layout.breakBefore); kind && m > 0) {
                marks.push_back(
                    LayoutMark{.kind = *kind, .measure = m, .x = measure->x, .y = system.top});
            }
            roomsOf(song, read, m, rooms);
            for (; column != page.columns.end() && column->measure == m; ++column) {
                // The column's room as the layout reads it (roomOf()).
                std::int8_t room = 0;
                for (const BeatRoom& beat : rooms) {
                    if (beat.start == column->start) {
                        room = detail::roomOf(room, beat.room);
                    }
                }
                if (room != 0) {
                    marks.push_back(LayoutMark{.kind = LayoutMarkKind::Room,
                                               .measure = m,
                                               .x = column->x,
                                               .y = system.top,
                                               .value = room});
                }
            }
            if (layout.spacing != core::MeasureLayout::kDefaultSpacing) {
                marks.push_back(LayoutMark{.kind = LayoutMarkKind::Spacing,
                                           .measure = m,
                                           .x = measure->x + measure->width,
                                           .y = system.top,
                                           .value = layout.spacing});
            }
        }
    }
    return marks;
}

} // namespace ghostnote::notation
