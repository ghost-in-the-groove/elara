# 0244. A view's geometry is held once, its pages shared and told apart by address

- Status: Accepted
- Date: 2026-12-02

## Context

The page cache (ADR-0052) kept every system it laid out, as `layoutLine()`
put it, so that an edit could stack the systems it left alone again; and it
copied every system into new pages after every edit. The pages it gave were
a second copy of the same geometry: the app kept both for each view it keeps
laid out (ADR-0175, ADR-0242). After each edit, the app then told the pages
the layout left as they were from the others by comparing every page item by
item with the page before (ADR-0150), and so did each page view before
painting (`ScorePage`). The resource study recorded it as LAYOUT-1 ("every
edit copies every system into new pages, and the geometry is held twice") and
LAYOUT-4 ("after each edit every page is compared item by item").

Measured before (the large generated song, 20 guitar tracks and 500
measures, release build, the two builds run in turn):

- What the layout worker keeps (`bench -- "[memory]"`, vectors by
  capacity): 468.6 MB for the six views of every track; 104.6 MB for every
  track as notation and tablature on pages, 52.5 MB of systems and 52.1 MB
  of pages.
- Laying out again after a one-note edit: 4.5 to 4.8 ms for the 20 staves on
  A4 pages, 2 of 126 systems laid out; 0.55 to 0.85 ms for one track.
  Through the view as the app lays it out (`bench -- "[relayout]"`): 12.5 to
  14.1 ms for every track as notation and tablature on pages, 1.0 to 1.6 ms
  for one track.
- Telling which of the 126 pages of the 20 staves an edit left as they were:
  2.1 to 2.4 ms.

## Decision

- **The cache keeps pages, not systems.** `PageLayoutCache::layout()` hands
  back `SharedPages`, pages shared with the cache, which keeps them for the
  next layout. Of each system it keeps only its line, its box as laid out,
  the page it is on, how far down it was moved there and where its items lie
  in each list of the page. The geometry is held once, by the pages.
- **A page an edit left alone is the same page.** A page whose systems are
  all reused (ADR-0052) at the very places they had, and whose credits or
  number are as they were, is handed back as the same object. Pages are then
  told apart by address: the app keeps the layout issues of a page handed
  back (and compares a page laid out again item by item, as before), and a
  page view that shows it does not compare it before skipping the paint.
- **A page filled again copies what did not move.** Stacking is worked out
  from the systems' boxes alone. A reused system that lands where it was is
  copied from its old page as it is; one that stacking moves (a taller
  system above it, a fuller page) is laid out again where it lands, since
  its items are held moved to where they were, and moving them again would
  round otherwise than laying them out does. The pages stay equal to those
  of `layoutPages()`, whatever came before, as the cache tests require.
- **One copy of the stacking.** `layoutPages()` and the cache share the
  placement of the systems and the filling of a page, so the pages are the
  same bytes as before this change.
- `ViewLayout` gives `ViewPages`, the shared pages, the staff space and the
  options. Strips are still cut from one endless page after every layout
  (LAYOUT-3 is the next change), so a view of strips still holds that page
  besides its strips.
- `LayoutMemory::heldBytes()` counts a page the layout and the memory share
  once (`PageLayoutCache::heldBytes(shown)`).

No setting is added.

## Consequences

Measured after, the same way:

- Kept: 335.6 MB for the six views of every track (133 MB less); 52.3 MB
  for every track as notation and tablature on pages, half. The six views of
  one track keep 20.1 MB instead of 28.4, those of one track of 1500
  measures 60.3 MB instead of 85.2. The packed app holding every track of
  the large song idle (`ghostnote.py usage`) has a working set of 285 to 286
  MiB instead of 316 to 320; shown in each of its six views in turn, 349 to
  350 MiB instead of 354 to 378, as the budget of ADR-0242 bounds both and
  now holds more views.
- Laying out again after a one-note edit: 1.37 ms for the 20 staves, 124 of
  126 pages handed back as they were; 0.22 ms for one track. Through the
  view: 3.8 to 6.5 ms for every track on pages, 41 of 42 pages handed back;
  0.20 to 0.28 ms for one track. After a change of room or of spacing, and a
  step of a drag of a grip, likewise two to four times faster.
- Telling the pages apart: 10 to 17 µs instead of 2.1 to 2.4 ms.
- Strips gain no time yet: every track in strips is laid out again in 32.8
  to 34.5 ms (35.6 to 39.2 before), as their one endless page is filled
  again after every edit; a view of strips keeps that page (46.6 MB for
  every track as notation and tablature) besides its strips (55.9 MB).
  Cutting them straight from the stacking is LAYOUT-3.
- A system moved by an edit costs a layout of it, where it cost a copy. A
  taller system moves the systems under it on its page, and a page that
  overflows moves every system after it: such an edit lays out at worst every
  system again, which a whole layout costs. A change of the system breaks of
  one track, which lays out 100 of 150 systems and moves 40 more, takes 1.7
  ms instead of 1.3 to 1.6 (a whole layout of the track: 2.4 to 3.0 ms).
- Counting the bytes a view holds looks each page shown up among those the
  cache keeps: 0.19 ms instead of 0.11 for every track, once per layout on
  the layout worker.
