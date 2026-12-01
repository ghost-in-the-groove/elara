# Measurements of 2026-12-01

The real programs run on large generated songs with `scripts/usage.py`.
One run per scenario.

## Machine and conditions

- Processor: Intel Core Ultra 7 255H, 16 cores, 16 logical processors.
- Memory: 31660 MiB in total, 1889 MiB free when the run started.
- Disk: one NVMe SSD (KIOXIA KBG6AZNT512G, 477 GB), 4.6 GB free on C:.
- Windows 11 Pro 10.0.26200 (build 26200).
- The machine was in normal desktop use. The processes with most accumulated processor time were explorer (14370 s, 266 MiB), WindowTop (6305 s, 33 MiB), ms-teams (5345 s, 117 MiB), msedgewebview2 (4583 s, 949 MiB) and audiodg (1242 s, 25 MiB). Only 6 % of the memory was free.
- Build measured: the **debug** build in `build/dev/bin` (`elara-cli.exe` of 2026-11-27 11:18, `elara.exe` of 2026-11-27 13:19), older than the current commit fe95d67. A release build of fe95d67 was started with `cmake --preset release` and `cmake --build --preset release --target elara-cli elara`, and was stopped at its 270 second limit, at step 77 of 276, before either program was linked. Debug timings are not comparable to release ones; only the memory and disk figures are indicative.
- Command line:

```
python scripts/usage.py --bin "build/dev/bin" --runs 1 --hold 6 --json usage.json --measures 200 --huge-measures 400
```

The run was stopped after 150 seconds, during the app scenarios.

## Songs

The songs were generated with `--measures 200` for the large song and `--huge-measures 400` for the huge one, smaller than the defaults. The run was stopped before `usage.py` printed its song summary, so the note counts are not recorded here. Both songs have 20 tracks, the tool's default; by proportion with the default songs recorded in `docs/performance.md` (121k notes in 500 measures, 360k in 1500) the large one holds about 48k notes and the huge one about 96k. The huge song as generated is about 19.6 MiB of MusicXML: that is what the import read, and it agrees with the 73 MiB the default 1500 measures take (73.4 x 400 / 1500 = 19.6). Sizes of what Elara wrote for it: 73.45 MiB as MusicXML (indented, with a standard and a tablature staff for every guitar, hence larger than the input), 0.98 MiB as .mxl, 0.70 MiB as MIDI, 0.26 MiB as .elara.

## Results

`usage.py` was stopped before it printed its table and the program sizes. These are the lines it printed, one per finished scenario, complete and unchanged:

```
[usage] cli: version (start and quit): 0.07 s, cpu 0.08 s, peak 13.8 MiB ws / 3.6 MiB private, read 0.0 MiB, wrote 0.0 MiB
[usage] cli: import huge MusicXML, save .elara: 6.31 s, cpu 36.47 s, peak 194.5 MiB ws / 185.1 MiB private, read 19.6 MiB, wrote 0.3 MiB, file 0.26 MiB
[usage] cli: import huge MIDI: 7.81 s, cpu 58.02 s, peak 125.9 MiB ws / 117.6 MiB private, read 0.7 MiB, wrote 0.0 MiB
[usage] cli: open huge .elara, save again: 1.78 s, cpu 1.81 s, peak 129.3 MiB ws / 120.0 MiB private, read 0.3 MiB, wrote 0.3 MiB, file 0.26 MiB
[usage] cli: transpose huge song 20 times: 18.70 s, cpu 9.45 s, peak 831.5 MiB ws / 843.7 MiB private, read 0.3 MiB, wrote 0.0 MiB
[usage] cli: export huge as MusicXML: 2.48 s, cpu 3.09 s, peak 204.9 MiB ws / 195.4 MiB private, read 0.3 MiB, wrote 73.4 MiB, file 73.45 MiB
[usage] cli: export huge as MXL: 3.89 s, cpu 4.39 s, peak 142.6 MiB ws / 132.8 MiB private, read 0.3 MiB, wrote 1.0 MiB, file 0.98 MiB
[usage] cli: export huge as MIDI: 3.96 s, cpu 17.62 s, peak 96.4 MiB ws / 87.1 MiB private, read 0.3 MiB, wrote 0.7 MiB, file 0.70 MiB
[usage] cli: sequence huge: 2.48 s, cpu 8.72 s, peak 96.4 MiB ws / 87.2 MiB private, read 0.3 MiB, wrote 0.0 MiB
[usage] cli: render large to audio (built-in synth): 45.45 s, cpu 205.77 s, peak 58.2 MiB ws / 47.6 MiB private, read 0.1 MiB, wrote 0.0 MiB
[usage] cli: one track of large as PDF pages: 0.77 s, cpu 1.78 s, peak 55.1 MiB ws / 45.3 MiB private, read 2.2 MiB, wrote 0.1 MiB, file 0.07 MiB
```

Program sizes on disk (debug build, not printed by the tool, read from the files): `elara.exe` 24.5 MiB (25729024 bytes), `elara-cli.exe` 15.4 MiB (16140800 bytes).

No app scenario finished: start and quit, open the large song (first track, all tracks), and the held scenarios (empty window, large song idle, playing) have no figures.

## What the numbers say

Peak memory per MiB of input:

- Import huge MusicXML: 194.5 MiB peak / 19.6 MiB of input = 9.9 MiB per MiB. The recorded release figure for the 73 MiB song is 412 / 73 = 5.6; the debug heap adds to every allocation, so the two are not the same measure.
- Import huge MIDI: 125.9 / 0.7 = 180 MiB per MiB.
- Open huge .elara: 129.3 / 0.26 = 497 MiB per MiB of file. The file is deflated JSON of a song that repeats itself, so this ratio says more about the compression than about the reader; against the song in memory it is the model plus the JSON being read.

Processor seconds divided by wall seconds:

- Import huge MusicXML: 36.47 / 6.31 = 5.8.
- Import huge MIDI: 58.02 / 7.81 = 7.4.
- Open huge .elara, save again: 1.81 / 1.78 = 1.0.
- Transpose 20 times: 9.45 / 18.70 = 0.5 (half the wall time is not processor time; with 843.7 MiB private and 1.9 GB of free memory, paging is the likely cause, not confirmed).
- Export MusicXML: 3.09 / 2.48 = 1.2.
- Export MXL: 4.39 / 3.89 = 1.1.
- Export MIDI: 17.62 / 3.96 = 4.4.
- Sequence: 8.72 / 2.48 = 3.5.
- Render large to audio: 205.77 / 45.45 = 4.5.
- One track as PDF: 1.78 / 0.77 = 2.3.

Bytes read and written against file sizes:

- .elara read: 0.3 MiB read / 0.26 MiB file = about 1.2, at the one-decimal precision of the tool: read once.
- .elara written: 0.3 / 0.26 = about 1.2: written once.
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
| CLI open huge .elara, save again | 157 MiB ws, 180 MiB private | 129.3 MiB ws, 120.0 MiB private |
| CLI export MIDI | 157 MiB ws, 180 MiB private | 96.4 MiB ws, 87.1 MiB private |
| CLI sequence | 186 MiB ws, 183 MiB private | 96.4 MiB ws, 87.2 MiB private |
| CLI one track of large as PDF | 58 MiB ws, 62 MiB private | 55.1 MiB ws, 45.3 MiB private |
| Import huge MusicXML (73 MiB) | 412 MiB peak | 194.5 MiB ws, 185.1 MiB private |
| Export .mxl | 373 MiB committed | 142.6 MiB ws, 132.8 MiB private |
| elara.exe | 8.7 MiB in the package | 24.5 MiB (debug) |
| elara-cli.exe | 3.1 MiB in the package | 15.4 MiB (debug) |

## Limits of this measurement

- One run per scenario: no spread, no median.
- The machine was also doing light file reads at the same time, was in desktop use, and had 1.9 GB of memory free out of 31.7 GB; the transpose scenario in particular may have been paging.
- Debug build of 2026-11-27, not the current commit and not optimised: its timings say nothing about a release build.
- Generated songs rather than real ones, and smaller than the defaults (`--measures 200 --huge-measures 400`).
- Cut by the deadline: the release build (stopped at step 77 of 276 after 267 s); every app scenario; the results table, the song summary and the program sizes that `usage.py` prints at the end; the JSON output.
