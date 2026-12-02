# 0248. A page is painted in bands, loaded near the view

- Status: Accepted
- Date: 2026-12-02

## Context

A page of the score was one texture, painted and held whole (ADR-0015): one
changed note painted and uploaded the whole page again (PAINT-2), and at a
high zoom on a dense screen a page was a texture of up to 128 MiB, painted at
a lower resolution and stretched past 8192 pixels a side (PAINT-1, in
`docs/resource-study/app-painting-and-idle.md`). The roadmap asked for the
change only if a measurement at 200 % on a high-density screen did. It did:
on the screen of 2.25 device pixels per pixel, with the large song at 200 %,
a typed note took 54 ms to reach the screen against 20 ms at 100 % on a plain
screen, the layout under 3 ms of it; each note painted one whole page, and
the window held 315 MiB, 131 MiB of it dedicated on the graphics card
(`docs/performance.md`, 2026-12-02).

## Decision

1. **A page is cut into bands, one a system.** A system's band reaches from
   one staff space above its ink to one below it, or halfway to the next
   system's when they are closer; what lies above, between and below the
   systems (the credits, the page number) is in bands of its own. Each band
   is as tall as the ink it holds, and where nothing is drawn there is no
   band. An item that reaches from one band into another is in both, so each
   band painted in its place shows the page (`pageBands()`, in
   `src/app/src/page_bands.hpp`).
2. **A band is a list of its own, from its own top.** Its coordinates are
   rounded to a millionth of a staff space, so that a system that only moved
   down the page (the systems are spread to fill it) keeps a band equal to
   the one it had, and keeps its texture.
3. **Bands are cut once for each page laid out, and held while shown.** The
   document cuts a page when a band of it is first asked for and keeps the
   cut while a relayout hands back the same page (ADR-0244) and a band of it
   is shown: each `ScorePage` showing a band holds its cut, and the cuts no
   band holds go once the events turn after the next relayout or page cut,
   when the bands shown have taken their new cuts, so that a page is not cut
   twice for one layout.
4. **The view loads a band only near the view**, as it already loaded pages:
   each band is a `ScorePage` showing that band, made by a `Loader` while it
   is within the view's height above or below the view. Bands come and go at
   the end of each page's list, so that a system joining or leaving the page
   does not make the others again. Between bands the paper shows.
5. **A `ScorePage` made by QML paints once all its properties are set**, not
   as each is set: set one by one, the page before its band would be painted
   and thrown away.
6. **The painter, the comparison and the counters are the same.** A band is
   painted by the same painter from the same items, compared with what its
   texture shows before it is painted again, and counted as a page was
   (`paintCount()`, `keptCount()`, `paintingCount()`). PDF export keeps painting
   whole pages.

## Consequences

- An edit paints and uploads the bands it changed, usually one system. At
  200 % on the dense screen a typed note reaches the screen in 21 ms, and the
  window holds 281 MiB, 90 MiB of it on the graphics card; at 100 % on a
  plain screen, 14 ms instead of 20 (`docs/performance.md`).
- The textures held are bounded by the window's height, not by a page's:
  at the zooms measured no band reaches the 8192-pixel cap. A band is still a
  page wide; at a zoom where the page is far wider than the window, cutting
  bands across as well is the next step, if a measurement asks for it.
- The items of the pages shown are held twice, as the pages' and as their
  bands'.
- The bands are cut on the interface thread when the layout comes, for the
  pages near the view that it changed.
- A texture is drawn in the shape it was painted in: a system that grows or
  shrinks shows its old texture, not stretched, for the frame or two until its
  new one is painted.
