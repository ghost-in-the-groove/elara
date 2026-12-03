# 0265. The lower panel

- Status: Accepted; its time, its marks and the moves of its view held in one module by 0286
- Date: 2026-12-02

## Context

The piano roll (`docs/roadmap.md`, "The piano roll"; `docs/piano-roll-study.md`)
is a panel under the score on the song's time axis, its notes over lanes for
volume, pan and dynamics. Later the fretboard and keyboard, the effects chain and
the rig show in the same place. Before any of them, the panel itself is needed:
where it sits, what time it shows, how it is zoomed and scrolled, how its lanes
are stacked and what of it is kept from one run to the next. The players the
study read hate controller lanes that forget their set-up and height (Cubase), a
view that moves by itself (Cubase) and one lane at a time (most programs). The
roadmap asks the panel to cost only what it shows: nothing held twice, only what
shows drawn, as one item, and drawn again only when what shows changes.

## Decision

1. **Under the score, opened from the View menu.** View ▸ Piano roll (F3) opens
   the lower panel under the score, between the note effects palette and the
   right dock, as Dorico's Key Editor and Pro Tools' MIDI editor dock under
   their main view. The panel is made the first time it opens (ADR-0247). Its
   height is set by dragging its top edge and kept with the window
   (`WindowState`, ADR-0137), with whether it is open. In a short window it
   gives way to the score: the score keeps 200 pixels, the panel takes at
   most what is left, and it hides while less than its tool row, its ruler and
   one small lane would fit, still open, until the window grows.
2. **The song as it is played, at the written tempo.** The panel's time axis is
   the sequence playback already holds (ADR-0110): its measures in the order
   they play, repeats unrolled, as the song string shows them. Times are the
   sequence's seconds times its speed, seconds at the written tempo, so that
   the practice speed or the speed trainer (ADR-0195) never stretches the
   panel. Nothing of the song or of the sequence is copied for it.
3. **A ruler of the measures and the sections.** Over the lanes, the ruler
   marks each measure played with a tick and its written number, so that a
   repeat counts 1, 2, 3, 4, 1, 2, 3, 4, 5; the numbers every one, two, four...
   measures, as the zoom leaves room for them (1, 5, 9 at four). The beats (the
   time signature's pulse) are marked while they stand apart. A section's name
   (ADR-0062) is written where its first measure starts, each time it plays. A
   click on the ruler moves playback there.
4. **Zoomed and scrolled on its own, and never moving by itself.** The panel
   has its own zoom (Ctrl and the wheel at the pointer, and Zoom in, Zoom out
   and The whole song in its tool row) and its own scroll (Shift and the wheel,
   a sideways wheel, its scroll bar). While playback runs it follows as the
   score does (ADR-0173): once the cursor leaves the view, the view turns so
   that the cursor stands a third of the way in; a scroll by hand holds it
   for a moment and while the cursor stays in view. Otherwise it never moves:
   an edit, a new sequence or another speed leave it where it was.
5. **Lanes stacked under the ruler, named and kept.** The lanes are, in this
   order, the notes, the dynamics, the volume and the pan. Each is named in its
   header at the left, shown or hidden from its header, from the tool row's
   Lanes menu and from View ▸ Lower panel, and as tall as its lower edge is
   dragged. The lanes are kept with the window as one text, so that they come
   back as they were. They scroll up and down when they are taller than the
   panel. What each lane shows comes with the tasks after this one; the grid
   of measures and beats shows under all of them.
6. **Drawn once, and only what shows.** The ruler is one painted item; the grid
   under the lanes is one item of lines for every lane; the playback cursor is
   one rectangle over both. Both work out the marks in view from the sequence
   by its time (a binary search, then the measures in view only) and draw
   again only when the marks or their colours change. The marks are worked out
   apart from QML (`timeMarks()`, `LowerLanes`) and tested.
7. **Its commands in the menus, their keys the player's.** View ▸ Piano roll
   (F3) and View ▸ Lower panel's Zoom in (Alt+=), Zoom out (Alt+-), The whole
   song and each lane are commands with ids (ADR-0202), listed among the
   window's commands for the command line (ADR-0233); the tool row's buttons
   run the same commands and name their keys.
8. **Its state kept off the window object.** Whether the panel is open, its
   height and whether it shows live in an object of their own in `Main.qml`
   (`lowerPanelState`), not as properties of the window, and `--lower-panel`
   opens it after the window loads. QML marks the signals of an object it is
   bound to in a mask of 64 bits, a signal's index modulo 64
   (`QQmlData::signalHasEndpoint`), and when a signal is emitted on another
   thread by an object whose bit is set, it posts an event to the object's
   thread. The render thread emits the window's frame signals
   (`beforeSynchronizing`, `afterRendering`, `frameSwapped`...) every frame, so
   one more property on the window can put a signal bound in QML on a frame
   signal's bit: three more properties there made playback wake the interface
   thread three times a frame instead of two, with 25 % more context switches,
   whatever the panel did. The smoke test now emits each frame signal on a
   thread of its own once the window is made and fails if QML takes any,
   naming the window's signals that share its bit; it found one more already in
   `main`, the update check's alias, bound by the update dialog and sharing
   `beforeSynchronizing`'s bit, now handed to the dialog through its loader.

## Consequences

- Every later panel of the lower panel (the piano roll's notes, its lanes, the
  fretboard and keyboard, the chain and the rig) draws on this time axis and
  this ruler, and adds its lanes to this stack.
- The lanes show nothing of their own yet; the notes, the volume and pan and the
  dynamics fill them in the tasks that follow (`docs/roadmap.md`).
- Opening the panel costs a ruler, a grid and a few rectangles; its memory and
  the processor while it follows playback are in `docs/performance.md`.
- A property added to the window can set off the smoke test's frame signal
  check; the check names the signals sharing the bit, and the property goes to
  an object of its own, as the lower panel's state did.
