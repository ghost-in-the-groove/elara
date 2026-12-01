# 0198. The measure after a jump outlined before it plays

- Status: Accepted
- Date: 2026-11-29

## Context

Following playback, the view goes to the system of the measure playing
(ADR-0170). At the end of a repeat, an ending to skip or a sign, playback
leaves the order of the page: the next measure is not the one to the right
but one earlier, or further on. Players reading along lose their place there;
Guitar Pro's sudden jump back to the start of a repeat is a complaint, and
"show the next measure after a repeat" is asked for by name.

## Decision

- `audio::Sequence::jumpAfter(played)` gives the written measure played after
  a played measure when it is not the one written after it: a repeat going
  back, an ending skipped, a sign or a coda. The order is the sequence's
  (`core::Song::playOrder()`), so every jump the player follows is found, and
  only those.
- While that measure plays, the score outlines the measure playback goes to,
  across its system, with "Next" over its corner
  (`ScoreDocument::jumpAt(seconds)`). It goes once playback is there.
- `ghostnote-cli render --cursor-at SECONDS` adds `"jumpsTo"` to the cursor when
  a jump follows the measure played then, and the text "then measure N".

## Consequences

- The outline shows only while playing; with playback stopped nothing jumps.
- Where the measure to go to is on another system or page the outline shows
  when the view gets there; the view still follows a system at a time.
- Finding a jump is a lookup in the played measures the cursor already does;
  nothing is laid out or sequenced for it.
