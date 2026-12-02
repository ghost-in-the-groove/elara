// SPDX-License-Identifier: AGPL-3.0-or-later
// Line breaking, justification and pages (ADR-0014).
#include <ghostnote/core/parallel.hpp>
#include <ghostnote/core/song.hpp>
#include <ghostnote/core/tempo.hpp>
#include <ghostnote/notation/page_layout.hpp>

#include "layout_common.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace ghostnote::notation {

namespace {

using detail::kMaxShrink;
using detail::MeasureWidth;

constexpr double kLinePenalty = 0.02; // per system, so that fewer win when spacing is alike
constexpr double kShrinkCost = 6.25; // tightening by kMaxShrink costs as much as stretching by half
constexpr double kOverfull = 1e6;    // a measure wider than the page
// A system starting at a measure kept with the one before (ADR-0152): more
// than any spacing costs, less than an overfull system.
constexpr double kKeepBroken = 1e5;
constexpr int kBisections = 60;
constexpr double kMaxSpread = 8.0; // added at most between systems to fill a page
constexpr std::size_t kParallelMeasures = 48;
// Items copied into pages before filling them on several threads pays: one
// track's 21 pages (40k items) copy faster than threads start.
constexpr std::size_t kParallelItems = 200'000;

constexpr double kTitleSize = 4.4;
constexpr double kSubtitleSize = 2.8;
constexpr double kArtistSize = 2.4;
constexpr double kCreditSize = 1.8;   // words, music, copyright and page numbers
constexpr double kCreditGap = 0.7;    // between lines of credits
constexpr double kCreditsBelow = 3.0; // between the credits and the first system

// A system: measures [first, last) of the laid out range, at `stretch`.
struct Line {
    std::size_t first = 0;
    std::size_t last = 0;
    double stretch = 0.0;
};

// The width of the system of measures [first, last) at `stretch`.
double lineWidth(std::span<const MeasureWidth> widths, std::size_t first, std::size_t last,
                 double stretch) {
    double width = widths[first].before(true) + detail::kFirstNoteGap;
    for (std::size_t m = first; m < last; ++m) {
        if (m > first) {
            width += widths[m].before(false) + detail::kBarlineGap;
        }
        width += widths[m].width(stretch) + widths[m].barline;
    }
    return width;
}

// Sums for one candidate system, grown a measure at a time.
struct Candidate {
    double room = 0.0; // the width it has to fill
    double natural = 0.0;
    double tightest = 0.0; // at -kMaxShrink
    double ideal = 0.0;
};

class LineBreaker {
public:
    // `indent` is taken from the width of the first system, `braces` from
    // the width of every system. `layouts` are the measure layouts of the
    // measures, one each, or none (ADR-0152).
    LineBreaker(std::span<const MeasureWidth> widths, double width, double indent, double braces,
                double lastFill, std::span<const core::MeasureLayout> layouts)
        : widths_(widths), layouts_(layouts), width_(width - braces), indent_(indent),
          lastFill_(lastFill) {
        natural_.reserve(widths.size());
        tightest_.reserve(widths.size());
        ideal_.reserve(widths.size());
        for (const MeasureWidth& measure : widths) {
            natural_.push_back(measure.width(0.0));
            tightest_.push_back(measure.width(-kMaxShrink));
            ideal_.push_back(measure.ideal());
        }
    }

    // The breaks that make the systems' spacing most even: the least sum of
    // squared stretches, tightening costing more than stretching. Stored
    // system and page breaks start a system, so no candidate runs over one
    // and the problem splits there; a system starting at a kept measure costs
    // kKeepBroken (ADR-0152).
    [[nodiscard]] std::vector<Line> best() const {
        const std::size_t count = widths_.size();
        std::vector<double> cost(count + 1, std::numeric_limits<double>::infinity());
        std::vector<std::size_t> from(count + 1, 0);
        cost[0] = 0.0;
        for (std::size_t first = 0; first < count; ++first) {
            Candidate line = start(first);
            const double keep =
                first > 0 && breakAt(first) == core::Break::Keep ? kKeepBroken : 0.0;
            for (std::size_t last = first + 1; last <= count; ++last) {
                add(line, first, last - 1);
                if (last > first + 1 && line.tightest > line.room) {
                    break;
                }
                const double total = cost[first] + keep + lineCost(line, endsAtBreak(last));
                if (total < cost[last]) {
                    cost[last] = total;
                    from[last] = first;
                }
                if (line.tightest > line.room || forced(last)) {
                    break;
                }
            }
        }
        std::vector<Line> lines;
        for (std::size_t last = count; last > 0; last = from[last]) {
            lines.push_back(Line{.first = from[last], .last = last});
        }
        std::ranges::reverse(lines);
        for (Line& line : lines) {
            line.stretch = stretchFor(line);
        }
        return lines;
    }

    // Systems of `perSystem` measures.
    [[nodiscard]] std::vector<Line> every(std::size_t perSystem) const {
        std::vector<Line> lines;
        for (std::size_t first = 0; first < widths_.size(); first += perSystem) {
            Line line{.first = first, .last = std::min(widths_.size(), first + perSystem)};
            line.stretch = stretchFor(line);
            lines.push_back(line);
        }
        return lines;
    }

private:
    [[nodiscard]] core::Break breakAt(std::size_t m) const {
        return m < layouts_.size() ? layouts_[m].breakBefore : core::Break::Auto;
    }

    // Whether a stored break starts a system at measure `m`.
    [[nodiscard]] bool forced(std::size_t m) const {
        const core::Break kind = breakAt(m);
        return kind == core::Break::System || kind == core::Break::Page;
    }

    // Whether a system ending before measure `last` ends where one must: at
    // the end, or at a stored break. It is then justified as the last system.
    [[nodiscard]] bool endsAtBreak(std::size_t last) const {
        return last == widths_.size() || forced(last);
    }

    [[nodiscard]] Candidate start(std::size_t first) const {
        const double fixed =
            widths_[first].before(true) + detail::kFirstNoteGap - detail::kBarlineGap;
        return Candidate{.room = first == 0 ? width_ - indent_ : width_,
                         .natural = fixed,
                         .tightest = fixed,
                         .ideal = 0.0};
    }

    void add(Candidate& line, std::size_t first, std::size_t m) const {
        const double around =
            (m > first ? widths_[m].before(false) : 0.0) + detail::kBarlineGap + widths_[m].barline;
        line.natural += natural_[m] + around;
        line.tightest += tightest_[m] + around;
        line.ideal += ideal_[m];
    }

    [[nodiscard]] bool ragged(const Candidate& line, bool last) const {
        return last && line.natural <= line.room && line.natural < lastFill_ * line.room;
    }

    [[nodiscard]] double lineCost(const Candidate& line, bool last) const {
        if (line.tightest > line.room) {
            return kOverfull + line.tightest - line.room;
        }
        if (ragged(line, last)) {
            return kLinePenalty;
        }
        if (line.natural <= line.room) {
            const double stretch = (line.room - line.natural) / line.ideal;
            return stretch * stretch + kLinePenalty;
        }
        const double shrink =
            kMaxShrink * (line.natural - line.room) / (line.natural - line.tightest);
        return kShrinkCost * shrink * shrink + kLinePenalty;
    }

    // The stretch that makes the system exactly as wide as the page, 0 for a
    // short last system and -kMaxShrink for one that cannot fit.
    [[nodiscard]] double stretchFor(const Line& line) const {
        Candidate sums = start(line.first);
        for (std::size_t m = line.first; m < line.last; ++m) {
            add(sums, line.first, m);
        }
        if (sums.tightest >= sums.room) {
            return sums.natural <= sums.room ? 0.0 : -kMaxShrink;
        }
        if (sums.natural <= sums.room) {
            return ragged(sums, endsAtBreak(line.last)) ? 0.0
                                                        : (sums.room - sums.natural) / sums.ideal;
        }
        // Tightening is not linear (springs stop at their ink): bisect.
        double low = -kMaxShrink;
        double high = 0.0;
        for (int i = 0; i < kBisections; ++i) {
            const double middle = (low + high) / 2;
            if (lineWidth(widths_, line.first, line.last, middle) > sums.room) {
                high = middle;
            } else {
                low = middle;
            }
        }
        return low;
    }

    std::span<const MeasureWidth> widths_;
    std::span<const core::MeasureLayout> layouts_;
    double width_;
    double indent_;
    double lastFill_;
    std::vector<double> natural_;
    std::vector<double> tightest_;
    std::vector<double> ideal_;
};

TextItem creditText(std::string text, Point origin, double size, TextAlign align,
                    std::size_t measure) {
    TextItem item;
    item.text = std::move(text);
    item.origin = origin;
    item.size = size;
    item.align = align;
    item.role = Role::Credit;
    item.measure = measure;
    return item;
}

// Title, subtitle and artist centred at the top of the first page, words by on
// the left and music by on the right under them. Returns where they end.
double addCredits(DisplayList& page, const core::SongInfo& info, const PageLayoutOptions& options,
                  std::size_t measure) {
    double y = options.margin;
    double below = 0.0; // descent of the line above
    bool any = false;
    const auto line = [&](const std::string& text, double size) {
        if (text.empty()) {
            return;
        }
        y += below + (any ? kCreditGap : 0.0) + detail::kTextAscent * size;
        page.texts.push_back(
            creditText(text, {options.width / 2, y}, size, TextAlign::Centre, measure));
        below = detail::kTextDescent * size;
        any = true;
    };
    line(info.title, kTitleSize);
    line(info.subtitle, kSubtitleSize);
    line(info.artist, kArtistSize);
    if (!info.words.empty() || !info.music.empty()) {
        y += below + (any ? kCreditGap : 0.0) + detail::kTextAscent * kCreditSize;
        if (!info.words.empty()) {
            page.texts.push_back(creditText("Words by " + info.words, {options.margin, y},
                                            kCreditSize, TextAlign::Left, measure));
        }
        if (!info.music.empty()) {
            page.texts.push_back(creditText("Music by " + info.music,
                                            {options.width - options.margin, y}, kCreditSize,
                                            TextAlign::Right, measure));
        }
        below = detail::kTextDescent * kCreditSize;
        any = true;
    }
    return any ? y + below + kCreditsBelow : options.margin;
}

DisplayList blankPage(const PageLayoutOptions& options) {
    DisplayList page;
    page.width = options.width;
    page.top = 0.0;
    page.bottom = options.height;
    return page;
}

} // namespace

core::LayoutScope layoutScope(std::span<const StaffSelection> staves) {
    const auto oneTrack = [&](const StaffSelection& staff) {
        return staff.track == staves.front().track;
    };
    if (!staves.empty() && std::ranges::all_of(staves, oneTrack)) {
        return core::LayoutScope::ofTrack(staves.front().track);
    }
    return core::LayoutScope::song();
}

std::vector<std::pair<std::size_t, core::Break>>
lockedBreaks(std::span<const DisplayList> pages, std::size_t first, std::size_t last,
             std::span<const core::MeasureLayout> current) {
    std::vector<std::pair<std::size_t, core::Break>> breaks;
    for (const DisplayList& page : pages) {
        for (const SystemBox& system : page.systems) {
            const std::size_t end = std::min(system.firstMeasure + system.measureCount, last);
            for (std::size_t m = std::max(system.firstMeasure, first); m < end; ++m) {
                const bool pageBreak =
                    m < current.size() && current[m].breakBefore == core::Break::Page;
                if (m == 0 || pageBreak) {
                    continue;
                }
                breaks.emplace_back(m, m == system.firstMeasure ? core::Break::System
                                                                : core::Break::Keep);
            }
        }
    }
    return breaks;
}

PageLayoutOptions pageOptions(const Paper& paper, double staffSpace, double margin) {
    PageLayoutOptions options;
    options.width = paper.width / staffSpace;
    options.height = paper.height / staffSpace;
    options.margin = margin / staffSpace;
    return options;
}

PageLayoutOptions pageOptions(const core::LayoutSettings& settings) {
    PageLayoutOptions options =
        pageOptions(Paper{.width = settings.paperWidth, .height = settings.paperHeight},
                    settings.staffSpace, settings.margin);
    options.density = settings.density / 100.0;
    options.staffDistance = settings.staffDistance;
    options.staffInkGap = settings.staffInkGap;
    options.systemDistance = settings.systemDistance;
    options.systemInkGap = settings.systemInkGap;
    options.lastSystemFill = settings.lastSystemFill;
    return options;
}

namespace {

// The measures a page layout lays out: [first, last), on lines `width` wide.
struct Span {
    std::size_t first = 0;
    std::size_t last = 0;
    double width = 0.0;
};

Span checkedSpan(const core::Song& song, std::span<const StaffSelection> staves,
                 const PageLayoutOptions& options) {
    if (staves.empty()) {
        throw std::invalid_argument("layoutPages: no staves");
    }
    if (options.firstMeasure >= song.measureCount()) {
        throw std::out_of_range("layoutPages: no measure " + std::to_string(options.firstMeasure));
    }
    const double width = options.width - 2 * options.margin;
    if (width <= 0.0 || (options.height > 0.0 && options.height <= 2 * options.margin)) {
        throw std::invalid_argument("layoutPages: the margins leave no room");
    }
    if (!(options.density > 0.0)) {
        throw std::invalid_argument("layoutPages: the density must be more than 0");
    }
    const std::size_t first = options.firstMeasure;
    return Span{.first = first,
                .last = first + std::min(options.measureCount, song.measureCount() - first),
                .width = width};
}

unsigned threadsFor(const PageLayoutOptions& options, const Span& span) {
    return core::threadsFor(options.threads, span.last - span.first, kParallelMeasures,
                            span.last - span.first);
}

// The measure layouts of the span's measures in the scope the staves read
// (ADR-0152), or none.
std::span<const core::MeasureLayout>
layoutsOf(const core::Song& song, std::span<const StaffSelection> staves, const Span& span) {
    const core::MeasureLayouts& layouts = song.measureLayouts(layoutScope(staves));
    if (!layouts) {
        return {};
    }
    return std::span(*layouts).subspan(span.first, span.last - span.first);
}

std::vector<Line> breakLines(const core::Song& song, std::span<const StaffSelection> staves,
                             std::span<const MeasureWidth> widths, const Span& span,
                             const PageLayoutOptions& options) {
    const LineBreaker breaker(widths, span.width, detail::nameIndent(song, staves),
                              detail::braceRoom(staves), options.lastSystemFill,
                              layoutsOf(song, staves, span));
    return options.measuresPerSystem > 0 ? breaker.every(options.measuresPerSystem)
                                         : breaker.best();
}

// One system: the first carries the track names, the others the
// number of their first measure.
DisplayList layOutLine(const core::Song& song, std::span<const StaffSelection> staves,
                       const EngravingFont& font, const Span& span, const Line& line,
                       const PageLayoutOptions& options) {
    return detail::layoutLine(song, staves, font, span.first + line.first, span.first + line.last,
                              {.stretch = line.stretch,
                               .numbered = line.first > 0,
                               .named = line.first == 0,
                               .density = options.density,
                               .staffDistance = options.staffDistance,
                               .staffInkGap = options.staffInkGap});
}

// The systems stacked into pages, with the credits and page numbers. The
// systems are copied, so they can be kept; the pages are filled on `threads`.
// A stored page break (in `layouts`, from measure `first` on) starts a page,
// not spread to the bottom margin, unless the page is as long as the music
// (ADR-0152).
std::vector<DisplayList> stackPages(const core::Song& song,
                                    std::span<const DisplayList* const> systems, std::size_t first,
                                    std::span<const core::MeasureLayout> layouts,
                                    const PageLayoutOptions& options, unsigned threads) {
    // Systems stacked from the top margin down; a full page spreads them to its
    // bottom margin, each gap growing at most kMaxSpread.
    struct Placed {
        std::size_t system = 0;
        double y = 0.0;
    };
    struct Page {
        std::vector<Placed> placed;
        double extra = 0.0; // added to each gap
    };
    std::vector<Page> layout;
    DisplayList firstPage = blankPage(options);
    double top =
        options.credits ? addCredits(firstPage, song.info(), options, first) : options.margin;
    const double bottom = options.height > 0.0 ? options.height - options.margin
                                               : std::numeric_limits<double>::infinity();
    std::vector<Placed> placed;
    const auto flush = [&](bool full) {
        double extra = 0.0;
        if (full && placed.size() > 1) {
            const double room =
                bottom - placed.back().y - systems[placed.back().system]->systems.front().bottom;
            extra = std::clamp(room / static_cast<double>(placed.size() - 1), 0.0, kMaxSpread);
        }
        layout.push_back(Page{.placed = std::exchange(placed, {}), .extra = extra});
    };
    double previousY = 0.0;
    double previousHeight = 0.0;
    double previousBottom = 0.0;
    for (std::size_t s = 0; s < systems.size(); ++s) {
        const SystemBox& box = systems[s]->systems.front();
        double y = top - box.top;
        if (!placed.empty()) {
            y = std::max(previousY + previousHeight + options.systemDistance,
                         previousBottom + options.systemInkGap - box.top);
            const std::size_t at = box.firstMeasure - first;
            const bool pageBreak = options.height > 0.0 && at < layouts.size() &&
                                   layouts[at].breakBefore == core::Break::Page;
            if (pageBreak || y + box.bottom > bottom) {
                flush(!pageBreak);
                top = options.margin;
                y = top - box.top;
            }
        }
        placed.push_back(Placed{.system = s, .y = y});
        previousY = y;
        previousHeight = box.height;
        previousBottom = y + box.bottom;
    }
    flush(false);

    // Every page on its own: each copies its systems where they go.
    std::size_t items = 0;
    for (const DisplayList* system : systems) {
        items += system->glyphs.size() + system->lines.size() + system->texts.size() +
                 system->beams.size() + system->curves.size();
    }
    std::vector<DisplayList> pages(layout.size());
    pages.front() = std::move(firstPage);
    core::forEachIndex(
        0, pages.size(),
        items < kParallelItems ? 1U
                               : std::min<unsigned>(threads, static_cast<unsigned>(pages.size())),
        [&](std::size_t p) {
            DisplayList& page = pages[p];
            if (p > 0) {
                page = blankPage(options);
            }
            std::vector<const DisplayList*> lists;
            lists.reserve(layout[p].placed.size());
            for (const Placed& each : layout[p].placed) {
                lists.push_back(systems[each.system]);
            }
            detail::reserveFor(page, lists);
            for (std::size_t k = 0; k < layout[p].placed.size(); ++k) {
                const Placed& each = layout[p].placed[k];
                detail::appendShifted(page, *systems[each.system], options.margin,
                                      each.y + layout[p].extra * static_cast<double>(k));
            }
        });
    if (options.height <= 0.0) {
        pages.front().bottom = previousBottom + options.margin;
    }
    if (options.credits) {
        for (std::size_t p = 0; p < pages.size(); ++p) {
            DisplayList& each = pages[p];
            const double baseline = each.bottom - options.margin / 2;
            if (p > 0) {
                each.texts.push_back(
                    creditText(std::to_string(p + 1), {options.width / 2, baseline}, kCreditSize,
                               TextAlign::Centre, each.systems.front().firstMeasure));
            } else if (!song.info().copyright.empty()) {
                each.texts.push_back(creditText(song.info().copyright,
                                                {options.width / 2, baseline}, kCreditSize,
                                                TextAlign::Centre, first));
            }
        }
    }
    return pages;
}

} // namespace

std::vector<DisplayList> layoutPages(const core::Song& song, std::span<const StaffSelection> staves,
                                     const EngravingFont& font, const PageLayoutOptions& options) {
    const Span span = checkedSpan(song, staves, options);
    const unsigned threads = threadsFor(options, span);
    const std::vector<MeasureWidth> widths =
        detail::measureWidths(song, staves, font, span.first, span.last, threads, options.density);
    const std::vector<Line> lines = breakLines(song, staves, widths, span, options);

    // Every system on its own: they share nothing but the song.
    std::vector<DisplayList> systems(lines.size());
    core::forEachIndex(0, lines.size(),
                       std::min<unsigned>(threads, static_cast<unsigned>(lines.size())),
                       [&](std::size_t s) {
                           systems[s] = layOutLine(song, staves, font, span, lines[s], options);
                       });
    std::vector<const DisplayList*> lists;
    lists.reserve(systems.size());
    for (const DisplayList& system : systems) {
        lists.push_back(&system);
    }
    return stackPages(song, lists, span.first, layoutsOf(song, staves, span), options, threads);
}

// ---- PageLayoutCache (ADR-0052) -------------------------------------------------------

namespace {

// The tempo in force before each measure, as a system starting there reads it:
// the start tempo, then the last change of the measures before.
std::vector<core::Tempo> temposBefore(const core::Song& song) {
    std::vector<core::Tempo> tempos;
    tempos.reserve(song.measureCount());
    core::Tempo current = song.startTempo();
    for (std::size_t m = 0; m < song.measureCount(); ++m) {
        tempos.push_back(current);
        for (const core::TempoChange& change : song.measureHeader(m).tempoChanges) {
            current = change.tempo;
        }
    }
    return tempos;
}

// Whether what the staves' writers read of their tracks besides the measures
// is the same in both songs: names (the first system's, and its indent),
// instruments, clefs, tunings and capos.
bool sameTracks(const core::Song& before, const core::Song& now,
                std::span<const StaffSelection> staves) {
    for (const StaffSelection& selection : staves) {
        if (selection.track >= before.trackCount() || selection.track >= now.trackCount()) {
            return false;
        }
        const core::Track& was = before.track(selection.track);
        const core::Track& is = now.track(selection.track);
        if (was.name() != is.name() || was.instrument() != is.instrument() ||
            was.staffCount() != is.staffCount()) {
            return false;
        }
        for (std::size_t s = 0; s < is.staffCount(); ++s) {
            const core::Staff& a = was.staff(s);
            const core::Staff& b = is.staff(s);
            if (a.clef() != b.clef() || a.tuning() != b.tuning() || a.capo() != b.capo()) {
                return false;
            }
        }
    }
    return true;
}

constexpr std::size_t kNone = std::numeric_limits<std::size_t>::max();

// Marks in `measures` those where the sound changes of two versions of a
// track differ (ADR-0208): one added, taken away or to another program. The
// lists are in order of place, so one walk compares them.
void markSoundChanges(const core::Track& was, const core::Track& is, std::vector<bool>& measures) {
    const std::vector<core::MixChange>& a = was.mixChanges();
    const std::vector<core::MixChange>& b = is.mixChanges();
    if (a == b) {
        return;
    }
    const auto next = [](auto it, auto end) {
        return std::ranges::find(it, end, core::MixParameter::Program, &core::MixChange::parameter);
    };
    const auto mark = [&measures](std::size_t m) {
        if (m < measures.size()) {
            measures[m] = true;
        }
    };
    auto i = next(a.begin(), a.end());
    auto j = next(b.begin(), b.end());
    while (i != a.end() || j != b.end()) {
        if (j == b.end() || (i != a.end() && core::mixChangeBefore(*i, *j))) {
            mark(i->measure);
            i = next(i + 1, a.end());
        } else if (i == a.end() || core::mixChangeBefore(*j, *i)) {
            mark(j->measure);
            j = next(j + 1, b.end());
        } else {
            if (i->value != j->value) {
                mark(i->measure);
            }
            i = next(i + 1, a.end());
            j = next(j + 1, b.end());
        }
    }
}

// What differs between two versions of a song with as many measures.
struct Changes {
    std::vector<bool> measures;       // a header or a staff's content
    std::size_t firstHeader = kNone;  // the first measure whose header differs
    std::vector<std::size_t> firstOn; // per staff, the first measure whose content differs
    // What the measure before reads of a measure to close: a staff's clef
    // change (ADR-0087), a repeat start that a double barline gives way to.
    std::vector<bool> closing;

    // Whether any of measures [from, to) differs, clipped to the song.
    [[nodiscard]] bool any(std::size_t from, std::size_t to) const {
        to = std::min(to, measures.size());
        for (std::size_t m = from; m < to; ++m) {
            if (measures[m]) {
                return true;
            }
        }
        return false;
    }
};

// Measures the two songs share compare by address.
Changes changesBetween(const core::Song& before, const core::Song& now,
                       std::span<const StaffSelection> staves) {
    Changes changes;
    changes.measures.assign(now.measureCount(), false);
    changes.firstOn.assign(staves.size(), kNone);
    changes.closing.assign(now.measureCount(), false);
    if (&before == &now) {
        return changes;
    }
    // Measure 0 draws the start tempo, and every system after it reads it.
    if (before.startTempo() != now.startTempo()) {
        changes.measures.front() = true;
        changes.firstHeader = 0;
    }
    for (std::size_t m = 0; m < now.measureCount(); ++m) {
        if (before.measureHeader(m) != now.measureHeader(m)) {
            changes.measures[m] = true;
            changes.firstHeader = std::min(changes.firstHeader, m);
            changes.closing[m] =
                before.measureHeader(m).repeatStart != now.measureHeader(m).repeatStart;
        }
        for (std::size_t i = 0; i < staves.size(); ++i) {
            const StaffSelection& selection = staves[i];
            const core::Measure& a =
                before.track(selection.track).staff(selection.staff).measure(m);
            const core::Measure& b = now.track(selection.track).staff(selection.staff).measure(m);
            if (&a != &b && a != b) {
                changes.measures[m] = true;
                changes.firstOn[i] = std::min(changes.firstOn[i], m);
                changes.closing[m] = changes.closing[m] || a.clef != b.clef;
            }
        }
    }
    // A track's sound changes are drawn above its first staff, not held in
    // its measures (ADR-0208). The staves of a track come together.
    for (std::size_t i = 0; i < staves.size(); ++i) {
        if (i == 0 || staves[i].track != staves[i - 1].track) {
            markSoundChanges(before.track(staves[i].track), now.track(staves[i].track),
                             changes.measures);
        }
    }
    // A gradual tempo change draws its word and dashed line on to the next
    // change, which picks the word (ADR-0082): where a measure's changes
    // differ, so do the measures of a ramp running into it or out of it.
    if (changes.firstHeader != kNone) {
        const auto changesIn = [](const core::Song& song, std::size_t m) -> const auto& {
            return song.measureHeader(m).tempoChanges;
        };
        const auto rampsOut = [&](std::size_t m) {
            return (!changesIn(before, m).empty() && changesIn(before, m).back().gradual) ||
                   (!changesIn(now, m).empty() && changesIn(now, m).back().gradual);
        };
        const auto hasChanges = [&](std::size_t m) {
            return !changesIn(before, m).empty() || !changesIn(now, m).empty();
        };
        const std::size_t count = now.measureCount();
        const auto mark = [&changes](std::size_t from, std::size_t to) { // [from, to)
            std::fill(changes.measures.begin() + static_cast<std::ptrdiff_t>(from),
                      changes.measures.begin() + static_cast<std::ptrdiff_t>(to), true);
        };
        for (std::size_t m = changes.firstHeader; m < count; ++m) {
            if (changesIn(before, m) == changesIn(now, m)) {
                continue;
            }
            std::size_t from = m; // just after the measure with changes before m
            while (from > 0 && !hasChanges(from - 1)) {
                --from;
            }
            std::size_t to = m + 1; // the measure with changes after m
            while (to < count && !hasChanges(to)) {
                ++to;
            }
            const bool rampIn = from > 0 && rampsOut(from - 1);
            if (rampIn) {
                mark(from - 1, m);
            }
            // A ramp out of m, or one that ran on through m without a change.
            const bool through =
                rampIn && (changesIn(before, m).empty() || changesIn(now, m).empty());
            if ((rampsOut(m) || through) && to < count) {
                mark(m, to + 1);
            }
        }
    }
    // The measures whose clef in force differs (ADR-0087): a clef change moves
    // the notes of every measure up to the next change.
    for (std::size_t i = 0; i < staves.size(); ++i) {
        if (changes.firstOn[i] == kNone) {
            continue;
        }
        const core::Staff& was = before.track(staves[i].track).staff(staves[i].staff);
        const core::Staff& is = now.track(staves[i].track).staff(staves[i].staff);
        std::size_t m = changes.firstOn[i];
        core::Clef a = was.clefAt(m);
        core::Clef b = is.clefAt(m);
        while (true) {
            if (a != b) {
                changes.measures[m] = true;
            }
            if (++m == now.measureCount()) {
                break;
            }
            a = was.measure(m).clef.value_or(a);
            b = is.measure(m).clef.value_or(b);
        }
    }
    // The measures whose spacing differs (ADR-0152). A stored break changes
    // only where the systems break, which is worked out again anyway.
    const core::LayoutScope scope = layoutScope(staves);
    const core::MeasureLayouts& layoutsWere = before.measureLayouts(scope);
    const core::MeasureLayouts& layoutsAre = now.measureLayouts(scope);
    if (layoutsWere != layoutsAre) {
        const auto spacing = [](const core::MeasureLayouts& layouts, std::size_t m) {
            return layouts ? (*layouts)[m].spacing : core::MeasureLayout::kDefaultSpacing;
        };
        for (std::size_t m = 0; m < now.measureCount(); ++m) {
            if (spacing(layoutsWere, m) != spacing(layoutsAre, m)) {
                changes.measures[m] = true;
            }
        }
    }
    return changes;
}

} // namespace

struct PageLayoutCache::State {
    struct System {
        Line line;
        DisplayList list;      // where layoutLine() put it, before stacking
        std::size_t bytes = 0; // what list holds besides its object, counted once laid out
    };

    std::shared_ptr<const core::Song> song;
    std::vector<StaffSelection> staves;
    const EngravingFont* font = nullptr;
    PageLayoutOptions options;
    std::vector<MeasureWidth> widths; // of the measures laid out
    std::vector<System> systems;
};

PageLayoutCache::PageLayoutCache() = default;
PageLayoutCache::~PageLayoutCache() = default;

PageLayoutCache::Reuse PageLayoutCache::lastReuse() const {
    const std::scoped_lock lock(mutex_);
    return reuse_;
}

std::size_t PageLayoutCache::heldBytes() const {
    const std::scoped_lock lock(mutex_);
    if (!state_) {
        return 0;
    }
    const State& state = *state_;
    std::size_t bytes = sizeof(State) + (state.staves.capacity() * sizeof(StaffSelection)) +
                        (state.widths.capacity() * sizeof(MeasureWidth)) +
                        (state.systems.capacity() * sizeof(State::System));
    for (const MeasureWidth& width : state.widths) {
        bytes += width.springs.capacity() * sizeof(detail::Spring);
    }
    for (const State::System& system : state.systems) {
        bytes += system.bytes;
    }
    return bytes;
}

std::vector<DisplayList> PageLayoutCache::layout(std::shared_ptr<const core::Song> song,
                                                 std::span<const StaffSelection> staves,
                                                 const EngravingFont& font,
                                                 const PageLayoutOptions& options) {
    if (!song) {
        throw std::invalid_argument("PageLayoutCache: no song");
    }
    const std::scoped_lock lock(mutex_);
    // Taken out while it lays out: an exception leaves the cache empty.
    std::unique_ptr<State> before = std::move(state_);
    const core::Song& now = *song;
    const Span span = checkedSpan(now, staves, options);
    const unsigned threads = threadsFor(options, span);

    const bool related = before && before->font == &font && before->options == options &&
                         std::ranges::equal(before->staves, staves) &&
                         before->song->measureCount() == now.measureCount() &&
                         sameTracks(*before->song, now, staves);
    Changes changes;
    if (related) {
        changes = changesBetween(*before->song, now, staves);
    }

    // Measure widths: a measure's own, and how it follows the one before.
    auto state = std::make_unique<State>();
    Reuse reuse{.measures = span.last - span.first};
    if (!related) {
        state->widths = detail::measureWidths(now, staves, font, span.first, span.last, threads,
                                              options.density);
        reuse.measured = reuse.measures;
    } else {
        state->widths = std::move(before->widths);
        // A measure's width depends on the one before (signature changes) and
        // on how the one after makes it close: the clef it changes to
        // (ADR-0087), a repeat start it opens with.
        const auto stale = [&changes](std::size_t m) {
            return changes.measures[m] || (m > 0 && changes.measures[m - 1]) ||
                   (m + 1 < changes.closing.size() && changes.closing[m + 1]);
        };
        for (std::size_t m = span.first; m < span.last;) {
            if (!stale(m)) {
                ++m;
                continue;
            }
            std::size_t end = m + 1;
            while (end < span.last && stale(end)) {
                ++end;
            }
            const std::vector<MeasureWidth> fresh =
                detail::measureWidths(now, staves, font, m, end, threads, options.density);
            std::ranges::copy(fresh,
                              state->widths.begin() + static_cast<std::ptrdiff_t>(m - span.first));
            reuse.measured += end - m;
            m = end;
        }
    }
    const std::vector<Line> lines = breakLines(now, staves, state->widths, span, options);

    // What a system reads from before its first measure: the tempo, if a
    // header before it changed, and on each staff whose notes before it
    // changed, the dynamic in force and the syllables held into it.
    std::optional<std::vector<core::Tempo>> temposWere;
    std::optional<std::vector<core::Tempo>> temposAre;
    const auto sameContext = [&](std::size_t first) {
        if (changes.firstHeader < first) {
            if (!temposWere) {
                temposWere = temposBefore(*before->song);
                temposAre = temposBefore(now);
            }
            if ((*temposWere)[first] != (*temposAre)[first]) {
                return false;
            }
        }
        for (std::size_t i = 0; i < staves.size(); ++i) {
            if (changes.firstOn[i] < first) {
                const StaffSelection& selection = staves[i];
                const core::Staff& was =
                    before->song->track(selection.track).staff(selection.staff);
                const core::Staff& is = now.track(selection.track).staff(selection.staff);
                if (detail::dynamicBefore(was, first) != detail::dynamicBefore(is, first) ||
                    detail::heldInto(was, first) != detail::heldInto(is, first)) {
                    return false;
                }
            }
        }
        return true;
    };

    // Systems: one reused when it starts and ends where it did, at the same
    // stretch, and neither its measures nor their neighbours nor what it reads
    // from before it changed.
    state->systems.resize(lines.size());
    std::vector<std::size_t> fresh;
    std::size_t next = 0; // the first cached system that may still match
    for (std::size_t s = 0; s < lines.size(); ++s) {
        State::System& system = state->systems[s];
        system.line = lines[s];
        const std::size_t first = span.first + lines[s].first;
        const std::size_t last = span.first + lines[s].last;
        bool reused = false;
        if (related) {
            while (next < before->systems.size() &&
                   before->systems[next].line.first < lines[s].first) {
                ++next;
            }
            if (next < before->systems.size()) {
                State::System& old = before->systems[next];
                if (old.line.first == lines[s].first && old.line.last == lines[s].last &&
                    old.line.stretch == lines[s].stretch &&
                    !changes.any(first > 0 ? first - 1 : 0, last + 1) && sameContext(first)) {
                    system.list = std::move(old.list);
                    system.bytes = old.bytes;
                    reused = true;
                }
            }
        }
        if (!reused) {
            fresh.push_back(s);
        }
    }
    core::forEachIndex(0, fresh.size(),
                       std::min<unsigned>(threads, static_cast<unsigned>(fresh.size())),
                       [&](std::size_t k) {
                           State::System& system = state->systems[fresh[k]];
                           system.list = layOutLine(now, staves, font, span, system.line, options);
                           system.bytes = notation::heldBytes(system.list) - sizeof(DisplayList);
                       });
    reuse.systems = lines.size();
    reuse.laidOut = fresh.size();

    std::vector<const DisplayList*> lists;
    lists.reserve(state->systems.size());
    for (const State::System& system : state->systems) {
        lists.push_back(&system.list);
    }
    std::vector<DisplayList> pages =
        stackPages(now, lists, span.first, layoutsOf(now, staves, span), options, threads);

    state->song = std::move(song);
    state->staves.assign(staves.begin(), staves.end());
    state->font = &font;
    state->options = options;
    state_ = std::move(state);
    reuse_ = reuse;
    return pages;
}

std::vector<DisplayList> cutIntoStrips(const DisplayList& page, double height) {
    if (!(height > 0.0)) {
        throw std::invalid_argument("strips need a positive height");
    }
    const std::vector<SystemBox>& systems = page.systems;
    if (systems.size() < 2) {
        return {page};
    }
    // Halfway between the ink of system s and the next.
    const auto cutBelow = [&systems](std::size_t s) {
        return (systems[s].bottom + systems[s + 1].top) / 2;
    };
    // Strip k runs from bounds[k] to bounds[k + 1] on the page.
    std::vector<double> bounds{0.0};
    std::size_t opening = 0; // the first system of the strip being filled
    for (std::size_t s = 0; s < systems.size(); ++s) {
        const double end = s + 1 < systems.size() ? cutBelow(s) : page.bottom;
        if (s > opening && end - bounds.back() > height) {
            bounds.push_back(cutBelow(s - 1));
            opening = s;
        }
    }
    bounds.push_back(page.bottom);
    const std::size_t count = bounds.size() - 1;
    const auto inner = std::span(bounds).subspan(1, count - 1);
    const auto stripAt = [inner](double y) {
        return static_cast<std::size_t>(std::ranges::upper_bound(inner, y) - inner.begin());
    };

    std::vector<DisplayList> strips(count);
    const auto deal = [&]<typename Item>(std::vector<Item> DisplayList::* member, auto anchor) {
        for (const Item& item : page.*member) {
            (strips[stripAt(anchor(item))].*member).push_back(item);
        }
    };
    const auto middle = [](const SystemBox& system) {
        return (system.top + system.bottom) / 2;
    };
    deal(&DisplayList::systems, middle);
    deal(&DisplayList::staves, [](const StaffBox& staff) { return staff.y + staff.height / 2; });
    deal(&DisplayList::measures,
         [](const MeasureBox& measure) { return measure.y + measure.height / 2; });
    deal(&DisplayList::glyphs, [](const GlyphItem& glyph) { return glyph.origin.y; });
    deal(&DisplayList::lines, [](const LineItem& line) { return (line.from.y + line.to.y) / 2; });
    deal(&DisplayList::beams,
         [](const BeamItem& beam) { return (beam.left.y + beam.right.y) / 2; });
    deal(&DisplayList::texts, [](const TextItem& text) { return text.origin.y; });
    deal(&DisplayList::curves,
         [](const CurveItem& curve) { return (curve.from.y + curve.to.y) / 2; });
    deal(&DisplayList::polygons, [](const PolygonItem& polygon) {
        return polygon.points.empty() ? 0.0 : polygon.points.front().y;
    });
    // A column has no height: it goes with the system of its measure.
    for (const ColumnBox& column : page.columns) {
        const auto after =
            std::ranges::upper_bound(systems, column.measure, {}, &SystemBox::firstMeasure);
        const double y = after == systems.begin() ? 0.0 : middle(*std::prev(after));
        strips[stripAt(y)].columns.push_back(column);
    }

    for (std::size_t k = 0; k < count; ++k) {
        DisplayList& strip = strips[k];
        detail::shift(strip, 0.0, -bounds[k]);
        strip.width = page.width;
        strip.top = 0.0;
        strip.bottom = bounds[k + 1] - bounds[k];
    }
    return strips;
}

} // namespace ghostnote::notation
