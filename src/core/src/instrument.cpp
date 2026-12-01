// SPDX-License-Identifier: AGPL-3.0-or-later
#include <ghostnote/core/instrument.hpp>

#include <algorithm>

namespace ghostnote::core {

namespace {

using enum InstrumentKind;

constexpr std::array<Clef, 2> treble8vb{Clef::Treble8vb, Clef::Treble8vb};
constexpr std::array<Clef, 2> treble{Clef::Treble, Clef::Treble};
constexpr std::array<Clef, 2> bass8vb{Clef::Bass8vb, Clef::Bass8vb};
constexpr std::array<Clef, 2> grandStaff{Clef::Treble, Clef::Bass};
constexpr std::array<Clef, 2> percussion{Clef::Percussion, Clef::Percussion};

// General MIDI programs are 0-based. Written offsets follow common practice:
// guitars and basses are written an octave above the sound, B-flat instruments
// a major second above, E-flat alto saxophone a major sixth above.
constexpr std::array kPresets{
    InstrumentPreset{"electric-guitar", "Electric Guitar", Fretted, 27, 12, 1, treble8vb, "guitar"},
    InstrumentPreset{"distortion-guitar", "Distortion Guitar", Fretted, 30, 12, 1, treble8vb,
                     "guitar"},
    InstrumentPreset{"acoustic-guitar", "Acoustic Guitar", Fretted, 25, 12, 1, treble8vb, "guitar"},
    InstrumentPreset{"classical-guitar", "Classical Guitar", Fretted, 24, 12, 1, treble8vb,
                     "guitar"},
    InstrumentPreset{"seven-string-guitar", "7-String Guitar", Fretted, 30, 12, 1, treble8vb,
                     "guitar-7"},
    InstrumentPreset{"electric-bass", "Electric Bass", Fretted, 33, 12, 1, bass8vb, "bass"},
    InstrumentPreset{"five-string-bass", "5-String Bass", Fretted, 33, 12, 1, bass8vb, "bass-5"},
    InstrumentPreset{"fretless-bass", "Fretless Bass", Fretted, 35, 12, 1, bass8vb, "bass"},
    InstrumentPreset{"ukulele", "Ukulele", Fretted, 24, 0, 1, treble, "ukulele"},
    InstrumentPreset{"mandolin", "Mandolin", Fretted, 25, 0, 1, treble, "mandolin"},
    InstrumentPreset{"banjo", "Banjo", Fretted, 105, 12, 1, treble8vb, "banjo"},
    InstrumentPreset{"drum-kit", "Drums", Percussion, 0, 0, 1, percussion, ""},
    InstrumentPreset{"piano", "Piano", Keyboard, 0, 0, 2, grandStaff, ""},
    InstrumentPreset{"voice", "Voice", Pitched, 53, 0, 1, treble, ""},
    InstrumentPreset{"violin", "Violin", Pitched, 40, 0, 1, treble, ""},
    InstrumentPreset{"flute", "Flute", Pitched, 73, 0, 1, treble, ""},
    InstrumentPreset{"trumpet", "Trumpet in B-flat", Pitched, 56, 2, 1, treble, ""},
    InstrumentPreset{"alto-sax", "Alto Saxophone", Pitched, 65, 9, 1, treble, ""},
    InstrumentPreset{"tenor-sax", "Tenor Saxophone", Pitched, 66, 14, 1, treble, ""},
};

} // namespace

std::span<const InstrumentPreset> instrumentPresets() noexcept {
    return kPresets;
}

const InstrumentPreset* findInstrumentPreset(std::string_view id) noexcept {
    const auto found = std::ranges::find(kPresets, id, &InstrumentPreset::id);
    return found == kPresets.end() ? nullptr : &*found;
}

namespace {

// The General MIDI Level 1 sound set, by program from 0.
constexpr std::array<std::string_view, 128> kGeneralMidiNames{
    // Piano
    "Acoustic Grand Piano",
    "Bright Acoustic Piano",
    "Electric Grand Piano",
    "Honky-tonk Piano",
    "Electric Piano 1",
    "Electric Piano 2",
    "Harpsichord",
    "Clavinet",
    // Chromatic Percussion
    "Celesta",
    "Glockenspiel",
    "Music Box",
    "Vibraphone",
    "Marimba",
    "Xylophone",
    "Tubular Bells",
    "Dulcimer",
    // Organ
    "Drawbar Organ",
    "Percussive Organ",
    "Rock Organ",
    "Church Organ",
    "Reed Organ",
    "Accordion",
    "Harmonica",
    "Tango Accordion",
    // Guitar
    "Acoustic Guitar (nylon)",
    "Acoustic Guitar (steel)",
    "Electric Guitar (jazz)",
    "Electric Guitar (clean)",
    "Electric Guitar (muted)",
    "Overdriven Guitar",
    "Distortion Guitar",
    "Guitar Harmonics",
    // Bass
    "Acoustic Bass",
    "Electric Bass (finger)",
    "Electric Bass (pick)",
    "Fretless Bass",
    "Slap Bass 1",
    "Slap Bass 2",
    "Synth Bass 1",
    "Synth Bass 2",
    // Strings
    "Violin",
    "Viola",
    "Cello",
    "Contrabass",
    "Tremolo Strings",
    "Pizzicato Strings",
    "Orchestral Harp",
    "Timpani",
    // Ensemble
    "String Ensemble 1",
    "String Ensemble 2",
    "Synth Strings 1",
    "Synth Strings 2",
    "Choir Aahs",
    "Voice Oohs",
    "Synth Voice",
    "Orchestra Hit",
    // Brass
    "Trumpet",
    "Trombone",
    "Tuba",
    "Muted Trumpet",
    "French Horn",
    "Brass Section",
    "Synth Brass 1",
    "Synth Brass 2",
    // Reed
    "Soprano Sax",
    "Alto Sax",
    "Tenor Sax",
    "Baritone Sax",
    "Oboe",
    "English Horn",
    "Bassoon",
    "Clarinet",
    // Pipe
    "Piccolo",
    "Flute",
    "Recorder",
    "Pan Flute",
    "Blown Bottle",
    "Shakuhachi",
    "Whistle",
    "Ocarina",
    // Synth Lead
    "Lead 1 (square)",
    "Lead 2 (sawtooth)",
    "Lead 3 (calliope)",
    "Lead 4 (chiff)",
    "Lead 5 (charang)",
    "Lead 6 (voice)",
    "Lead 7 (fifths)",
    "Lead 8 (bass + lead)",
    // Synth Pad
    "Pad 1 (new age)",
    "Pad 2 (warm)",
    "Pad 3 (polysynth)",
    "Pad 4 (choir)",
    "Pad 5 (bowed)",
    "Pad 6 (metallic)",
    "Pad 7 (halo)",
    "Pad 8 (sweep)",
    // Synth Effects
    "FX 1 (rain)",
    "FX 2 (soundtrack)",
    "FX 3 (crystal)",
    "FX 4 (atmosphere)",
    "FX 5 (brightness)",
    "FX 6 (goblins)",
    "FX 7 (echoes)",
    "FX 8 (sci-fi)",
    // Ethnic
    "Sitar",
    "Banjo",
    "Shamisen",
    "Koto",
    "Kalimba",
    "Bagpipe",
    "Fiddle",
    "Shanai",
    // Percussive
    "Tinkle Bell",
    "Agogo",
    "Steel Drums",
    "Woodblock",
    "Taiko Drum",
    "Melodic Tom",
    "Synth Drum",
    "Reverse Cymbal",
    // Sound Effects
    "Guitar Fret Noise",
    "Breath Noise",
    "Seashore",
    "Bird Tweet",
    "Telephone Ring",
    "Helicopter",
    "Applause",
    "Gunshot",
};

constexpr std::array<std::string_view, 16> kGeneralMidiFamilies{
    "Piano",         "Chromatic Percussion",
    "Organ",         "Guitar",
    "Bass",          "Strings",
    "Ensemble",      "Brass",
    "Reed",          "Pipe",
    "Synth Lead",    "Synth Pad",
    "Synth Effects", "Ethnic",
    "Percussive",    "Sound Effects",
};

} // namespace

std::string_view generalMidiName(int program) noexcept {
    return program < 0 || program >= static_cast<int>(kGeneralMidiNames.size())
               ? std::string_view()
               : kGeneralMidiNames[static_cast<std::size_t>(program)];
}

std::string_view generalMidiFamily(int program) noexcept {
    return program < 0 || program >= static_cast<int>(kGeneralMidiNames.size())
               ? std::string_view()
               : kGeneralMidiFamilies[static_cast<std::size_t>(program / 8)];
}

namespace {

constexpr std::array kDrumPieces{
    DrumPiece{49, "Crash cymbal"}, DrumPiece{42, "Closed hi-hat"}, DrumPiece{46, "Open hi-hat"},
    DrumPiece{51, "Ride cymbal"},  DrumPiece{53, "Ride bell"},     DrumPiece{50, "High tom"},
    DrumPiece{47, "Mid tom"},      DrumPiece{38, "Snare"},         DrumPiece{37, "Side stick"},
    DrumPiece{43, "Floor tom"},    DrumPiece{36, "Bass drum"},     DrumPiece{44, "Hi-hat pedal"},
};

} // namespace

std::span<const DrumPiece> drumPieces() noexcept {
    return kDrumPieces;
}

} // namespace ghostnote::core
