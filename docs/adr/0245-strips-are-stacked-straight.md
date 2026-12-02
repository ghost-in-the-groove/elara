# 0245. Strips are stacked straight, each from its own top

- Status: Accepted
- Date: 2026-12-02

## Context

The continuous view shows the music in strips no higher than a page
(ADR-0057). They were cut from one endless page after every layout: the
page as long as the music was filled again on one thread, then each of its
items was copied once more into the strip that holds its anchor
(`cutIntoStrips()`). With the pages shared and handed back as they were
(ADR-0244), the endless page was still one page, so any edit filled it again
whole, and a view of strips kept that page besides its strips. The resource
study recorded it as LAYOUT-3, and asked first for the relayout of the
continuous view to be measured.

Measured before (the large generated song, 20 guitar tracks and 500
measures, release build, `bench -- "[relayout]"` and `"[memory]"`):
every track as notation and tablature in strips was laid out again after a
one-note edit in 30.7 to 31.5 ms, one track in 1.25 to 1.48 ms (the quietest
of three runs of each build in turn), where the same view on pages took 3.7
to 4.0 ms and 0.20 ms. A view of strips of every track kept its endless page
(46.6 MB) besides its strips (55.9 MB), 102.5 MB, the largest of the views;
the six views of every track held 335.6 MB, of one track 20.1 MB, of one
track of 1500 measures 60.3 MB.

## Decision

- **Strips are a layout of their own.** With a page height of 0,
  `PageLayoutOptions::stripHeight` asks `layoutPages()` and the page cache
  for strips: the systems are stacked as on the endless page and cut halfway
  between the ink of one system and the next, each strip holding as many as
  fit and a system higher than a strip one of its own, as before.
- **Each strip from its own top.** A strip's systems are moved down from its
  own top: the first strip's like the endless page's, under the credits; a
  later strip's first system as far under its top as it was under the cut.
  So a strip depends on its systems and the one before it alone. To the page
  cache a strip is a page (ADR-0244): an edit hands back the strips it left
  alone, and a strip filled again copies the systems that did not move, on
  several threads.
- **Items go with their system.** The cut dealt each item to the strip that
  holds its anchor; a strip now holds its systems' items. On the 25 files of
  the test corpus in each of the three views, at a page's height and at 40
  staff spaces, and on 20 guitar tracks of 120 measures, the 206 strips were
  those cut from the endless page: the same items in the same strips, every
  height within a billionth of a staff space, the rounding of the sums.
- The title is on the first strip and the copyright on the last; strips have
  no page numbers, as before. `cutIntoStrips()` goes. `ViewLayout` and
  `layoutView()` ask for strips as high as a page at the staff space they
  try, or as asked (`ghostnote-cli render --strip-height`).

No setting is added: the strip height is the page's, as before.

## Consequences

- Every track in strips is laid out again after a one-note edit in 3.7 to
  3.9 ms instead of 30.7 to 31.5, one track in 0.20 ms instead of 1.25 to
  1.48: 41 of 42 strips, and 17 of 18, are handed back as they were. Strips
  cost what pages do.
- A view of strips keeps its strips alone: every track as notation and
  tablature 46.6 MB instead of 102.5; the six views of every track 213.6 MB
  instead of 335.6, of one track 13.3 MB instead of 20.1, of one track of
  1500 measures 40.1 MB instead of 60.3.
- The app holding every track in the continuous view (the large song of
  `scripts/usage.py`, packed build, private MiB, two runs of each build in
  turn) holds 338.5 to 344.7 instead of 377.8 to 378.3 as notation and
  tablature, 365.2 to 367.9 instead of 380.4 to 381.2 as notation. Shown in
  each of the six views in turn it holds more, 396.1 to 407.6 instead of
  379.7 to 384.9, because its views are smaller and the 128 MiB budget of
  ADR-0242 keeps more of them: counted by the app after each layout, five
  views of 112.9 MiB where it kept two of 77.7 MiB, the heap 35.2 MiB larger,
  as much as the counts. Going back to any of the five lays out nothing.
  (Corrected the same day: first estimated from the song of `[memory]`, not
  that of `usage.py`, as three views kept where two, the process holding more
  than the counts said.)

- A strip's heights differ from those of the strip cut from the endless page
  by the rounding of the sums, a billionth of a staff space at most; what is
  drawn is the same. `ghostnote-cli render --layout strips --json` may print
  other last digits.
- A system an edit makes taller moves the systems under it on its strip,
  which is filled again; a strip after it is handed back as it was unless a
  system moves from one strip to the next.
