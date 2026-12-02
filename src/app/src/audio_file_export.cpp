// SPDX-License-Identifier: AGPL-3.0-or-later
#include "audio_file_export.hpp"

#include <ghostnote/audio/audio_export.hpp>
#include <ghostnote/audio/audio_files.hpp>
#include <ghostnote/audio/offline_renderer.hpp>
#include <ghostnote/audio/sequence.hpp>
#include <ghostnote/audio/sound_bank.hpp>
#include <ghostnote/audio/wav_writer.hpp>
#include <ghostnote/core/song.hpp>

#include <exception>
#include <memory>
#include <system_error>
#include <utility>

namespace ghostnote::app {

namespace {

constexpr std::uint32_t kSampleRate = 48000;

// Removes the file a stopped or failed export left.
void removePartial(const std::filesystem::path& partial) {
    std::error_code ignored;
    std::filesystem::remove(partial, ignored);
}

} // namespace

double AudioExportProgress::fraction() const noexcept {
    const std::int64_t frames = total.load(std::memory_order_relaxed);
    if (frames <= 0) {
        return 0.0;
    }
    return static_cast<double>(rendered.load(std::memory_order_relaxed)) /
           static_cast<double>(frames);
}

std::expected<bool, std::string> writeSongAudio(const core::Song& song,
                                                std::shared_ptr<const audio::SoundBank> bank,
                                                const std::filesystem::path& path,
                                                AudioExportProgress& progress) {
    if (progress.stop.load()) {
        return false;
    }
    std::filesystem::path partial = path;
    partial += ".part";
    try {
        const audio::Sequence sequence(song);
        audio::OfflineRenderer renderer(
            song, sequence,
            {.sampleRate = static_cast<double>(kSampleRate), .bank = std::move(bank)});
        const std::int64_t start = renderer.start();
        progress.total.store(renderer.length(), std::memory_order_relaxed);
        // The format is the name's, WAV when it names none (ADR-0251); the
        // temporary name says nothing of it.
        const audio::AudioFileFormat format =
            audio::audioFileFormat(path).value_or(audio::AudioFileFormat::Wav);
        std::unique_ptr<audio::AudioSink> writer;
        {
            auto created = audio::createAudioFile(partial,
                                                  {.format = format,
                                                   .sampleRate = kSampleRate,
                                                   .channels = 2,
                                                   .encoding = audio::WavEncoding::Pcm16,
                                                   .dither = audio::Dither::Triangular},
                                                  static_cast<std::uint64_t>(renderer.length()));
            if (!created) {
                return std::unexpected(created.error());
            }
            writer = std::move(*created);
        }
        const auto rendered = audio::renderInto(
            renderer, writer.get(), audio::kExportBlockFrames,
            [&progress, start](std::int64_t position) {
                progress.rendered.store(position - start, std::memory_order_relaxed);
                return !progress.stop.load();
            });
        if (!rendered) {
            writer.reset();
            removePartial(partial);
            return std::unexpected(rendered.error());
        }
        if (rendered->frames < renderer.length()) {
            writer.reset();
            removePartial(partial);
            return false;
        }
        auto finished = writer->finish();
        writer.reset(); // closed before it is renamed
        if (!finished) {
            removePartial(partial);
            return std::unexpected(finished.error());
        }
        std::error_code error;
        std::filesystem::rename(partial, path, error);
        if (error) {
            removePartial(partial);
            return std::unexpected(error.message());
        }
    } catch (const std::exception& error) {
        removePartial(partial);
        return std::unexpected(std::string(error.what()));
    }
    return true;
}

} // namespace ghostnote::app
