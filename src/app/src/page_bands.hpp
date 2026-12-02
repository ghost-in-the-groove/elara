// SPDX-License-Identifier: AGPL-3.0-or-later
// A page cut into bands, one a system, each painted on its own (ADR-0248).
#pragma once

#include <ghostnote/notation/display_list.hpp>
#include <ghostnote/notation/smufl.hpp>

#include <memory>
#include <vector>

namespace ghostnote::app {

/// How far the band of a system reaches past its ink, in staff spaces.
inline constexpr double kBandMargin = 1.0;

/// What of a page lies from `top` to `bottom`, in staff spaces from the page's
/// top-left corner, as a list of its own moved up by `top`: from 0 to its
/// height, its coordinates rounded to a millionth of a staff space, so that a
/// band that only moved down the page keeps a list equal to the one it had.
struct PageBand {
    double top = 0.0;
    double bottom = 0.0;
    std::shared_ptr<const notation::DisplayList> list;
};

/// A page and the bands it is cut into, kept together so that the bands are
/// cut once for each page laid out.
struct PageBands {
    std::shared_ptr<const notation::DisplayList> page;
    std::vector<PageBand> bands;
};

/// The bands of `page`, top to bottom and none overlapping. Each system has a
/// band, from kBandMargin above its ink to kBandMargin below it, or halfway to
/// the next system's when they are closer; what lies above, between and below
/// them (the credits, the page number) is in bands of its own. Each band is
/// as tall as the ink it holds, and where there is no ink there is no band.
/// An item reaching from one band into another is in both, so that each
/// painted in its place shows the page. `font` gives the glyphs' extents.
[[nodiscard]] std::vector<PageBand> pageBands(const notation::DisplayList& page,
                                              const notation::EngravingFont& font);

} // namespace ghostnote::app
