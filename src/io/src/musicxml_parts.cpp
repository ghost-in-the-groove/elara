// SPDX-License-Identifier: AGPL-3.0-or-later
#include "musicxml_parts.hpp"

#include <algorithm>
#include <cstring>
#include <functional>

namespace ghostnote::io::detail {

namespace {

// Outside the parts the scan walks the text with plain loops: MusicXML is
// nearly all tags, a few bytes each, so a library search per tag would cost
// more than the bytes. A part's end is found by its text alone, which the
// library searches far faster than any walk through the tags (33 MB of
// MusicXML in 3 ms instead of 32).

enum class Kind {
    start, // <name ...>
    empty, // <name .../>
    end,   // </name>
    other, // a comment, CDATA section, processing instruction or document type
};

/// One piece of markup: its kind, where its name starts, and past its end
/// (null when the scan cannot follow it).
struct Markup {
    Kind kind = Kind::other;
    const char* name = nullptr;
    const char* end = nullptr;
};

/// Past the first `c` from `at`, or null.
const char* pastChar(const char* at, const char* end, char c) {
    while (at != end && *at != c) {
        ++at;
    }
    return at == end ? nullptr : at + 1;
}

/// Past the first `close` from `at`, or null.
const char* pastText(const char* at, const char* end, std::string_view close) {
    const auto found = std::search(at, end, close.begin(), close.end());
    return found == end ? nullptr : found + close.size();
}

/// Past the '>' that ends a tag, from `at` inside it; quoted attribute values
/// may hold '>' and are passed over whole.
const char* pastTag(const char* at, const char* end) {
    for (; at != end; ++at) {
        const char c = *at;
        if (c == '>') {
            return at + 1;
        }
        if (c == '"' || c == '\'') {
            at = pastChar(at + 1, end, c);
            if (at == nullptr) {
                return nullptr;
            }
            --at; // the closing quote; the loop steps past it
        }
    }
    return nullptr;
}

bool startsWith(const char* at, const char* end, std::string_view text) {
    return static_cast<std::size_t>(end - at) >= text.size() &&
           std::memcmp(at, text.data(), text.size()) == 0;
}

/// The markup that starts with the '<' at `at`. A document type is followed
/// only outside the root and without an internal subset.
Markup markupAt(const char* at, const char* end, bool inRoot) {
    if (end - at < 2) {
        return {};
    }
    const char next = at[1];
    if (next == '/') {
        return {.kind = Kind::end, .name = at + 2, .end = pastChar(at + 2, end, '>')};
    }
    if (next == '?') {
        return {.end = pastText(at + 2, end, "?>")};
    }
    if (next == '!') {
        if (startsWith(at, end, "<!--")) {
            return {.end = pastText(at + 4, end, "-->")};
        }
        if (startsWith(at, end, "<![CDATA[")) {
            return {.end = pastText(at + 9, end, "]]>")};
        }
        if (inRoot || !startsWith(at, end, "<!DOCTYPE")) {
            return {};
        }
        const char* close = pastTag(at + 9, end);
        const bool subset = close != nullptr && std::find(at, close, '[') != close;
        return {.end = subset ? nullptr : close};
    }
    const char* close = pastTag(at + 1, end);
    if (close == nullptr) {
        return {};
    }
    return {.kind = close[-2] == '/' ? Kind::empty : Kind::start, .name = at + 1, .end = close};
}

/// Whether the tag name at `at` is "part".
bool namesPart(const char* at, const char* end) {
    if (end - at < 5 || std::memcmp(at, "part", 4) != 0) {
        return false;
    }
    const char next = at[4];
    return next == '>' || next == '/' || next == ' ' || next == '\t' || next == '\r' ||
           next == '\n';
}

/// The next '<' from `at`, or null.
const char* nextTag(const char* at, const char* end) {
    while (at != end && *at != '<') {
        ++at;
    }
    return at == end ? nullptr : at;
}

/// Past the first </part> after `at`, or null. One in a comment, a CDATA
/// section or an attribute value, or closing a part inside the part, is taken
/// for the end: the part cut there does not parse, and the text is parsed whole.
const char* partEnd(const char* at, const char* end) {
    static constexpr std::string_view kClose = "</part";
    while (true) {
        const std::size_t found =
            std::string_view(at, static_cast<std::size_t>(end - at)).find(kClose);
        if (found == std::string_view::npos) {
            return nullptr;
        }
        const char* name = at + found + 2;
        if (namesPart(name, end)) {
            return pastChar(name + 4, end, '>');
        }
        at = name;
    }
}

} // namespace

std::optional<PartSpans> partSpans(std::string_view xml) {
    const char* const begin = xml.data();
    const char* const end = begin + xml.size();
    PartSpans spans;
    int depth = 0;
    bool rootSeen = false;
    const char* kept = begin; // where the next piece of the head starts
    const char* at = begin;
    while ((at = nextTag(at, end)) != nullptr) {
        const Markup markup = markupAt(at, end, depth > 0);
        if (markup.end == nullptr) {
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
        if (markup.kind != Kind::end && depth == 1 && namesPart(markup.name, end)) {
            const char* partClose =
                markup.kind == Kind::empty ? markup.end : partEnd(markup.end, end);
            if (partClose == nullptr) {
                return std::nullopt;
            }
            spans.head.append(kept, at);
            spans.parts.emplace_back(at - begin, partClose - begin);
            kept = at = partClose;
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
    spans.head.append(kept, end);
    return spans;
}

} // namespace ghostnote::io::detail
