// SPDX-License-Identifier: AGPL-3.0-or-later
// What the layout worker keeps of the views of a song shown last (ADR-0175),
// bounded by the bytes their geometry holds (ADR-0242).
#pragma once

#include <ghostnote/core/song.hpp>
#include <ghostnote/core/validation.hpp>
#include <ghostnote/notation/display_list.hpp>
#include <ghostnote/notation/layout_issues.hpp>
#include <ghostnote/notation/staff_layout.hpp>
#include <ghostnote/notation/staff_size.hpp>

#include <cstddef>
#include <memory>
#include <vector>

namespace ghostnote::app {

/// The layout issues of one page (ADR-0150): a layout that leaves the page as
/// it was keeps the same list.
using PageIssues = std::shared_ptr<const std::vector<notation::LayoutIssue>>;

/// What the layout worker keeps of one view from one layout to the next: where
/// the systems it laid out are and the staff space it fitted (ADR-0052,
/// ADR-0176), and the pages it laid out last, shared with `layout` (ADR-0244),
/// with their layout issues (ADR-0150), so that the next layout checks only
/// the pages it changed. Used by one layout at a time: the layout lane runs
/// one job at once.
struct LayoutMemory {
    notation::ViewLayout layout;
    /// The song `pages` are the layout of; empty until a layout succeeds.
    std::shared_ptr<const core::Song> song;
    std::shared_ptr<const notation::SharedPages> pages;
    std::vector<PageIssues> issues; ///< of each of pages
    int issueCount = 0;
    /// The song whose short and long voices `measureIssues` are, kept so that
    /// the next layout compares its measures with those (ADR-0051).
    std::shared_ptr<const core::Song> checked;
    std::shared_ptr<const std::vector<core::Issue>> measureIssues;
    double staffSpace = 0.0;
    bool hasTablature = false;

    /// The bytes of geometry it holds: what `layout` keeps and the pages, as
    /// notation::heldBytes() counts them, a page they share counted once. The
    /// songs are not counted: they share their measures with the song shown
    /// (ADR-0129).
    [[nodiscard]] std::size_t heldBytes() const;
};

/// The memories of the views of a song shown last (ADR-0175): a track or every
/// track, as notation, tablature or both, on pages or as one continuous page.
/// Going back to a view shown before lays out only what was edited since, and
/// nothing when nothing was. The views used longest ago are let go past
/// `kMost`, and while the memories hold more bytes than the budget (ADR-0242),
/// so that a song of many tracks does not keep a layout of each, and a large
/// score not six layouts of every track.
class LayoutMemories {
public:
    struct View {
        int track = 0; ///< from 0, or ScoreDocument::kAllTracks
        notation::TrackView view = notation::TrackView::Both;
        bool continuous = false;
        friend bool operator==(const View&, const View&) = default;
    };

    /// The most views kept, however small.
    static constexpr std::size_t kMost = 6;
    /// The bytes the views kept may hold together, the one shown last
    /// excepted (ADR-0242).
    static constexpr std::size_t kBudget = std::size_t{128} << 20U;

    explicit LayoutMemories(std::size_t budget = kBudget) noexcept : budget_(budget) {}

    /// The memory of `view`, now the one used last: a new one when it was not
    /// kept.
    [[nodiscard]] LayoutMemory& of(const View& view);

    /// Counts the bytes of the memory used last, once its layout is done, and
    /// lets go of the views used longest ago while the memories hold more than
    /// the budget. The view used last stays, however large.
    void trim();

    /// The bytes the memories held when each was last counted.
    [[nodiscard]] std::size_t heldBytes() const noexcept;

    [[nodiscard]] std::size_t size() const noexcept { return kept_.size(); }

    /// Whether a memory of `view` is kept.
    [[nodiscard]] bool keeps(const View& view) const noexcept;

    /// Another song is shown: nothing kept is of use.
    void clear() noexcept { kept_.clear(); }

private:
    struct Kept {
        View view;
        std::unique_ptr<LayoutMemory> memory;
        std::size_t bytes = 0; ///< counted when its layout was last done
    };
    std::vector<Kept> kept_; // the view used last first
    std::size_t budget_;
};

} // namespace ghostnote::app
