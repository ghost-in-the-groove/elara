// SPDX-License-Identifier: AGPL-3.0-or-later
#include <ghostnote/notation/staff_size.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace ghostnote::notation {

namespace {

constexpr double kStandardHeight = 4.0; // five lines
constexpr double kTabLineSpace = 1.5;   // between string lines, as tablature draws them
constexpr double kUsualDistance = 5.0;  // between the lines of neighbouring staves
constexpr double kInkRoom = 8.0;        // above the first staff and below the last
constexpr double kSystemGap = 2.0;      // between the ink of two systems
constexpr int kSystemsPerPage = 2;
constexpr double kTolerance = 1e-6; // a system that ends on the margin is inside it

} // namespace

double typicalSystemHeight(const core::Song& song, std::span<const StaffSelection> staves) {
    if (staves.empty()) {
        return 0.0;
    }
    double height = kInkRoom + kUsualDistance * static_cast<double>(staves.size() - 1);
    for (const StaffSelection& selection : staves) {
        const core::Staff& staff = song.track(selection.track).staff(selection.staff);
        if (selection.view == StaffView::Tablature && staff.tuning()) {
            height += kTabLineSpace * static_cast<double>(staff.tuning()->stringCount() - 1);
        } else {
            height += kStandardHeight;
        }
    }
    return height;
}

double fittedStaffSpace(const core::Song& song, std::span<const StaffSelection> staves,
                        const Paper& paper, double staffSpace, double margin) {
    if (!(staffSpace > 0.0)) {
        throw std::invalid_argument("the staff space must be positive");
    }
    const double room = paper.height - 2.0 * margin; // mm between the margins
    if (!(room > 0.0)) {
        throw std::invalid_argument("the margins leave no room on the page");
    }
    const double system = typicalSystemHeight(song, staves);
    if (system <= 0.0) {
        return staffSpace;
    }
    const double perPage = static_cast<double>(kSystemsPerPage);
    double space = room / (perPage * system + (perPage - 1.0) * kSystemGap);
    if (space >= staffSpace) {
        return staffSpace;
    }
    space = std::max(space, kLeastStaffShare * staffSpace);
    if (system * space > room) {
        space = room / system; // one system a page
    }
    space = std::max(space, kLeastStaffSpace);
    return std::min(staffSpace, std::floor(space * 100.0) / 100.0);
}

namespace {

const DisplayList& pageOf(const DisplayList& page) noexcept {
    return page;
}

const DisplayList& pageOf(const std::shared_ptr<const DisplayList>& page) noexcept {
    return *page;
}

template <class Page>
WidthOverflow widestOf(std::span<const Page> pages, const PageLayoutOptions& options) {
    WidthOverflow widest;
    for (const Page& each : pages) {
        const DisplayList& page = pageOf(each);
        const double limit = page.width - options.margin;
        for (const SystemBox& system : page.systems) {
            const double past = system.x + system.width - limit;
            if (past > widest.amount + kTolerance) {
                widest = {.amount = past, .measure = system.firstMeasure};
            }
        }
    }
    return widest;
}

} // namespace

WidthOverflow widthOverflow(std::span<const DisplayList> pages, const PageLayoutOptions& options) {
    return widestOf(pages, options);
}

WidthOverflow widthOverflow(std::span<const std::shared_ptr<const DisplayList>> pages,
                            const PageLayoutOptions& options) {
    return widestOf(pages, options);
}

double narrowedStaffSpace(const Paper& paper, double asked, double laidOut, double overflow,
                          double margin) {
    if (!(asked > 0.0) || !(laidOut > 0.0)) {
        throw std::invalid_argument("the staff space must be positive");
    }
    const double room = paper.width - 2.0 * margin; // mm between the margins
    if (!(room > 0.0)) {
        throw std::invalid_argument("the margins leave no room on the page");
    }
    const double least = std::max(kLeastStaffShare * asked, kLeastStaffSpace);
    if (!(overflow > 0.0) || laidOut <= least) {
        return laidOut;
    }
    // The system needs the staff spaces the page has and `overflow` more.
    const double space = room / (room / laidOut + overflow);
    return std::clamp(std::floor(space * 100.0) / 100.0, least, laidOut);
}

namespace {

// The options of a page of `fit.paper` at `staffSpace`, the rest from `rest`.
PageLayoutOptions optionsAt(const PaperFit& fit, double staffSpace, const PageLayoutOptions& rest) {
    const PageLayoutOptions size = pageOptions(fit.paper, staffSpace, fit.margin);
    PageLayoutOptions options = rest;
    options.width = size.width;
    options.height = rest.height == 0.0 ? 0.0 : size.height;
    options.margin = size.margin;
    return options;
}

// Lays out with `layOut` at `start` mm and, when fitting and a measure runs
// past the margin, once more at the narrowed staff space; sets `narrowedBy` to
// that measure.
template <class Result, class LayOut>
Result fitPages(const LayOut& layOut, const PaperFit& fit, const PageLayoutOptions& rest,
                double start, std::size_t& narrowedBy) {
    Result result;
    result.staffSpace = start;
    for (int pass = 0;; ++pass) {
        result.options = optionsAt(fit, result.staffSpace, rest);
        result.pages = layOut(result.options);
        if (!fit.fit || pass > 0) {
            return result;
        }
        const WidthOverflow over = widthOverflow(std::span(result.pages), result.options);
        const double narrower = narrowedStaffSpace(fit.paper, fit.staffSpace, result.staffSpace,
                                                   over.amount, fit.margin);
        if (narrower >= result.staffSpace) {
            return result;
        }
        result.staffSpace = narrower;
        narrowedBy = over.measure;
    }
}

double staffSpaceOf(const core::Song& song, std::span<const StaffSelection> staves,
                    const PaperFit& fit) {
    return fit.fit ? fittedStaffSpace(song, staves, fit.paper, fit.staffSpace, fit.margin)
                   : fit.staffSpace;
}

// Whether measure `m` is in `now` as it was in `before`: its header and what
// each of `staves` plays in it.
bool sameMeasure(const core::Song& before, const core::Song& now,
                 std::span<const StaffSelection> staves, std::size_t m) {
    if (m >= before.measureCount() || m >= now.measureCount() ||
        before.measureHeader(m) != now.measureHeader(m)) {
        return false;
    }
    return std::ranges::all_of(staves, [&](const StaffSelection& shown) {
        if (shown.track >= before.trackCount() ||
            shown.staff >= before.track(shown.track).staffCount() ||
            shown.track >= now.trackCount() || shown.staff >= now.track(shown.track).staffCount()) {
            return false;
        }
        const core::Measure& was = before.track(shown.track).staff(shown.staff).measure(m);
        const core::Measure& is = now.track(shown.track).staff(shown.staff).measure(m);
        return &was == &is || was == is;
    });
}

// The paper and the page options of `settings` for `view`: one endless page
// for strips and a scroll, as wide as asked.
std::pair<PaperFit, PageLayoutOptions> viewPaper(const core::LayoutSettings& settings,
                                                 const ViewOptions& view) {
    PaperFit fit = paperFit(settings);
    fit.fit = view.fit;
    PageLayoutOptions rest = pageOptions(settings);
    rest.firstMeasure = view.firstMeasure;
    rest.measureCount = view.measureCount;
    rest.measuresPerSystem = view.measuresPerSystem;
    rest.credits = view.credits;
    rest.threads = view.threads;
    if (view.flow != Flow::Pages) {
        rest.height = 0.0;
        if (view.width > 0.0) {
            fit.paper.width = view.width * settings.staffSpace;
        }
    }
    return {fit, rest};
}

// How high the strips of `view` are: a page at `staffSpace`, or as asked.
double stripHeight(const PaperFit& fit, double staffSpace, const ViewOptions& view) {
    return view.stripHeight > 0.0 ? view.stripHeight
                                  : pageOptions(fit.paper, staffSpace, fit.margin).height;
}

// `laidOut` as `view` flows: for strips, its one endless page cut into strips.
FittedPages flowed(FittedPages laidOut, const PaperFit& fit, const ViewOptions& view) {
    if (view.flow == Flow::Strips) {
        laidOut.pages =
            cutIntoStrips(laidOut.pages.front(), stripHeight(fit, laidOut.staffSpace, view));
    }
    return laidOut;
}

ViewPages flowed(ViewPages laidOut, const PaperFit& fit, const ViewOptions& view) {
    if (view.flow == Flow::Strips) {
        std::vector<DisplayList> strips =
            cutIntoStrips(*laidOut.pages.front(), stripHeight(fit, laidOut.staffSpace, view));
        laidOut.pages.clear();
        laidOut.pages.reserve(strips.size());
        for (DisplayList& strip : strips) {
            laidOut.pages.push_back(std::make_shared<const DisplayList>(std::move(strip)));
        }
    }
    return laidOut;
}

} // namespace

PaperFit paperFit(const core::LayoutSettings& settings) {
    return {.paper = {.width = settings.paperWidth, .height = settings.paperHeight},
            .staffSpace = settings.staffSpace,
            .margin = settings.margin,
            .fit = true};
}

FittedPages layoutFitted(const core::Song& song, std::span<const StaffSelection> staves,
                         const EngravingFont& font, const PaperFit& fit,
                         const PageLayoutOptions& rest) {
    std::size_t narrowedBy = 0;
    return fitPages<FittedPages>(
        [&](const PageLayoutOptions& options) { return layoutPages(song, staves, font, options); },
        fit, rest, staffSpaceOf(song, staves, fit), narrowedBy);
}

FittedPages layoutView(const core::Song& song, std::span<const StaffSelection> staves,
                       const EngravingFont& font, const core::LayoutSettings& settings,
                       const ViewOptions& view) {
    const auto [fit, rest] = viewPaper(settings, view);
    return flowed(layoutFitted(song, staves, font, fit, rest), fit, view);
}

ViewPages ViewLayout::layout(std::shared_ptr<const core::Song> song,
                             std::span<const StaffSelection> staves, const EngravingFont& font,
                             const core::LayoutSettings& settings, const ViewOptions& view) {
    const auto [fit, rest] = viewPaper(settings, view);
    // Until this layout is done nothing is kept: one that throws starts again.
    const std::shared_ptr<const core::Song> before = std::move(song_);
    song_.reset();
    const double byStaves = staffSpaceOf(*song, staves, fit);
    double start = byStaves;
    if (narrowed_ > 0.0 && narrowed_ < byStaves && before && fit == fit_ &&
        std::ranges::equal(staves, staves_) && sameMeasure(*before, *song, staves, narrowedBy_)) {
        start = narrowed_;
    }
    ViewPages result = fitPages<ViewPages>(
        [&](const PageLayoutOptions& options) {
            return cache_.layout(song, staves, font, options);
        },
        fit, rest, start, narrowedBy_);
    narrowed_ = result.staffSpace < byStaves ? result.staffSpace : 0.0;
    staves_.assign(staves.begin(), staves.end());
    fit_ = fit;
    song_ = std::move(song);
    return flowed(std::move(result), fit, view);
}

} // namespace ghostnote::notation
