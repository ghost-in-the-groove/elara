// SPDX-License-Identifier: AGPL-3.0-or-later
// Text tablature import (ADR-0209): the ASCII tabs most tabs on the web are.
#pragma once

#include <ghostnote/core/signature.hpp>
#include <ghostnote/core/tuning.hpp>
#include <ghostnote/io/result.hpp>

#include <array>
#include <expected>
#include <filesystem>
#include <optional>
#include <string_view>
#include <vector>

namespace ghostnote::io {

/// What a reader of text tablature is told instead of guessing (ADR-0256).
/// The default guesses everything, as importTextTab() always did.
struct TextTabOptions {
    /// Tunings to read staves in, each for the staves with as many strings as
    /// it has: the letters at the start of their lines and a "Tuning:" line
    /// are then not read. At most one per count of strings is used, the first.
    std::vector<core::Tuning> tunings{};
    /// The meter of every measure: time signatures written in the text and
    /// what rhythm lines add up to are then not read.
    std::optional<core::TimeSignature> time{};
    /// The columns a beat (the meter's unit) takes, which places the notes
    /// of a measure without a rhythm line where their columns say; one of
    /// kBeatColumns. 0 guesses the rhythm from each measure's spacing. A
    /// measure whose notes do not fit its beats at that many columns is still
    /// guessed, said.
    int beatColumns = 0;

    /// The columns a beat may take: what makes plain values and triplets.
    static constexpr std::array<int, 8> kBeatColumns{1, 2, 3, 4, 6, 8, 12, 16};

    friend bool operator==(const TextTabOptions&, const TextTabOptions&) = default;
};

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
/// the text holds no staff. `options` fix what would otherwise be guessed.
[[nodiscard]] std::expected<ImportResult, FormatError>
importTextTab(std::string_view text, const TextTabOptions& options = {});

/// Reads a .txt file of text tablature.
[[nodiscard]] std::expected<ImportResult, FormatError>
importTextTabFile(const std::filesystem::path& path, const TextTabOptions& options = {});

} // namespace ghostnote::io
