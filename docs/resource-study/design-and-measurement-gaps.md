# Design across layers, and what the measurements do not yet see

Part of the resource study of 2026-12-01 (see `README.md` in this folder); a static reading of `main` at `fe95d67`; numbers quoted from `docs/performance.md` are marked recorded, the rest are estimates.

## How this area uses the machine today

Processor. Idle is recorded at 0.0 % of a core, on the welcome pane and with
the large song open. Playing the large song is recorded at 9.0 % of a core
with the built-in synthesizer, 14.9 % with the included guitar SFZ and 16.7 %
through MuseScore General. Work leaves the interface thread through two
pools that do not know each other. Qt's global pool runs the layout lane, the
sequence lane, each page paint, the recovery copy and the opening of the
audio device. Core's `WorkerPool` (cores - 1 threads, asleep on a condition
variable) runs what `forEachIndex` hands it: the layout and the sequence both
fan out to it, and the calling thread takes jobs too. The page painter does
not fan out: one page is painted by one thread. Saves and exports each have a
queue of one thread. The timers of the audio controller stop by themselves:
the 16 ms transport timer stops in the first poll that finds nothing playing,
and the 50 ms poll runs only while a test tone sounds.

Memory. Recorded working set: 132 MiB on the welcome pane and 250 MiB with
the large song open and idle, both in a 1280 x 860 window. An older recorded
measurement in a 2880 x 1935 window gives 221 to 278 MB, of which about
100 MB is the graphics driver's. For one open song the app holds the edited
document and its history (capped at 256 MiB, ADR-0121), a few shared-pointer
copies of the song over shared measures, the sequence, up to six layout
memories (ADR-0175), and for each loaded page an image and then a texture.
Two of these have no bound in bytes: the layout memories (six views, whatever
their size) and the page textures (32 million pixels a page, no total).

Disk. A recovery copy is written by a worker after the first unsaved change,
never two at once. Nothing in this area writes more than that.

Measurement. `scripts/usage.py` starts a fresh process for each scenario,
uses one window size and one generated song, and takes one sample of memory
in the held window. It reports the peak of a smoke-test session, but not how
memory moves during one. It does not see memory after a song is closed or
replaced, growth over many edits, graphics memory, thread or handle counts,
wake-ups, or the time from a key to the frame that shows it. The benchmarks
time single functions. The roadmap's "Checks before 1.0" already asks for
the whole app measured under load, memory and latency included; the findings
below say what that measurement is missing today.

## Findings

| Id | Finding | Axis | Impact | Effort | Verdict | Where |
|---|---|---|---|---|---|---|
| DESIGN-4 | `usage.py` measures one fresh process and one memory sample per scenario | design | medium | M | confirmed | `scripts/usage.py:126` |
| DESIGN-5 | The latency of a keystroke from end to end is not measured | latency | medium | M | confirmed | `src/app/src/startup.cpp:2303` |
| DESIGN-1 | Layout memories are bounded by count, not bytes | memory | medium | M | partial | `src/app/src/score_document.cpp:122` |
| DESIGN-2 | Page textures have a cap per page and no total | memory | low | M | partial | `src/app/src/score_page.cpp:24` |
| DESIGN-3 | Qt's global pool and `WorkerPool` can run together | design | low | M | partial | `src/app/src/job_lane.hpp:48` |
| DESIGN-6 | Wake-ups while idle are not counted | cpu | low | S | partial | `src/app/src/audio_controller.cpp:33` |

### DESIGN-4 · `usage.py` measures one fresh process and one memory sample per scenario

Where: `scripts/usage.py:126` (the held window), `scripts/usage.py:527` to `562` (the app scenarios).

Axis, impact, effort, verdict: design, medium, M, confirmed.

Evidence:

```python
    if hold > 0 and hold_seen.wait(timeout) and (not WINDOWS or proc.poll() is None):
        settle = hold / 2
        span = max(hold - settle - 0.5, 0.5)
        time.sleep(settle)
        if WINDOWS:
            handle = int(proc._handle)  # noqa: SLF001 - the process handle Popen holds
            cpu0, t0 = _cpu(handle), time.perf_counter()
            time.sleep(span)
            cpu1, t1 = _cpu(handle), time.perf_counter()
            memory = _memory(handle)
```

Why it matters: every app scenario starts the program, opens one generated
song once, samples the working set and private bytes once, and quits. Nothing
recorded says whether memory comes back after a song is closed or replaced
(history, layout memories, sequence, textures), whether it climbs over an
hour of edits, view changes and undo, or whether threads and handles pile up.
The generated song has no lyrics, chord diagrams, bends, repeats or drums, so
a real imported file is not measured either. The one growth figure recorded
is the CLI transposing the huge song 20 times (391 / 397 MiB, recorded).

Proposal: let the app print `mark: <name>` lines as it prints `hold:` today,
and let `usage.py` sample working set, private bytes, handle count and thread
count at each mark. Add one smoke option that runs a cycle several times
(open the large song, edit, switch views, undo, go back to the welcome pane,
open the next file) with a mark per cycle. Accept a `--songs <folder>`
argument so the same scenarios run on the self-made Guitar Pro corpus.

How to measure it: the scenario is the measurement. Report private bytes,
threads and handles per cycle over 20 cycles (target: flat after the second
cycle) and private bytes after the last close against the welcome pane's
132 MiB (recorded).

Second reading: the script is as quoted. Two qualifications. The scenario
"smoke-test session on large song (edits, views, PDF, export)" already runs
edits and view changes in one process, but reports only its peak. And the
roadmap's "Checks before 1.0" already lists the whole-app measurement as an
open task, so this finding gives that task its shape; it is not a new one.
No cost to a person is shown, only that one could hide: impact lowered from
high to medium.

### DESIGN-5 · The latency of a keystroke from end to end is not measured

Where: `src/app/src/startup.cpp:2303` (what the smoke test reports), `docs/performance.md` section "Switching tracks".

Axis, impact, effort, verdict: latency, medium, M, confirmed.

Evidence:

```cpp
        std::printf("pages kept: %d\n", ScorePage::keptCount());
        detail = QStringLiteral("%1 pages, %2 painted, %3 layouts")
                     .arg(score_->pageCount())
                     .arg(ScorePage::paintCount())
                     .arg(layouts_);
```

Why it matters: a keystroke is a chain. The command and the song copy run on
the interface thread (63 to 81 µs recorded for the copy). A layout runs on a
worker (0.48 ms for one track, 3.78 ms for all tracks, recorded). The result
is applied on the interface thread. A page is painted on another worker
(5.8 ms at 100 %, 18.3 ms at 200 %, 10.9 ms for the 20-staff page, recorded).
Then the texture is uploaded and a frame is shown. A full sequence of the
song runs beside it (22.3 ms recorded). Each part is recorded; their sum, the
waits between threads and the effect of fast typing on the lanes are not.
Switching tracks was measured once by hand with the QML profiler, where a
hidden cost of two vsyncs (32 ms, recorded) was found: the kind of cost only
an end-to-end number shows.

Proposal: a smoke option that types a number of notes at a fixed pace on the
large song and stamps each one: key delivered, layout applied, the frame that
shows the caret's page. Print the median, the 95th percentile and the worst,
in milliseconds, on one line that `usage.py` reads like `hold:`. Run it for
one track and all tracks, idle and playing.

How to measure it: the new scenario, three runs, the median of each figure.
A limit such as a 95th percentile under two frames belongs in the roadmap
once the first number exists.

Second reading: the smoke test prints counts only, as quoted, and the lane
counters (asked, run, skipped, stale) are already printed just below, at
`startup.cpp:2313`, so the proposal need not add them. Nothing in `src`
listens to `frameSwapped` today. The recorded parts add up to well under one
frame for one track on the reference machine (estimate: about 7 ms before
the frame), so a person there likely feels nothing; the gap matters for
all-tracks views and slower machines. Impact lowered from high to medium.

### DESIGN-1 · Layout memories are bounded by count, not bytes

Where: `src/app/src/score_document.cpp:122` (the bound), `:130` (letting a view go), `:93` (what a memory holds).

Axis, impact, effort, verdict: memory, medium, M, partial.

Also reported as LAYOUT-2 in `notation-layout.md`.

Evidence:

```cpp
    static constexpr std::size_t kMost = 6;
```

```cpp
            if (kept_.size() >= kMost) {
                kept_.pop_back();
            }
            kept_.insert(kept_.begin(), Kept{view, std::make_unique<LayoutMemory>()});
```

```cpp
struct LayoutMemory {
    notation::ViewLayout layout;
    /// The song `pages` are the layout of; empty until a layout succeeds.
    std::shared_ptr<const core::Song> song;
    std::shared_ptr<const std::vector<notation::DisplayList>> pages;
```

Why it matters: each memory holds the systems of a view and its pages, so
the geometry twice. Recorded: the pages of one track of the large song hold
2.9 MB, those of all 20 staves 34.7 MB. A person who reads the whole score
and a few single tracks keeps about 70 MiB for the full score and about
6 MiB for each track (estimate: twice the recorded pages). The worst case is
six views of all tracks (three kinds of view, on pages and continuous): about
400 MiB for the large song (estimate), more than the 250 MiB the app holds
with it open (recorded). Each memory also keeps the song it last laid out
and the song it last checked. A view not shown again pins every measure
edited since, outside the history's cap; after an edit of the whole song that
is one whole song for each such view.

Proposal: measure first. If the all-tracks figure is as estimated, give the
memories a budget in bytes, counted by capacity as the 2026-11-26 row does,
and let the views used longest ago go past it, always keeping the one shown.
A lighter step for views not shown is to keep the systems and drop the pages
and the two songs.

How to measure it: a smoke step that shows each of the six all-tracks views
in turn and then holds, as a `usage.py` scenario; compare the held private
bytes with "large song open and idle". Add a memory row to the benchmarks for
the bytes of a view's systems beside the bytes of its pages.

Second reading: the code is as quoted. Four things change the finding.
First, ADR-0175 took this cost knowingly ("about 2 MiB a view of one track
... more for every track at once"); what it did not record is the all-tracks
figure. Second, the worst case needs all six kept views to be all-tracks
views of a 20-track song, which few people will do: impact lowered from high
to medium. Third, the memories are the layout worker's state, not the
interface thread's (`layOut` runs on the layout lane and holds them through
a shared pointer), so any trimming must happen inside a layout job, where one
job runs at a time. Fourth, dropping the pages of a view not shown gives up
part of ADR-0175: coming back would lay the view out from its systems and
find the page issues again (1.3 ms for 72 pages, recorded) where today it
returns the same pages with nothing done. That is a change to an accepted
decision and needs the measurement behind it.

### DESIGN-2 · Page textures have a cap per page and no total

Where: `src/app/src/score_page.cpp:24` (the caps), `:153` (the paint), `src/app/qml/ScoreView.qml:797` (the pages kept loaded).

Axis, impact, effort, verdict: memory, low, M, partial.

The same cap as PAINT-1 in `app-painting-and-idle.md`, which proposes bands
of a page as the way to bound it.

Evidence:

```cpp
constexpr double kMaxSide = 8192.0;
constexpr double kMaxPixels = 32.0 * 1024 * 1024;
```

```cpp
    whenDone(QtConcurrent::run([page = std::move(page), scale, ratio, colours = colours_] {
                 return ScoreDocument::painter().render(*page, scale, ratio, colours);
             }),
```

Why it matters: each loaded page is painted on a worker into a 32-bit image,
held until the render thread makes a texture of it. Recorded: about 8 MB a
page in a 2880 x 1935 window. The cap is 32 million pixels, 128 MiB a page,
and no total across pages. The view keeps loaded the pages in it and those
within one view height either side, so at a high zoom, where a page is
taller than the view, that is two or three pages. At the cap that is 250 to
400 MiB of textures (estimate), and while they are painted again (zoom,
theme, pixel ratio) the new image and the old texture of each exist
together. Textures live in driver or video memory, which the working set and
private bytes of `usage.py` see only in part. No setting releases them when
the window is minimised.

Proposal: measure before changing anything. If the figure is too high, make
the budget a total across the loaded pages instead of one per page. Painting
the pages one after the other would lower the transient, but only above a
size: at usual sizes painting them together is what shows a new view fast.

How to measure it: a `usage.py` scenario with a 3840 x 2160 window and a
zoom option on the large song, all tracks, held; add the per-process video
memory counter of the system to the held window; let the app print, on
`--hold`, the pages loaded and the bytes of the textures it made.

Second reading: the code is as quoted and the loaded range is as described
(`Loader` at `ScoreView.qml:876`). Two corrections. The claim that this is
measured only at 1280 x 860 holds for `usage.py`, but `docs/performance.md`
records a 2880 x 1935 window too (221 to 278 MB, about 8 MB a page), and
judged 8-bit page images not worth doing at those sizes. And the cap is
reached only at a zoom far above reading size, so the 250 to 750 MiB of the
first reading is a ceiling, not a usual state. Impact lowered from medium to
low; what remains is a missing measurement at a large window and a high zoom.

### DESIGN-3 · Qt's global pool and `WorkerPool` can run together

Where: `src/app/src/job_lane.hpp:48` and `:90`, `src/core/src/parallel.cpp:27`, `src/app/src/score_page.cpp:153`.

Axis, impact, effort, verdict: design, low, M, partial.

CORE-4 in `core-model-and-history.md` covers the thresholds of the same pool.

Evidence:

```cpp
    explicit JobLane(QObject* context, std::function<void()> busyChanged = {},
                     QThreadPool* pool = QThreadPool::globalInstance())
```

```cpp
    static WorkerPool pool(std::max(1U, std::thread::hardware_concurrency()) - 1);
```

Why it matters: after an edit the layout job and the sequence job each start
on a thread of Qt's global pool and both fan out to `WorkerPool`; each loaded
page then paints on the global pool. Neither pool knows the other. On a
machine of four cores an all-tracks edit can ask for about eight threads for
some tens of milliseconds (estimate: three pool threads, the two calling
threads, two or three page paints), while the audio thread plays. No number
is recorded for this. Results are the same on any number of threads.

Proposal: do nothing until it is measured. If the measurement shows late
frames or audio underruns on few cores, the smallest step is a cap on how
many pages paint at once. No scheduler.

How to measure it: the playing scenario of `usage.py` with a smoke option
that types notes during playback and the process limited to four cores;
record underruns, the peak thread count and the keystroke latency of
DESIGN-5.

Second reading: the code is as quoted, and the sequence fans out to
`WorkerPool` as well as the layout (`src/audio/src/sequence.cpp`). The first
reading's figure of 23 + 24 runnable threads does not hold: Qt's pool starts
a thread only for a job handed to it, and the jobs are the two lanes and a
few page paints, so the excess over the cores is about five threads, not a
second full pool. The page painter does not fan out, which the first reading
left open. `threadsFor` also limits the fan-out by the size of the work, so a
one-track edit uses few threads. No cost to a person is shown: impact lowered
from medium to low, and the proposal reduced to measuring first.

### DESIGN-6 · Wake-ups while idle are not counted

Where: `src/app/src/audio_controller.cpp:33` to `38` (the timers), `:423` and `:1001` (where they stop).

Axis, impact, effort, verdict: cpu, low, S, partial.

Evidence:

```cpp
    pollTimer_.setInterval(50ms);
    connect(&pollTimer_, &QTimer::timeout, this, &AudioController::pollPlayback);
    // About one screen refresh: the cursor follows the position.
    transportTimer_.setInterval(16ms);
    transportTimer_.setTimerType(Qt::PreciseTimer);
```

```cpp
    if (!playing) {
        transportTimer_.stop();
    }
```

Why it matters: idle is recorded at 0.0 % of a core over 4.5 s. That figure
cannot tell no wake-ups from tens of them a second, and on a laptop the
second keeps a core out of its deep sleep. There is no held scenario for a
minimised window, for the app after playback has stopped, or for the audio
device left open with nothing playing.

Proposal: count instead of guessing. During `--hold` the app counts the
wake-ups of its event loop and the frames shown, and prints them; `usage.py`
adds both, per second, to the held columns. Add held scenarios after a seek,
after playback stops and with the window minimised. Change only what the
count shows above zero when nothing moves.

How to measure it: the held scenarios with the new columns. Expected, idle
and minimised: no frames and under one wake-up a second.

Second reading: the timers the first reading could not follow do stop. The
transport timer is started by `playLoaded()` and `seek()`, and `seek()` polls
at once, so a seek while nothing plays stops it in the same call (`:388` to
`:389`, `:423`). The 50 ms poll starts only for a test tone and stops when
the tone ends (`:996`, `:1001`). The tuner's 30 ms poll starts and stops with
the tuner. So no timer of this area runs while idle, and the finding is only
the missing count. The line reference moved from 36 to 33.

## Already solved

- `WorkerPool` threads sleep on a condition variable and are started once (`src/core/src/parallel.cpp:51`, ADR-0053): recorded 27 µs for a parallel call of 64 empty jobs.
- Idle processor use is recorded at 0.0 % of a core, on the welcome pane and with the large song open.
- The transport timer and the playback poll stop by themselves when nothing plays (`src/app/src/audio_controller.cpp:423`, `:1001`).
- The undo history is capped by bytes (256 MiB, ADR-0121): recorded 1151 MB down to 404 MB for 20 transposes of the whole huge song.
- The copies of the song the app holds are shared pointers over shared measures: a copy is recorded at 63 to 81 µs.
- Layout memories start again when another song is opened (`src/app/src/score_document.cpp:409`, `:1560`) and are limited to six views (ADR-0175).
- `JobLane` runs one job and keeps only the newest request waiting, so a burst of edits runs two layouts, not one per key (`src/app/src/job_lane.hpp:53`).
- A page whose geometry, scale and colours did not change keeps its texture after an edit elsewhere (`src/app/src/score_page.cpp:142`), and a page out of any window does not paint (`:128`).
- Only the pages in the view and within one view height of it are loaded (`src/app/qml/ScoreView.qml:797`, `:876`), and the image is let go once the texture is made (`src/app/src/score_page.cpp:188`).
- The player's retired sequence is tidied from the control thread on each transport poll (`src/app/src/audio_controller.cpp:405`), not by the audio thread.
- The recovery copy is written by a worker after the first unsaved change, not at every edit, and never two at once (`src/app/src/score_document.cpp:922` to `937`).
- Saves and exports run in their own queues of one thread, in order, off the interface thread (`src/app/src/score_document.cpp:637`).
- Tracks share one loaded SoundFont (ADR-0146): recorded 560 to 379 MiB working set while playing through MuseScore General.

## Measured on 2026-12-01: what the measurement could not see

DESIGN-4, DESIGN-5 and DESIGN-6 are measured now: the app counts and times what a check asks of it (ADR-0214), and `scripts/usage.py` reads it.

### How it was taken

- Machine: the reference machine of `docs/performance.md`.
  - AMD Ryzen 9 5900X, 24 threads, 32 GB.
  - Radeon RX 6800 XT, 3440 x 1440 screen.
  - Windows 11 Home 10.0.26300.
- Build: the release package (`release` preset) of the branch that adds the hooks, at bffd7a92: `main` at e699ed09 with the hooks.
- Command line, from 21:54:51 to 22:04:10 UTC:

```
python scripts/ghostnote.py usage --no-package -- --only "app:" --json usage.json
```

- Settings: the defaults.
  - Three runs per scenario, one for each cycles scenario.
  - The app held 10 s, in a 1280 x 860 window on the real screen.
  - 40 notes typed, one every 200 ms.
  - 20 cycles.
  - The large song: 20 tracks of 500 measures, 120624 notes. The huge one: 1500 measures, 360032 notes.
  - The Guitar Pro corpus: `tests/corpus/gp`, 16 songs.
- The measurement lock was held. The run waited until no build or test of other work was running.

### A key to its frame (DESIGN-5)

The app types a fret at the caret (a digit, then the right arrow) every 200 ms. Each note is timed from its key to the layout that holds it, and to the first frame swapped once no page is left painting. Milliseconds, the median of three runs of 40 notes:

| Large song | Notes shown | Key to layout: median, 95th percentile, worst | Key to frame: median, 95th percentile, worst |
|---|---|---|---|
| one track, idle | 40 of 40 | 9.2, 11.4, 53.4 | 31.0, 40.3, 234.4 |
| one track, playing | 40 of 40 | 8.7, 12.8, 53.7 | 27.7, 39.0, 241.6 |
| all tracks, idle | 40 of 40 | 25.0, 31.5, 37.3 | 59.3, 72.1, 165.3 |
| all tracks, playing | 40 of 40 | 21.2, 28.5, 35.6 | 56.3, 64.5, 171.8 |

- On one track a note is on the screen about two frames after its key (60 Hz), on all tracks three to four. The layout takes about a third of it.
- The rest is the page's paint and the frames waited until it is swapped. The study added up the parts it had recorded to about 7 ms before the frame; from key to frame it is 31 ms.
- Playing does not slow typing.
- The 95th percentile stays within 13 ms of the median. The worst, 165 to 242 ms, is one note in forty; which one has not been looked at.

### Use over cycles (DESIGN-4)

In one process, each cycle opens the next song and types three notes. It then shows tablature, notation and both, all tracks, the continuous view and pages again, undoes everything and closes the song. The counters are read once each step has settled.

| Cycles | Start | After cycle 1 | After cycle 2 | After cycle 11 | After cycle 20 | Cycle 2 to cycle 20 |
|---|---|---|---|---|---|---|
| Guitar Pro corpus: private MiB | 131.9 | 248.8 | 273.8 | 288.2 | 289.2 | +15.4 |
| Guitar Pro corpus: threads, handles | 37, 1855 | 38, 1879 | 39, 1880 | 39, 1879 | 36, 1879 | -3, -1 |
| generated songs (large and huge in turn): private MiB | 134.3 | 310.0 | 397.9 | 675.5 | 438.6 | +40.7 |
| generated songs: threads, handles | 37, 1857 | 65, 1920 | 66, 1921 | 67, 1924 | 63, 1924 | -3, +3 |

- **On the Guitar Pro corpus, nothing grows past cycle 11.** Private bytes stay between 287.7 and 289.2 MiB from cycle 11 to cycle 20. GDI and USER objects stay at 28 and 48 to 49 from the first cycle on.
- **On the generated songs, memory does not climb, but it is not given back.**
  - After a song closes the app holds 411 to 466 MiB, or 661 to 701 MiB after six of the twenty cycles, with no trend over the cycles.
  - It is about 300 MiB above its 134 MiB at start.
  - Where that memory is held has not been traced: the heap keeping what was freed, the QML engine's objects not yet collected, or caches.
- Threads: 37 at start, about 65 once a large song has been laid out (39 with the corpus' songs), and 63 after the last cycle. They do not pile up.
- Handles, GDI and USER objects: flat.

### Wake-ups and frames while idle (DESIGN-6)

Counted over the hold's second half. The share of a core and the switches cover all threads; the wake-ups are the interface thread's event loop. Medians of three runs.

| Large song | CPU, % of a core | Wake-ups/s | Frames/s | Context switches/s | Threads |
|---|---|---|---|---|---|
| welcome pane, idle | 0.00 | 0.4 | 0.0 | 165.3 | 36 |
| open, idle | 0.00 | 0.4 | 0.0 | 165.3 | 65 |
| open, window minimised | 0.00 | 0.4 | 0.0 | 165.3 | 62 |
| after 3 s of playback, stopped | 0.00 | 0.8 | 0.0 | 265.8 | 68 |
| playing, built-in synthesizer | 8.68 | 249.8 | 62.4 | 1408.0 | 69 |
| playing, window minimised | 0.69 | 125.6 | 0.0 | 405.5 | 63 |

- **Idle, the app is quiet: 0.4 wake-ups a second and no frames**, under the one a second the finding expected. The hold's own timer is among the wake-ups counted.
- **The context switches outside the event loop do not stop.** They are 165 a second while idle and minimised. On the offscreen platform (no graphics device) they were none in a trial on the debug build, which points at the graphics stack's threads. Not traced further.
- **After playback stops, 100 switches a second more go on.** That points at the audio device, which stays open after playing, but no processor time shows over the hold.
- **The share of a core while playing varies from run to run.** The built-in synthesizer took 8.7 % here, 4.9 % in the whole run of `measurements.md` an hour before, and 9.0 % recorded on 2026-11-27.
- **Minimised while playing, nothing is drawn.**
  - The processor share falls from 8.7 % to 0.7 % of a core: most of what playing costs is drawing the cursor's frames.
  - The transport timer still wakes the event loop 125 times a second.
