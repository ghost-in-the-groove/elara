# 0178. A click edits a symbol

- Status: Accepted
- Date: 2026-11-28

## Context

ADR-0130 made the symbols drawn on a page editable where they are: a time
signature, a key signature, a clef, a tempo, a section's name, a chord symbol
and a beat's text. The gesture was a double click, because a click already
put the caret under the pointer and moved playback there, and a double click
did that first and then edited.

In use the double click is a step too many for something done often, and
its first click did what any click on the page does: it put the caret and
playback on the beat under the pointer, where there is one. The symbol under
the pointer is already lit, and the pointer is a hand over it, so the page
says what a click there would edit before it is clicked.

## Decision

- A click on a symbol edits it: the card of a time signature, a key
  signature, a clef, a tempo or a section's name opens under it, and a chord
  symbol or a text opens its popup at its beat, as a double click did
  (ADR-0130).
- A click on a time signature, a key signature, a clef, a tempo or a section
  edits it only: the caret and playback stay where they were. A chord symbol
  or a text is edited at the caret, which goes to its beat, as before.
- A click anywhere else on the page still puts the caret under it and moves
  playback there; a drag still scrolls.
- There is no double click on the page: a second click on a symbol opens the
  same card again.

## Consequences

- A symbol is edited in one click, and editing it leaves the caret and
  playback alone.
- A click meant to put the caret at the start of a measure, but landing on
  the time signature, key signature, clef or tempo drawn there, opens their
  card instead. The symbol is lit under the pointer before the click, Escape
  closes the card, and a click beside the symbol puts the caret.
- The smoke test clicks the first page's time signature once and its card
  opens; with the double click it stayed closed.
