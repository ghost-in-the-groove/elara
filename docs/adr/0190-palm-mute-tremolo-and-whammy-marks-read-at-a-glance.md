# 0190. Palm mute, tremolo and whammy-bar marks read at a glance

- Status: Accepted
- Date: 2026-11-28

## Context

Three of the technique lanes over the tablature (ADR-0012) were hard to read
at arm's length:

- **"P.M." and "let ring"** ran on as a line of 0.3-space dashes, thinner
  than any other line of the score, which read as dots, and ended in a hook
  0.4 spaces long that hardly showed. A run that went on over the end of a
  line was hooked there too, as if it stopped.
- **Tremolo picking** in its lane was the stem's slashes at 0.7 of their
  size with no stem: a single slash read as a dash, and two or three as an
  equals sign or as part of the "P.M." line under them.
- **Whammy-bar labels** were written left-aligned from each beat, the first
  of a run as "w/bar -1": on quarters and shorter beats a label ran into the
  next one ("w/bar -1-1/2"), and the depth stood over the start of the
  curve, not where the bar goes that far. ADR-0061 had accepted the
  crowding.

## Decision

- **"P.M." and "let ring" lines are dashed as octave lines are** (ADR-0089):
  dashes and gaps 0.4 spaces long, the octave line's thickness, through the
  middle of the capitals, and a closing hook down to the text's baseline,
  towards the staff. A run that the first beats of the next measure go on
  with is cut at the end of its line, without a hook; the next line writes
  the text again.
- **Tremolo picking in a lane is drawn as on a stem** (ADR-0101): the
  slashes, at 0.85 of their size, centred on a short upright stem 2.5 spaces
  long, so that one slash reads as a stem with a slash. The standard staff
  keeps its slashes through the notes' stems.
- **Whammy-bar labels keep clear of each other.** "w/bar" is a label of its
  own from the start of a run's first curve. Each depth is centred over the
  point where the bar first goes that far, moved right off the label before
  it (at least 0.4 spaces between labels). A depth that would have to move
  and only repeats the depth written before it in the run is left out; a new
  depth is always written. The curve stays as ADR-0061 draws it.

## Consequences

- The three marks read as their shapes, not as dashes, at the sizes the
  pages are read at; a palm mute's end shows where it is.
- A tremolo-picked beat raises the tablature's top lane by its stem.
- In a crowded run of equal dips some curves carry no number; they read as
  "the same as before", as a repeated dynamic is not written again.
- Tests: `notation.Tablature layout:` palm mute and let ring, the palm mute
  the next line goes on with, strums and tremolo picking, the whammy bar,
  and whammy-bar depths clear of each other; the render snapshots of the
  Guitar Pro corpus.
