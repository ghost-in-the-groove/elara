// SPDX-License-Identifier: AGPL-3.0-or-later
// Audio files through libsndfile (ADR-0251).
#include <ghostnote/audio/audio_files.hpp>

#if defined(_WIN32)
#define ENABLE_SNDFILE_WINDOWS_PROTOTYPES 1
#endif
#include <sndfile.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace ghostnote::audio {

namespace {

constexpr double kFlacCompression = 5.0 / 8.0; // FLAC's level 5 of 0 to 8
constexpr std::array<std::uint32_t, 9> kMp3Rates{8000,  11025, 12000, 16000, 22050,
                                                 24000, 32000, 44100, 48000};

SNDFILE* openFile(const std::filesystem::path& path, int mode, SF_INFO& info) {
#if defined(_WIN32)
    return sf_wchar_open(path.c_str(), mode, &info);
#else
    return sf_open(path.c_str(), mode, &info);
#endif
}

std::string lastError(SNDFILE* file) {
    return sf_strerror(file);
}

// A file being encoded by libsndfile: FLAC from integers rounded as WAV's
// are, MP3 and Vorbis from floats.
class SndFileSink final : public AudioSink {
public:
    SndFileSink(SNDFILE* file, std::filesystem::path path, std::uint64_t samples,
                std::optional<PcmQuantizer> quantizer)
        : file_(file), path_(std::move(path)), samplesLeft_(samples),
          quantizer_(std::move(quantizer)) {}
    ~SndFileSink() override { close(); }
    SndFileSink(const SndFileSink&) = delete;
    SndFileSink& operator=(const SndFileSink&) = delete;
    SndFileSink(SndFileSink&&) = delete;
    SndFileSink& operator=(SndFileSink&&) = delete;

    std::expected<void, std::string> write(std::span<const float> interleaved) override {
        if (file_ == nullptr) {
            return std::unexpected("the file " + path_.string() + " is closed");
        }
        if (interleaved.size() > samplesLeft_) {
            return std::unexpected("more samples than were announced for " + path_.string());
        }
        const auto count = static_cast<sf_count_t>(interleaved.size());
        sf_count_t written = 0;
        if (quantizer_) {
            ints_.resize(interleaved.size());
            quantizer_->quantize(interleaved, ints_);
            // libsndfile scales a full 32-bit integer down to the file's bits.
            const int shift = quantizer_->bits() == 16 ? 16 : 8;
            for (std::int32_t& sample : ints_) {
                sample = static_cast<std::int32_t>(static_cast<std::uint32_t>(sample) << shift);
            }
            written = sf_write_int(file_, ints_.data(), count);
        } else {
            written = sf_write_float(file_, interleaved.data(), count);
        }
        if (written != count) {
            return std::unexpected("failed to write " + path_.string() + ": " + lastError(file_));
        }
        samplesLeft_ -= interleaved.size();
        return {};
    }

    std::expected<void, std::string> finish() override {
        if (samplesLeft_ != 0) {
            return std::unexpected("fewer samples than were announced for " + path_.string());
        }
        if (!close()) {
            return std::unexpected("failed to finish " + path_.string());
        }
        return {};
    }

private:
    bool close() {
        if (file_ == nullptr) {
            return true;
        }
        const int error = sf_close(file_);
        file_ = nullptr;
        return error == 0;
    }

    SNDFILE* file_ = nullptr;
    std::filesystem::path path_;
    std::uint64_t samplesLeft_ = 0;
    std::optional<PcmQuantizer> quantizer_;
    std::vector<std::int32_t> ints_;
};

} // namespace

std::optional<AudioFileFormat> audioFileFormat(const std::filesystem::path& path) {
    std::string extension = path.extension().string();
    std::ranges::transform(extension, extension.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (extension == ".wav") {
        return AudioFileFormat::Wav;
    }
    if (extension == ".flac") {
        return AudioFileFormat::Flac;
    }
    if (extension == ".mp3") {
        return AudioFileFormat::Mp3;
    }
    if (extension == ".ogg") {
        return AudioFileFormat::OggVorbis;
    }
    return std::nullopt;
}

std::string_view extensionOf(AudioFileFormat format) noexcept {
    switch (format) {
    case AudioFileFormat::Wav:
        return ".wav";
    case AudioFileFormat::Flac:
        return ".flac";
    case AudioFileFormat::Mp3:
        return ".mp3";
    case AudioFileFormat::OggVorbis:
        return ".ogg";
    }
    return ".wav";
}

std::expected<std::unique_ptr<AudioSink>, std::string>
createAudioFile(const std::filesystem::path& path, const AudioFileSettings& settings,
                std::uint64_t frames) {
    if (settings.format == AudioFileFormat::Wav) {
        auto wav = WavFileWriter::create(path,
                                         {.sampleRate = settings.sampleRate,
                                          .channels = settings.channels,
                                          .encoding = settings.encoding},
                                         frames, settings.dither);
        if (!wav) {
            return std::unexpected(wav.error());
        }
        return std::make_unique<WavFileWriter>(std::move(*wav));
    }
    SF_INFO info{};
    info.samplerate = static_cast<int>(settings.sampleRate);
    info.channels = settings.channels;
    std::optional<PcmQuantizer> quantizer;
    double compression = 0.0;
    switch (settings.format) {
    case AudioFileFormat::Flac:
        if (settings.encoding == WavEncoding::Float32) {
            return std::unexpected(std::string("FLAC holds 16 or 24 bits, not floats"));
        }
        info.format = SF_FORMAT_FLAC | (settings.encoding == WavEncoding::Pcm24 ? SF_FORMAT_PCM_24
                                                                                : SF_FORMAT_PCM_16);
        quantizer.emplace(settings.encoding, settings.dither);
        compression = kFlacCompression;
        break;
    case AudioFileFormat::Mp3:
        // MPEG 1, 2 and 2.5 Layer III, and no more than two channels.
        if (!std::ranges::contains(kMp3Rates, settings.sampleRate) || settings.channels > 2) {
            return std::unexpected("MP3 cannot hold " + std::to_string(settings.sampleRate) +
                                   " Hz in " + std::to_string(settings.channels) +
                                   " channels: it takes 8000 to 48000 Hz, one or two channels");
        }
        info.format = SF_FORMAT_MPEG | SF_FORMAT_MPEG_LAYER_III;
        compression = 1.0 - settings.quality.value_or(kMp3Quality);
        break;
    case AudioFileFormat::OggVorbis:
        info.format = SF_FORMAT_OGG | SF_FORMAT_VORBIS;
        compression = 1.0 - settings.quality.value_or(kVorbisQuality);
        break;
    case AudioFileFormat::Wav:
        break;
    }
    if (sf_format_check(&info) == 0) {
        return std::unexpected("cannot write " + path.string() + " at " +
                               std::to_string(settings.sampleRate) + " Hz in " +
                               std::to_string(settings.channels) + " channels in this format");
    }
    SNDFILE* file = openFile(path, SFM_WRITE, info);
    if (file == nullptr) {
        std::string error = "cannot open " + path.string() + " for writing: " + lastError(nullptr);
        std::error_code ignored;
        std::filesystem::remove(path, ignored); // what libsndfile may have made of it
        return std::unexpected(std::move(error));
    }
    compression = std::clamp(compression, 0.0, 1.0);
    if (settings.format == AudioFileFormat::Mp3) {
        int mode = SF_BITRATE_MODE_VARIABLE;
        sf_command(file, SFC_SET_BITRATE_MODE, &mode, sizeof(mode));
    }
    sf_command(file, SFC_SET_COMPRESSION_LEVEL, &compression, sizeof(compression));
    if (!quantizer) {
        sf_command(file, SFC_SET_CLIPPING, nullptr, SF_TRUE);
    }
    return std::make_unique<SndFileSink>(file, path, frames * settings.channels,
                                         std::move(quantizer));
}

std::expected<WavAudio, std::string> readRecording(const std::filesystem::path& path) {
    SF_INFO info{};
    SNDFILE* file = openFile(path, SFM_READ, info);
    if (file == nullptr) {
        return std::unexpected("cannot read " + path.string() + ": " + lastError(nullptr));
    }
    WavAudio decoded;
    decoded.format = {.sampleRate = static_cast<std::uint32_t>(info.samplerate),
                      .channels = static_cast<std::uint16_t>(info.channels),
                      .encoding = WavEncoding::Float32};
    std::vector<float> block(static_cast<std::size_t>(info.channels) * 4096);
    while (true) {
        const sf_count_t read =
            sf_read_float(file, block.data(), static_cast<sf_count_t>(block.size()));
        if (read <= 0) {
            break;
        }
        decoded.samples.insert(decoded.samples.end(), block.begin(), block.begin() + read);
    }
    const int error = sf_error(file);
    sf_close(file);
    if (error != SF_ERR_NO_ERROR) {
        return std::unexpected("cannot read " + path.string() + ": " + sf_error_number(error));
    }
    return decoded;
}

} // namespace ghostnote::audio
