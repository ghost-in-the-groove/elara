// SPDX-License-Identifier: AGPL-3.0-or-later
#include "track_engine.hpp"

#include <ghostnote/core/instrument.hpp>

#include "program_set.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace ghostnote::audio::detail {

ProgramChanges::ProgramChanges(int first, std::span<const MixPoint> points, double rate)
    : first_(first) {
    frames_.reserve(points.size());
    programs_.reserve(points.size());
    for (const MixPoint& point : points) {
        frames_.push_back(std::llround(point.time * rate));
        programs_.push_back(static_cast<int>(point.value));
    }
}

int ProgramChanges::before(std::int64_t frame) const noexcept {
    const auto after = std::ranges::lower_bound(frames_, frame) - frames_.begin();
    return after == 0 ? first_ : programs_[static_cast<std::size_t>(after - 1)];
}

std::optional<int> EngineTrack::seat(std::int64_t frame) noexcept {
    next = firstAt(events, frame);
    if (programs.empty()) {
        return std::nullopt;
    }
    const int program = programs.before(frame);
    sound->changeProgram(program);
    return program;
}

TrackLevel EngineTrack::levelAt(std::int64_t frame, double rate, const core::TrackMix& mix,
                                bool audible, float headroom) const noexcept {
    if (metronome) {
        return kMetronomeLevel;
    }
    return curve.levelAt(static_cast<double>(frame) / rate, mix, audible, headroom);
}

void EngineTrack::fit(std::size_t frames) {
    if (buffer.size() < frames) {
        buffer.resize(frames);
    }
    if (sound->stereo() && right.size() < frames) {
        right.resize(frames);
    }
}

void EngineTrack::clear(std::size_t frames) noexcept {
    std::fill_n(buffer.begin(), std::min(frames, buffer.size()), 0.0f);
    std::fill_n(right.begin(), std::min(frames, right.size()), 0.0f);
}

void EngineTrack::run(std::size_t at, std::size_t count) noexcept {
    if (right.empty()) {
        sound->render(slice(buffer, at, count));
    } else {
        sound->renderStereo(slice(buffer, at, count), slice(right, at, count));
    }
}

EngineTracks makeTracks(const core::Song& song, const Sequence& sequence,
                        const EngineOptions& options, const SoundOf& soundOf) {
    const double rate = options.sampleRate;
    const std::size_t tracks = song.trackCount();
    // The metronome's events are the last list (Sequence::metronomeTrack()).
    auto events = eventsByTrack(sequence, tracks + 1, rate, options.only);
    EngineTracks made{.headroom = headroom(sequence, tracks),
                      .endFrame = std::llround(sequence.duration() * rate)};
    made.tracks.reserve(tracks + 1);
    const auto add = [&](EngineTrack track) {
        // A stereo sound renders its right channel apart (ADR-0207).
        track.buffer.assign(options.blockFrames, 0.0f);
        track.right.assign(track.sound->stereo() ? options.blockFrames : 0, 0.0f);
        made.tracks.push_back(std::move(track));
    };
    for (std::size_t t = 0; t < tracks; ++t) {
        if (events[t].empty()) {
            // Nothing to play: no sound is made for it (a SoundFont preset or
            // an SFZ instrument nothing plays is not loaded), and it is
            // silent in the mix.
            continue;
        }
        const core::Instrument& instrument = song.track(t).instrument();
        const std::span<const MixPoint> changes =
            sequence.mixPoints(t, core::MixParameter::Program);
        add({.index = t,
             .sound = soundOf(t, instrument, programsOf(instrument, changes)),
             .events = std::move(events[t]),
             .programs = ProgramChanges(instrument.midiProgram, changes, rate),
             .curve = MixCurve::of(sequence, t)});
    }
    if (!events[tracks].empty()) {
        add({.index = tracks,
             .metronome = true,
             .sound = builtinBank()->sound({.kind = core::InstrumentKind::Percussion}, rate),
             .events = std::move(events[tracks])});
    }
    return made;
}

void master(std::span<float> left, std::span<float> right) noexcept {
    for (float& sample : left) {
        sample = limit(sample);
    }
    for (float& sample : right) {
        sample = limit(sample);
    }
}

} // namespace ghostnote::audio::detail
