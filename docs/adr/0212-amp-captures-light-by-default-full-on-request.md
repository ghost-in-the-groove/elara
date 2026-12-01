# 0212. Amp captures: light by default, full on request

- Status: Accepted
- Date: 2026-12-01

## Context

Milestone 9 plans captures of real amplifiers played by NeuralAmpModelerCore
(MIT), with defaults "chosen from what is measured". The figures in the
roadmap were reports from others. `tools/nam-bench` measured them on this
project's own machine (`docs/performance.md`, "Amp captures"):

- On one performance core at 48 kHz, an A1 Nano takes about 2 % of the core,
  a Feather 3 %, a Lite 5 %, a Standard 8 %; an A2-Lite about 2 % and an
  A2-Full 6.5 to 8.5 %, the same as a Standard, not a fraction of it. The
  block size changes nothing beyond the noise (the machine was loaded by
  other builds; the figures are upper bounds, good to about 20 %).
- The trainer (neural-amp-modeler v0.13.0) no longer offers the A1 sizes: it
  trains an A2-Lite and an A2-Full together and writes both in one `.nam`
  file (a `SlimmableContainer`), about 128 KiB deflated. NeuralAmpModelerCore
  plays either one, chosen with `SetSlimmableSize` (up to 0.5: Lite).
- Once a model is prepared with `Reset(sampleRate, maxBufferSize)`,
  `process()` made no allocation and no free in any architecture, at any
  block size up to that maximum, including the varying block lengths a
  resampler hands it. `Reset()`, loading and `SetSlimmableSize()` allocate,
  and the latter takes a mutex. NeuralAmpModelerCore's `SlimmableWavenet`
  (another kind of slimmable file) swaps its network inside `process()` and
  frees the previous one there.
- Resampling a 44.1 kHz song to 48 kHz and back with r8brain-free-src (MIT)
  costs about 0.25 % of a core per track; the captures are not oversampled.

## Decision

- **Sizes.** A capture Ghostnote includes is an A2 file with both sizes, as the
  trainer writes it. A track plays its A2-Lite unless the player asks for
  the full one. A1 captures the player brings play at their own size.
- **Choice.** The rig's face shows no size. One door deeper, its capture has
  a single control, "Quality": Automatic (the default), Light, Full. The
  automatic choice plays Full on as many capture tracks as fit a processor
  budget, in track order, and Light on the rest. The budget is a share of the
  audio thread's time for one buffer, measured on the player's machine: when
  the app is idle it times one second of each size once and keeps the result,
  so a slow laptop and a fast desktop each get their own answer. Rendering to
  a file has no budget and plays Full. A choice the player makes is kept with
  the song and never overridden.
- **Real time.** A model is loaded, prepared with `Reset(48000, the largest
  block the device may give)` and given its size on a worker thread; the
  audio thread receives it ready through Ghostnote's own hand-over and hands the
  old one back to be freed off the audio thread. The audio thread calls only
  `process()`, with blocks no longer than that maximum; a larger device block
  is split. Changing size means preparing the other size off the audio thread
  and handing it over the same way, never `SetSlimmableSize()` on the audio
  thread. `SlimmableWavenet` files are not played until their swap frees
  nothing on the audio thread.
- **Rate.** A song at another rate plays its captures through a pair of
  resamplers around them, one pair per track that has a capture; the capture
  itself always runs at 48 kHz.

## Consequences

- Eight guitar tracks with captures cost about 15 % of one core on Light and
  about 65 % on Full: the automatic choice is what keeps a large song
  playing on a laptop, and Light is the size the player hears first.
- A few included captures cost the package little: about 128 KiB each
  deflated, against a 68 MiB package.
- Each prepared capture holds 0.5 MiB (A2-Lite) to 1.3 MiB (A2-Full); an A1
  Standard holds 3.9 MiB, mostly buffers sized by `Reset`, not weights.
- The costs measured with random weights are those of real captures of the
  same architecture; the listening quality of Light against Full is the
  trainer's to report and the player's to judge, and is not measured here.
- `tools/nam-bench` is rerun when NeuralAmpModelerCore is updated or the
  defaults are questioned.
