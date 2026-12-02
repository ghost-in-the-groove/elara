# 0263. Values read from words once, `--measures` first and last

- Status: Accepted
- Date: 2026-12-02

## Context

`ghostnote-cli` reads the same values from words in a command's options and
in the words of an edit step: a time signature, a tuning, a key, a duration.
Each was read where it was needed. A time signature was read in five places
with three failures (with a hint in `new` and `import`, without one in
`meter`, `rests` and the `time` step); a tuning ("a preset, else open
strings") was written out twice in the `tuning` step beside the commands'
`tuningFromOption()`, and failed as "unknown tuning" in a command and "not a
tuning" in a step; a key and a duration failed with texts written twice. The
readers the commands shared lived in `common.cpp`, built into the executable,
outside the steps library, so the steps could not use them.

`--measures A B` meant the first and the last measure in `read` and `find`,
and the first measure and how many in `fretting`: the same words gave another
range.

Candidate 13 of the second pass of `docs/architecture-review.md`.

## Decision

- **`src/cli/src/values.hpp`, in the steps library**, reads each value once:
  `readTimeSignature()`, `readTuning()`, `readKey()` and `readDuration()` give
  the value or a `Failure` (ADR-0230) that says what was given, how such a
  value is written and, for a tuning or a key, the names allowed. A step
  throws it as a `StepSyntaxError`, which puts the step's forms first; a
  command prints it. `Failure` moved there from `common.hpp`.
- **`--measures FIRST LAST`, counted from 0, in every command that takes it
  from 0**: `readMeasures()` gives the range or says the song's measures, for
  `read`, `find` and now `fretting`.
- The failures read alike: "not a time signature: 6/7", "not a tuning: lute",
  "not a key: H major", "not a duration: 3", each with its hint.

## Consequences

- `fretting --measures 0 1` now names two measures where it named one; a call
  written for the first measure and a count is refused when it runs past the
  song, with the range the song has.
- What is left as it was: `render-audio --measures` counts from 1, as the
  window's playback does (the audio export work owns it), and the steps
  `transpose`, `fretting` and `copy` take `<m> <n>` as the first measure and
  how many, as their forms say, while `loop`, `lock-breaks` and `reset-layout`
  take `<first> <last>`.
- Reading a value costs what parsing it did; the figures are in
  `docs/performance.md`.
