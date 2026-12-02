// SPDX-License-Identifier: AGPL-3.0-or-later
// Songs shared by the benchmarks.
#pragma once

#include <ghostnote/core/song.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ghostnote::bench {

// A large score: 20 guitar tracks x 500 measures, eight eighth notes per measure,
// a two-note chord on every beat (80 000 beats, 160 000 notes). Other numbers
// of tracks and measures give a song made the same way.
inline ghostnote::core::Song largeSong(int tracks = 20, std::size_t measures = 500) {
    using namespace ghostnote::core;
    Song song;
    const auto* preset = findInstrumentPreset("electric-guitar");
    for (int t = 0; t < tracks; ++t) {
        song.addTrack(Track::fromPreset(*preset));
    }
    song.appendMeasures(measures);
    for (std::size_t t = 0; t < song.trackCount(); ++t) {
        Staff& staff = song.track(t).staff(0);
        for (std::size_t m = 0; m < song.measureCount(); ++m) {
            auto& beats = staff.measure(m).voices[0].beats;
            beats.reserve(8);
            for (int b = 0; b < 8; ++b) {
                beats.push_back(
                    Beat{.duration = Duration(NoteValue::Eighth),
                         .notes = {staff.frettedNote(6, b % 5), staff.frettedNote(5, b % 5)}});
            }
        }
    }
    return song;
}

// `song` with a system break before every measure, in the song's measure
// layouts and in each track's (ADR-0152): the most layout adjustments hold.
inline ghostnote::core::Song withBreaksEverywhere(ghostnote::core::Song song) {
    using namespace ghostnote::core;
    const auto everywhere = [&] {
        return MeasureLayouts(std::vector<MeasureLayout>(
            song.measureCount(), MeasureLayout{.breakBefore = Break::System}));
    };
    song.setMeasureLayouts(LayoutScope::song(), everywhere());
    for (std::size_t t = 0; t < song.trackCount(); ++t) {
        song.setMeasureLayouts(LayoutScope::ofTrack(t), everywhere());
    }
    return song;
}

// `song` with room before every beat (ADR-0152), from 0.25 to 2 staff spaces:
// a measure of each track changed in every beat, as many as a song holds.
inline ghostnote::core::Song withRoomEverywhere(ghostnote::core::Song song) {
    for (std::size_t t = 0; t < song.trackCount(); ++t) {
        auto& track = song.track(t);
        for (std::size_t s = 0; s < track.staffCount(); ++s) {
            for (std::size_t m = 0; m < song.measureCount(); ++m) {
                for (auto& voice : track.staff(s).measure(m).voices) {
                    for (std::size_t b = 0; b < voice.beats.size(); ++b) {
                        voice.beats[b].room = static_cast<std::int8_t>(1 + (b % 8));
                    }
                }
            }
        }
    }
    return song;
}

} // namespace ghostnote::bench
