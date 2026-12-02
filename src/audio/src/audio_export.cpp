// SPDX-License-Identifier: AGPL-3.0-or-later
// Export as audio (ADR-0210).
#include <ghostnote/audio/audio_export.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <semaphore>
#include <span>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace ghostnote::audio {

namespace {

// Writes the blocks handed to it on a thread of its own, one at a time, while
// the next block renders: an encoder (FLAC, MP3, Vorbis) costs about as much
// as the render of every track does on every core (ADR-0251). The block
// handed over is read by that thread until the next write() returns.
class BlockWriter {
public:
    explicit BlockWriter(AudioSink& sink) : sink_(sink), thread_([this] { run(); }) {}
    BlockWriter(const BlockWriter&) = delete;
    BlockWriter& operator=(const BlockWriter&) = delete;
    BlockWriter(BlockWriter&&) = delete;
    BlockWriter& operator=(BlockWriter&&) = delete;
    ~BlockWriter() { (void)close(); }

    // Waits until the block before is written, then hands `samples` over: the
    // error of a block before, if one could not be written.
    [[nodiscard]] std::expected<void, std::string> write(std::span<const float> samples) {
        written_.acquire();
        if (!result_) {
            written_.release();
            return result_;
        }
        samples_ = samples;
        handed_.release();
        return {};
    }

    // Waits until the last block is written and lets the thread go.
    [[nodiscard]] std::expected<void, std::string> close() {
        if (thread_.joinable()) {
            written_.acquire();
            stopping_ = true;
            handed_.release();
            thread_.join();
        }
        return result_;
    }

private:
    void run() {
        for (;;) {
            handed_.acquire();
            if (stopping_) {
                return;
            }
            result_ = sink_.write(samples_);
            written_.release();
        }
    }

    AudioSink& sink_;
    std::binary_semaphore handed_{0};  // a block to write, or the stop
    std::binary_semaphore written_{1}; // the block before is written
    std::span<const float> samples_;
    std::expected<void, std::string> result_;
    bool stopping_ = false;
    std::thread thread_; // last: started once the rest is made
};

} // namespace

std::expected<RenderedAudio, std::string>
renderInto(OfflineRenderer& renderer, AudioSink* writer, std::size_t blockFrames,
           const std::function<bool(std::int64_t)>& keepGoing) {
    const std::size_t samples = 2 * std::max<std::size_t>(blockFrames, 1);
    // Two blocks when written: one rendered while the other is written.
    std::vector<float> block(samples);
    std::vector<float> other(writer != nullptr ? samples : 0);
    std::optional<BlockWriter> background;
    if (writer != nullptr) {
        background.emplace(*writer);
    }
    RenderedAudio rendered;
    double sumOfSquares = 0.0;
    while (const std::size_t frames = renderer.render(block)) {
        const std::span<const float> made(block.data(), 2 * frames);
        for (const float sample : made) {
            rendered.peak = std::max(rendered.peak, std::abs(sample));
            sumOfSquares += static_cast<double>(sample) * static_cast<double>(sample);
        }
        rendered.frames += static_cast<std::int64_t>(frames);
        if (background) {
            if (auto handed = background->write(made); !handed) {
                return std::unexpected(handed.error());
            }
            // The block before is written: the next renders into it.
            std::swap(block, other);
        }
        if (keepGoing && !keepGoing(renderer.position())) {
            break;
        }
    }
    if (background) {
        if (auto closed = background->close(); !closed) {
            return std::unexpected(closed.error());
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
