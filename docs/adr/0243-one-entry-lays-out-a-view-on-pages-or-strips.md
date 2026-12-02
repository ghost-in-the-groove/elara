# 0243. One entry lays out a view on pages or strips

- Status: Accepted
- Date: 2026-12-02

## Context

A view of a song is laid out in four places: the app's view, the app's PDF
export, `ghostnote-cli render` and the `lock-breaks` edit step. Each chained
the same steps by hand (`docs/architecture-review.md`, candidate 5): the page
options of the song's layout settings, a height of 0 for an endless page,
the paper to fit the staff space on, `layoutFitted()` or
`ViewLayout::layout()`, the page options worked out again at the staff space
laid out, and `cutIntoStrips()` for the continuous view. The app and the CLI
held the whole recipe, the PDF export a third copy without strips, and
`lock-breaks` a fourth that left out the fitting: it locked the breaks of
pages laid out at the song's staff space, while the view lays out many
tracks at a smaller one (ADR-0171), so the systems it kept were not the ones
shown.

The continuous view is to be stacked straight into strips (the resource
study's LAYOUT-3); with four recipes that change would be made in four
places.

## Decision

- **`layoutView()` and `ViewLayout::layout()` take the song's layout
  settings and a `ViewOptions`**: how the systems flow (`Flow::Pages`,
  `Flow::Strips`, `Flow::Scroll`), whether the staff space is fitted, and what
  the command line narrows (first measure, measure count, measures per system,
  credits, the width of an endless page, the height of a strip, threads). They
  work out the paper, the page options, the fitting, the endless page and the
  cut into strips, and hand back the pages or strips with the staff space and
  the options they were laid out with, which the layout issues read.
- `ViewLayout::layout()` takes nothing else: the paper and page options it
  took before are worked out inside.
- The app's view, its PDF export, `ghostnote-cli render` and `lock-breaks`
  lay out through it. `lock-breaks` lays out the tracks of its scope as
  notation and tablature, as before, now at the staff space the view fits
  them to.
- `layoutFitted()`, `PaperFit` and the fitting's steps stay public for the
  tests that check them; no caller outside the module uses them now.

## Consequences

- LAYOUT-3 changes how strips are made in `staff_size.cpp` alone.
- `edit lock-breaks` keeps the systems the view of its tracks shows. A song
  whose staves fit at its own staff space, and whose measures fit the page,
  locks the same breaks as before; many tracks at once lock others, those
  the app shows.
- The pages, strips and PDF files are the same as before: the steps are the
  ones each caller made, in the same order (the notation tests compare the
  entry with them, and `app.exporting` the PDF with the pages shown).
