# 0256. Reading options for text tablature

- Status: Accepted
- Date: 2026-12-02

## Context

Text tablature leaves much unsaid, so the reader guesses (ADR-0209,
ADR-0254): standard tuning when no letters or "Tuning:" line give one, 4/4
when no time signature is written, and the rhythm of a measure from its
spacing. Every guess is a warning, but a player who sees a wrong one had no
way to correct it short of editing every measure. The fix is usually one
fact the player knows and the text does not say: the guitar is in drop D,
the song is in 3/4, the tab gives a beat four columns. Telling it should be
as simple as the import was (open first, ask later) and should not cost the
edits made since.

## Decision

**Three reading options** (`io::TextTabOptions`) tell the reader what it
would otherwise guess:

- **Tunings**, each for the staves with as many strings as it has: the
  letters at the start of their lines and a "Tuning:" line are then not read
  for them. Staves of another size are read as before.
- **A time signature** for every measure: time signatures written in the
  text and what rhythm lines add up to are then not read.
- **The columns a beat takes** (1, 2, 3, 4, 6, 8, 12 or 16), which places the
  notes of a measure without a rhythm line where their columns say instead
  of guessing from the spacing. Some of the dashes before the first note may
  be padding (tabs put one or two after a bar line): as many as put the notes
  on the coarsest grid, and among those as leave the beats ending nearest the
  next bar line, so `|--0---3---5---3--|` is four quarters and
  `|----0---2---3---|` a quarter rest and three quarters. The notes go on the
  coarsest grid they lie on; with three or six columns a beat, what lies
  inside a beat is a triplet. A measure whose notes lie past its beats is
  still guessed from its spacing, said as before. A rhythm line that fills
  its measure still wins.

The default options guess everything, so every file reads as before; the
reader stays one pass over the lines.

**In the app**, a song read from text tablature (pasted, ADR-0255, or a
`.txt` file opened) keeps its text, and **Reading options** shows what it
was read with beside what was still guessed: a tuning for each size of staff
read ("As written" or a preset with as many strings), the time signature
("As written" or a common meter), and a beat's columns ("Guessed from the
spacing" or a count). It opens from Edit ▸ Reading options… and from "N
changes on import" in the status bar, where any other file still lists its
warnings alone. Each change reads the text again on a worker and puts the
song read in place as one undo step, "Reading options" (`core::ReplaceSong`,
which holds the song it replaced). The import warnings become what that
reading guessed; undo and redo give back the song, the options and the
warnings of the state they return to (kept by the revision each reading
starts at). Choosing the options already in use changes nothing.

**Edits made since are not carried over**: the song is read again from the
text, as the menu item's place under Edit and the undo step say; undo gives
them back. A song saved as `.ghost` and opened again has no text to read.

**`ghostnote-cli import`** takes the same options for a `.txt` file:
`--tuning` (a preset or open strings, repeated for staves of other sizes),
`--time` and `--beat-columns`; any other file refuses them with a hint.

## Consequences

- A wrong guess is one choice away, and the warnings say what is still
  guessed after it; nothing is asked before the song opens.
- The text is kept beside the song while it is open: a 3 MB tab adds 3 MB
  to a song of about 100 MB. Each reading again keeps the song it replaced
  in the undo history, measured as any other step's (ADR-0121).
- Choosing an option reads and lays out the whole song again; on a long tab
  that takes as long as opening it, on a worker, the song shown meanwhile.
  The reader with options is no slower: on the 3 MB tab of 20,000 measures
  (debug build) `ghostnote-cli import` takes 2.8 s and 99.6 MiB as guessed,
  2.5 s and 99.8 MiB with a beat of four columns, and 2.5 s and 99.5 MiB with
  all three options (placing by columns skips the spacing guess); trying each
  padding costs a few comparisons per note.
- Tunings with a capo, per-staff time signatures and spacing per measure are
  not options; the song's own editing covers them.
