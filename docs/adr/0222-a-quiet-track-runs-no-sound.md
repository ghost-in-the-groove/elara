# 0222. A track kept quiet by mute or solo runs no sound

- Status: Accepted
- Date: 2026-12-01

## Context

Playback mixes each track at its fader's level, and a track that mute or solo
keeps quiet mixes at silence (ADR-0020, ADR-0039). Until now the player and
the offline renderer still ran its sound for every block and threw the result
away in the mix: soloing one track of twenty to practise paid for all twenty.
Playing the large song through MuseScore General was recorded at 16.7 % of a
core in the app (ADR-0146); synthesis is most of it, FluidSynth's voices
above all (resource study, `docs/resource-study/audio-playback.md`, AUDIO-1).

Not running a sound loses its notes. A note held when the person unmutes the
track would stay silent until the track's next attack, and long notes are
what a person who toggles solo while listening hears missing. The offline
render, which exports and tests compare with, must not change at all.

## Decision

- **Player.** At the start of each block the audio thread reads each song
  track's `audible` flag once, and uses that one reading for the block. A
  track that is not audible and whose level was last mixed at zero is
  *silent*: its sound is reset once, then it no longer renders, rings or
  mixes. A sound may end the voices a reset silenced only as it renders:
  FluidSynth queues their end for its next block. So a silent track's sound
  still renders, unmixed and fed no events, until it reports no voice left,
  one block as a rule; otherwise its voices would never end, a paused
  player would never stop running every sound, and each seek or loop would
  queue their end again until FluidSynth's queue filled. Its events are
  still walked as playback passes them, and a small
  fixed table (`detail::HeldNotes`, 128 keys) follows the notes they hold:
  velocity, touch, the pitch a bend, slide or legato moved them to, and the
  program they were struck on. The table is cleared wherever playback lets
  notes go (seek, loop, a new song, pause, the end), as the sounds are.
- **Coming back.** When the fader lets the track be heard again, the block
  starts by striking the notes it holds, each at the pitch it holds (reached
  at once, not glided), on the program that struck it, then the program in
  force. The level ramps up from silence over that block, as any mix change
  does. A note struck again starts again: its attack is heard, not the decay
  it had reached. This is how a DAW chases notes when playback starts inside
  one. A drum kit's notes are not struck again: a hit is over as it starts,
  its written length means nothing to the kit, and struck late it would be
  heard off the beat. A drum track comes back with its next hit.
- **The block that goes quiet still renders**, so the ramp down to silence is
  heard as before; the skip starts with the next block. Volume at zero, from
  the fader or a mix change, is not silence for this purpose: the sound runs.
- **Offline.** A track that is not audible is mixed at silence for the whole
  render (its level is fixed), so the renderer does not run its sound and
  leaves it out of the mix. It still walks its events, counted and logged as
  dispatched. The output is the same byte for byte, on one thread or many,
  over a range and for stems; the threads are counted from the tracks whose
  sound runs.
- **Real-time rules.** Nothing allocates, locks, logs, throws or does I/O:
  the table is a fixed array in each track, and striking a note is a call the
  `TrackSound` interface already makes real-time safe.

## Consequences

- With one track of twenty heard, the player runs one sound instead of
  twenty (measured in `docs/performance.md`).
- A track that is heard again strikes its held notes afresh. Instruments that
  decay (piano, plucked strings) are louder for that moment than they would
  have been; organ-like sounds are not told apart. A cymbal still ringing
  when its track is heard again is not heard: before, its tail faded in.
  Only the real-time player does this: the offline render never changes its
  mute or solo while it plays.
- A sound's own clock stands still while its track is silent (as it does
  for a paused player). FluidSynth's 64-frame block phase may then differ
  from a run that never muted, which only the real-time player can show.
- The tests compare a muted or soloed-out track's offline render with the
  same track at no volume, whose sound runs, so a change that made skipping
  change the output would fail on every platform.
