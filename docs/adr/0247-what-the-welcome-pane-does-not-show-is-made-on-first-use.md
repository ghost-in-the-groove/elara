# 0247. What the welcome pane does not show is made on first use

- Status: Accepted
- Date: 2026-12-02

## Context

Loading the window is most of the start: from the engine about to load it to
the window loaded takes 63 % to 74 % of the time to the first frame
(ADR-0246, `docs/performance.md`). `Main.qml` built every panel, dialog and
popup with the window, for a welcome pane that shows none of them (START-1 in
`docs/resource-study/startup-and-footprint.md`).

## Decision

1. **What the welcome pane does not show is declared inside a `Loader`,
   inactive until its first use and then kept.** A function `made(loader)`,
   on the window and on the score view, makes the item if it has not been
   made and returns it; every use goes through it. Made on first use:
   - the song panel, when the right dock first holds it;
   - the pedal, recovery, layout settings, keys, keyboard guide and updates
     dialogs;
   - the details, measure issues, save loop, layout issues, unsaved
     changes, About and clear layout dialogs;
   - the seven popups over the score: the measure, symbol, chord, text,
     grip, mix and lyrics popups.
2. **Each step is kept only if the start-up split shows it.** A step is
   measured on its own: warm starts of the release build holding the welcome
   pane, interleaved with the build before the step (A, B, B, A…), compared
   by the paired median of the time from the engine to the window loaded.
   Runs taken while other work kept the machine busy do not count; they are
   taken again. Kept: the song panel (-67 ms), the six dialogs
   (-26 ms), the popups over the score (-33 ms) and the seven small dialogs
   (-12 ms). Not kept: the command palette (-4 ms) and the tuner pane
   (-1 ms), within the noise.
3. **Still built with the window:** the menu bar, whose commands the window
   reads as it completes; the score view, since opening a song must not wait
   for it; the command palette and the tuner pane (above); the file dialogs,
   thin until the platform's dialog opens; and the note effects palette,
   which keeps whether it is open, remembered with the window, and which the
   score view is anchored to: moving that out of it is a step of its own,
   for when a measurement asks for it.
4. **A popup made in a `Loader` keeps its place.** Its parent item would be
   the `Loader`, so it names the parent it had: the window's content item for
   the dialogs, the score view for the popups.
5. **The checks hold it.** The plain smoke check fails when the welcome pane
   has made any of them; the checks that use one make it as the window does,
   by its `Loader`'s object name (`<name>Loader`).

## Consequences

- The first time each opens, it is made then: once per run, a few
  milliseconds for the largest.
- What is never opened is never made, nor held in memory.
- Inside a `Loader`'s component, a name resolves to the item's own
  properties before the window's ids: the updates dialog names the window's
  update check through the window (`window.updateCheck`), since its own
  property has the same name.
- A check or a start option reaching one of these items by its object name
  makes it first; nothing else outside the window may assume it exists.
