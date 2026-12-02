// SPDX-License-Identifier: AGPL-3.0-or-later
// Pages a layout shares (ADR-0244), as values to compare with layoutPages().
#pragma once

#include <ghostnote/notation/display_list.hpp>

#include <vector>

namespace ghostnote::notation::test {

inline std::vector<DisplayList> values(const SharedPages& pages) {
    std::vector<DisplayList> copies;
    copies.reserve(pages.size());
    for (const auto& page : pages) {
        copies.push_back(*page);
    }
    return copies;
}

} // namespace ghostnote::notation::test
