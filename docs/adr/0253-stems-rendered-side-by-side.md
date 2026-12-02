# 0253. Stems rendered side by side

- Status: Accepted
- Date: 2026-12-02

## Context

An export of stems writes a file for each track heard and one for the
metronome (ADR-0210, ADR-0252). `exportAudio()` rendered them one after
another, each by a renderer of its own playing its track alone: one track
on one thread, the other cores idle. Each renderer also made every track's
sound and every track's events, though only one track renders: a
SoundFont's synthesizer for each track, made and dropped once a stem.
The roadmap measured 20 stems of a minute of the large song at 3.2 s on
2026-12-01, and asks for them side by side.

A renderer of the mix spreads its tracks over the cores already
(`RenderOptions::threads`), so the question is only how stems share them.

## Decision

- **A stem per job.** With more than one file, `exportAudio()` renders the
  files on `core::forEachIndex()`, as many at once as the machine has threads
  (`threadsFor(options.threads, files, 2, files)`), each renderer on one
  thread: a stem's track is its only work, so a renderer per thread keeps
  every core busy with no splitting inside a block. One file renders as
  before, its tracks on every core. `RenderOptions::threads = 1` renders
  the files one after another, as before.
- **The same files.** Each stem is the same samples whether rendered alone
  or beside the others: renderers share nothing but the song, the sequence
  and the sound bank, which they only read. Normalised, the mix is measured
  first, on every core, then the stems render side by side into their
  scratch files, then are read back, scaled and encoded side by side.
- **A stem makes only its track's sound and events.** A renderer given
  `RenderOptions::track` makes no sound for the other tracks and none of
  their events (`eventsByTrack()` with that track only); they keep their
  place among its tracks, never rendered nor mixed, as a stem never mixed
  them. The headroom, which counts the tracks with events, is counted from
  the sequence, so the stem is the samples it was; the player counts it
  the same way.
- **Encoders opened one at a time.** `makeSink` is called from the threads
  rendering, one call at a time behind a lock: an encoder may fill tables of
  its own the first time it opens. Writing goes on in parallel, each file
  through its own writer thread (ADR-0251).
- **A failure stops the rest.** A file that fails or is stopped tells the
  others to stop after their block; the first error is the one reported, and
  no file is left, as before. The length every file renders is known before
  any renderer is made (`renderedLength()`), so the progress is whole from
  the start.

## Consequences

- A minute of the large song as 20 stems takes 0.33 s instead of 1.53 s,
  five minutes 1.18 s instead of 6.87 s, and the minute normalised to a
  loudness 0.76 s instead of 2.72 s, the same bytes; the whole song as one
  file is unchanged (2.8 s). The processor time doubles: the 12 cores of the
  machine measured run 20 renderers on their 24 threads, each slower than
  alone (`docs/performance.md`).
- The memory grows with the files rendered at once: each holds its renderer,
  its track's sound and events and two blocks of a second (768 KB at 48
  kHz). The 20 stems peak at 81 MiB instead of 71. A first version, each
  renderer still making every track's events, peaked at 148 MiB: making only
  a stem's own track's events is what keeps it down.
- Up to twice as many threads run as the machine has while stems render:
  one renderer and one writer per file, the writers mostly waiting.
- A `SinkMaker` must be safe to call from any thread, one call at a time;
  the window's and the CLI's are.
