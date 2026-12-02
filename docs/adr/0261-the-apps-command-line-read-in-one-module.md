# 0261. The app's command line is read in one module

- Status: Accepted
- Date: 2026-12-02

## Context

`main()` declared the app's 37 options and read them over 171 lines into the
28 fields of `StartupOptions`, with 14 ways out through `EXIT_FAILURE`. None of
it could be reached from a test: a rule between options was only met by
launching the app, and three of the error paths had a CTest case. The rule
"this run is a check" was written twice (in `main()` and in
`Startup::checking()`), and a third, wider list decided whether `Startup` ran
at all. An option touched up to nine places in six files.

Spread so, the rules had gaps that nothing reported:

- `--stop-after` and `--minimised` without a check were taken and never acted
  on: `Startup::tick()` stops before what measures.
- Six checks of `--smoke-test` without a file were picked by the first that
  matched: `--hold-still`, `--follow` and `--updates-from` were taken without
  `--smoke-test`, or with a file, and did nothing; with two of them, one ran in
  place of the other.
- The menus `--menu` takes were one list and the menus the smoke test closes
  before it clicks the score another, which lacked the layout menu.
- `--screenshot=shot.png` was not seen by the check made before the
  application exists, so the window rendered on a thread of its own, whose
  animations stall without a screen.

Candidate 9 of the second pass of `docs/architecture-review.md`.

## Decision

- **`src/app/src/command_line.hpp` reads the command line**, in the app's view
  library, which the app tests link:
  - `declareOptions(parser)` declares the options with their help, translated
    in the context `main` as before, from one table;
  - `readCommandLine(parser, current folder, application folder)` gives a
    `CommandLine` or the error to print after "ghostnote: ";
  - `readEarlyArguments(argc, argv)` reads what is needed before
    `QGuiApplication` exists, in both forms of an option.
- **A `CommandLine` answers what the app asks of it**:
  `StartupOptions::checking()`, `drivesWindow()` and
  `windowProperties(recovery folder)`, the window's initial properties.
  `main()` only acts on them.
- **The rules are the reader's, each with a test**: what measures needs a
  check; the smoke test's own checks need `--smoke-test` and no file, go one
  at a time and are resolved once into `StartupOptions::smokeCheck`, which
  `Startup` switches on; `--crash-after-recovery-copy` needs
  `--recovery-folder`; `--menu` takes the names of `menuNames()`, which the
  smoke test also closes.
- `StartupOptions` names the view as `notation::TrackView`, so that the module
  needs nothing of `ScoreDocument`; `Startup` turns it into the document's.

## Consequences

- A new option is a row of the table, its reading and its test in
  `tests/app/test_command_line.cpp`, and what acts on it.
- The error texts the CTest cases expect are the same; the combinations above
  are errors now, said before the window opens. Nothing in the repository
  passed one.
- The start is as fast as before; the figures are in `docs/performance.md`.
