# 0264. READMEs held to what the code declares

- Status: Accepted
- Date: 2026-12-02

## Context

The READMEs copy what the code declares, and nothing checked the copies. The
app's command line summary named 24 of its 37 options (`--hold-still`
appeared nowhere). The synopsis of `ghostnote-cli` lacked `--from` and
`--max-bytes` of `edit` and `find`, and `--strip-height` and `--metadata` of
`render`. Of the 98 forms the edit steps declare (ADR-0218), 20 were written
in the README in words of their own (`tempo-gradual <m> on|off`, `pitch <C..B>
[add]`, `effect <name>`). The steps column of `app-commands` (ADR-0233) was
checked by its verbs only, and named four steps as `repeat <m> ...`. And
`tests/cli/test_edit_steps.cpp` kept a third copy of the 98 forms, written to
hold them while candidate 7 moved them.

Candidate 14 of the second pass of `docs/architecture-review.md`.

## Decision

- **The CLI's README is held by a case**, `cli.readme_names_what_is_declared`
  (`tests/cli/readme_names.py`): every subcommand `--help` lists is in the
  synopsis at the README's top, with every option its own `--help` lists, and
  every form `edit --help` lists is written out in backticks, wherever the
  README's lines wrap.
- **The app's README is held by a test** in `tests/app/test_command_line.cpp`:
  every option `declareOptions()` puts in the help is in the summary that
  opens the section "Command line".
- **A step the `app-commands` table names is a declared form**, written as the
  form is or with some of its values given: a word among a value's choices
  (`measure-spacing <m> none`), a value of its own whose choices are among
  them (`<volume|pan>` of `<volume|pan|program>`), a value it names
  (`feel <m> <feel>`), a group left out or kept; never `...` for what is left
  out.
- The copy of the forms in `test_edit_steps.cpp` is gone: the README now
  holds each form's words, and the tests of the sections hold their order.

## Consequences

- A new option, subcommand or step form fails a test until the README says it,
  in the words the code declares.
- What the README says of each option and step beyond its name is still read,
  not checked.
- The checks cost nothing at run time; the figures are in
  `docs/performance.md`.
