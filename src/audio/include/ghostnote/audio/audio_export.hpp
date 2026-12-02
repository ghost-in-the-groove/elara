// SPDX-License-Identifier: AGPL-3.0-or-later
// Export as audio (ADR-0210): an offline render written to a file as it is
// made.
#pragma once

#include <ghostnote/audio/audio_sink.hpp>
#include <ghostnote/audio/offline_renderer.hpp>
#include <ghostnote/audio/wav_writer.hpp>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

namespace ghostnote::audio {

/// What renderInto() rendered.
struct RenderedAudio {
    std::int64_t frames = 0; ///< frames rendered (and written)
    float peak = 0.0f;       ///< the largest magnitude of any sample
    double rms = 0.0;        ///< the root mean square of every sample, both channels
};

/// Frames rendered at a time by default: one second at 48 kHz, enough for the
/// tracks to render in parallel inside each block.
inline constexpr std::size_t kExportBlockFrames = 48000;

/// Renders every frame `renderer` has left into `writer` (when not null): a
/// WavFileWriter or a file another backend encodes (ADR-0251),
/// `blockFrames` at a time. Each block is written on a thread of its own
/// while the next renders, so that an encoder costs little more time than
/// the render; two blocks are held, and memory does not grow with the song.
/// `writer` is used by one thread at a time, and by none once this returns.
/// `keepGoing(position)`, when given, is asked after each block with the
/// renderer's position(); false stops, the file then left short of what its
/// header announces. An error when the file cannot be written.
[[nodiscard]] std::expected<RenderedAudio, std::string>
renderInto(OfflineRenderer& renderer, AudioSink* writer,
           std::size_t blockFrames = kExportBlockFrames,
           const std::function<bool(std::int64_t)>& keepGoing = {});

/// Where the stem of a track goes when the mix would go to `mix`: beside it,
/// its name followed by the track's number (from 1) and name, with the
/// characters a file name cannot hold replaced by `_`. "song.wav", 2,
/// "Lead: left" gives "song-2-Lead_ left.wav".
[[nodiscard]] std::filesystem::path stemPath(const std::filesystem::path& mix, std::size_t number,
                                             std::string_view name);

} // namespace ghostnote::audio
