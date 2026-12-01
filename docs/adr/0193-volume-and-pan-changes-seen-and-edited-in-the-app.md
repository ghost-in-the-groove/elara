# 0193. Volume and pan changes seen and edited in the app

- Status: Accepted
- Date: 2026-11-29

## Context

A track's volume and pan can change during the song (ADR-0191): Guitar Pro's
automations and mix tables and MIDI's controllers come in as
`core::MixChange`s, playback follows them, and `ghostnote-cli edit` sets them.
The app showed only the song panel's faders (ADR-0039), which set the values
at the start, so the fades of an imported song could be heard but not seen,
changed or taken away. Three things shape how the app shows them:

- They are sound, not notation: `core::SetMixChanges` lays nothing out, and
  the page shows the music and nothing over it but what the caret asked for
  (`docs/interface.md`).
- A change from a file can stand where no beat starts: Guitar Pro places
  automations at 960ths of a bar, MIDI at any tick.
- The faders already mean something: the values before the first change.

## Decision

**The song panel draws them.** A track with changes gets a lane in its card,
under its faders, for each of volume and pan that changes: the written song
from left to right, each measure as long as its time signature, and the value
as a line in the track's hue, volume up from the bottom and pan up for left
(as mixers draw a pan's lane), stepping at a sudden change and sloping across
a gradual one, with a dot at each change. The pointer over a dot names it
("Measure 12: volume 80 %, gradual"); a click puts the caret on its beat,
showing its track, and opens the popup below there. A track without changes
has no lane, so its card is as it was.

**The faders are the start.** They go on setting the values before the first
change (`TrackMix`); on a track with changes their tips say "at the start".
Moved while the song plays, they change what plays until the first change,
as before (ADR-0191).

**"Volume and pan here…"** (the Edit menu, after the other popups of the
caret, and so the command palette) opens a popup at the caret, as the measure
popup opens: the caret's track and measure, then for volume and for pan a
fader at the value at the caret's beat, a "Gradual" chip and a cross while
the beat has a change. Letting go of a fader sets a change at the beat, the
chip makes the beat's change move on to the next one or not, the cross takes
it away. Each is one undo step, "Change mix changes", which playback hears at
once and which lays nothing out.

**A beat's change** is the one whose place falls in the beat's time: from its
start to the start of the next beat of the caret's voice, or to the end of the
measure after the last beat (the free slot, an empty measure). Setting a value
on a beat without one adds a change at the beat's start; on a beat with one it
changes that one where it is, so a change from a file at a place no beat
starts can still be changed and taken away. Of two changes of one parameter in
one beat, the first is the beat's. A beat that starts at or past the end of
its measure, in an overfull measure, can hold none: the popup's faders are
disabled there.

**The value at a place** is the last change's at or before it; after a
gradual change it moves in a straight line, in the score's time, to the next
change's value, as the MIDI export steps it (ADR-0191); before a parameter's
first change it is the fader's. The popup shows it on a beat without a change.

**Nothing on the page.** Marks over the staves would cover the music, and
written into the notation they would lay pages out and print for an edit that
changes how the song sounds only.

**Headless** (ADR-0003, ADR-0181): `ScoreDocument::caretMix`,
`setCaretMix()`, `setCaretMixGradual()`, `removeCaretMix()`,
`caretToMixChange()` and each track's `mixLane` in `tracks()` (its lines and
dots, worked out in `mix_changes.cpp`) are tested in `tests/app` on new songs
and on imported ones; `app.smoke` loads the popup and the lanes without QML
warnings.

## Consequences

- An imported song's fades and pans show in the song panel and change at the
  caret; a new song gets them the same way.
- Finding a change on the page takes a click on its dot. If players miss them
  there, a lane under each system in a view of its own is the next step, not
  marks on the music.
- The lane follows the written measures, not the time played: repeats and
  tempo changes are not unrolled, so it shows the score's shape of a fade
  rather than its seconds.
- A change moves to another place by being taken away and set again there;
  values are set with a fader, in whole percents of its travel.
