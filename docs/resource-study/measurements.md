# Measurements of 2026-12-01

The real programs run on large generated songs with `scripts/usage.py`.
One run per scenario.

## Machine and conditions

- Processor: Intel Core Ultra 7 255H, 16 cores, 16 logical processors.
- Memory: 31660 MiB in total, 1889 MiB free when the run started.
- Disk: one NVMe SSD (KIOXIA KBG6AZNT512G, 477 GB), 4.6 GB free on C:.
- Windows 11 Pro 10.0.26200 (build 26200).
- The machine was in normal desktop use. The processes with most accumulated processor time were explorer (14370 s, 266 MiB), WindowTop (6305 s, 33 MiB), ms-teams (5345 s, 117 MiB), msedgewebview2 (4583 s, 949 MiB) and audiodg (1242 s, 25 MiB). Only 6 % of the memory was free.
- Build measured: the **debug** build in `build/dev/bin` (`ghostnote-cli.exe` of 2026-11-27 11:18, `ghostnote.exe` of 2026-11-27 13:19), older than the current commit fe95d67. A release build of fe95d67 was started with `cmake --preset release` and `cmake --build --preset release --target ghostnote-cli ghostnote`, and was stopped at its 270 second limit, at step 77 of 276, before either program was linked. Debug timings are not comparable to release ones; only the memory and disk figures are indicative.
- Command line:

```
python scripts/usage.py --bin "build/dev/bin" --runs 1 --hold 6 --json usage.json --measures 200 --huge-measures 400
```

The run was stopped after 150 seconds, during the app scenarios.

## Songs

The songs were generated with `--measures 200` for the large song and `--huge-measures 400` for the huge one, smaller than the defaults. The run was stopped before `usage.py` printed its song summary, so the note counts are not recorded here. Both songs have 20 tracks, the tool's default; by proportion with the default songs recorded in `docs/performance.md` (121k notes in 500 measures, 360k in 1500) the large one holds about 48k notes and the huge one about 96k. The huge song as generated is about 19.6 MiB of MusicXML: that is what the import read, and it agrees with the 73 MiB the default 1500 measures take (73.4 x 400 / 1500 = 19.6). Sizes of what Ghostnote wrote for it: 73.45 MiB as MusicXML (indented, with a standard and a tablature staff for every guitar, hence larger than the input), 0.98 MiB as .mxl, 0.70 MiB as MIDI, 0.26 MiB as .ghost.

## Results

`usage.py` was stopped before it printed its table and the program sizes. These are the lines it printed, one per finished scenario, complete and unchanged:

```
[usage] cli: version (start and quit): 0.07 s, cpu 0.08 s, peak 13.8 MiB ws / 3.6 MiB private, read 0.0 MiB, wrote 0.0 MiB
[usage] cli: import huge MusicXML, save .ghost: 6.31 s, cpu 36.47 s, peak 194.5 MiB ws / 185.1 MiB private, read 19.6 MiB, wrote 0.3 MiB, file 0.26 MiB
[usage] cli: import huge MIDI: 7.81 s, cpu 58.02 s, peak 125.9 MiB ws / 117.6 MiB private, read 0.7 MiB, wrote 0.0 MiB
[usage] cli: open huge .ghost, save again: 1.78 s, cpu 1.81 s, peak 129.3 MiB ws / 120.0 MiB private, read 0.3 MiB, wrote 0.3 MiB, file 0.26 MiB
[usage] cli: transpose huge song 20 times: 18.70 s, cpu 9.45 s, peak 831.5 MiB ws / 843.7 MiB private, read 0.3 MiB, wrote 0.0 MiB
[usage] cli: export huge as MusicXML: 2.48 s, cpu 3.09 s, peak 204.9 MiB ws / 195.4 MiB private, read 0.3 MiB, wrote 73.4 MiB, file 73.45 MiB
[usage] cli: export huge as MXL: 3.89 s, cpu 4.39 s, peak 142.6 MiB ws / 132.8 MiB private, read 0.3 MiB, wrote 1.0 MiB, file 0.98 MiB
[usage] cli: export huge as MIDI: 3.96 s, cpu 17.62 s, peak 96.4 MiB ws / 87.1 MiB private, read 0.3 MiB, wrote 0.7 MiB, file 0.70 MiB
[usage] cli: sequence huge: 2.48 s, cpu 8.72 s, peak 96.4 MiB ws / 87.2 MiB private, read 0.3 MiB, wrote 0.0 MiB
[usage] cli: render large to audio (built-in synth): 45.45 s, cpu 205.77 s, peak 58.2 MiB ws / 47.6 MiB private, read 0.1 MiB, wrote 0.0 MiB
[usage] cli: one track of large as PDF pages: 0.77 s, cpu 1.78 s, peak 55.1 MiB ws / 45.3 MiB private, read 2.2 MiB, wrote 0.1 MiB, file 0.07 MiB
```

Program sizes on disk (debug build, not printed by the tool, read from the files): `ghostnote.exe` 24.5 MiB (25729024 bytes), `ghostnote-cli.exe` 15.4 MiB (16140800 bytes).

No app scenario finished: start and quit, open the large song (first track, all tracks), and the held scenarios (empty window, large song idle, playing) have no figures.

## What the numbers say

Peak memory per MiB of input:

- Import huge MusicXML: 194.5 MiB peak / 19.6 MiB of input = 9.9 MiB per MiB. The recorded release figure for the 73 MiB song is 412 / 73 = 5.6; the debug heap adds to every allocation, so the two are not the same measure.
- Import huge MIDI: 125.9 / 0.7 = 180 MiB per MiB.
- Open huge .ghost: 129.3 / 0.26 = 497 MiB per MiB of file. The file is deflated JSON of a song that repeats itself, so this ratio says more about the compression than about the reader; against the song in memory it is the model plus the JSON being read.

Processor seconds divided by wall seconds:

- Import huge MusicXML: 36.47 / 6.31 = 5.8.
- Import huge MIDI: 58.02 / 7.81 = 7.4.
- Open huge .ghost, save again: 1.81 / 1.78 = 1.0.
- Transpose 20 times: 9.45 / 18.70 = 0.5 (half the wall time is not processor time; with 843.7 MiB private and 1.9 GB of free memory, paging is the likely cause, not confirmed).
- Export MusicXML: 3.09 / 2.48 = 1.2.
- Export MXL: 4.39 / 3.89 = 1.1.
- Export MIDI: 17.62 / 3.96 = 4.4.
- Sequence: 8.72 / 2.48 = 3.5.
- Render large to audio: 205.77 / 45.45 = 4.5.
- One track as PDF: 1.78 / 0.77 = 2.3.

Bytes read and written against file sizes:

- .ghost read: 0.3 MiB read / 0.26 MiB file = about 1.2, at the one-decimal precision of the tool: read once.
- .ghost written: 0.3 / 0.26 = about 1.2: written once.
- MusicXML written: 73.4 / 73.45 = 1.0: written once.
- MXL written: 1.0 / 0.98 = 1.0: written once.
- MIDI written: 0.7 / 0.70 = 1.0: written once.
- MusicXML import read 19.6 MiB, the size of the generated input (see Songs): read once.
- PDF of one track read 2.2 MiB for a 0.1 MiB song file: 2.1 MiB of other files (fonts are the likely source, not confirmed).

App memory over its empty window by view, and share of a core idle and playing: not measured, the app scenarios did not run.

Three costliest scenarios:

- By processor time: render large to audio 205.77 s, import huge MIDI 58.02 s, import huge MusicXML 36.47 s.
- By peak working set: transpose 20 times 831.5 MiB, export MusicXML 204.9 MiB, import MusicXML 194.5 MiB.
- By bytes written: export MusicXML 73.4 MiB, export MXL 1.0 MiB, export MIDI 0.7 MiB.

## Against the last recorded figures

The recorded figures are from `docs/performance.md` (2026-11-27 and 2026-11-28), for the packaged release build on the reference machine (AMD Ryzen 9 5900X, 24 threads, 32 GB). **The comparison is not fair**: this run is a debug build, on a different machine, of an older commit, and with smaller songs (400 measures for the huge one). Timings must not be compared at all; memory is only indicative.

| Scenario | Recorded (release, reference machine) | This run (debug, this machine) |
|---|---|---|
| App start and quit | 1.63 s wall, 0.72 s processor, 159 MiB ws, 150 MiB private | not run |
| App open large song, first track | 1.77 s, 1.42 s, 266 MiB, 341 MiB | not run |
| App open large song, all tracks | 1.91 s, 2.27 s, 347 MiB, 417 MiB | not run |
| Held 10 s, empty window | 0.0 % of a core, 132 MiB | not run |
| Held 10 s, large song idle | 0.0 %, 250 MiB | not run |
| Held 10 s, playing, built-in synthesizer | 9.0 %, 238 MiB | not run |
| CLI open huge .ghost, save again | 157 MiB ws, 180 MiB private | 129.3 MiB ws, 120.0 MiB private |
| CLI export MIDI | 157 MiB ws, 180 MiB private | 96.4 MiB ws, 87.1 MiB private |
| CLI sequence | 186 MiB ws, 183 MiB private | 96.4 MiB ws, 87.2 MiB private |
| CLI one track of large as PDF | 58 MiB ws, 62 MiB private | 55.1 MiB ws, 45.3 MiB private |
| Import huge MusicXML (73 MiB) | 412 MiB peak | 194.5 MiB ws, 185.1 MiB private |
| Export .mxl | 373 MiB committed | 142.6 MiB ws, 132.8 MiB private |
| ghostnote.exe | 8.7 MiB in the package | 24.5 MiB (debug) |
| ghostnote-cli.exe | 3.1 MiB in the package | 15.4 MiB (debug) |

## Limits of this measurement

- One run per scenario: no spread, no median.
- The machine was also doing light file reads at the same time, was in desktop use, and had 1.9 GB of memory free out of 31.7 GB; the transpose scenario in particular may have been paging.
- Debug build of 2026-11-27, not the current commit and not optimised: its timings say nothing about a release build.
- Generated songs rather than real ones, and smaller than the defaults (`--measures 200 --huge-measures 400`).
- Cut by the deadline: the release build (stopped at step 77 of 276 after 267 s); every app scenario; the results table, the song summary and the program sizes that `usage.py` prints at the end; the JSON output.

# The release build, measured whole the same evening

What the run above could not measure: the release build through `scripts/usage.py` at its defaults, with the app's scenarios, on a quiet machine. The twenty whole-song transpositions were taken first.

## How it was taken

- Machine: the reference machine of `docs/performance.md`. AMD Ryzen 9 5900X (12 cores, 24 threads), 32647 MiB of memory with 18107 MiB free when the run started, AMD Radeon RX 6800 XT driving a 3440 x 1440 screen, two NVMe SSDs (Lexar NM620 2 TB, KIOXIA EXCERIA PRO 1 TB), 244 GB free on `C:`, Windows 11 Home 10.0.26300.
- Build: the package of `main` at 7b0c0fc1 in `build/package/stage`. It was made by `python scripts/ghostnote.py usage`'s packaging step: the `release` preset (RelWithDebInfo, MSVC), with the included SoundFont and guitar SFZ.
- Command line, from 20:46 to 20:52 UTC (5 min 44 s for the whole run):

```
python scripts/ghostnote.py usage --no-package -- --json usage.json
```

- Settings: the defaults.
  - Songs of 20 tracks: 500 measures for the large one, 1500 for the huge one.
  - Three runs per scenario, and their median.
  - The app held 10 s, in a 1280 x 860 window on the real screen (not offscreen).
- Two scenarios were added to `usage.py` for this run, so that every view is measured: the large song opened in notation only and in tablature only (`--view notation`, `--view tab`).
- The machine was quiet:
  - 1 to 7 % of the processor in use before the run.
  - A disk search by another program kept one of the 24 threads busy throughout.
  - The measurement lock was held, and no build or test ran.

## Twenty transpositions

The same scenario (`ghostnote-cli edit --in` the huge song with 20 whole-song transpositions) in the release package and in the debug build of the same sources (`build/dev/bin`, `dev` preset), on this machine. Three runs each. The undo steps kept are the `undo.count` that `ghostnote-cli --json edit` prints after the twenty steps, on the same generated songs.

| Build, huge song's measures | Undo steps kept | Wall s | Processor s | Peak working set / private MiB |
|---|---|---|---|---|
| debug, 400 (the study's run) | 17 | 6.41 | 6.28 | 834.4 / 845.7 |
| release, 400 | 20 | 0.59 | 0.56 | 311.2 / 311.7 |
| debug, 1500 | 4 | 27.05 | 26.83 | 999.2 / 1024.2 |
| release, 1500 (the default) | 5 | 2.16 | 2.19 | 400.3 / 406.2 |

The 831.5 MiB of the study was the debug build, not a regression:

- The same scenario takes 834 MiB in debug here and 311 MiB in release.
- On the default song the release build takes 400.3 MiB, against 391 MiB recorded on 2026-11-27 (2.4 % more), with the same 5 steps kept. It took 2.16 s against 2.01 s.

The history's cap counts the measures that each step keeps (ADR-0121), and two things in the debug build fall outside that count:

- Its containers are larger, so its measures count larger: at 400 measures 17 steps fit under the cap, against all 20 in release.
- Its heap adds bytes around every allocation, and the count does not see them.

Here the debug run's wall time was its processor time (6.41 s against 6.28 s). So the study's 18.70 s against 9.45 s did not come from the debug build. Paging on that machine, which had 1.9 GB of memory free, is the likely cause, still not confirmed.

## Results

Wall and processor time in seconds, peak working set and peak private bytes in MiB, the median of three runs.

| Scenario | Wall s | Processor s | Peak working set MiB | Peak private MiB | Read MiB | Written MiB | File MiB |
|---|---|---|---|---|---|---|---|
| cli: version (start and quit) | 0.01 | 0.02 | 8.9 | 2.1 | 0.0 | 0.0 | - |
| cli: import huge MusicXML, save .ghost | 0.79 | 1.30 | 413.0 | 407.4 | 73.3 | 1.0 | 0.95 |
| cli: import huge MIDI | 0.34 | 1.55 | 180.9 | 183.0 | 2.6 | 0.0 | - |
| cli: open huge .ghost, save again | 0.61 | 0.66 | 158.1 | 180.3 | 1.0 | 1.0 | 0.95 |
| cli: transpose huge song 20 times | 2.16 | 2.19 | 400.3 | 406.2 | 1.0 | 0.0 | - |
| cli: export huge as MusicXML | 0.57 | 3.25 | 337.0 | 333.6 | 1.0 | 274.2 | 274.22 |
| cli: export huge as MXL | 1.53 | 3.58 | 224.4 | 373.3 | 1.0 | 3.6 | 3.64 |
| cli: export huge as MIDI | 0.28 | 0.83 | 158.1 | 180.4 | 1.0 | 2.6 | 2.62 |
| cli: sequence huge | 0.28 | 0.70 | 189.7 | 186.5 | 1.0 | 0.0 | - |
| cli: render large to audio (built-in synth) | 2.80 | 32.25 | 70.7 | 65.3 | 0.3 | 0.0 | - |
| cli: one track of large as PDF pages | 0.10 | 0.23 | 59.3 | 62.5 | 2.4 | 0.2 | 0.17 |
| cli: render large to audio (included SoundFont) | 32.81 | 463.52 | 199.8 | 203.1 | 23.5 | 0.0 | - |
| cli: read the included guitar SFZ | 0.03 | 0.11 | 31.0 | 27.3 | 3.0 | 0.0 | - |
| app: start, show the welcome pane, quit | 1.60 | 0.70 | 169.4 | 159.8 | 0.4 | 0.1 | - |
| app: open large song, first track | 1.76 | 1.80 | 278.1 | 347.2 | 0.7 | 0.3 | - |
| app: open large song, all tracks | 1.95 | 3.05 | 431.1 | 427.1 | 0.7 | 0.6 | - |
| app: open large song, continuous view | 1.85 | 1.77 | 321.9 | 352.9 | 0.7 | 0.4 | - |
| app: open large song, notation only | 1.85 | 1.36 | 284.7 | 354.7 | 0.7 | 0.4 | - |
| app: open large song, tablature only | 1.83 | 1.50 | 280.2 | 355.4 | 0.7 | 0.3 | - |
| app: smoke-test session on large song (edits, views, PDF, export) | 3.04 | 5.55 | 455.8 | 558.6 | 0.7 | 0.0 | - |

The app held for 10 s: ready is the seconds until its window is ready. The share of one core and the memory are sampled over the hold's second half.

| App state | Ready s | Processor, % of a core | Working set MiB | Private MiB |
|---|---|---|---|---|
| welcome pane, idle | 0.49 | 0.00 | 141.7 | 126.0 |
| the large song open, idle | 0.60 | 0.00 | 246.4 | 266.9 |
| playing it, built-in synthesizer | 0.64 | 4.86 | 253.6 | 269.4 |
| playing it, included SoundFont | 0.68 | 21.18 | 396.9 | 421.4 |
| playing it, guitars through the included SFZ | 0.65 | 5.90 | 275.8 | 290.2 |

Songs: large 120624 notes, 24.6 MiB of MusicXML, 0.32 MiB as `.ghost`. Huge 360032 notes, 73.3 MiB of MusicXML, 0.95 MiB as `.ghost`.

Programs: `ghostnote.exe` 9.77 MiB, `ghostnote-cli.exe` 3.53 MiB. Install folder 114.5 MiB in 121 files: Qt libraries 48.6, SoundFont 38.1, Ghostnote programs 13.3, other libraries 3.7, fonts for the CLI 3.5, guitar SFZ 3.0, Qt plugins 2.1, C++ runtime 1.4, Qt QML modules 0.6, Qt translations 0.4. Zip 66.1 MiB.

## Against the last recorded figures

Same machine and preset as the figures of 2026-11-27 and 2026-11-28 in `docs/performance.md`, on a newer commit (7b0c0fc1). None of the differences has been traced to a change.

- **Within a few percent:**
  - CLI: import (413 / 407 against 412 / 407), open and save (158 / 180 against 157 / 180), MXL export, sequencing, PDF.
  - App: opening the large song on its first track (1.76 s against 1.77 s) and holding it idle (246 MiB against 250 MiB).
- **Faster:**
  - MIDI export: 0.28 s against 0.40 s.
  - Rendering through the built-in synthesizer: 2.80 s against 3.34 s, 65 MiB private against 75 MiB.
  - Rendering through the included SoundFont: 32.8 s and 464 s of processor time, against 35.4 s and 478 s; 200 / 203 MiB against 209 / 217 MiB.
  - Playing:
    - through the built-in synthesizer, 4.9 % of a core against 9.0 %; but 13.2 % and 5.6 % in the two passes of `design-and-measurement-gaps.md` later that night, so this share varies from run to run;
    - with the guitars through the included SFZ, 5.9 % against 14.9 %.
- **More:**
  - MusicXML export of the huge song: 3.25 s of processor time against 1.69 s, in the same wall time (0.57 s against 0.56 s), so more threads are at work for the same result.
  - The large song opened with all its tracks:
    - peak working set 431 MiB against 347 MiB, and private bytes 427 MiB against 417 MiB;
    - processor time 3.05 s against 2.27 s.
  - On its first track the processor time is 1.80 s against 1.42 s.
  - The app's start: 169 / 160 MiB against 159 / 150 MiB. Its welcome pane held idle: 141.7 MiB against 132 MiB.
  - Playing through the included SoundFont: 21.2 % of a core against 16.7 %. The earlier runs ranged from 16.7 % to 20.5 %.
  - Memory while playing: 254 MiB of working set against 238 MiB through the built-in synthesizer, 276 MiB against 261 MiB through the SFZ, and 397 MiB against 379 MiB through the included SoundFont.
  - Programs: `ghostnote.exe` 9.77 MiB against 8.7 MiB, and `ghostnote-cli.exe` 3.53 MiB against 3.1 MiB. Install folder 114.5 MiB against 112.7 MiB; the zip is smaller, 66.1 MiB against 68.4 MiB.

## Limits of this measurement

- Three runs per scenario: `usage.py` keeps only their median, so there is no spread.
- One thread of 24 was busy with another program throughout.
- The notation-only and tablature-only scenarios have no earlier figure to compare with.
- The app's figures say nothing about the key-to-frame latency, use over many cycles, or wake-ups while idle: the next roadmap task, "What the measurement cannot see yet", covers those.
