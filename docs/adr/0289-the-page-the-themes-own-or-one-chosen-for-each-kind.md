# 0289. The page, the theme's own or one chosen for each kind

- Status: Accepted
- Date: 2026-12-04

## Context

With themes (ADR-0288) each theme gave its own page, and in the dark themes
the dark page could be turned off for the printed page under a veil
(ADR-0114). Two things did not hold.

What is drawn over the page, and never in it, took the theme's accent: the
caret, the playback cursor, the measure playing, the selection, the A-B loop,
the measure playback goes to next, the gaps of the short voices and the
layout marks. That accent is chosen to read on the theme's surfaces, not on
the page. High contrast with its dark page turned off drew its yellow on the
veiled white page, at about 1 to 1.

And the page went with the theme. A player in Sepia's warm window could not
have a white page, nor one in a light window a dark page, the page ADR-0114
made for a dim room; the one choice was the dark page in the dark themes, on
or off.

## Decision

**The page is a style of its own, light or dark whatever the window is. Each
theme names its own; a page can be chosen for all the light themes and
another for all the dark ones. What is drawn over the page takes the page's
colours.**

- `PageColours` (`src/app/src/themes.hpp`): the paper, the ink and the
  staves' lines; the accent over the page as a wash, as a line or a word, and
  what is written on its fill; the gaps' warning. Four pages, each the page of
  a theme there was, with its colours unchanged: White, the printed page, with
  violet marks; Cream, Sepia's paper, with blue ones; Dark, ADR-0114's page,
  with lines in the lighter violet; Black, High contrast's, with yellow ones.
  Each theme names a page of its kind.
- `Themes` keeps `lightThemePage` and `darkThemePage`: "" for each theme's
  own, and an id that is no page is "". It gives the page shown
  (`currentPage`, `pageDark`, `page`).
- `Theme.qml` reads the page from it: `page`, `pageInk` and `pageStaff`, and
  `pageAccent`, `pageAccentInk`, `pageAccentText` and `pageWarning` for what
  `ScoreView.qml` draws over the page. A light page in a dark theme lies under
  the veil (ADR-0114); a dark page on a dark desk has its hairline
  (ADR-0288); a dark page in a light theme needs neither, its shadow is
  enough. The theme's `printPage` and `printInk` are gone.
- View ▸ Theme ▸ Page in light themes, and Page in dark themes: As the theme,
  then the pages. They replace Dark page in dark themes. The choice is kept
  with the window's state (ADR-0137), and a dark page turned off before reads
  back as the White page in the dark themes.
- What leaves the program stays black on white.

## Consequences

- `tests/app/test_themes.cpp` holds every page to every colour `PageColours`
  declares, and to the contrast of what is on it: the ink at 7 to 1, the
  staves' lines at 4, the lines and words over the page and what is written
  on its accent at 4.5, the gaps at 3. It holds each theme to a page of its
  kind, and that page to being the brightest of the theme's surfaces.
- Each theme with its own page looks as it did, but for the dark page's A-B
  loop and the outline of the measure playback goes to next: they take the
  page's lighter violet (#a99bff), not the command bar's lilac (#b3a4ff).
- The window lost its `darkPage` property, and with it a signal: the signals
  declared after it moved one place, and `roomyChanged` fell on
  `frameSwapped`'s bit of QML's mask, which the smoke test caught
  (ADR-0265). `roomy` is declared where `darkPage` was, which puts every
  signal back where it was.
- A page of the player's own would be one more `PageColours`, held to the
  same tests; it is not offered yet.
