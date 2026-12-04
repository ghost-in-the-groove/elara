# 0288. Themes, each light or dark, one chosen for each kind

- Status: Accepted
- Date: 2026-12-04

## Context

The window had two looks, light and dark, and followed the system's. Every
colour was in `Theme.qml` (ADR-0108), each written as `dark ? a : b`, and the
window set `dark` from the Material style, which followed the system. Nothing
let a player choose: a dark room with a light system, or a player who needs
more contrast than either look gives, had no way out but the system's
setting. A third look would have meant a third branch in every colour.

A few colours were still written where they were used: the page's white and
black and the veil over it in the dark theme, the shadows under the pages,
the dimming behind a dialog, and the text on a mute or solo button.

Three ways were weighed: each theme with a light and a dark version; each
theme of one kind only; and the light and the dark look chosen apart. Themes
for low vision or for paper exist in one kind only, and asking each to make
up the other doubles the work and gives a second look nobody wanted.

## Decision

**A theme is light or dark. The window keeps one theme for each kind, and is
light or dark as the system is, or as the player says.**

- `Themes` (`src/app/src/themes.hpp`, in `ghostnote_app_view`, the QML
  singleton `Themes`) holds the themes there are and the one shown:
  - Each theme has an id, a name, its kind, its own page (ADR-0289) and its
    colours (`ThemeColours`): the command bar, the surfaces, text, the accent,
    the states, the text on a state's or a track's fill, and eight track hues.
    Adding a theme is adding an entry in `themes.cpp`.
  - `appearance` is `system`, `light` or `dark`; `lightTheme` and
    `darkTheme` are the theme kept for each kind, and an id that is no theme
    of that kind gives the kind's first. The window shows the theme of its
    kind (`current`, `dark`, `colours`).
  - `choose(id)` keeps the theme for its kind and, when the window is of the
    other kind, makes the appearance that kind: a theme chosen always shows.
  - It follows the system's colour scheme while the appearance is
    `system`, and asks the system to draw its own parts, such as the title
    bar, in the kind shown.
- `Theme.qml` keeps its names, so no other QML file changes: it reads each
  colour from `Themes.colours` and works out the rest (the states under the
  pointer, the washes, the shadows, the dimming behind a dialog) from them
  and from whether the theme is dark. The window sets the Material theme and
  accent from it.
- The page is the theme's own: `page`, `pageInk` and `pageStaff` replace the
  dark theme's `nightPage`, `nightInk` and `nightStaff` (ADR-0114, ADR-0174).
  What the page is, and what is drawn over it, is ADR-0289's. What leaves the
  program stays black on white.
- View ▸ Theme: Like the system, Light, Dark; the light themes and the dark
  themes in a submenu each; and the page in each kind (ADR-0289). The choice is kept from one
  run to the next with the window's state (ADR-0137). `--theme ID` shows a
  theme at start, for screenshots and checks.
- Four themes to start with: Ghostnote light and dark, the two looks there
  were, unchanged; Sepia, light, warm paper and brown ink; and High contrast,
  dark, white on black with a yellow accent.

## Consequences

- `tests/app/test_themes.cpp` reads every colour `ThemeColours` declares and
  holds every theme to it, so a colour added to the struct is one each theme
  must give. It holds each to the contrast its colours' uses ask for: text at
  7 to 1, what explains or is written on a fill at 4.5, hues at 3; the
  surfaces lightening as they come nearer, its own page the brightest; light
  on dark exactly when the theme is dark.
- `app.smoke_theme_*` load the window and paint a song in each theme; a theme
  added to `themes.cpp` gets a line there too.
- The hairline round a dark page, and round the continuous view's dark sheet,
  is drawn over the page's bands: the bands, painted to the page's edges, hid
  it across every system, which High contrast's bright hairline showed.
- The command bar's colours keep the names of the first theme (`night`,
  `pearl`, `lilac`) though another theme gives them other hues.
- A theme of the player's own, read from a file, would give a
  `ThemeColours` too and be held to the same tests when read; it is not
  offered yet.
