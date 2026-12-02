// SPDX-License-Identifier: AGPL-3.0-or-later
// Offline rendering (ADR-0018), through a sound bank (ADR-0043).
#include <ghostnote/audio/offline_renderer.hpp>
#include <ghostnote/core/instrument.hpp>
#include <ghostnote/core/parallel.hpp>
#include <ghostnote/core/song.hpp>

#include "playback.hpp"
#include "program_set.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <span>

namespace ghostnote::audio {

namespace {

constexpr std::size_t kParallelFrames = 8192; // frames x tracks worth starting threads for
// Frames over which a changing level moves in a straight line (ADR-0191),
// counted from the start of the song.
constexpr std::int64_t kMixFrames = 256;

// Adds `track` (and `trackRight`, as detail::mixInto()) to `left` and
// `right` at a level moving from `from` to `to` over the block of kMixFrames
// that starts `into` frames before `track`: each frame's level depends on its
// place in the block alone.
void rampInto(std::span<const float> track, std::span<const float> trackRight,
              detail::TrackLevel from, detail::TrackLevel to, std::int64_t into,
              std::span<float> left, std::span<float> right) noexcept {
    const bool stereo = !trackRight.empty();
    const std::span<const float> onRight = stereo ? trackRight : track;
    from = detail::framesLevel(from, stereo);
    to = detail::framesLevel(to, stereo);
    for (std::size_t i = 0; i < track.size(); ++i) {
        const float t = static_cast<float>(into + static_cast<std::int64_t>(i) + 1) /
                        static_cast<float>(kMixFrames);
        left[i] += track[i] * (from.left + ((to.left - from.left) * t));
        right[i] += onRight[i] * (from.right + ((to.right - from.right) * t));
    }
}

// The frames a render of `sequence` covers with `options`: from the range's
// start, the range's end (-1 without one), and the end of its tail.
struct RenderSpan {
    std::int64_t start = 0;
    std::int64_t stopAt = -1;
    std::int64_t frames = 0;
};

RenderSpan renderSpan(const Sequence& sequence, const RenderOptions& options) noexcept {
    const double rate = options.sampleRate;
    const double tail = std::max(0.0, options.tail);
    if (!options.range) {
        return {.frames = std::llround((sequence.duration() + tail) * rate)};
    }
    const double from = std::clamp(options.range->first, 0.0, sequence.duration());
    const double to = std::clamp(options.range->second, from, sequence.duration());
    return {.start = std::llround(from * rate),
            .stopAt = std::llround(to * rate),
            .frames = std::llround((to + tail) * rate)};
}

} // namespace

std::int64_t renderedLength(const Sequence& sequence, const RenderOptions& options) noexcept {
    const RenderSpan span = renderSpan(sequence, options);
    return span.frames - span.start;
}

struct OfflineRenderer::TrackPlayer {
    std::unique_ptr<TrackSound> sound{}; // none outside a stem's track
    std::vector<detail::FrameEvent> events{};
    std::size_t next = 0;
    std::size_t stop = 0;        // the first event not played: at or after the range's end
    std::int64_t releaseAt = -1; // where every note is let go: the range's end, if any
    bool included = true;        // rendered and mixed: false outside a stem's track
    std::vector<float> buffer{};
    std::vector<float> right{}; // a stereo sound's right channel (ADR-0207), empty for mono
    std::vector<LoggedEvent> dispatched{};
    std::size_t played = 0; // events dispatched
    // How the track's volume and pan change (ADR-0191), from its mix.
    detail::MixCurve curve{};
    core::TrackMix mix{};
    bool audible = true;
    float headroom = 1.0f;

    [[nodiscard]] detail::TrackLevel levelAt(std::int64_t frame, double rate) const noexcept {
        return curve.levelAt(static_cast<double>(frame) / rate, mix, audible, headroom);
    }

    // Starts at `frame` as a player seeking there does: on the program in
    // force, with the events from there on (ADR-0210).
    void seat(std::int64_t frame) {
        next = detail::firstAt(events, frame);
        const auto before = std::span(events).first(next);
        const auto program =
            std::ranges::find_last(before, EventKind::Program, &detail::FrameEvent::kind);
        if (!program.empty() && sound) {
            sound->changeProgram(program.front().key);
        }
    }

    // Counts `event` as dispatched, and logs it when asked.
    void record(const detail::FrameEvent& event, std::size_t track, bool log) {
        ++played;
        if (log) {
            dispatched.push_back({.frame = event.frame,
                                  .kind = event.kind,
                                  .touch = event.touch,
                                  .cents = event.cents,
                                  .glide = event.glide,
                                  .track = track,
                                  .key = event.key,
                                  .velocity = event.velocity});
        }
    }

    void render(std::int64_t from, std::size_t count, std::size_t track, bool log) {
        const auto playable = std::span<const detail::FrameEvent>(events).first(stop);
        const std::int64_t end = from + static_cast<std::int64_t>(count);
        if (!audible) {
            // Kept quiet by mute or solo for the whole render, so mixed at
            // silence: its sound need not run (ADR-0222). Its events are
            // still counted and logged, as dispatched.
            for (; next < playable.size() && playable[next].frame < end; ++next) {
                record(playable[next], track, log);
            }
            return;
        }
        buffer.assign(count, 0.0f);
        if (sound->stereo()) {
            right.assign(count, 0.0f);
        }
        const auto play = [&](std::int64_t at, std::size_t offset, std::size_t frames) {
            const std::span<float> rightPart =
                right.empty() ? std::span<float>() : std::span(right).subspan(offset, frames);
            detail::playTrack(*sound, playable, next, at, std::span(buffer).subspan(offset, frames),
                              rightPart,
                              [&](const detail::FrameEvent& event) { record(event, track, log); });
        };
        if (releaseAt < from || releaseAt >= end) {
            play(from, 0, count);
            return;
        }
        // Paused at the range's end: what still sounds rings out from there.
        const auto before = static_cast<std::size_t>(releaseAt - from);
        if (before > 0) {
            play(from, 0, before);
        }
        sound->releaseAll();
        play(releaseAt, before, count - before);
    }
};

OfflineRenderer::OfflineRenderer(const core::Song& song, const Sequence& sequence,
                                 RenderOptions options)
    : options_(options) {
    const double rate = options_.sampleRate;
    const RenderSpan span = renderSpan(sequence, options_);
    const std::int64_t stopAt = span.stopAt; // the range's end
    start_ = span.start;
    frames_ = span.frames;
    position_ = start_;
    const std::size_t tracks = song.trackCount();
    // A stem's track alone (ADR-0253); the metronome's last.
    auto events = detail::eventsByTrack(sequence, tracks + 1, rate, options_.track);
    const float headroom = detail::headroom(sequence, tracks);
    levels_.reserve(2 * (tracks + 1));
    for (std::size_t t = 0; t < tracks; ++t) {
        const detail::TrackLevel level = detail::levelOf(song, t, headroom);
        levels_.push_back(level.left);
        levels_.push_back(level.right);
    }
    const std::shared_ptr<const SoundBank> bank = options_.bank ? options_.bank : builtinBank();
    timbres_.reserve(tracks);
    sounds_.reserve(tracks);
    players_.reserve(tracks + 1);
    // A stem renders its track alone: the others are never rendered, so
    // their sounds are not made (a SoundFont's synthesizer each) nor their
    // events, which matters with stems rendered side by side.
    const auto rendered = [this](std::size_t t) {
        return !options_.track || *options_.track == t;
    };
    for (std::size_t t = 0; t < tracks; ++t) {
        const core::Instrument& instrument = song.track(t).instrument();
        timbres_.push_back(timbreFor(instrument));
        sounds_.push_back(bank->soundName(instrument));
        if (!rendered(t)) {
            players_.emplace_back(); // in its place, neither rendered nor mixed
            continue;
        }
        const std::vector<int> programs =
            detail::programsOf(instrument, sequence.mixPoints(t, core::MixParameter::Program));
        players_.push_back(TrackPlayer{.sound = detail::soundFor(*bank, instrument, programs, rate),
                                       .events = std::move(events[t]),
                                       .curve = detail::MixCurve::of(sequence, t),
                                       .mix = song.track(t).mix(),
                                       .audible = song.audible(t),
                                       .headroom = headroom});
    }
    // The metronome plays after the tracks, so its index is its track's.
    if (!events[tracks].empty()) {
        levels_.push_back(detail::kMetronomeLevel.left);
        levels_.push_back(detail::kMetronomeLevel.right);
        players_.push_back(TrackPlayer{
            .sound = builtinBank()->sound({.kind = core::InstrumentKind::Percussion}, rate),
            .events = std::move(events[tracks])});
    }
    for (std::size_t t = 0; t < players_.size(); ++t) {
        TrackPlayer& player = players_[t];
        player.included = rendered(t);
        player.stop = stopAt < 0 ? player.events.size() : detail::firstAt(player.events, stopAt);
        player.releaseAt = stopAt;
        if (start_ > 0) {
            player.seat(start_);
        }
    }
}

OfflineRenderer::~OfflineRenderer() = default;
OfflineRenderer::OfflineRenderer(OfflineRenderer&&) noexcept = default;
OfflineRenderer& OfflineRenderer::operator=(OfflineRenderer&&) noexcept = default;

std::size_t OfflineRenderer::render(std::span<float> out) {
    const double rate = options_.sampleRate;
    const auto count = static_cast<std::size_t>(
        std::min(static_cast<std::int64_t>(out.size() / 2), frames_ - position_));
    if (count == 0) {
        return 0;
    }
    // The work is the tracks whose sound runs; the others only walk events.
    const auto sounding = static_cast<std::size_t>(std::ranges::count_if(
        players_, [](const TrackPlayer& player) { return player.included && player.audible; }));
    const unsigned threads =
        core::threadsFor(options_.threads, count * sounding, kParallelFrames, sounding);
    core::forEachIndex(0, players_.size(), threads, [&](std::size_t t) {
        if (players_[t].included) {
            players_[t].render(position_, count, t, options_.logEvents);
        }
    });

    // Mix in track order, so the sums do not depend on the threads.
    mix_.assign(2 * count, 0.0f);
    const std::span<float> left(mix_.data(), count);
    const std::span<float> right(mix_.data() + count, count);
    for (std::size_t t = 0; t < players_.size(); ++t) {
        const TrackPlayer& player = players_[t];
        if (!player.included || !player.audible) {
            continue; // a quiet track mixes at silence, adding nothing
        }
        if (player.curve.empty()) {
            const detail::TrackLevel level{.left = levels_[2 * t], .right = levels_[(2 * t) + 1]};
            detail::mixInto(player.buffer, player.right, level, level, left, right);
            continue;
        }
        // Along its mix changes, in straight lines between the levels at the
        // edges of blocks counted from the start: the same however the
        // frames are split into calls.
        for (std::size_t done = 0; done < count;) {
            const std::int64_t frame = position_ + static_cast<std::int64_t>(done);
            const std::int64_t start = frame - (frame % kMixFrames);
            const auto piece = static_cast<std::size_t>(std::min<std::int64_t>(
                static_cast<std::int64_t>(count - done), start + kMixFrames - frame));
            const detail::TrackLevel from = player.levelAt(start, rate);
            const detail::TrackLevel to = player.levelAt(start + kMixFrames, rate);
            const std::span<const float> part = std::span(player.buffer).subspan(done, piece);
            const std::span<const float> partRight =
                player.right.empty() ? std::span<const float>()
                                     : std::span(player.right).subspan(done, piece);
            if (from == to) {
                detail::mixInto(part, partRight, from, to, left.subspan(done, piece),
                                right.subspan(done, piece));
            } else {
                rampInto(part, partRight, from, to, frame - start, left.subspan(done, piece),
                         right.subspan(done, piece));
            }
            done += piece;
        }
    }
    if (options_.master) {
        for (std::size_t i = 0; i < count; ++i) {
            out[2 * i] = detail::limit(left[i]);
            out[(2 * i) + 1] = detail::limit(right[i]);
        }
    } else {
        for (std::size_t i = 0; i < count; ++i) {
            out[2 * i] = left[i];
            out[(2 * i) + 1] = right[i];
        }
    }

    if (options_.logEvents) {
        const std::size_t first = log_.size();
        for (TrackPlayer& player : players_) {
            log_.insert(log_.end(), player.dispatched.begin(), player.dispatched.end());
            player.dispatched.clear();
        }
        std::stable_sort(
            log_.begin() + static_cast<std::ptrdiff_t>(first), log_.end(),
            [](const LoggedEvent& a, const LoggedEvent& b) { return a.frame < b.frame; });
    }
    position_ += static_cast<std::int64_t>(count);
    return count;
}

std::size_t OfflineRenderer::eventCount() const noexcept {
    std::size_t count = 0;
    for (const TrackPlayer& player : players_) {
        count += player.played;
    }
    return count;
}

std::vector<float> OfflineRenderer::renderRest() {
    std::vector<float> out(2 * static_cast<std::size_t>(frames_ - position_));
    static_cast<void>(render(out));
    return out;
}

} // namespace ghostnote::audio
