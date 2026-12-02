# 0255. Tablature pasted into the app

- Status: Accepted
- Date: 2026-12-02

## Context

Most tabs are read in a browser, so the quickest way into the app is to copy
the text and paste it, not to save a `.txt` file first. ADR-0209 read text
tabs from files only, and the Open dialog listed `.txt` among "Scores" but
gave it no line of its own, so a player looking for "text" did not find it.

## Decision

**Edit ▸ Paste tablature** reads the text the system clipboard holds as text
tablature, in a song of its own: the song shown when that one is empty, else
a new one after the others, as a new song or a file opened goes (ADR-0160).
The text is read and laid out on the layout worker, through the same path a
file takes (`layOutRead()` serves both), so the song opens with its first
track shown and every guess in its import warnings, behind "N changes on
import" in the status bar. While it is read the song's tab says "Pasted
tablature"; then it takes the song's title, or "Untitled".

**No file holds it.** A pasted song is unsaved from the start, as a song
recovered after a crash is (ADR-0106): closing it asks first, its recovery
copy keeps it, and Save asks where to put it.

**Text without tablature** closes its song again and says why ("Pasted text:
no tablature found: …"), as a file that does not open does; an empty
clipboard opens nothing and says "The clipboard holds no text."

**The Open dialog** gives "Text tablature (*.txt)" a line of its own after
Ghostnote's, and `.txt` stays among "Scores".

The command (`edit.pasteTablature`) has no key of its own by default; the
Keys dialog can give it one (ADR-0202). `ghostnote-cli app-commands` lists it
as the window's (files), done outside the window by `ghostnote-cli import`.

## Consequences

- Text copied from a web page becomes a song in one step; what was guessed
  is listed as for any import.
- "Reading options" (changing a guess and reading the text again) needs the
  text the song was read from; the song pasted does not keep it yet.
