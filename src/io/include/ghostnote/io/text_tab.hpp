// SPDX-License-Identifier: AGPL-3.0-or-later
// Text tablature import (ADR-0209): the ASCII tabs most tabs on the web are.
#pragma once

#include <ghostnote/io/result.hpp>

#include <expected>
#include <filesystem>
#include <string_view>

namespace ghostnote::io {

/// Reads text tablature in one pass over its lines. Staves are found among the
/// prose as blocks of four to eight lines of dashes and frets; their bar lines
/// make the measures, the letters at their start the tuning (a "Tuning:" line
/// above them, or standard tuning otherwise), and a "Capo" line the capo.
/// Blocks with the same tuning are one track, measure after measure; another
/// tuning is another track from measure 1. Techniques are read as text tabs
/// write them (h, p, b and r, /, \ and s, ~, x, t, <12> and [12] harmonics,
/// (5) ghost notes, a PM line above the staff), |* and *| as repeats and
/// "x2" after a bar as the times it is played. The rhythm comes from a rhythm
/// line (q e s or W H Q E S) where one is written over the staff, and is
/// otherwise guessed from the spacing inside each measure against the time
/// signature written above (4/4 if none). Chord names written over a staff
/// become the chord symbols of the beats under them. Every guess and every
/// mark not understood is listed in ImportResult::warnings. Fails only when
/// the text holds no staff.
[[nodiscard]] std::expected<ImportResult, FormatError> importTextTab(std::string_view text);

/// Reads a .txt file of text tablature.
[[nodiscard]] std::expected<ImportResult, FormatError>
importTextTabFile(const std::filesystem::path& path);

} // namespace ghostnote::io
