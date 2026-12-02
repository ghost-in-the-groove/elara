// SPDX-License-Identifier: AGPL-3.0-or-later
#include "layout_memories.hpp"

#include <algorithm>
#include <span>

namespace ghostnote::app {

std::size_t LayoutMemory::heldBytes() const {
    return sizeof(LayoutMemory) + layout.heldBytes() +
           (pages ? notation::heldBytes(std::span(*pages)) : 0);
}

LayoutMemory& LayoutMemories::of(const View& view) {
    const auto found = std::ranges::find(kept_, view, &Kept::view);
    if (found != kept_.end()) {
        std::rotate(kept_.begin(), found, found + 1); // the latest first
    } else {
        if (kept_.size() >= kMost) {
            kept_.pop_back();
        }
        kept_.insert(kept_.begin(), Kept{.view = view, .memory = std::make_unique<LayoutMemory>()});
    }
    return *kept_.front().memory;
}

void LayoutMemories::trim() {
    if (kept_.empty()) {
        return;
    }
    kept_.front().bytes = kept_.front().memory->heldBytes();
    std::size_t total = heldBytes();
    while (kept_.size() > 1 && total > budget_) {
        total -= kept_.back().bytes;
        kept_.pop_back();
    }
}

std::size_t LayoutMemories::heldBytes() const noexcept {
    std::size_t total = 0;
    for (const Kept& kept : kept_) {
        total += kept.bytes;
    }
    return total;
}

bool LayoutMemories::keeps(const View& view) const noexcept {
    return std::ranges::find(kept_, view, &Kept::view) != kept_.end();
}

} // namespace ghostnote::app
