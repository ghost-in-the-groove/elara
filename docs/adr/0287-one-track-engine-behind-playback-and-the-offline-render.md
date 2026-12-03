# 0287. One track engine behind playback and the offline render

- Status: Accepted
- Date: 2026-12-03

## Context

What plays and what is exported must be the same, sample by sample
(ADR-0019, ADR-0210). `Player` plays in real time and `OfflineRenderer`
renders a song, a range or a stem. Each made the tracks it plays on its own,
from the same pieces of `playback.hpp`:

- the events of each track in frames, and which tracks play at all;
- a sound for each (ADR-0043);
- the program in force at a frame (ADR-0208);
- the level along the mix changes (ADR-0191), the headroom and the
  metronome;
- each block of a track, in mono or stereo (ADR-0207);
- the release of every note where a range ends or playback pauses, and the
  master's limiter.

Tests of equality kept the two in step, with the built-in synthesizer only.
Of the 4 changes to the offline render before this one, 3 changed the
player by the same rule. The program in force had two implementations: a
search back through the events in the render, a binary search over the
changes in the player. No test rendered a range that starts after a program
change.

## Decision

- `src/audio/src/track_engine.hpp` makes the tracks of a song once for both
  (`detail::makeTracks()`):
  - each track that has something to play, then the metronome's;
  - its events in frames, its program changes, its curve of volume and pan;
  - buffers for a block, and a right channel for a stereo sound;
  - the headroom and the frame where the song ends;
  - a stem's track alone, at the mix's headroom.
- A track (`detail::EngineTrack`) seats itself at a frame on the program in
  force there (`ProgramChanges`, one implementation), plays a block letting
  every note go where a range ends, runs what still rings, follows the
  events it skips, and gives its level at a frame. `detail::master()` is the
  master's chain over a block, today the limiter.
- Each asks for the sounds its own way, through `SoundOf`: the player keeps a
  track's sound while it stays the same (ADR-0120); the render makes each
  anew; tests give sounds of their own.
- The player keeps what only real time needs: the faders it reads from
  atomics, the chase of a track heard again (ADR-0222), the count-in, the
  loop's handover (ADR-0195) and the sounds it keeps. The render keeps the
  range, its threads and its log.

## Consequences

- A rule of how a track plays is written once and holds for playback and
  export alike; the tests of equality guard what each adds around it.
- The tracks are tested through the engine, without a device or a renderer:
  which tracks play, a stem, the program where a seek lands, the levels
  along the mix changes, a stereo sound and the release at a range's end
  (`tests/audio/test_track_engine.cpp`).
- Each track's chain of effects (Milestone 8) comes in here, once.
