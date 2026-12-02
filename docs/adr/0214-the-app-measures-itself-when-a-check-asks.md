# 0214. The app measures itself when a check asks

- Status: Accepted
- Date: 2026-12-01

## Context

`scripts/usage.py` runs the packaged programs as a person would and reads
what the system says of the process: its processor time, memory and bytes
read and written. The resource study of 2026-12-01 named what that cannot
see (`docs/resource-study/design-and-measurement-gaps.md`):

- the time from a key to the frame that shows its note (DESIGN-5);
- whether memory, threads and handles come back after songs are opened,
  edited and closed many times (DESIGN-4);
- how often the app wakes up and draws while nothing moves (DESIGN-6).

From outside the process, the first and the last need tools of each system:
event tracing, `perf`, or driving the window by accessibility. Those are
heavy, differ by system, and cannot run in CI. A profiling build would
measure something other than what ships. The app already prints lines for
the checks (`hold:`, `smoke-test:`), and `usage.py` reads them.

## Decision

1. **Hooks in the app, made only when a check option asks for them.**
   `src/app/src/measuring.hpp` holds them:
   - `--hold` counts, over its second half, the event loop's wake-ups and
     the frames swapped, and prints them. A wake-up is counted as the loop
     goes back to sleep (the dispatcher's `aboutToBlock`): its `awake` comes
     twice for each on Windows.
   - `--stop-after` and `--minimised` hold the app after playback stopped and
     with its window minimised.
   - `--type-notes` types frets at the caret.
   - `--cycles` opens, edits, shows, undoes and closes songs in turn. At
     each step it prints a `mark:` line, then keeps still half a second
     while the script reads the process.

   A run without these options creates none of it.
2. **A key is pressed as the system would press it**, through Qt's
   `qt_handleKeyEvent`, so the whole path from the window's key event is
   timed. Its note counts as shown on the first frame swapped after a
   synchronisation that saw the new layout applied and no page left
   painting. For that, `ScorePage` counts the pages being painted: an
   atomic increment and decrement per paint, the only cost every run pays.
   A page deleted while it paints takes its count back.
3. **The script reads the process at each mark**: threads, handles and
   each thread's context switches on Windows (`NtQuerySystemInformation`,
   `GetGuiResources` for GDI and USER objects) and on Linux (`/proc`);
   nothing on macOS. Over a span, the switches are diffed thread by thread,
   each known by its id and the time it started. A thread that started
   counts all of its own, and one that ended takes its last ones with it.
4. **What the app prints is one line per result**, which `usage.py` parses
   into tables, so the release package a person installs is what is
   measured.

## Consequences

- Latency, growth over cycles and wake-ups have numbers on the release
  package, taken by `python scripts/ghostnote.py usage`. CI runs each hook
  once on the offscreen platform (`app.hold`, `app.hold_after_playback`,
  `app.type_notes`, `app.cycles`).
- The key-to-frame time ends at the swap. What the compositor and the
  screen add after it is not counted.
- The wake-ups counted include the one in which the count starts: at least
  one per hold.
- A minimised window behaves differently only on a real screen, so those
  scenarios mean something only when `usage.py` runs without `--offscreen`.
- New hooks follow the same rule: made only by an option that a check
  passes, and printed as a line that `usage.py` reads.
