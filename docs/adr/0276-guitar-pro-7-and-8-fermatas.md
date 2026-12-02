# 0276. The fermatas of Guitar Pro 7 and 8 files

- Status: Accepted
- Date: 2026-12-02

## Context

A beat's fermata holds it longer: a short one half as long again, a normal
one twice, a long one three times (ADR-0085). Playback holds every track
together, each stretch of the measure by the longest fermata over it.

Guitar Pro 7 and 8 keep fermatas on the master bar, not on beats, so one
fermata stands over every track:

```xml
<Fermatas>
  <Fermata><Type>Medium</Type><Offset>1/2</Offset><Length>0.5</Length></Fermata>
</Fermatas>
```

- `Type` is `Short`, `Medium` or `Long`.
- `Offset` is where it stands, in quarter notes from the start of the bar, as
  a fraction: `0/1`, `1/2`, `3/1`.
- `Length` is how long Guitar Pro holds it, from 0 to 1.

The reader warned "fermatas dropped". In the public files, one file has 17
fermatas over four bars; two of them stand in a bar whose only beat is a grace
note, which is dropped.

An offset need not be where a beat of every track starts. In that file, a
fermata half-way through a quarter note of one track stands on an eighth of
the other.

## Decision

- **A fermata goes on the beats that start at its offset**, in every voice
  of every staff of every track. A beat that only holds the offset is not
  given it: a whole note held for a fermata on its last quarter would double
  the whole bar.
- **When no beat starts there, it goes on the beats that hold the offset**,
  so that it is not lost.
- `Short` is a short fermata, `Medium` a normal one, `Long` a long one. Two
  fermatas on one beat keep the longer.
- **`Length` is dropped.** The model holds a fermata for a fixed share of its
  beat, by its kind. Guitar Pro's own length has no place in it, and the kind
  already says whether it is short or long.
- A fermata of an unknown kind, or with an offset that is not a fraction, is
  dropped with the warning "unknown fermatas dropped". One on no beat, past
  the end of its bar or in a bar with no beats, is dropped with "fermatas on
  no beat dropped".

## Consequences

- Fermatas from Guitar Pro 7 and 8 are drawn over every track and held in
  playback.
- Guitar Pro 3 to 6 files have no fermatas, so nothing changes for them.
- Placing them walks the beats of only the bars that have fermatas, after
  the staves are read.
