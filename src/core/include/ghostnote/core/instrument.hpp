// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <ghostnote/core/names.hpp>

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace ghostnote::core {

/// What code paths an instrument needs (docs/instruments.md). Everything else
/// about an instrument is data.
enum class InstrumentKind : std::uint8_t {
    Fretted,    // has a tuning; can show tablature
    Percussion, // notes are General MIDI percussion keys placed by a drum map
    Keyboard,   // usually two staves
    Pitched,    // any other melodic instrument or voice
};
template <>
struct EnumNames<InstrumentKind> {
    static constexpr auto kNames =
        std::to_array<std::string_view>({"fretted", "percussion", "keyboard", "pitched"});
};
static_assert(namesEnd(InstrumentKind::Pitched));

enum class Clef : std::uint8_t {
    Treble,
    Treble8vb, // guitar: sounds an octave below the written note
    Bass,
    Bass8vb, // bass guitar
    Alto,
    Tenor,
    Percussion,
};
template <>
struct EnumNames<Clef> {
    static constexpr auto kNames = std::to_array<std::string_view>(
        {"treble", "treble-8vb", "bass", "bass-8vb", "alto", "tenor", "percussion"});
};
static_assert(namesEnd(Clef::Percussion));

struct Instrument {
    std::string name{};
    InstrumentKind kind = InstrumentKind::Pitched;
    int midiProgram = 0;   // General MIDI program, 0-based
    int writtenOffset = 0; // semitones the written note sits above the sound

    friend bool operator==(const Instrument&, const Instrument&) = default;
};

/// A ready-made instrument: what a new track of this kind starts with.
struct InstrumentPreset {
    std::string_view id;   // stable identifier, e.g. "electric-guitar"
    std::string_view name; // default track name
    InstrumentKind kind;
    int midiProgram;
    int writtenOffset;
    int staffCount;                // 1 or 2
    std::array<Clef, 2> clefs;     // one per staff
    std::string_view tuningPreset; // Tuning::preset() id; empty when not fretted
};

[[nodiscard]] std::span<const InstrumentPreset> instrumentPresets() noexcept;

/// nullptr when there is no preset with that id.
[[nodiscard]] const InstrumentPreset* findInstrumentPreset(std::string_view id) noexcept;

/// The General MIDI name of `program`, counting from 0 ("Overdriven Guitar"
/// is 29); empty outside 0 to 127.
[[nodiscard]] std::string_view generalMidiName(int program) noexcept;
/// The General MIDI family of `program`, one for each eight programs
/// ("Guitar" for 24 to 31); empty outside 0 to 127.
[[nodiscard]] std::string_view generalMidiFamily(int program) noexcept;

/// A piece of the drum kit: its General MIDI percussion key and English name.
struct DrumPiece {
    int key;
    std::string_view name;
};

/// The kit pieces drum entry offers (ADR-0035), from the top of the staff down
/// as the default drum map places them (docs/instruments.md): crash, hi-hats,
/// ride, toms, snare, bass drum and hi-hat pedal.
[[nodiscard]] std::span<const DrumPiece> drumPieces() noexcept;

} // namespace ghostnote::core
