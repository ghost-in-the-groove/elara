# 0257. A MIDI guitar read a channel a string

- Status: Accepted
- Date: 2026-12-02

## Context

A MIDI guitar, a hexaphonic pickup with its converter, sends each string on a
channel of its own, so that each string can bend on its own: in mono mode,
string 1 (the high E) on the first channel, string 6 on the sixth. Guitar Pro's
MIDI capture takes it so, and so do Logic and Cubase before 14. A recording
made that way keeps that in the file: one MIDI track whose six channels each
play one string.

The import read each channel of each MIDI track as a track (ADR-0009). Such a
guitar came in as six tracks of one string each, none with a fret: the guitar
was there, but cut in six.

MIDI says nothing of strings. A file cannot tell a guitar's six channels from
a band's instruments, a choir's voices or a piano spread over channels. So the
import has to look at the notes. What gives a string away:

- the channels of a guitar lie side by side, from its first;
- a string sounds one note at a time;
- each string plays from its open note up the neck, and the open notes are a
  guitar's or a bass's tuning;
- the channels carry one guitar's or bass's program, or none, as a MIDI
  guitar sends none.

A track's name could say "guitar", but names come in every language and
spelling, and a name says nothing of the strings. It is not used.

## Decision

- **Where.** The channels of one MIDI track are looked at together, a format 0
  file's one track among them. Channels in different MIDI tracks stay apart.
- **Runs.** The channels other than the drums' (10), in order, fall into runs
  of channels side by side; the drums' channel is passed over, so 9 and 11 lie
  side by side. A channel with a program other than the one of the run before
  it starts a new run. A channel with only a program and no notes is part of a
  run: it holds a string's place.
- **Strings.** A run is a guitar's strings when:
  - it has notes on at least three channels, or five when none of them has a
    program, since four voices of a choir can look like the four low strings;
  - its program, if it has one, is a guitar's or a bass's (25 to 40, counted
    from 1);
  - each of its channels sounds one note at a time: a note may still sound a
    32nd note into the next, as a pitch tracker's release comes late;
  - a tuning fits: the first channel is string 1, or a lower string when the
    first strings went unplayed, the next channel the next string, and every
    channel's notes lie between its string's open note and 24 frets above.
    The tunings tried are the guitars' presets for a guitar's program or none,
    and the basses' for a bass's. Of those that fit, the import takes the one
    whose strings' lowest notes are played lowest on the neck (the frets of
    each string's lowest note, added up), and the first tried of equals: the
    standard tuning before drop D, the six-string guitar before the
    seven-string one.
- **One track.** A guitar's channels become one track where the first of them
  was. Each note goes on its channel's string, at the fret its key lies at
  there, whatever string would be nearer. A note still sounding when the next
  on its string starts ends there. The track is fretted, with the tuning found.
  Its program is the channels' one, or an electric guitar's or bass's when they
  have none. The first channel with a volume or a pan gives the track its own;
  later changes, the lyrics and the sustain pedal of all its channels are the
  track's.
- **A tuning named.** A text event "tuning: D2 G2 D3 G3 B3 D4, capo 2" in a
  MIDI track says that its channels are a guitar's strings in that tuning,
  string 1 on the first channel, with the capo. Ghostnote's MIDI export writes
  it (ADR-0258), so that a guitar comes back with its tuning and frets, which
  notes alone cannot say. With it, nothing else is asked of the channels. A
  later one changes the tuning from the measure it falls in. The text is
  removed from the track's texts, so a karaoke file does not sing it.
- **What stays.** A run that is no guitar's strings is read as before, a track
  a channel. Pitch bends are still dropped and reported; reading them as
  bends, slides and vibrato is left for later.

## Consequences

- A MIDI guitar's recording opens as the guitar it is, with tablature, in the
  app and `ghostnote-cli import`.
- The heuristic may be wrong both ways:
  - A guitar tuned in a way no preset holds, a guitar played on fewer than
    three strings, or a guitar without a program played on fewer than five,
    stays a track a string. A string that once plays two notes together, as a
    converter's glitch may make it, keeps the whole guitar apart.
  - Three or more channels side by side in one MIDI track, of one guitar's
    program, each playing one note at a time within a guitar's strings'
    reach, are read as one guitar even when they were three guitars.
- Frets found from the notes are the tuning's guess: an open-E guitar played
  in standard tuning's reach reads as standard tuning, its frets a step off.
  A tuning named in the file is exact.
- It costs a sort of each channel's notes (already made) and a look at each
  note's key per run and tuning tried: nothing measurable beside the rest of
  the import.
