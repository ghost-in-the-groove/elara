# 0152. Layout adjustments

- Status: Accepted
- Date: 2026-11-27

## Context

Ghostnote lays out every page by rules (ADR-0012 to ADR-0014) and lays it out again
after every edit, only where the edit reached (ADR-0052). A writer edits a
measure far before the end, or inserts music, and the score stays laid out.
Two things are still missing:

- **Stability.** Line breaks are chosen for the whole song at once, for the
  most even spacing (ADR-0014). An edit can move the breaks of systems far from
  it. Nothing tells the engine "keep these systems as they are".
- **Exceptions.** Where the rules do not give what the writer wants (this
  measure starts a system, this beat needs a little more room), there is
  nothing to say so with.

Other editors answer both in ways that age badly: positions stored as
coordinates of a page, which a reflow leaves behind, or adjustments kept by
system, which is not music. The model here is made of values addressed by
index (ADR-0004, ADR-0129); nothing in it has an identity to hang an
adjustment on.

## Decision

- **Layout stays a pure function** of the song, the staves shown, the font and
  the options. No rule prefers what the layout was before: the incremental
  layout stays equal to a full one, the CLI can check everything, undo is
  exact.
- **Stability comes from stored breaks, not from memory.** A writer who wants
  systems to stay says so with system and page breaks; "lock" turns the breaks
  of the current layout into stored ones. Between two stored breaks the engine
  still chooses.
- **An adjustment is stored on what it adjusts.** A beat's on the `Beat`; a
  measure's in a per-measure vector inserted and removed with the measures. It
  follows its music through insertion, removal, undo, copy and paste with no
  identity and no measure numbers kept anywhere; removing the music removes
  it.
- **Spacing adjustments and offsets are different kinds.** A spacing
  adjustment changes what the spacing and the line breaker work with and
  cannot make ink overlap, since a spring never goes under its ink. Offsets
  (moving one mark after layout) are not part of this decision.
- **Two scopes for what belongs to a measure**, since breaks depend on how wide
  the music is, and that on what is shown: a track's own measure layouts when
  it is shown alone, the song's when staves of more than one track are.
  `LayoutScope` names one.
- **Nothing vertical per system.** Distances between staves and systems come
  from the ink and from the song's settings, never from an adjustment of one
  system, which would not survive a reflow.
- **Foreign coordinates are not imported**: imports are laid out by Ghostnote.
- **What is not used costs nothing.** `MeasureLayout` is two bytes (a `Break`
  and a spacing in percent). `Track` and `Song` each hold a
  `SharedOptional<std::vector<MeasureLayout>>`, a null pointer until the first
  adjustment of the scope and again once every entry is back to the default:
  a song without adjustments allocates, copies, compares and saves as before.
  Once used, a scope holds one entry per measure (1 KB for 500 measures),
  shared by the song's copies and replaced as a whole by a change.
- **Breaks**: `Break::System` and `Break::Page` start a system or a page at the
  measure; `Break::Keep` keeps the measure on the system of the one before
  while it fits; `Break::Auto` leaves it to the line breaker. The first
  measure's means nothing.
- **Commands**: `changeBreaks(song, scope, {measure, break}...)` sets several
  at once as one undo step, "Change breaks"; it changes what is drawn, never
  what sounds (ADR-0111), and its vectors count in the history's budget
  (ADR-0121).
- **Under edits**: measures inserted get the default; measures removed take
  their layouts with them, in every scope, and undo brings them back; measures
  pasted over keep their layouts (they belong to the place, not to the music
  pasted); a track removed takes its own.
- **Files**: `.ghost` writes `"layout"` on the song and on each track, a sparse
  array of the measures that differ (`{"measure": 12, "break": "system"}`),
  and nothing when a scope is empty, so a song without adjustments is written
  byte for byte as before. `formatVersion` stays 1: an older reader ignores
  it, and ADR-0139 warns before it is lost. MusicXML and MIDI export write
  none of it, and their warnings say so: "system and page breaks dropped" and
  "measure spacing dropped", for the song and for each track.
- `ghostnote-cli edit` has the step `break <measure> <system|page|keep|auto>
  [track <n>]`; `dump --json` shows each scope's breaks.
- **The spacing of a measure**: `MeasureLayout::spacing`, a percent of the
  measure's ideal spaces from 50 to 200 (100 by default), in the same two
  scopes as the breaks. Measuring multiplies each spring's ideal length by it,
  and by the settings' density (ADR-0153), before the ink is weighed, so a
  tighter measure never goes under its ink, and the line breaker reads the
  widths it gives: a looser measure moves a break when it no longer fits.
  `changeMeasureSpacing(song, scope, {measure, percent}...)` sets one measure
  or a selection as one undo step, "Change measure spacing", that does not
  change the sound; it shares its checks with `changeBreaks()`. `.ghost`
  writes `"spacing":125` in the scope's `"layout"` entries; `ghostnote-cli edit`
  has the step `measure-spacing <measure> <percent|none> [track <n>]`.
- **Clearing a range**: `resetLayout(song, scope, first, last, parts)` clears
  room, spacing, breaks or all of them (`LayoutParts`) in measures
  [first, last) as one undo step, "Clear layout adjustments", that does not
  change the sound: room before the beats of the scope's tracks (every track
  for the song's scope), spacing and breaks in the scope's measure layouts.
  It copies only the measures that hold room, so the others stay shared
  (ADR-0051), and a scope left with nothing holds no measure layouts.
  `layoutAdjustmentCount()` counts the same without changing anything, a byte
  per beat read, so the app can say how many before it clears them.
  `ghostnote-cli edit` has the step `reset-layout <first> <last>
  <room|spacing|breaks|all> [track <n>]`, and its output says what the last
  one cleared (`"cleared"`).
- **Marks**: `notation::layoutMarks(page, song, staves)` says where a laid-out
  page holds adjustments, from the page's column, measure and system boxes and
  the song: the room of each column as the layout reads it, and the spacing
  and break of each measure in `layoutScope()`. A mark stands on the top of
  its system's ink. The marks are not in the display list, so they are never
  painted, printed or exported, and finding them lays nothing out: the app
  asks for those of the pages it has made while its Show layout adjustments
  switch is on, and draws them over the pages; turning it on or off paints no
  page again. `ghostnote-cli render --marks` reports them.
- **Grips**: while the marks are shown, the caret's measure has a grip above
  each of its columns, for its room, and one above its closing barline, for
  its spacing, found from the caret page's boxes like the marks. A drag
  steps a quarter staff space or 10 % and shows each step without editing
  the song: a copy of it, which shares every measure but the one the edit
  replaces (ADR-0051), is laid out through the layout lane, which runs only
  the newest request (ADR-0110), with the view's own memory, so a step lays
  out the systems of one measure. Letting go executes the step shown last
  as one undo step; its song equals the preview's by value, so its layout
  reuses every system. Escape before letting go lays out the song as it is.
  `core::setColumnRoom()` and `core::columnRoomAt()` take the column's start
  as well, so a grip edits any column of the caret's measure and the caret
  stays. Breaks have no grip: a break is not a length, and a key or the
  Layout menu sets it at the caret.
- **Room before a beat**: `Beat::room`, a signed byte in the padding after the
  duration, so a beat is no larger (a test pins its size on every compiler),
  in quarter staff spaces from -8 to 40 (-2 to 10 staff spaces). Whole
  quarters keep equality exact, which the incremental layout and undo rely
  on. A column's room is the largest positive room of the beats of the shown
  staves that start there, or, when none is positive, the most negative. It is
  read with the ink of the beats, a byte per beat. It goes into the space before
  the column: the spring after the column before it, or, for the first column,
  the measure's lead, which is all ink, so only positive room changes it. A
  spring is `max(ideal + room, ink + max(room, 0)) + stretch × ideal` from
  stretch 0 up and `max(ideal × (1 + stretch) + room, ink + max(room, 0))`
  below: room is a fixed length that justification does not scale, positive
  room goes past the ink, negative room stops at it, stretching stays linear as
  the line breaker needs, and without room the length is what it was. Since
  columns are shared, room moves the column on every staff of the system.
  `setRoom(song, caret, quarters)` sets it on the caret's beat as one undo step
  ("Set room", "Remove room") that does not change the sound; a measure that
  differs only in room is notation only. What the app's Layout menu changes is
  the column's room: `setColumnRoom(song, caret, tracks, quarters)` puts it on
  the caret's beat, or on the free slot on the first beat starting there in the
  caret's staff, else in the staves of the tracks shown, and clears the room of
  the column's other beats in the same step, so that a column has one room. `.ghost` writes `"room":1.5` on a beat
  in staff spaces, a multiple of 0.25, and nothing at 0; `ghostnote-cli edit` has
  the step `room <spaces|none>`.
- **Room follows the beat.** No edit rebuilds a beat from parts, so a beat
  keeps its room through every entry edit, header change, transposition,
  retuning, undo and redo; a removed beat takes its room with it. A beat split
  so that another can start inside it (`splitBeatAt`, ADR-0096) keeps its room
  on the part that starts where it started; the other parts have none.
  Copy and paste carry the room of the beats they copy, a written-out measure
  repeat the room of the measure it played. Measures pasted over keep their
  measure layouts, new measures get the default. Importers write no room.

## Consequences

- Breaks are the first adjustment; room before a beat, the spacing of a
  measure and the song's layout settings follow under the same rules. The
  incremental layout counts a measure whose spacing changed in the scope its
  staves read as a changed measure: it and the one after are measured again,
  as after a one-note edit; spacing in a scope the staves do not read
  measures nothing again.
- The page layout reads the breaks of the scope its staves call for,
  `layoutScope()`: the track's when every staff shown is of one track, the
  song's otherwise. In ADR-0014's line breaker a system or page break starts a
  system: no candidate system runs over it, so the problem splits there and
  the systems between two breaks depend only on the measures between them. A
  system that ends at a stored break is justified as the last system is (left
  at its natural width when it fills less than the last system's fill). A
  system starting at a kept measure costs a penalty (1e5) above any cost of
  spacing and below an overfull system, so a keep is broken only when keeping
  it would overfill a system. A page break starts a page, not spread to the
  bottom margin; on a page as long as the music it is a system break.
  `measuresPerSystem` wins over stored breaks. `layoutIssues()` reports a
  system that starts at a kept measure as `keepBroken`. The incremental
  layout needs nothing new: breaks change no measure's width, so a change of
  breaks measures nothing again; the line breaks are found again, as on every
  call, and systems with the same measures and stretch are reused.
- Locking is breaks, not a state: `lockedBreaks()` reads the system boxes of
  laid-out pages, with no layout of its own, and gives a system break at the
  first measure of each system of a range and a keep at every other measure;
  measure 0 and page breaks stay as they are. One `changeBreaks()` sets them,
  one undo step. After it an edit that fits changes no system, and the cache
  lays out again only the edited measure's system; an edit that overfills one
  breaks a keep, which `layoutIssues()` reports. Each system of a lock ends at
  a stored break, so one that fills less than the last system's fill is then
  left at its natural width. Unlocking sets the range's system breaks and
  keeps back to auto, page breaks staying.
- Two scopes mean a writer who shows one track alone and then the whole band
  sees two sets of breaks. That is what the widths call for; a later command
  may copy one scope's into the other.
- A song with breaks on every measure of every track holds 1 KB per track per
  500 measures, and inserting a measure copies each scope's vector once.
- No offsets of single marks for now (decided once the grips were done).
  Guitar Pro's page design mode, the closest model to Ghostnote's, drags beat
  positions and measure widths, which room and spacing cover; MuseScore,
  Dorico and Finale move single marks too. The automatic layout leaves no
  overlap over the corpus and songs made at random (ADR-0150), and an offset
  would cost every song memory: a pointer in each `Beat`, whose padding is
  spent, and a beat on the display list's movable items. A mark the rules
  place badly that room cannot fix reopens the question.
