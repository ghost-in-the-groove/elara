// SPDX-License-Identifier: AGPL-3.0-or-later
// Export as audio from the window (ADR-0210, ADR-0250): the song rendered into
// a file on a worker, its progress read and its stop asked for from the
// interface thread.
#pragma once

#include <atomic>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <memory>
#include <string>

namespace ghostnote::core {
class Song;
}

namespace ghostnote::audio {
class SoundBank;
}

namespace ghostnote::app {

/// How far an audio export got, shared between the worker rendering it and
/// the interface thread showing it: the worker writes the frames, the
/// interface asks it to stop.
struct AudioExportProgress {
    std::atomic<std::int64_t> rendered{0}; ///< frames rendered so far
    std::atomic<std::int64_t> total{0};    ///< frames to render, 0 until known
    std::atomic<bool> stop{false};         ///< heard after the block being rendered

    /// rendered / total, from 0 to 1.
    [[nodiscard]] double fraction() const noexcept;
};

/// Renders `song` as written, at its own tempo and without the metronome,
/// with each track as its mix has it, through `bank` (the built-in
/// synthesizer when null) into `path`, at 48 kHz in stereo, a second at a
/// time (renderInto()), in the format its extension names (ADR-0251): WAV
/// or FLAC of 16 bits, dithered, MP3 or Ogg Vorbis; WAV for any other. Written under a temporary
/// name beside `path`, then renamed over it, so that a stopped or failed
/// export leaves no file behind. True when written, false when stopped, an
/// error when it could not be.
[[nodiscard]] std::expected<bool, std::string>
writeSongAudio(const core::Song& song, std::shared_ptr<const audio::SoundBank> bank,
               const std::filesystem::path& path, AudioExportProgress& progress);

} // namespace ghostnote::app
