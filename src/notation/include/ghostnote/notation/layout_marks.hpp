// SPDX-License-Identifier: AGPL-3.0-or-later
// Where a laid-out page holds layout adjustments (ADR-0152): the marks an
// editor shows over the page, never drawn into it.
#pragma once

#include <ghostnote/core/song.hpp>
#include <ghostnote/notation/display_list.hpp>
#include <ghostnote/notation/staff_layout.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace ghostnote::notation {

enum class LayoutMarkKind : std::uint8_t {
    Room,        ///< room before a column; `value` in quarter staff spaces
    Spacing,     ///< a measure looser or tighter; `value` in percent
    SystemBreak, ///< a system starts at the measure
    PageBreak,   ///< a page starts at the measure
    Keep,        ///< the measure keeps with the one before
};

/// The kind's name in JSON: "room", "spacing", "systemBreak", "pageBreak",
/// "keep".
[[nodiscard]] std::string_view markKindName(LayoutMarkKind kind) noexcept;

/// One layout adjustment on a page and where its mark stands: on the top of
/// its system's ink (`y`), in staff spaces from the page's top-left corner. A
/// room's `x` is its column's, a spacing's the end of its measure, a break's
/// or a keep's the start of its measure.
struct LayoutMark {
    LayoutMarkKind kind{};
    std::size_t measure = 0;
    double x = 0.0;
    double y = 0.0;
    int value = 0; ///< a room's quarter staff spaces, a spacing's percent; 0 otherwise

    friend bool operator==(const LayoutMark&, const LayoutMark&) = default;
};

/// The marks of `page`, laid out from `song` with `staves` (ADR-0152): the room
/// before each column as the layout reads it from the beats of the staves
/// shown, and the spacing and the break of each measure from the measure
/// layouts of layoutScope(staves). The first measure's break means nothing and
/// has no mark. System by system, measure by measure: a measure's break, its
/// rooms from the left, its spacing. Reads the page's boxes and the song only,
/// so that it lays nothing out.
[[nodiscard]] std::vector<LayoutMark> layoutMarks(const DisplayList& page, const core::Song& song,
                                                  std::span<const StaffSelection> staves);

} // namespace ghostnote::notation
