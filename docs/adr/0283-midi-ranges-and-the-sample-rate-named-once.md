# 0283. MIDI ranges and the default sample rate named once

- Status: Accepted
- Date: 2026-12-03

## Context

Every module checks or clamps MIDI numbers: notes, velocities, programs and
controllers all run from 0 to 127. Before this decision the bound was written
out each time, about a hundred times across core, audio, io, notation, the CLI
and the app, as `std::clamp(x, 0, 127)`, `x < 0 || x > 127`, `x < 128` or a
table of 128 entries. The twelve semitones of an octave were written out the
same way, and the 48 kHz Ghostnote plays and exports at by default was written
in nine places in four modules. io kept its own copy of the 128 General MIDI
names that core already has (ADR-0206).

Nothing had gone wrong yet, but each copy was one more place to read when
checking a bound, and a change to one of them (velocity 0 allowed or not, the
default rate) had to find all of them.

## Decision

- `core/midi.hpp` names the ranges: `kMidiMax` (127), `kMidiValues` (128, the
  size of a table indexed by a MIDI number), `kSemitonesPerOctave`, and
  `isMidi()`, `clampMidi()` and `clampVelocity()` (1 to 127, since a note on
  at velocity 0 is a note off).
- `audio/sample_rate.hpp` names `kDefaultSampleRate`, 48 kHz: rendering,
  playback, WAV writing, audio files, the CLI and the app's export start from
  it.
- io names General MIDI programs with core's `generalMidiName()`; its own
  table is gone. The app keeps its table of the same names, marked for
  translation, which its tests hold to core's.
- Numbers that only look the same stay written out: MusicXML's programs, which
  run from 1 to 128, the RPN null (127) in MIDI export, binary formats' header
  sizes, fret limits, and error messages that tell the user the range.

## Consequences

- A check of a MIDI bound reads as what it checks (`isMidi(program)`), and a
  table of keys or controllers says why it has 128 entries.
- Code that clamps a MIDI value or builds a per-key table uses these names;
  a reviewer asks for them in place of a literal 127 or 128.
- The default sample rate changes in one place, and the app, the CLI and the
  renderer change with it.
