# Resource study of 2026-12-01

How Ghostnote uses the processor, the memory and the disk, and what in its design
causes that use. Time-boxed to 15 minutes: one measurement of the real
programs and a static reading of `main` at fe95d67, area by area, each
finding read a second time against the code with the aim of refuting it.
Afterwards every `file:line` reference and every code quote in these files
was checked against the tree at fe95d67, and the figures given as recorded
against `docs/performance.md`.

It follows `docs/performance-study.md` (2026-11-24), most of whose large
findings have been solved since; each area file lists what it found solved.
What it leaves to do is in `docs/roadmap.md`, Milestone 7, under "Checks
before 1.0".

## What was done, and what was not

- **Measured**: `scripts/usage.py` on generated songs, 11 command-line
  scenarios, one run each. See [measurements.md](measurements.md).
- **Not measured**: the app. The release build did not finish inside its
  limit (step 77 of 276 after 267 s), so the run fell back to the debug build
  of 2026-11-27, and the tool was stopped by the deadline before the app
  scenarios (start, open by view, idle, playing).
- So the timings of this run say nothing about a release build. Its memory
  and disk figures are indicative only, and every cost in the area files is
  either a figure recorded in `docs/performance.md` or an estimate, marked as
  such.
- The machine was not quiet: 1.9 GB of 31.7 GB of memory free and 4.6 GB free
  on `C:` when the run started.
- **Measured since**: the release build, whole and with the app, the same
  evening on a quiet machine. It is in the second part of
  [measurements.md](measurements.md) and in `docs/performance.md`. The
  831.5 MiB below was the debug build: the release build takes 311 MiB for
  the same scenario.
- **The start, moment by moment**, on 2026-12-02: from the process to the
  first frame, warm and cold, and as a person starts it. It is in
  [startup-and-footprint.md](startup-and-footprint.md) and in
  `docs/performance.md`.
- **Painting at a high zoom on a dense screen**, on 2026-12-02: the large
  song held and typed into at 100, 200 and 400 % on pixel ratios of 1, 1.5
  and 2.25, before and after PAINT-1 and PAINT-2. It is in
  [app-painting-and-idle.md](app-painting-and-idle.md) and in
  `docs/performance.md`.

## What the measurement shows

| Scenario (debug build, 20 tracks x 400 measures) | Wall s | Processor s | Peak working set MiB | Written MiB |
|---|---|---|---|---|
| transpose the song 20 times | 18.70 | 9.45 | 831.5 | 0.0 |
| export as MusicXML | 2.48 | 3.09 | 204.9 | 73.4 |
| import the MusicXML (19.6 MiB) | 6.31 | 36.47 | 194.5 | 0.3 |
| export as MXL | 3.89 | 4.39 | 142.6 | 1.0 |
| open the `.ghost`, save it again | 1.78 | 1.81 | 129.3 | 0.3 |
| import the MIDI | 7.81 | 58.02 | 125.9 | 0.0 |
| render 200 measures to audio, built-in synthesizer | 45.45 | 205.77 | 58.2 | 0.0 |

- **Memory**: the undo history is the largest holder by far. Twenty
  whole-song transpositions peaked at 831.5 MiB, four times any other
  scenario, on a song of 400 measures; the release build is recorded at
  391 MiB for the same scenario on 1500 measures. Half of that run's wall
  time was not processor time, which points at paging on a machine this
  full. The history's cap counts the measures a step keeps (ADR-0121), not
  what the allocator adds around each of them, and a debug heap adds a lot,
  so this is the first figure to take again in a release build. See CORE-3
  and CORE-5.
- **Disk**: every file was read once and written once (bytes written equal
  the file's size for MusicXML, MXL, MIDI and `.ghost`). Nothing here asks
  for work on how files reach the disk; what is left is in the app (IO-5,
  IO-6).
- **Processor**: imports, MIDI export, sequencing and rendering use 3.5 to
  7.4 cores; opening and saving a `.ghost` file and the MusicXML and MXL
  exports ran on about one core in this build.

## Findings

45 findings stood after the second reading: 5 confirmed and 40 partial (the
code is as described, the impact or the proposal was qualified). Six subjects
were reported from two areas, so they are 39 subjects. None is of high
impact: on songs of ordinary size nothing here is felt, as in the study
before. One finding was refuted and is kept in its file under "Looked at and
dropped" (CORE-6, in `core-model-and-history.md`).

Findings of medium impact, a subject reported from two areas on one row:

| Finding | Axis | Effort | Ids | File |
|---|---|---|---|---|
| MusicXML and MIDI export run whole on the interface thread, flush included | latency | S | UI-1, IO-1 | [app-interface-thread.md](app-interface-thread.md), [io-files-and-disk.md](io-files-and-disk.md) |
| `tracks()` is rebuilt on every edit, and once more per song-panel row | processor | S | UI-2 | [app-interface-thread.md](app-interface-thread.md) |
| Muted and soloed-out tracks are synthesised in full and then discarded | processor | S | AUDIO-1 | [audio-playback.md](audio-playback.md) |
| Up to six views stay laid out, bounded by count and not by bytes | memory | S to M | LAYOUT-2, DESIGN-1 | [notation-layout.md](notation-layout.md), [design-and-measurement-gaps.md](design-and-measurement-gaps.md) |
| Start-up has one whole-process number and no breakdown; the recorded start is not the start a person gets | start-up | S | START-5, START-2 | [startup-and-footprint.md](startup-and-footprint.md) |
| Every edit copies every system into new pages, and the geometry is held twice | design | M | LAYOUT-1 | [notation-layout.md](notation-layout.md) |
| The continuous view builds one page of the whole song on one thread, then copies it into strips, on every edit | processor | M | LAYOUT-3 | [notation-layout.md](notation-layout.md) |
| MusicXML import keeps the whole tree and the text until the last part is read | memory | M | IO-4 | [io-files-and-disk.md](io-files-and-disk.md) |
| Each SoundFont track is its own FluidSynth with 128 voices; the per-voice cost has no recorded breakdown | processor | M | AUDIO-4 | [audio-playback.md](audio-playback.md) |
| The whole window is built before the first frame | start-up | M | START-1 | [startup-and-footprint.md](startup-and-footprint.md) |
| `usage.py` measures one fresh process and one memory sample per scenario | design | M | DESIGN-4 | [design-and-measurement-gaps.md](design-and-measurement-gaps.md) |
| The latency of a keystroke from end to end is not measured | latency | M | DESIGN-5 | [design-and-measurement-gaps.md](design-and-measurement-gaps.md) |
| A page is one texture of up to 128 MiB, painted, uploaded and held whole; one changed note repaints all of it | memory, processor | L | PAINT-1, PAINT-2 (UI-6 and DESIGN-2 rate the same subject low) | [app-painting-and-idle.md](app-painting-and-idle.md) |

Findings of low impact, by area:

| Area | Ids | File |
|---|---|---|
| Interface thread | UI-3 (coarse change signals), UI-4 (stale jobs discarded, not stopped), UI-5 (playback tick lookups), UI-6 (the whole page painted again, as PAINT-2) | [app-interface-thread.md](app-interface-thread.md) |
| Painting and idle | PAINT-3 (16 ms timer for the playback cursor, as UI-5), PAINT-4 (paints on every size change), PAINT-5 (fonts and outlines rebuilt per paint), PAINT-6 (a live delegate per page) | [app-painting-and-idle.md](app-painting-and-idle.md) |
| Layout | LAYOUT-4 (pages compared item by item), LAYOUT-5 (padding in display-list items), LAYOUT-6 (measures measured again on a page-geometry change) | [notation-layout.md](notation-layout.md) |
| Core | CORE-1 (beats copied to tell whether the sound changed), CORE-2 (backward scans for tuning and clef), CORE-3 (49 to 58 MB per whole-song undo step), CORE-4 (pool thresholds), CORE-5 (what the history cap does not count) | [core-model-and-history.md](core-model-and-history.md) |
| Audio | AUDIO-2 (silent tracks still run their chain), AUDIO-3 (retired song freed on the interface thread), AUDIO-5 (tuner on the interface thread) | [audio-playback.md](audio-playback.md) |
| Files | IO-2, IO-3 (`.mxl` export reserves and holds too much), IO-5 (a full flushed recovery copy every 5 s of editing), IO-6 (`<name>.saving` left behind by an interrupted write) | [io-files-and-disk.md](io-files-and-disk.md) |
| Start-up and footprint | START-3 (the fonts ship twice), START-4 (every DLL vcpkg built is installed) | [startup-and-footprint.md](startup-and-footprint.md) |
| Design and measurement | DESIGN-2 (no total for page textures, as PAINT-1), DESIGN-3 (Qt's pool and `WorkerPool` can run together, as CORE-4), DESIGN-6 (wake-ups while idle are not counted) | [design-and-measurement-gaps.md](design-and-measurement-gaps.md) |

## Order of work

The project's rule is to measure before changing anything, and this run left
the app unmeasured. So, as the roadmap's tasks follow:

1. **Finish the measurement.** Build the release preset to the end, then
   `python scripts/usage.py --bin build/release/bin` with its defaults, on a
   quiet machine with memory free. Take the transposition scenario again
   first.
2. **Close the measurement gaps** that hide the costs a person feels:
   keystroke latency from end to end (DESIGN-5), a long session and memory
   after a song is closed (DESIGN-4), a breakdown of start-up (START-5,
   START-2), wake-ups while idle (DESIGN-6).
3. **Small changes with a clear case** (effort S): exports off the interface
   thread (UI-1, IO-1), `tracks()` built once per change (UI-2), muted
   tracks (AUDIO-1), layout memories bounded by bytes (LAYOUT-2, DESIGN-1).
   Each area file gives the qualification the second reading added; read it
   before starting.
4. **Larger ones, only where step 1 or 2 shows the cost**: the geometry held
   twice (LAYOUT-1), the continuous view (LAYOUT-3), the MusicXML tree
   (IO-4), FluidSynth per track (AUDIO-4), the window built before the first
   frame (START-1), and last the page textures (PAINT-1, PAINT-2), which is
   the costliest change of all.

Not proposed, because already decided: compacting the musical model
(ADR-0129), streaming SFZ samples from disk, incremental sequencing.

## Files

| File | Holds |
|---|---|
| [measurements.md](measurements.md) | the run of `scripts/usage.py`: machine, command, every line it printed, derived figures, limits |
| [app-interface-thread.md](app-interface-thread.md) | what the interface thread pays per edit, open, save, export, playback tick |
| [app-painting-and-idle.md](app-painting-and-idle.md) | page textures, repaints, timers and bindings while idle |
| [notation-layout.md](notation-layout.md) | layout time, the geometry kept, views kept laid out |
| [core-model-and-history.md](core-model-and-history.md) | the model in memory, the undo history, the thread pool |
| [audio-playback.md](audio-playback.md) | processor per buffer by sound, what runs when silent, loading |
| [io-files-and-disk.md](io-files-and-disk.md) | open, save, import, export: memory against file size, how writes reach the disk |
| [startup-and-footprint.md](startup-and-footprint.md) | the path to the first frame, program size, the install folder |
| [design-and-measurement-gaps.md](design-and-measurement-gaps.md) | data held more than once across layers, growth over a session, what the tools do not measure |
