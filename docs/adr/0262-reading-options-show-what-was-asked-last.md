# 0262. Reading options show what was asked last

- Status: Accepted
- Date: 2026-12-02

## Context

Reading options (ADR-0256) read a text tab again on a worker and put the song
read in place as one undo step. What a song read from text keeps for that
lived in five members of `ScoreDocument` and three of its functions, tested
only through the window's document and its event loop. Read in the code, and
then shown by two tests, it had two faults:

- **A change made while a read ran was lost.** The dialog builds each request
  from the options the document shows, which were those of the song shown,
  not those of the read still running. A second change (the meter, after the
  beat's columns) asked for the song's options with only the meter changed,
  and the worker lane delivers only the newest request: the first change was
  gone. Choosing again the options in use while a read ran did nothing, so the
  read still running replaced the song with what was just taken back.
- **A new song kept the reading of the one before.** `newSong()` on the same
  document left the text, so Reading options read the old tab again in place
  of the new song.

Candidate 11 of the second pass of `docs/architecture-review.md`.

## Decision

- **Reading options show the options asked last**: those of a read that runs,
  else those the song shown was read with. A change made meanwhile builds on
  the one before, and both are read, as one step.
- **Asking again for the options the song was read with drops the read that
  runs**: the song stays as it is and adds no step.
- **A read that cannot be put in place gives back the options read with.**
- **A new song ends the reading**: nothing to read again, and a read of the
  song before is dropped.
- These rules live in `TextReadings` (`src/app/src/text_readings.hpp`, in the
  app's view library), with no Qt type besides the warnings' `QStringList`:
  `start()`, `ask()` (read, nothing, or drop), `failed()`, `replaced()` and
  `returnTo()` for undo and redo. `ScoreDocument` keeps the `QVariantMap` the
  dialog shows, the worker lane and the undo step.

## Consequences

- The rules are tested without the window (`tests/app/test_text_readings.cpp`),
  the two faults through the document (`tests/app/test_document_set.cpp`).
- An open song read from text keeps one more set of options, a few dozen
  bytes; deciding what to do about options asked takes nanoseconds against the
  read itself (`docs/performance.md`).
