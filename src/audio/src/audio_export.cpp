// SPDX-License-Identifier: AGPL-3.0-or-later
// Export as audio (ADR-0210).
#include <ghostnote/audio/audio_export.hpp>

#include <algorithm>
#include <cmath>
#include <span>
#include <string>
#include <vector>

namespace ghostnote::audio {

std::expected<RenderedAudio, std::string>
renderInto(OfflineRenderer& renderer, WavFileWriter* writer, std::size_t blockFrames,
           const std::function<bool(std::int64_t)>& keepGoing) {
    std::vector<float> block(2 * std::max<std::size_t>(blockFrames, 1));
    RenderedAudio rendered;
    double sumOfSquares = 0.0;
    while (const std::size_t frames = renderer.render(block)) {
        const std::span<const float> samples(block.data(), 2 * frames);
        for (const float sample : samples) {
            rendered.peak = std::max(rendered.peak, std::abs(sample));
            sumOfSquares += static_cast<double>(sample) * static_cast<double>(sample);
        }
        rendered.frames += static_cast<std::int64_t>(frames);
        if (writer != nullptr) {
            if (auto written = writer->write(samples); !written) {
                return std::unexpected(written.error());
            }
        }
        if (keepGoing && !keepGoing(renderer.position())) {
            break;
        }
    }
    if (rendered.frames > 0) {
        rendered.rms = std::sqrt(sumOfSquares / (2.0 * static_cast<double>(rendered.frames)));
    }
    return rendered;
}

std::filesystem::path stemPath(const std::filesystem::path& mix, std::size_t number,
                               std::string_view name) {
    std::string safe;
    for (const char c : name) {
        const bool control = static_cast<unsigned char>(c) < 0x20;
        safe += control || std::string_view(R"(<>:"/\|?*)").contains(c) ? '_' : c;
    }
    // Track names are UTF-8, whatever the system's code page.
    const std::string added =
        "-" + std::to_string(number) + (safe.empty() ? std::string() : "-" + safe);
    std::filesystem::path stem = mix.stem();
    stem += std::filesystem::path(std::u8string(added.begin(), added.end()));
    stem += mix.extension();
    // In the mix's folder, written as the mix's path writes it.
    std::filesystem::path path = mix;
    return path.replace_filename(stem);
}

} // namespace ghostnote::audio
