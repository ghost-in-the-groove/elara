# 0246. A measured start is a person's start

- Status: Accepted
- Date: 2026-12-02

## Context

The start-up recorded in `docs/performance.md` is one number for the whole
process: "start, show the welcome pane, quit", 1.6 s of wall time against
0.7 s of processor time. Nothing says where the rest goes (START-5 in
`docs/resource-study/startup-and-footprint.md`).

It is also not the start a person gets (START-2). Every check (`--hold`,
`--screenshot`, `--smoke-test`) leaves the settings of the person using the
machine alone, so it starts with `rememberSettings` off. That skips what a
real start does: reading the settings, restoring the window's state and the
sound of the last session. With no sound saved, the start opens the included
38 MiB SoundFont on a worker. A check cannot simply turn the settings on: it
would read and change the settings of whoever runs it, and its result would
depend on them.

## Decision

1. **The start is stamped at six moments.** Each stamp is one read of the
   steady clock: main entered, the application made, the engine about to
   load the window, the window loaded, its first frame swapped, and the
   SoundFont the start restores read, stamped on its worker when it is ready
   rather than when the interface hears of it, which is only after the first
   frame. Every run stamps the first four and the first SoundFont it
   reads; the first frame is stamped under `--hold`. `--hold` prints them as
   `start:` lines,
   in milliseconds from the process's creation, which the system tells on
   Windows, Linux (to its 10 ms clock tick) and macOS; elsewhere they count
   from main. The time before main is the loading of the program and its
   libraries.
2. **`--settings FOLDER` gives a run settings of its own**, in an INI file in
   that folder. With it, a check keeps `rememberSettings` on and starts as a
   person's start does, restoring the window's state and the sound. A check
   given its own settings never turns the update check at start on, so a
   measured start does not ask the network.
3. **`scripts/usage.py` starts the package as a person does, warm and cold.**
   - Warm: the package as the scenarios before it left it in the file cache,
     with the settings kept from one run to the next (the first run starts
     with none, as a first start after installing does).
   - Cold: each run starts from a fresh copy of the package that the file
     cache does not hold, with settings of its own, so that the SoundFont it
     restores is the copy's. On Windows the copy is written unbuffered
     (`robocopy /J`); on Linux it is copied and its pages dropped
     (`posix_fadvise`). On macOS there is no cold start: nothing drops the
     cache without privileges.

## Consequences

- START-5 has its split and START-2 its measured start; changes to the start,
  START-1 first, are judged against them.
- A stamp costs a read of the clock: four in every run, one more for each
  SoundFont opened and one for the first frame under `--hold`. The lines are
  printed only under `--hold`.
- The cold start is the first start of a freshly written copy. It cannot drop
  what the system keeps of its own libraries (the graphics stack's, for one),
  and what the system's malware scanner does with new files is part of it:
  closer to the first start after installing than to one after a restart.
- A check that writes the person's settings stays impossible: `--settings`
  is the only way for a check to keep settings at all.
