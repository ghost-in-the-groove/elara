# 0218. The edit steps declared in one table

- Status: Accepted
- Date: 2026-12-01

## Context

`ghostnote-cli edit` runs steps written as words (`"repeat 1 end 3"`), parsed and
run in the `ghostnote_cli_steps` library so that tests run them against a song
without the executable. Seen from outside the library is deep: `runStep()`
and `stepForms()` against some 1400 lines. Inside, a step lived in several
places: its form in a list for the help, a branch in one of three `if`/`else`
chains (101 comparisons of the verb), and a check that a verb is known going
through the list apart from the branches (candidate 7 of
`docs/architecture-review.md`).

More steps are coming, and more readers of them: the piano roll's gestures and
the mixing effects each get a step, and the chat's `edit` tool takes the steps
and builds its tool list from their declarations (`docs/chat-study.md`). Two
rules bound where the steps may live: `src/core` uses nothing but the standard
library, while the step `lock-breaks` lays the song out with `ghostnote_notation`;
and the app may not include `src/cli` (`CONTRIBUTING.md`,
`scripts/verify_architecture.py`).

## Decision

1. **One table declares every step**, `kSteps` at the end of
   `src/cli/src/edit_steps.cpp`, in the order the help lists them. A row holds
   the step's verb, its forms as the help shows them (one, or two when the
   step has a second shape such as `repeat <m> none`), and the function that
   reads its words and runs it. The help (`stepForms()`), the refusal of an
   unknown verb and the dispatch all read the table; a static check refuses a
   verb declared twice and a form that does not start with its row's verb.
2. **What a step reads is the shape of its function.** There are five kinds,
   and the dispatch gives each what it reads and does the rest:
   - *reads the song*: returns the edit the step makes, null when the song
     has what it names already; the dispatch executes it;
   - *reads the run*: the same, given also what a run carries (`StepState`:
     the clipboard, the songs open beside the one edited, the music font, the
     reports);
   - *reads the caret*: given the session's caret, input duration and typing
     mode, returns what typing there enters; the dispatch enters it as the
     app's keys do, with the refusals of ADR-0180;
   - *changes the session*: the caret, the voice, the input duration, the
     typing mode (ADR-0127); `drum` also enters a drum note, at the lane it
     moves the caret to, as the caret steps do;
   - *changes the history*: undo, redo, save.
   A step of the first three kinds cannot read what its kind is not given,
   and the compiler says so; the last two are given the document itself.
3. **The table stays in `ghostnote_cli_steps`**, a library of `src/cli` that uses
   `ghostnote_core` and `ghostnote_notation` only. Not in core, which may not use
   notation, and whose model the steps drive from outside, as the CLI does.
   Not in a module of its own: the library is one already, the one the chat
   study names. It depends on nothing of the executable (CLI11, the JSON
   writer, `ghostnote_io`, `ghostnote_audio`), so that the app can link it.
4. **The library's interface does not change**: `runStep()`, `stepForms()`,
   `StepState` and `StepSyntaxError`. The table is private to it. What a later
   reader needs of the declarations (the forms by section for the chat's
   grammar, each step's kind) is added to that interface by the task that
   needs it.
5. **The app links the library when it first runs steps** (the chat's `edit`
   tool), and no other part of `src/cli`. That task adds the rule to the guard
   and the module table, and sends through the run's state the two warnings
   the library still writes to standard error (nothing at the caret takes an
   entry; syllables of a verse dropped). Gestures in the app keep calling
   core, as the steps do, so the step a gesture gets tests the same core edit
   (ADR-0003).
6. **What a step reports stays a field of `StepState`** (`cleared`,
   `restsFilled`, `fretted`), printed by the `edit` subcommand. Three steps
   report, tests read the fields, and the JSON keeps the typing mode among
   them; a generic report would cost a variant and its writers for three
   cases.

## Consequences

- A new step is a function and a row in the table, with its form in
  `src/cli/README.md` and its cases in `tests/cli/cases/`. A step that reports
  still adds a field to `StepState` and its two writers in `edit_commands.cpp`.
- Dispatching a step costs one search for its verb among 91 rows and one call,
  and allocates nothing more than before; before, the verb was checked against
  the 96 forms, then compared along the chains.
- The help lists the same forms in the same order, and every step reads its
  words, fails and runs as before: the characterization tests in
  `tests/cli/test_edit_steps.cpp` and the `edit` cases pass unchanged.
- The file grew by some 300 lines: a signature and a comment per step, and the
  table.
