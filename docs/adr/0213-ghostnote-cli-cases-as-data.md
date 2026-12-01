# 0213. The ghostnote-cli cases are data

- Status: Accepted
- Date: 2026-12-01

## Context

ADR-0003 gives every feature a `ghostnote-cli` subcommand and tests that drive it.
Those end-to-end tests were written one by one in `tests/cli/CMakeLists.txt`:
501 pairs of `add_test` and `set_tests_properties`, each checked by a regular
expression over a line of JSON, escaped once for CMake and once for the
expression, with `FIXTURES_SETUP` and `FIXTURES_REQUIRED` names to pass files
from one test to the next and `WILL_FAIL` for the ones that must fail. Nearly
a third of the commits touched that file, and to write a case one had to know
all of CTest (candidate 1 of `docs/architecture-review.md`).

The mechanism also hid faults:

- CMake splits a string at `;` into a list, and CTest passes a test when any
  expression of the list matches. Three cases whose expression held a `;`
  checked only a piece of what they said.
- A test with an expression to match ignores the exit code, so the cases that
  look for an error message passed whatever code `ghostnote-cli` gave.
- An expression matches pieces of text in order, not the JSON: a number cut
  short or a field in another object could still match.

## Decision

1. **A case is a `[[case]]` table** in `tests/cli/cases/*.toml`: its `name`
   (the test is `cli.<name>`), the arguments of `ghostnote-cli` quoted as in a
   shell (`run`), the exit code it must give (`exit`: 0, 1 for an error, 2 for
   a bad argument), and what the output must hold:
   - `json` and `json_has`: JSON compared field by field. Objects may have
     more fields, and arrays have the same length and order. `json` is the
     whole of standard output; each `json_has` object is held by some object
     in it.
   - `stdout`, `stderr` and `output` (both, one after the other): regular
     expressions in Python's syntax, `.` matching newlines too.
   - `absent`: regular expressions the output must not match.

   A case may instead run a helper script next to the runner (`script`), or
   check a file an earlier case wrote (`read`, and its byte `size`).
   `{corpus}`, `{out}`, `{src}`, `{build}` and `{version}` stand for the
   folders and the version, and are matched literally in expressions.
2. **One runner, `tests/cli/cli_cases.py`**, reads the cases. When CMake
   configures, it checks every case (unknown keys, duplicate names, JSON that
   does not parse, expressions that do not compile) and writes one CTest test
   per case. `ctest -R`, the parallel runs and the fixtures work as they did,
   and a case that fails says what differs: the exit code, the expression, or
   the path of the first JSON field that differs. Its own tests are
   `cli.cases_runner`.
3. **Files pass between cases by name.** A case lists the files under `{out}`
   it `makes` for others, and a case that names one of them runs after it.
   `needs` names the fixtures set up outside the cases (the test instruments).
4. **TOML**, because Python reads it from its standard library (3.11, already
   the task runner's minimum), it keeps comments next to the cases they
   explain, and its literal strings need no escapes.
5. **JSON output is compared as JSON** (`json`, `json_has`). Expressions are
   for text output and for values that vary: paths, times, the last digits of
   a measurement.
6. **What is not a case stays in CMake:** the programs that write the test
   instruments, the import and render snapshots over the whole corpus
   (ADR-0003's reviewed files), the heavy-use script, and the files written
   when CMake configures.

## Consequences

- Adding or changing a case touches no CMake file: CMake configures again by
  itself when a case file changes.
- The 495 cases were converted by running each one first. Every old
  expression matched the output it was checking:
  - 126 expressions became JSON comparisons;
  - the rest stayed expressions, with only TOML's quoting;
  - 101 cases that only looked for an error message now also check its exit
    code;
  - the three expressions CMake had split are whole again;
  - `tune_rejects_other_files` named the corpus folder before the old file
    set it, so it ran on a path that does not exist and passed on any error;
    it now reads the corpus's `band.gp` and expects its error.
- Each case starts a Python process. The `cli.` tests took about 22 s instead
  of 15 s in the debug build on a 16-thread machine.
- `check_file_size.cmake` is gone: `read` and `size` do its work.
