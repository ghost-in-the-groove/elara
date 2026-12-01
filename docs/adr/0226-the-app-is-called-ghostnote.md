# 0226. The app is called Ghostnote

- Status: Accepted
- Date: 2026-12-01

## Context

The app was called Elara until its first preview was near. The name said
nothing about music, and the app had no link to its publisher, Ghost in the
Groove, whose logo is a ghost whose eyes are two quarter rests. A ghost note
is a note played so softly that it is felt more than heard, its fret or
notehead written between parentheses: what gives a groove its feel. Ghostnote
names the app after it and ties it to the publisher.

The name was everywhere: the namespaces, the include paths, the CMake targets
and options, the executables, the task runner, the QML module, the files the
app saves, its settings, its ids on each platform, the installer and the
repository. No version had been published, so no one holds a song or settings
of the old name.

## Decision

1. **One name, written three ways.** "Ghostnote" where people read it (the
   window, the menus, the installer, the docs); `ghostnote` in code and files
   (`ghostnote::core`, `<ghostnote/core/...>`, the `ghostnote_*` targets,
   `ghostnote` and `ghostnote-cli`, `scripts/ghostnote.py`, the QML module
   `Ghostnote.App`); `GHOSTNOTE_` for the CMake options and the environment
   variables. Shorter names were weighed and left: `ghost::` reads as the
   model's ghost note (`NoteEffects::ghost`), and `gn` and `gnote` are other
   programs' commands.
2. **Songs are `.ghost` files.** The extension is short and says the name. The
   archive's mimetype is `application/vnd.ghostnote.song+zip`, and song.json
   says `"format": "ghostnote"`.
3. **Nothing of the old name is read.** With no published version there is
   nothing to stay compatible with: the app opens only `.ghost` songs and
   keeps its settings under Ghost in the Groove/Ghostnote, the publisher being
   the organisation, without looking for older ones.
4. **Ids follow the publisher's GitHub account.** `ghost-in-the-groove` stays
   as it is: `io.github.ghost_in_the_groove.Ghostnote` on Linux, where the id is
   a D-Bus name, and `io.github.ghost-in-the-groove.ghostnote` on macOS, where a
   bundle id may not hold `_`. The Windows installer keeps its upgrade code.
5. **A new icon and logo.** The ghost's two quarter-rest eyes, redrawn by hand,
   between the parentheses of a ghost note, in white on the night of the
   command bar (`#1e1940`). A second drawing, the eyes alone and heavier,
   is used at 16 pixels, where the parentheses only blur (ADR-0064 foresaw
   it): `icons/ghostnote-16.svg`, used by `ghostnote-icon-files` up to
   `kSmallIconLargest`. The logo in the app is the same mark, with the name
   after it in the text font. The app's accent stays violet.

## Consequences

- The repository is `ghost-in-the-groove/ghostnote`; GitHub sends the old
  address there, and the check for a newer version asks the new one.
- The Guitar Pro files of the test corpus name Ghostnote's contributors as
  their transcriber, written again by their generators.
