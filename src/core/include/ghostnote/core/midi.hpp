// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cstddef>

namespace ghostnote::core {

/// The largest value of a MIDI data byte: a note number, a velocity, a program,
/// a controller and a controller's value all run from 0 to kMidiMax.
inline constexpr int kMidiMax = 127;

/// How many values a MIDI data byte has: the size of a table indexed by one.
inline constexpr std::size_t kMidiValues = 128;

/// Semitones in an octave, and pitch classes in the circle of fifths: MIDI
/// numbers twelve-tone equal temperament.
inline constexpr int kSemitonesPerOctave = 12;

/// Whether `value` is a MIDI data byte, 0 to kMidiMax.
[[nodiscard]] constexpr bool isMidi(int value) noexcept {
    return value >= 0 && value <= kMidiMax;
}

/// `value` brought into 0 to kMidiMax.
[[nodiscard]] constexpr int clampMidi(int value) noexcept {
    return std::clamp(value, 0, kMidiMax);
}

/// A velocity that sounds, 1 to kMidiMax: a note on at velocity 0 is a note off.
[[nodiscard]] constexpr int clampVelocity(int value) noexcept {
    return std::clamp(value, 1, kMidiMax);
}

static_assert(kMidiValues == static_cast<std::size_t>(kMidiMax) + 1);

} // namespace ghostnote::core
