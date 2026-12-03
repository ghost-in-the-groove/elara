// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <ghostnote/audio/audio_sink.hpp>
#include <ghostnote/audio/sample_rate.hpp>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <vector>

namespace ghostnote::audio {

/// How a WAV file stores each sample (ADR-0210).
enum class WavEncoding : std::uint8_t {
    Pcm16,   ///< 16-bit integers
    Pcm24,   ///< 24-bit integers
    Float32, ///< 32-bit IEEE floats, the samples as they are
};

/// The bits one sample of `encoding` takes.
[[nodiscard]] std::uint16_t bitsPerSample(WavEncoding encoding) noexcept;

struct WavFormat {
    std::uint32_t sampleRate = kDefaultSampleRate;
    std::uint16_t channels = 1;
    WavEncoding encoding = WavEncoding::Pcm16;
};

/// What is added to the samples before they are rounded to fewer bits
/// (ADR-0210). Floats are written as they are, with or without.
enum class Dither : std::uint8_t {
    Off,        ///< rounded as they are: the same samples always make the same file
    Triangular, ///< TPDF noise of up to one step either way, from a fixed seed
};

/// Rounds float samples in [-1, 1] to 16 or 24-bit integers as a WAV file
/// holds them, clipped, with or without dither: the numbers WavFileWriter
/// writes, for another file to encode (FLAC, ADR-0251). Its dither starts
/// from the same seed.
class PcmQuantizer {
public:
    /// `encoding` is Pcm16 or Pcm24; Float32 rounds as Pcm24.
    PcmQuantizer(WavEncoding encoding, Dither dither) noexcept;

    /// The bits each sample is rounded to: 16 or 24.
    [[nodiscard]] int bits() const noexcept { return encoding_ == WavEncoding::Pcm16 ? 16 : 24; }

    /// Rounds `in` into `out`, which is as long, one integer a sample.
    void quantize(std::span<const float> in, std::span<std::int32_t> out) noexcept;

private:
    WavEncoding encoding_;
    Dither dither_;
    std::uint64_t noise_;
};

/// Encodes interleaved float samples in [-1, 1] as a RIFF/WAVE file in
/// `format`, without dither. Out-of-range samples are clipped, except as
/// floats.
[[nodiscard]] std::vector<std::byte> encodeWav(std::span<const float> interleaved,
                                               WavFormat format);

/// Encodes interleaved float samples in [-1, 1] as a 16-bit PCM RIFF/WAVE file.
/// Out-of-range samples are clipped.
[[nodiscard]] std::vector<std::byte> encodeWavPcm16(std::span<const float> interleaved,
                                                    WavFormat format);

/// Writes encodeWavPcm16() to `path`. Returns an error message on failure.
[[nodiscard]] std::expected<void, std::string> writeWavPcm16(const std::filesystem::path& path,
                                                             std::span<const float> interleaved,
                                                             WavFormat format);

/// Writes a WAV file block by block, for audio too long to hold in memory:
/// it holds only the bytes of the block being written. The header announces
/// the frame count given to create().
class WavFileWriter final : public AudioSink {
public:
    /// Creates (or truncates) `path` and writes the header for `frames` frames.
    [[nodiscard]] static std::expected<WavFileWriter, std::string>
    create(const std::filesystem::path& path, WavFormat format, std::uint64_t frames,
           Dither dither = Dither::Off);

    /// Appends interleaved samples; an error once more than the announced
    /// frames would be written.
    [[nodiscard]] std::expected<void, std::string>
    write(std::span<const float> interleaved) override;

    /// Flushes the file; an error when fewer frames than announced were written.
    [[nodiscard]] std::expected<void, std::string> finish() override;

    WavFileWriter(WavFileWriter&&) noexcept = default;
    WavFileWriter& operator=(WavFileWriter&&) noexcept = default;
    ~WavFileWriter() override = default;

    /// The bytes held for encoding: as many as the largest block written
    /// so far takes, however many blocks were written.
    [[nodiscard]] std::size_t heldBytes() const noexcept { return bytes_.capacity(); }

private:
    WavFileWriter(std::ofstream file, std::filesystem::path path, std::uint64_t samples,
                  WavEncoding encoding, Dither dither);

    std::ofstream file_;
    std::filesystem::path path_;
    std::uint64_t samplesLeft_ = 0;
    WavEncoding encoding_ = WavEncoding::Pcm16;
    Dither dither_ = Dither::Off;
    std::uint64_t noise_ = 0; // the dither's random state
    std::vector<std::byte> bytes_;
};

} // namespace ghostnote::audio
