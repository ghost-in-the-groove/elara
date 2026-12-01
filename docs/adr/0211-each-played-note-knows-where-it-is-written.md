# 0211. Each played note knows where it is written

- Status: Accepted
- Date: 2026-12-01

## Context

The piano roll and the fretboard view planned for 1.0 (`docs/roadmap.md`, "The
piano roll") draw the song as it is played: the sequence playback already
holds (ADR-0017), not a copy of their own (ADR-0110). A click on a bar of the
piano roll must put the caret on the note it plays, and the fretboard must
know the string each note sounds on. A `PlayedNote` had its track, staff,
voice and the played measure of its attack (`pass`), but not the beat, the
note or the string, so neither view could go from what plays to what is
written.

The sequencer already knew. `core::SoundingNote` says where each attack is
written (measure, beat, note, and the grace note it is, ADR-0022, ADR-0079),
and the sequencer reads the note's effects there. It dropped that place once
the note was timed.

One written note can make several played notes, and several written notes one
played note:

- a tied chain is one played note (`core::soundingNotes()` joins it);
- tremolo picking, a trill, a mordent or a turn strike one written note
  several times (ADR-0025, ADR-0090, ADR-0091);
- a repeat, a jump or an ending plays the same written note in several
  passes (ADR-0016);
- a measure repeat plays the notes written in the measure it repeats, and has
  none of its own (ADR-0102);
- a grace note is written in its beat's graces, not among its notes;
- a strum or an arpeggio only delays each string's own written note.

## Decision

- **A played note carries its written place.** `PlayedNote` gains `measure`
  (the written measure, beside the played `pass`), `beat` (in its voice),
  `grace` (0, or the beat's grace `grace - 1` it is in), `note` (in the beat
  or the grace) and `string` (its fret position's string on a fretted staff,
  0 without one). With track, staff and voice they name one `core::Note` of
  the song, as a `core::Caret` and a note index do.
- **What it points at.** Every played note points at the written note it is
  played from:
  - a tied chain at its first note, where the attack is and whose effects it
    plays;
  - each attack of tremolo picking, a trill, a mordent or a turn at the one
    written note they ornament;
  - each pass of a repeat at the same note, told apart by `pass`;
  - a note of a measure repeat at the note in the measure it repeats: the
    note that is written, and the one an edit changes. `measures()[pass]`
    still names the measure with the repeat sign;
  - a grace note at its place in the beat's graces;
  - each string of a strum or an arpeggio at its own note.
- **It costs no room.** Track, staff, voice, pass, measure and beat take 32
  bits, and note and grace 16 as in `core::SoundingNote`; the string takes the
  byte a `core::FretPosition` gives it, in the padding after `struck`. A played
  note stays 64 bytes, as it was before it knew its place, and the sequence of
  the large song holds what it held. The model in `src/core` is unchanged
  (ADR-0129).
- **Sequences compare their places.** Two sequences are equal when they play
  the same notes from the same written places. An edit that changes where a
  note is written without changing its sound, a note moved to another string
  at the same pitch or a chord's notes written in another order, makes a new
  sequence for playback, as the piano roll needs it to point at the notes as
  they are now. A mix, a title or a loop still keeps the sequence (ADR-0039).
- **Headless.** `ghostnote-cli sequence --notes` prints, after each note's voice,
  `measure`, `beat`, `grace` for a grace note, `note` and `string` on a
  fretted staff: counted from 1 in the text, as measures and beats are named
  to a player, and from 0 in `--json`, as the model counts. Without `--notes`
  the output is the same as before.

## Consequences

- The piano roll and the fretboard view find a played note's written note in
  the sequence they draw, without a copy of the song or a search through it.
- A tied note's later notes and a measure repeat's sign have no played note
  of their own: a click on a tied chain goes to its first note, and one on a
  repeated measure's notes goes to the measure written out.
- The sequencer does a little more per note: the measure a measure repeat
  plays is found once per written note (`core::repeatSource()`, a comparison
  for a measure without a repeat sign) and four more fields are written per
  played note. The sequencing benchmarks are to be run again for it
  (`docs/performance.md`).
- The CLI's JSON for `sequence --notes` has three to five more fields between
  `pass` and `start`; scripts that read it by name are not affected.
