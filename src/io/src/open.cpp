// SPDX-License-Identifier: AGPL-3.0-or-later
#include <ghostnote/io/guitar_pro.hpp>
#include <ghostnote/io/midi.hpp>
#include <ghostnote/io/musicxml.hpp>
#include <ghostnote/io/native_format.hpp>
#include <ghostnote/io/open.hpp>
#include <ghostnote/io/text_tab.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <initializer_list>
#include <span>
#include <string>

namespace ghostnote::io {

namespace {

constexpr std::array<std::string_view, 14> kExtensions{
    ".ghost", ".musicxml", ".xml", ".mxl", ".mid", ".midi", ".smf",
    ".kar",   ".gp",       ".gpx", ".gp5", ".gp4", ".gp3",  ".txt",
};

bool among(std::string_view extension, std::initializer_list<std::string_view> names) {
    return std::ranges::find(names, extension) != names.end();
}

} // namespace

std::expected<ImportResult, FormatError> openFile(const std::filesystem::path& path) {
    const std::u8string raw = path.extension().u8string();
    std::string extension(raw.begin(), raw.end());
    std::ranges::transform(extension, extension.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (extension == kNativeExtension) {
        return openNative(path);
    }
    if (among(extension, {".musicxml", ".xml", ".mxl"})) {
        return importMusicXmlFile(path);
    }
    if (among(extension, {".mid", ".midi", ".smf", ".kar"})) {
        return importMidiFile(path);
    }
    if (among(extension, {".gp", ".gpx", ".gp5", ".gp4", ".gp3"})) {
        return importGuitarProFile(path);
    }
    if (extension == ".txt") {
        return importTextTabFile(path);
    }
    return std::unexpected(FormatError{.message = "unsupported file type"});
}

std::span<const std::string_view> openExtensions() noexcept {
    return kExtensions;
}

} // namespace ghostnote::io
