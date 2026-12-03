// SPDX-License-Identifier: AGPL-3.0-or-later
// The tracks that playback and the offline render play (ADR-0018, ADR-0019,
// ADR-0287): made once from a song and its sequence, each with its events in
// frames, its sound, its program in force and its level along its mix
// changes, and played block by block the same way by both.
#pragma once

#include <ghostnote/audio/sample_rate.hpp>
#include <ghostnote/audio/sequence.hpp>
#include <ghostnote/audio/sound_bank.hpp>
#include <ghostnote/core/song.hpp>

#include "playback.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace ghostnote::audio::detail {

/// The program in force along a track whose program changes (ADR-0208).
class ProgramChanges {
public:
    ProgramChanges() = default;
    /// A track that starts on `first`, its instrument's program, and changes
    /// at `points` (Sequence::mixPoints(track, MixParameter::Program)), each
    /// at frame round(t x rate), as its events are.
    ProgramChanges(int first, std::span<const MixPoint> points, double rate);

    /// Whether the program never changes.
    [[nodiscard]] bool empty() const noexcept { return frames_.empty(); }

    /// The program in force just before `frame`: a change at `frame` is
    /// dispatched with the events there, after the releases and before the
    /// attacks (eventsByTrack()).
    [[nodiscard]] int before(std::int64_t frame) const noexcept;

private:
    std::vector<std::int64_t> frames_;
    std::vector<int> programs_;
    int first_ = 0;
};

/// One track as playback and the offline render play it.
struct EngineTrack {
    /// Its place in the song, which its mix and its stem have, also after
    /// tracks with nothing to play; the song's track count for the metronome.
    std::size_t index = 0;
    bool metronome = false;
    std::shared_ptr<TrackSound> sound;
    std::vector<FrameEvent> events{};
    std::size_t next = 0; ///< the next event to dispatch
    /// The first event not played: at or after the end of a range, which
    /// lets every note go there (play()).
    std::size_t stop = std::numeric_limits<std::size_t>::max();
    ProgramChanges programs{};
    MixCurve curve{};            ///< how its volume and pan change (ADR-0191)
    std::vector<float> buffer{}; ///< its frames of the block
    std::vector<float> right{};  ///< a stereo sound's right channel (ADR-0207), empty for mono

    /// Points it at its first event at or after `frame`, its sound on the
    /// program in force there, as a seek does. Returns that program, or
    /// nothing when its program never changes.
    std::optional<int> seat(std::int64_t frame) noexcept;

    /// Its level at the song's `frame`, at `rate`, with its fader at `mix`
    /// and heard or not (`audible`), moved by its mix changes (ADR-0191),
    /// times `headroom`. The metronome's is fixed (kMetronomeLevel).
    [[nodiscard]] TrackLevel levelAt(std::int64_t frame, double rate, const core::TrackMix& mix,
                                     bool audible, float headroom) const noexcept;

    /// Makes its buffers hold at least `frames`. It may allocate: for the
    /// offline render, whose blocks are as long as it is asked.
    void fit(std::size_t frames);

    /// Silences the first `frames` of its buffers.
    void clear(std::size_t frames) noexcept;

    /// Plays the song's frames from `from` into its buffers from `at`, for
    /// `count` frames, dispatching its events there and calling
    /// `dispatched(event)` for each. When `releaseAt` falls in them, every
    /// note is let go there, as a pause there does.
    template <typename Dispatched>
    void play(std::int64_t from, std::size_t at, std::size_t count, Dispatched&& dispatched,
              std::int64_t releaseAt = -1) {
        const std::span<const FrameEvent> playable =
            std::span<const FrameEvent>(events).first(std::min(stop, events.size()));
        const std::int64_t end = from + static_cast<std::int64_t>(count);
        if (releaseAt < from || releaseAt >= end) {
            playTrack(*sound, playable, next, from, slice(buffer, at, count),
                      slice(right, at, count), dispatched);
            return;
        }
        const auto before = static_cast<std::size_t>(releaseAt - from);
        if (before > 0) {
            playTrack(*sound, playable, next, from, slice(buffer, at, before),
                      slice(right, at, before), dispatched);
        }
        sound->releaseAll();
        playTrack(*sound, playable, next, releaseAt, slice(buffer, at + before, count - before),
                  slice(right, at + before, count - before), dispatched);
    }

    /// Goes past its events before the song's frame `end` without playing
    /// them, calling `followed(event)` for each: a track kept quiet follows
    /// what it would play (ADR-0222).
    template <typename Followed>
    void skip(std::int64_t end, Followed&& followed) {
        const std::span<const FrameEvent> playable =
            std::span<const FrameEvent>(events).first(std::min(stop, events.size()));
        for (; next < playable.size() && playable[next].frame < end; ++next) {
            followed(playable[next]);
        }
    }

    /// Runs its sound for `count` frames from `at` with no event: what still
    /// rings.
    void run(std::size_t at, std::size_t count) noexcept;

    /// Its frames of the block: `count` from `at`, and those of the right
    /// channel, none for a mono sound.
    [[nodiscard]] std::span<const float> frames(std::size_t at, std::size_t count) const noexcept {
        return std::span<const float>(buffer).subspan(at, count);
    }
    [[nodiscard]] std::span<const float> rightFrames(std::size_t at,
                                                     std::size_t count) const noexcept {
        return right.empty() ? std::span<const float>()
                             : std::span<const float>(right).subspan(at, count);
    }

private:
    static std::span<float> slice(std::vector<float>& frames, std::size_t at,
                                  std::size_t count) noexcept {
        return frames.empty() ? std::span<float>() : std::span<float>(frames).subspan(at, count);
    }
};

/// How the tracks of a song are made.
struct EngineOptions {
    double sampleRate = kDefaultSampleRate;
    /// The frames of a block their buffers hold; none, to fit each block as
    /// it comes (EngineTrack::fit()).
    std::size_t blockFrames = 0;
    /// Only this track (a stem, ADR-0253): the others get no events and no
    /// sound. The metronome's is Sequence::metronomeTrack().
    std::optional<std::size_t> only{};
};

/// The sound of the song's track `t` of `instrument`, which plays `programs`
/// (programsOf(), the instrument's first). The player keeps the sounds that
/// stay the same; the offline render makes each anew.
using SoundOf = std::function<std::shared_ptr<TrackSound>(
    std::size_t t, const core::Instrument& instrument, const std::vector<int>& programs)>;

/// The tracks of a song as a sequence plays them.
struct EngineTracks {
    /// The song's tracks with something to play, in order, then the
    /// metronome's when it clicks.
    std::vector<EngineTrack> tracks{};
    /// Room for every track to play at once (headroom()), whichever play.
    float headroom = 1.0f;
    /// The frame where the song ends.
    std::int64_t endFrame = 0;
};

/// Makes the tracks of `song` as `sequence` plays them, at the start of the
/// song: their events in frames, each on its program, its curve of volume and
/// pan, and buffers for `options.blockFrames`. A track with nothing to play
/// gets no sound: it is left out, silent in the mix. `soundOf` gives each
/// other its sound; the metronome clicks on the built-in drums. Not
/// real-time safe.
[[nodiscard]] EngineTracks makeTracks(const core::Song& song, const Sequence& sequence,
                                      const EngineOptions& options, const SoundOf& soundOf);

/// The master's chain over a block of the mix (ADR-0252), in place: today the
/// soft limiter (limit()), sample by sample.
void master(std::span<float> left, std::span<float> right) noexcept;

} // namespace ghostnote::audio::detail
