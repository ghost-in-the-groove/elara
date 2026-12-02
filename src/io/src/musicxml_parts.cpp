// SPDX-License-Identifier: AGPL-3.0-or-later
#include "musicxml_parts.hpp"

namespace ghostnote::io::detail {

namespace {

constexpr std::size_t kNone = std::string_view::npos;

enum class Kind {
    start, // <name ...>
    empty, // <name .../>
    end,   // </name>
    other, // a comment, CDATA section, processing instruction or document type
};

/// One piece of markup: its kind, where its name starts, and past its end
/// (kNone when the scan cannot follow it).
struct Markup {
    Kind kind = Kind::other;
    std::size_t name = 0;
    std::size_t end = kNone;
};

/// Past the first `close` from `from`, or kNone.
std::size_t past(std::string_view xml, std::size_t from, std::string_view close) {
    const std::size_t found = xml.find(close, from);
    return found == kNone ? kNone : found + close.size();
}

/// Past the '>' that ends a tag, from `from` inside it; quoted attribute
/// values may hold '>' and are passed over whole.
std::size_t pastTag(std::string_view xml, std::size_t from) {
    for (std::size_t at = from; at < xml.size(); ++at) {
        const char c = xml[at];
        if (c == '>') {
            return at + 1;
        }
        if (c == '"' || c == '\'') {
            at = xml.find(c, at + 1);
            if (at == kNone) {
                return kNone;
            }
        }
    }
    return kNone;
}

/// The markup that starts with the '<' at `at`. A document type is followed
/// only outside the root and without an internal subset.
Markup markupAt(std::string_view xml, std::size_t at, bool inRoot) {
    const char next = at + 1 < xml.size() ? xml[at + 1] : '\0';
    if (next == '/') {
        return {.kind = Kind::end, .name = at + 2, .end = past(xml, at + 2, ">")};
    }
    if (next == '?') {
        return {.end = past(xml, at + 2, "?>")};
    }
    if (next == '!') {
        const std::string_view rest = xml.substr(at);
        if (rest.starts_with("<!--")) {
            return {.end = past(xml, at + 4, "-->")};
        }
        if (rest.starts_with("<![CDATA[")) {
            return {.end = past(xml, at + 9, "]]>")};
        }
        if (inRoot || !rest.starts_with("<!DOCTYPE")) {
            return {};
        }
        const std::size_t end = pastTag(xml, at + 9);
        const bool subset =
            end != kNone && xml.substr(at, end - at).find('[') != std::string_view::npos;
        return {.end = subset ? kNone : end};
    }
    const std::size_t end = pastTag(xml, at + 1);
    if (end == kNone) {
        return {};
    }
    return {.kind = xml[end - 2] == '/' ? Kind::empty : Kind::start, .name = at + 1, .end = end};
}

/// Whether the tag name at `at` is "part".
bool namesPart(std::string_view xml, std::size_t at) {
    constexpr std::string_view kPart = "part";
    if (xml.substr(at, kPart.size()) != kPart || at + kPart.size() >= xml.size()) {
        return false;
    }
    const char next = xml[at + kPart.size()];
    return next == '>' || next == '/' || next == ' ' || next == '\t' || next == '\r' ||
           next == '\n';
}

/// Past the </part> that closes the part whose start tag ends at `from`, or
/// kNone if a part starts inside it or it is never closed.
std::size_t partEnd(std::string_view xml, std::size_t from) {
    std::size_t at = from;
    while ((at = xml.find('<', at)) != kNone) {
        const Markup markup = markupAt(xml, at, true);
        if (markup.end == kNone) {
            return kNone;
        }
        if (markup.kind != Kind::other && namesPart(xml, markup.name)) {
            return markup.kind == Kind::end ? markup.end : kNone;
        }
        at = markup.end;
    }
    return kNone;
}

} // namespace

std::optional<PartSpans> partSpans(std::string_view xml) {
    if (xml.find('\0') != kNone) {
        return std::nullopt;
    }
    PartSpans spans;
    int depth = 0;
    bool rootSeen = false;
    std::size_t kept = 0; // where the next piece of the head starts
    std::size_t at = 0;
    while ((at = xml.find('<', at)) != kNone) {
        const Markup markup = markupAt(xml, at, depth > 0);
        if (markup.end == kNone) {
            return std::nullopt;
        }
        if (markup.kind == Kind::other) {
            at = markup.end;
            continue;
        }
        if (markup.kind != Kind::end && depth == 0) {
            if (rootSeen) {
                return std::nullopt;
            }
            rootSeen = true;
        }
        if (markup.kind != Kind::end && depth == 1 && namesPart(xml, markup.name)) {
            const std::size_t end =
                markup.kind == Kind::empty ? markup.end : partEnd(xml, markup.end);
            if (end == kNone) {
                return std::nullopt;
            }
            spans.head.append(xml.substr(kept, at - kept));
            spans.parts.emplace_back(at, end);
            kept = at = end;
            continue;
        }
        if (markup.kind == Kind::start) {
            ++depth;
        } else if (markup.kind == Kind::end && --depth < 0) {
            return std::nullopt;
        }
        at = markup.end;
    }
    if (spans.parts.empty()) {
        return std::nullopt;
    }
    spans.head.append(xml.substr(kept));
    return spans;
}

} // namespace ghostnote::io::detail
