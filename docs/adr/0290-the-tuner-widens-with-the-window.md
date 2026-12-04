# 0290. The tuner widens with the window

- Status: Accepted
- Date: 2026-12-04

## Context

The tuner (ADR-0029) docks at the right of the score, where the song panel
does, and like it is 320 px wide (ADR-0108: a panel docks and the score makes
room for it). It is read from a metre or so, with the instrument in the hands
(`docs/interface.md`), so its reading is drawn large: the note is 84 px, the
cents 40 px.

In a large window the dock stays 320 px: a sixth of a window 1920 wide, while
the page beside it, which the player is not reading while tuning, is the
largest and brightest thing on the screen. The further the screen, the more
the reading needs room, and a large window is the one on a desk monitor, away
from the player.

Three ways were weighed:

- The dock widens for the tuner when the window has room, and the reading is
  drawn in proportion to its width.
- The tuner takes only the height it has: at 320 px wide the note can hardly
  grow.
- The tuner fills the window, or opens in a window of its own. It would cover
  the music, which the interface promises never to do but for what the caret
  asks (`docs/interface.md`, principle 1).

## Decision

- The right dock is as wide as the panel it shows. The song panel keeps
  320 px. The tuner is 320 px wide in a window up to 1280 px, 440 px from
  1600 px, and grows with the window in between (`rightDock.tunerWidth` in
  `Main.qml`).
- The tuner draws its reading, its arc, the note and the strings in
  proportion to its width (`TunerPane.grow`, its width over 320): at 440 px
  the note is 115 px. Its fields, the tuning picker and the reference A4, keep
  their sizes.
- The dock slides in and out as before (`Theme.calm`). A change of the
  window's width changes its width at once, so that it follows the edge of
  the window as it is dragged instead of trailing it.
- Under 1040 px, where the score keeps a panel at one side only, nothing
  changes: the tuner is 320 px wide there.

## Consequences

- While the tuner shows in a wide window, the score has up to 120 px less.
  The tuner is open only to tune, so the score gets the room back when it
  closes.
- A panel at the right takes its width from the dock and never writes one of
  its own; a new panel there says how wide it is in the dock.
- The sizes of the reading stay in `Theme` at their narrowest; the pane
  multiplies them by `grow`. A part added to the reading does the same.
- `app.smoke_tuner_track` checks the tuner's width in windows 1280 and 1700
  px wide, and that its parts stay inside it there and with every tuning.
