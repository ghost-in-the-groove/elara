# 0240. The SoundFont's voices counted, its settings kept

- Status: Accepted
- Date: 2026-12-02

## Context

Each SoundFont track plays through a FluidSynth of its own (ADR-0146), made
with 128 voices (`kPolyphony`), reverb and chorus off and FluidSynth's
default interpolation, fourth order. Rendering is the costliest thing
Ghostnote does: 464 s of processor time for the 1000 s of the large song of
`scripts/usage.py` (`docs/performance.md`, 2026-12-01). The resource study
(AUDIO-4) asked what that time is made of before any setting changes: many
release tails or a few costly voices. Two settings could make it cheaper,
fewer voices and a cheaper interpolation, and both change what is heard
when they bite: a voice taken is a tail cut short, and linear interpolation
dulls high notes. Nobody listened for this; the renders were compared
instead, a change to be kept only if the WAV files were the same.

## Decision

- `bench -- "[voices]"` counts the voices each track's sound holds as the
  large song of the benchmarks renders through the SoundFont, every 64
  frames and after every note struck, against the notes it holds: its tracks
  as electric guitars, and as the grand piano that the large song of
  `scripts/usage.py` gets, its MusicXML naming no instrument.
- The polyphony stays 128 and the interpolation FluidSynth's default:
  - A guitar track holds 12.8 voices on average and 16 at most, a piano track
    34 and 42, for 1.9 notes held: 6.8 and 18.1 voices for each note held.
    The cost is the release tails, which are the sound.
  - 32 voices left 22 MiB of 200 uncommitted in the render of 20 piano
    tracks (about 11 KiB a voice), took no processor time off, and changed
    1.4 million samples of the WAV file: piano tracks there sound more than
    32 voices. 16 voices changed nearly all of them. How many voices a song
    needs is not known before it plays, a held pedal multiplies them, and
    raising the bound as voices run out would allocate on the audio thread.
  - Linear interpolation took 9 % off the processor time of one thread and
    changed 78 million samples of 96 million, by at most 36 of 32767.

## Consequences

- The cost per voice is known: 0.29 ms of one core for each voice and second
  of sound, so a song costs what its voices ring for. A change to the voices
  shows in `bench -- "[voices]"`, a change to the sound in the WAV files.
- The 464 s recorded are twenty grand pianos, rendered on every core: held
  to one core the same render takes 176 s of processor time, so more
  than half of what was recorded is the price of running on all cores at
  once, not of the voices. How many threads the offline render starts is
  where to look next.
- A listening test could still find linear interpolation acceptable; it
  would be a setting, which these checks do not add.
