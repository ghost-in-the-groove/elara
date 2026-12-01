# 0205. A keyboard guide in the app

- Status: Accepted
- Date: 2026-11-29

## Context

Ghostnote is typed from the keys (ADR-0021): frets, note names, durations,
tuplets, voices and note effects each have a key in the score. The menus show
the keys of every command, and the command palette finds a command by name
(ADR-0135), but the keys the score itself reads are written nowhere a player
can see them: a newcomer learns that Ctrl+3 starts a triplet, or that Insert
puts a rest, only by reading the docs. Players of other editors name the lack
of help as one of the things that make a program hard to start with; a short
guide to typing helps more than another feature.

The score's keys live in `ScoreView.qml`, and `KeyMap` keeps the same keys
from the commands (ADR-0202) so that none can be given away. The commands'
keys can be changed by the player, so a guide written once would go stale.

## Decision

- Help ▸ Keyboard guide… (F1, and the platform's own help keys) opens a
  dialog that lists, by part: moving through the score, writing notes,
  durations and voices, the note effects, and the commands most used while
  typing (play, undo, the measure, a chord symbol, lyrics, find a command).
  A button takes the player to Edit ▸ Keys….
- The guide's lines are a table in C++ (`keyboard_guide.cpp`), each line
  either keys of the score (portable text, or the two ends of a run such as
  0 to 9) or a command of `KeyMap`. `KeyMap::guide()` gives QML the lines with
  each key as the platform writes it, and a command's line with the keys the
  player gives it now, so the guide follows the Keys dialog. The note effects
  come from the caret's editor, as on the effects palette.
- Tests hold the table to the keys: every key of the score it names is one
  `KeyMap` refuses to give to a command, and every command it names is one of
  the window's with keys by default.

## Consequences

- A key the score starts to read needs a line in the guide and a place among
  `KeyMap`'s keys of the score; `docs/interface.md` says so.
- The guide shows the keys, not what each layout types for them: on AZERTY the
  digits still need Shift (ADR-0204).
- The guide is not a manual: anything longer, such as how each effect sounds
  or how a file is imported, belongs in documentation outside the app.
