// SPDX-License-Identifier: AGPL-3.0-or-later
// Where a render goes as it is made (ADR-0210, ADR-0251): a WAV file of
// ghostnote_audio's own, or a file another backend encodes.
#pragma once

#include <expected>
#include <span>
#include <string>

namespace ghostnote::audio {

/// Takes a render's interleaved samples a block at a time, holding only what
/// it needs for the block, and ends the file when told.
class AudioSink {
public:
    AudioSink() = default;
    virtual ~AudioSink() = default;
    AudioSink(const AudioSink&) = delete;
    AudioSink& operator=(const AudioSink&) = delete;

    /// Appends interleaved samples in [-1, 1]; an error once more than the
    /// frames announced would be written, or when the file cannot be.
    [[nodiscard]] virtual std::expected<void, std::string>
    write(std::span<const float> interleaved) = 0;

    /// Ends the file; an error when fewer frames than announced were written
    /// or it cannot be flushed.
    [[nodiscard]] virtual std::expected<void, std::string> finish() = 0;

protected:
    AudioSink(AudioSink&&) = default;
    AudioSink& operator=(AudioSink&&) = default;
};

} // namespace ghostnote::audio
