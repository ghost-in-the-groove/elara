# 0242. The views kept laid out are bounded by their bytes

- Status: Accepted
- Date: 2026-12-02

## Context

The layout worker keeps a memory of each of the last six views shown
(ADR-0175): the systems its view layout keeps for the next edit and the pages
it gave, each a copy of the geometry. ADR-0175 counted views, not bytes, and
sized only a view of one track ("about 2 MiB"). A view of every track holds
far more, and the six views of every track (notation, tablature and both, on
pages and continuous) all fit under the count.

Measured on the large generated song of the benchmarks (20 guitar tracks,
500 measures), vectors by capacity (`bench -- "[memory]"`): the six views of
one track hold 28.4 MB, 6.3 MB the largest; every track holds 74.8 MB as notation,
49.9 MB as tablature and 104.6 MB as both on pages, and 80.6, 50.4 and
108.4 MB in the continuous view: 468.6 MB for the six. The app, measured
whole (`scripts/usage.py`, the release build, its own large song of 20
tracks and 500 measures, 121k notes, held 10 s): open on one track, 245.9 MiB
of working set (261.4 MiB private); with every track shown, 320.5 MiB; with
every track shown in each of the six views in turn, 545.5 MiB (585.7 MiB
private), 225 MiB more for the five views kept besides the one shown.

## Decision

- **A budget in bytes besides the count.** `LayoutMemories` keeps at most six
  views, as before, and lets the views used longest ago go while the memories
  kept hold more than `kBudget`, 128 MiB. The view laid out last always stays,
  however large: it is the one shown.
- **What a memory holds** is counted as the benchmarks count it: the systems
  its view layout keeps (`PageLayoutCache::heldBytes()`) and its pages or
  strips (`notation::heldBytes()`), vectors by capacity and what their items
  hold besides. The songs a memory keeps are not counted: they share their
  measures with the song shown (ADR-0129).
- **Counted after each layout, on the layout worker**, which owns the
  memories (one job at a time), and only for the view just laid out: the
  others are as they were when counted. The cache counts each system when it
  lays it out and keeps the count with it, so a system an edit left alone is
  not counted again; the pages are counted whole, 0.25 ms for the largest
  view of every track (1.1 ms when the cache counted its systems each time).
- **The budget comes from the measurement**, not a setting. The largest view
  of every track of the large song, notation and tablature on one continuous
  page, holds 108 MB; 128 MiB keeps it with views of one track shown around
  it, and keeps all six views of one track of a song three times as long
  (1500 measures, 85.2 MB). A larger budget would keep more views of every track at
  about 100 MB each to spare a layout of tens of milliseconds when one is
  shown again; a smaller one would let a view of one track of a long song
  go.
- `ghostnote --every-view` shows the tracks shown in each view in turn, for
  `scripts/usage.py`'s scenario "every track shown in its six views".

## Consequences

- A person who reads single tracks sees no change: the six views of one track
  of the large song hold 28.4 MB.
- With every track of the large song shown in each of the six views in
  turn, the app holds 360.3 MiB of working set (371.7 MiB private) instead
  of 545.5 MiB (585.7 MiB): 40 MiB more than with one view of every track.
  Its peak while it lays them out does not fall: a view is laid out whole
  before the views used longest ago go.
- A view let go is laid out again when shown, as a view shown for the first
  time is (ADR-0175): on the large song's every track, tens of milliseconds
  in the release build.
- Holding the geometry once (the resource study's LAYOUT-1) would halve what
  each view counts, and more views would fit the same budget.
