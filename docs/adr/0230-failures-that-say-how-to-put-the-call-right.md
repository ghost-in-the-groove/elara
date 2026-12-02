# 0230. Failures that say how to put the call right

- Status: Accepted
- Date: 2026-12-02

## Context

The chat's tools are `ghostnote-cli` in another wrapper (`docs/chat-study.md`):
`read`, `edit` and `find` answer a model, which can only put a call right from
what the answer says. On 2026-12-01 `ghostnote-cli --json new song.ghost
--track guitar` failed with one line of text on standard error, under
`--json`, and named no preset; the presets were listed nowhere. A step with a
word missing said `note: missing argument 5` and not how the step is written,
which `edit --help` holds among 5 KB of other steps. A model that gets such an
answer guesses again, and every guess is a turn and its tokens.

## Decision

1. **With `--json`, a failure is one JSON object on standard output**, as any
   other answer: `{"error": {"message", "hint", "valid"}}`, and nothing on
   standard error. The exit codes stay what they were: 1 for a call that
   could not be done, 2 for a call written wrong. `--json` is read as soon as
   it is parsed, wherever it stands, so that a call the parser refuses fails
   as JSON too; `--help` stays help.
2. **`message`** says what went wrong, as the text did. **`hint`** says how the
   call is written, null when there is nothing more to say: for a step, its
   forms as the help lists them, then what else puts it right (`a tuning is a
   preset, or the open strings from the lowest...`); for a call the parser
   refuses, the command whose help shows the call; for a step not known, the
   command that lists the steps. **`valid`**, null when no name was wrong, holds
   the names allowed where the call gave another (every instrument preset,
   tuning preset, key, or word a step takes there), or, where they are many,
   the nearest of them: the steps a few letters away from an unknown verb.
3. Without `--json`, the same failure is text on standard error, the message
   first as before (`error: ...`), then `hint: ...` and `valid: a, b, c` when
   there are.
4. **Each place that refuses a name says what it allows**: a step's words
   through `StepSyntaxError`, which carries the names and a hint, and gets its
   step's forms from the steps' table (ADR-0218) as it leaves `runStep()`;
   the commands through a `Failure` (`src/cli/src/common.hpp`); the names
   themselves come from the model (`core::EnumNames`, the presets) or from
   the list the step reads, never from a second list of their own.
5. **Every name a command takes is listed by a command**: `tunings`,
   `instruments` (with the drum kit's pieces), `keys`, `font --glyphs`,
   `devices`, `midi-inputs`. The forms of the steps spell the words each step
   takes (`effect <tie|legato|...>`), and a step whose names are listed by a
   command says so in its hint (`ghostnote-cli instruments lists them`). A test
   tries every step with a word none takes in each of its first places and
   holds both: each name a failure allows is in the step's forms or listed by
   the command its hint names.

## Consequences

- A model, a script or a person sees in the failure what to write instead,
  and the chat's tools relay the parser's answer as it is.
- A new name the command line takes comes with its listing in the failure,
  through the list it is read from. A step whose words are free text (a
  title, a chord name) has none to give.
- `valid` can be long (the 30 keys: about 400 bytes); a list of more than a
  few dozen names gives the nearest instead and the command that lists them.
- A failure of the parser takes its message from CLI11, and the names of a
  choice it checks (`--view`) from that message's `not in {...}`.
