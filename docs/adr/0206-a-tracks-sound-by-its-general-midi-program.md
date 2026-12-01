# 0206. A track's sound, by its General MIDI program

- Status: Accepted
- Date: 2026-11-29

## Context

Every track has a General MIDI program (`Instrument::midiProgram`): the
SoundFont preset FluidSynth plays it with (ADR-0043), the timbre of the
built-in synthesizer, whether an SFZ library plays it as a guitar or a bass
(ADR-0066), and whether a drive overdrives it (ADR-0203). Imports keep the
program a file gives, and a track added in the app takes its preset's. Then it
stays: nothing in the app or `ghostnote-cli` changes it. A player who opens a song
whose lead guitar is a clean electric and wants it overdriven, or who wants a
steel-string guitar where the file had a nylon one, cannot have it. Players of
other editors change the sound of any track as a matter of course.

A track's sound could also be chosen as a sound file of its own (a SoundFont
or an SFZ library per track). That is a choice of the player's machine, not of
the song, and the app's sound choices are kept with its settings (ADR-0043,
ADR-0066). The program, by contrast, is part of the song: the native format,
MusicXML and MIDI already carry it.

## Decision

- A track's program is changed as one undo step, "Change sound"
  (`core::SetTrackProgram`, `Track::setMidiProgram()`): 0 to 127, counted
  from 0 as General MIDI's 1 to 128. Its kind, staves, tuning and notes stay
  as they are, so a guitar may sound as a violin and keep its tablature.
- A drum track keeps the kit: its program is refused, as the sequencer plays
  percussion on the kit whatever the program says.
- The change says the pages stay as they are and playback changes
  (`Changes{.notation = false, .sound = true}`): the player keeps a sound only
  while the program is the same (ADR-0120), so the track gets the new one.
- `core::generalMidiName()` and `generalMidiFamily()` name the 128 programs
  and their 16 families of eight, as the General MIDI Level 1 sound set does.
- `ghostnote-cli edit` takes `program <track> <0..127>`, and its tracks say their
  `kind`, `program` and `sound` (null on drums).
- In the app, a track's row in the song panel and Sound > Track sound offer
  the programs in sixteen submenus by family, named in the interface's
  language. A menu makes its 16 submenus and 128 items the first time it
  opens, so the window does not make them at start.

## Consequences

- Whatever bank the player chose follows: a program from 24 to 31 plays on the
  guitars' SFZ, 29 and 30 through the drive, any other on the SoundFont.
- A sound file per track stays possible later, on top of the program, kept
  with the app's settings rather than in the song.
