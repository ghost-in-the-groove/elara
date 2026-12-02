# 0227. The logo with engraved parentheses

- Status: Accepted
- Date: 2026-12-02

## Context

ADR-0226 gave the app its mark: the two quarter-rest eyes of the Ghost in the
Groove ghost between the parentheses of a ghost note. The parentheses were two
strokes of even width with round caps, drawn like a felt pen, while the rests
beside them are drawn like engraving, thick and thin. In the app the name
followed the mark in the interface font, which any app could show. The
publisher was named nowhere in the app.

The small drawing (the eyes alone, heavier) was used only at 16 pixels. Drawn
at 24 pixels, the full mark leaves the parentheses one or two pixels wide and
grey, and the eyes too small to read.

## Decision

1. **Engraved parentheses.** Each parenthesis is a filled shape with an outer
   and an inner quadratic edge: 9 units thick in the middle of the icon's
   100-unit grid and thin at its round ends (3.4 units). Light on dark they
   are 8.5 units thick, since light shapes look heavier. The rests and their
   places do not change.
2. **The small drawing up to 24 pixels.** `icons/ghostnote-16.svg` becomes
   `icons/ghostnote-small.svg`, and `ghostnote-icon-files` draws the sizes up
   to `kSmallIconLargest`, now 24, from it (`drawnSmall()`). Linux installs the
   16 and 24 pixel images next to the SVG, so desktops show the small drawing
   at those sizes.
3. **The name drawn, not typed.** `Logo.qml` draws "Ghostnote" as shapes taken
   from the Fraunces typeface (semibold, optical size 72, SOFT 100, WONK 0;
   SIL OFL 1.1). Only the outlines are in the app, not the font, so the name
   looks the same on every system. The interface keeps its own fonts.
4. **The publisher in About.** `PublisherLogo.qml` draws the Ghost in the
   Groove ghost in one colour, its eyes the same two rests cut out of it. The
   About dialog shows it in the ink of the theme, black or white, beside
   "© 2026 Ghost in the Groove".

## Consequences

- The icon, `Logo.qml` and `PublisherLogo.qml` hold path data, not drawing
  code. A change to the mark means new paths in all three, made from one
  geometry so they stay alike.
- The name's outlines are about 8 KB of path data in `Logo.qml`. It is drawn
  once per logo shown (the welcome pane and the About dialog), not per frame.
- The copyright's year is written by hand and must be brought up to date.
