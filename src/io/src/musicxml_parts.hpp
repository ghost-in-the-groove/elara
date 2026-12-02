// SPDX-License-Identifier: AGPL-3.0-or-later
// Where a MusicXML text keeps its parts, so that each can be parsed on its own
// (ADR-0239).
#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ghostnote::io::detail {

/// The parts of a score-partwise text: each <part> element that is a child
/// of the root, from its '<' to past the '>' that ends it, and the rest of the
/// text with those spans taken out.
struct PartSpans {
    std::string head{};
    std::vector<std::pair<std::size_t, std::size_t>> parts{}; // [begin, end) in the text
};

/// The parts of `xml`, found by one scan. Outside the parts it passes over
/// comments, processing instructions, CDATA sections and quoted attribute
/// values as an XML parser does; a part ends at the first </part> after its
/// start, wherever that is, so a part may be cut short and then fail to parse.
/// Nullopt when there are none, or when the text holds what the scan does not
/// follow: a document type with an internal subset, a second root, a part
/// left open. The caller then parses the text whole.
[[nodiscard]] std::optional<PartSpans> partSpans(std::string_view xml);

} // namespace ghostnote::io::detail
