# 0194. Guitar Pro 3 to 5 mix transitions as gradual changes

- Status: Accepted
- Date: 2026-11-29

## Context

A Guitar Pro 3 to 5 mix table sets a track's volume and balance at a beat, and
each value can take some beats to get there: a fade-in over a measure, a pan
across a phrase. ADR-0191 read the values but wrote every transition as a
sudden change, with the warning "gradual volume and pan changes written as
sudden ones", so a slow swell jumped at its first beat.

The file stores the transition as a number of beats. Guitar Pro calls each
rhythmic column of a voice a beat (the beats that carry notes, rests and
effects, and the mix table itself), so the count is taken in the voice's
beats, not in the time signature's.

## Decision

A table whose volume or balance takes some beats becomes two of the track's
mix changes (ADR-0191):

- a **gradual change at the table**, holding the value the parameter had just
  before it (the previous table's, or the fader's before the first), and
- a **sudden change where the transition ends**, holding the table's value: at
  the start of the beat that many beats after the table's own, counted in the
  table's voice and across measures (beats that take no time do not count).

A gradual change moves in a straight line to the next change of its
parameter, so the value travels from where it was to the table's over the
beats the file names.

- **Cut short.** When the parameter's next table comes before the transition
  ends (or where it ends), no end change is written: the ramp moves on to that
  table's value, reached at that table. One table never overrides another's
  place.
- **Past the end.** A transition that runs past the voice's last beat in the
  song ends at the start of that last beat. One that starts on the last beat
  has nowhere to go: it is written as a sudden change with the warning
  "gradual volume and pan changes written as sudden ones", as before.
- A table whose value equals the current one, or that takes no beats, is a
  sudden change as before.

Tempo transitions in mix tables stay sudden (ADR-0082 already reads Guitar Pro
6 to 8's gradual tempos); instrument changes stay dropped.

## Consequences

- A Guitar Pro 3 to 5 song plays its fades and pans as written, in the app,
  `render-audio` and MIDI export, and keeps them in the native format, with no
  change to the model, the format or playback.
- Where a transition is cut short, the value reached at the next table is that
  table's rather than the cut one's: the shape differs from Guitar Pro's
  only where tables overlap, which writers rarely do.
- `ghostnote-cli import` reports the transition warning only for transitions that
  cannot be kept.
- The work is done once per import and walks each transition's beats once.
