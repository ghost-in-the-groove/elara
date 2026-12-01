# 0197. Named loops kept with the song

- Status: Accepted
- Date: 2026-11-29

## Context

Players practise a song a passage at a time and come back to the same
passages day after day: the intro riff, the solo, the bridge into the last
chorus. Songsterr, Soundslice and the dedicated practice programs let them
save such loops by name; players of the others ask for it. Ghostnote's A-B loop
(ADR-0024) lives in the transport, in seconds, and goes with the song; marking
it again every session, while playing, is what players complain about.

A saved loop must outlive the session, another speed, a tempo edit and edits
that add or take away measures, and it must mean the same passage to whoever
opens the file: a teacher who saves "Solo, slow part" for a student.

## Decision

- **Loops are part of the song.** `core::NamedLoop {name, first, last}`:
  measures `first` to `last` as written, whole measures, as the loop's band
  on the score already shows (ADR-0172). `Song::loops()` holds them sorted by
  their measures; `setLoops()` refuses an empty name, two loops of one name
  and measures outside the song or the wrong way round.
- **They stay on their music.** Measures inserted before a loop move it,
  inside it make it longer; measures removed make it shorter, or take it away
  with its last measure. `RemoveMeasures` keeps the loops for undo, as it keeps
  the mix changes (ADR-0191); inserting is undone exactly by removing.
- **Edits are one undo step**: `SetLoops`, made by `saveLoop()` ("Save loop",
  a loop saved under a name the song has replacing that one) and
  `removeLoop()` ("Remove loop"). They change neither the pages nor the
  sound, so nothing is laid out or sequenced again.
- **In seconds where it is played.** `audio::Sequence::passage(first, last)`
  is the passage from the first time `first` plays to the end of the first
  `last` played from then on: a repeat inside the loop is played as it is
  written, and a loop starting in a repeated section plays its first time
  through. The speed and the tempo are the sequence's, so the same loop is
  the same music at any speed.
- **The native format** keeps them under `"loops"` (`{"name","first","last"}`,
  measures counted from 0), only when there are some; other formats have no
  place for them and leave them out.
- `ghostnote-cli edit` saves and removes them (`loop <first> <last> <name>`,
  `unloop <name>`) and reports them; `play` and `trainer` take
  `--loop-named NAME` in place of `--loop FROM TO`.

## Consequences

- A file with loops opens in an older Ghostnote of this format, which ignores the
  key and drops the loops on saving.
- Saving a loop marks the song modified, as any edit does.
- A loop is whole measures; a passage that starts on a beat is looped from its
  measure. The A-B loop the transport marks keeps its exact times.
- The app lists them in Sound ▸ Saved loops: choosing one sets the transport's
  loop to its seconds at once (`AudioController::setLoop`), and the speed
  trainer starts over on it. Saving names the A-B loop by the measures its
  band covers, or the selected measures.
