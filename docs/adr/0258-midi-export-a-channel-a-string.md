# 0258. MIDI export a channel a string

- Status: Accepted
- Date: 2026-12-02

## Context

The MIDI export writes each track on one channel (ADR-0009). A guitar's
strings and frets, its capo and tuning, and its bends, slides, vibrato and
whammy bar are dropped and reported. A single pitch bend could carry them for a
melody, but not for a chord, because pitch bend moves every note on its
channel. A bend on the G string would bend the whole chord.

A MIDI guitar sends each string on a channel of its own for this reason
(ADR-0257). Guitar Pro, Logic and Cubase write a guitar that way when asked, so
that each string bends on its own. Ghostnote's import now reads such a file as
one guitar. A file written the same way comes back with its strings and frets.

MIDI has sixteen channels, and the drums keep the tenth. Fifteen are left for
the pitched tracks, which is two six-string guitars and a bass beside a piano,
or one guitar beside nine other instruments.

The export as written must not change for those who do not ask for this: it
is the file read back the same (ADR-0009).

## Decision

- **An option.** `MidiOptions::stringChannels` writes strings on channels.
  - The app's File menu has "Export as MIDI, a channel a string…" beside
    "Export as MIDI…" (`file.exportMidiStrings`).
  - The CLI has `ghostnote-cli export … --string-channels`, which only writes
    MIDI.
  - Without the option, the file is written byte for byte as before.
- **Which tracks.** A track gets a channel for each string when:
  - it is not the drums;
  - it has one staff;
  - that staff is fretted.

  It takes as many channels as the most strings of any tuning it is in.
- **How channels are shared.** The channels are handed out in track order:
  - each pitched track first keeps one channel;
  - the channels left over go to the fretted tracks in turn, as many more as
    their strings need;
  - a track whose strings no longer fit keeps one channel, as before. It warns
    "strings share one channel: MIDI's channels are all taken", and its frets
    and techniques are reported dropped as before;
  - the drums stay on channel 10, and the strings pass over it (9, then 11).
- **What a track a channel a string writes.** Still one MIDI track per track:
  - its name and instrument name;
  - on each string's channel, at the start: its program, volume and pan, and a
    pitch bend range of 24 semitones (RPN 0, then the null RPN). That is two
    octaves, as far as a whammy-bar dive goes, and General MIDI players
    accept it;
  - a text event naming the tuning and capo, `tuning: D2 A2 D3 G3 B3 E4,
    capo 2`, at the start;
  - another such text at each played measure where the tuning in force
    changes (ADR-0201), along the measures as played;
  - each note on its string's channel, string 1 on the first channel. A note
    without a string takes the one tablature shows it on: the lowest fret on a
    string that no note starting with it is on (ADR-0150);
  - program changes, the sustain pedal and mix changes on every one of its
    channels.
- **Pitch bend.** Each note's pitch follows the line that playback sounds
  (ADR-0023): its bend, its beat's whammy bar, vibrato, and slides in and out.
  - A shift or legato slide goes to the next note on its string.
  - The line moves to `core::pitchLine`, shared by playback and export, so the
    file bends as the app plays.
  - On the note's channel, the line is set before the note strikes. It is then
    written as a pitch bend each 128th note while it moves. A value is
    written only when it changes.
  - Seconds become ticks through the conductor track's tempos.
  - A pitch beyond 24 semitones is cut there, with a warning.
- **What is no longer reported dropped.** For such a track, these warnings are
  not given:
  - fret positions;
  - the capo;
  - bends, slides and vibrato;
  - the whammy bar.

  Hammer-ons, pull-offs and the other techniques are still reported.
- **The import.** A text that names a tuning sets the tuning and capo
  (ADR-0257).
  - The channels it names may be as many as the strings of the largest
    tuning it names, so a change to a seven-string tuning reads back.
  - Pitch bends are still dropped on import and reported.

## Consequences

- A guitar part goes to a DAW or another tab editor with each string bending
  on its own. Ghostnote reads it back with the same strings, frets, tuning and
  capo.
- Its notes come back with the same strings and frets. Its bends and slides
  come back as pitch bend that the import drops: the file sounds them, but
  reading them back as techniques is left for later.
- Two six-string guitars and a four-string bass take 15 channels between them,
  or 16 with the drums. A third guitar, or a piano beside them, sends the last
  guitar back to one channel, with a warning.
- A file a channel a string is larger. Each string's pitch bend is written a
  128th note at a time while it moves, and each channel's setup at the start.
  The measured costs are in the pull request.
- Players that do not know RPN 0 bend 2 semitones either way instead of 24, so
  a whole-tone bend sounds as a quarter of one. Every General MIDI player
  knows it.
