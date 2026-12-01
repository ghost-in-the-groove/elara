# Piano roll study: what players love and hate

Date: 2026-12-01. The owner moved the piano roll into 1.0 (`docs/SCOPE.md`).
Before planning Ghostnote's (`docs/roadmap.md`, "The piano roll"), this study looked
at the piano rolls players come from: what they praise, what they complain about,
and how the programs that also write scores keep both views of the same notes.

## 1. Method and limits

Web only: the vendors' manuals, reviews (Sound On Sound, MusicRadar, Scoring
Notes) and players' posts (KVR, the Steinberg, Image-Line, Ableton, MuseScore
and Avid forums, GitHub discussions). Reddit and Gearspace could not be read, so
some popular complaints may be missing. Old posts are dated where the program
has changed since. Nothing was tried by hand in the programs.

## 2. Conclusion

1. **Editing without switching tools wins.** Click to add, drag to move or
   lengthen, a click or a key to remove, the last length remembered (FL Studio,
   Ableton). Tool switching and modifier chords are the commonest complaint.
2. **One controller lane at a time is everyone's weak spot** (FL Studio, Logic,
   Ableton's session clips, Bitwig's expressions, Cubase's forgetful lanes).
   Several lanes stacked on the notes' time axis, with names, sensible heights
   that are remembered, and ramps by default, is what players ask for.
3. **Players want to see the other tracks**: ghost notes in each track's colour,
   always available (FL Studio, Cubase, REAPER, Pro Tools). Reopening the editor
   or one window per part is hated.
4. **Help with the key should highlight, not hide.** Notes outside the key stay
   visible; rows can fold to the pitches in use (Ableton, Studio One, Cubase).
5. **The view must not move by itself.** It opens on the notes, does not jump to
   the start of the part (Cubase, ten years of reports), and the mouse wheel
   scrolls as it does elsewhere (REAPER's zoom is hated).
6. **Where the score is the truth, nothing may be reinterpreted behind the
   player's back.** Cubase's display quantize, which shows something other than
   what plays, draws the angriest threads. Dorico keeps a written and a played
   length and draws both; when players miss which one they are editing, they get
   surprised.
7. **On a fretted instrument, a pitch edit must keep the hand where it is.**
   Dorico moves transposed tablature notes to "random" strings and prefers open
   strings; Guitar Pro's MIDI capture spreads notes over the neck. Both are
   complained about.
8. **A piano roll that crashes or loses data is worse than none.** MuseScore 3's
   was labelled unstable in its own handbook and was dropped from MuseScore 4,
   which also stopped reading its played lengths and broke the guitar plugins
   built on them.

## 3. Program by program

### FL Studio
- Loved: editing without tools (left click adds, right click deletes, the last
  length is reused); ghost notes of the other channels, which can be made
  editable; scale highlighting and chord stamps; strum, arpeggiate and chop on
  the selection.
- Hated: the event editor shows one target at a time; ghosts are all one grey and
  several channels cannot be edited at once; some per-note features work only
  with FL's own instruments; the view can open away from the notes.

### Ableton Live
- Loved: chance and velocity ranges per note; scale highlighting and fold to the
  notes used or to the scale; few tools ("just edit"); keyboard editing in Live 12
  (the arrows go from note to note, with Shift they lengthen); several clips at
  once.
- Hated: for years no split, strum or chord tools; the draw tool draws new notes
  where players expect it to lengthen one; zooming by dragging the ruler; keys
  that cannot be remapped.

### Logic Pro
- Loved: selection commands (lowest or highest notes, equal positions); Scale
  Quantize; the Brush tool with Collapse Mode (only the pitches in use); the
  Step Sequencer; the original note dimmed while one is dragged.
- Hated: one controller lane in the piano roll; no scale highlighting and no
  ghosts of other tracks; functions behind cryptic key commands; the view
  jumping while drawing.

### Bitwig Studio
- Loved: expressions inside each note (gain, pan, pitch); chance and repeats per
  note; several clips layered; note effects instead of destructive edits.
- Hated: for years a basic piano roll without strum, chop or ramps; scale
  highlighting asked for over years; one expression lane at a time; handles that
  overlap near a note's end.

### Cubase
- Loved: the Logical Editor (edits by rule); controller lanes with ramps that bend
  into curves; several parts edited together (Cubase 13); one range covering notes
  and lanes; drum maps with named rows in any order; the Scale Assistant.
- Hated: controller lanes that forget their set-up and height, show numbers
  instead of names and cannot hide when empty; the view jumping to the start of a
  part; features hard to find; note names with sharps only.

### Studio One
- Loved: lane drawing shapes and a box to scale or tilt the data; the Scale Panel
  (in and out of the scale coloured, rows folded); chords followed by the notes;
  the Drum Editor; notes heard while their velocity is dragged.
- Hated: no rule-based editor; velocity stalks of a chord overlapping; scale
  tools that must be applied again after each change.

### REAPER
- Loved: several tracks in one editor with a list of which are shown and which
  editable; everything remappable; as many lanes as needed, named; a drum view that
  hides empty rows; piano roll, notation and list as views of the same notes.
- Hated: defaults that need much setting up; the mouse wheel zooming instead of
  scrolling; a weak notation view.

### Pro Tools
- Loved: several tracks in one editor, coloured by track; the editor docked at
  the bottom of the window; velocity drawn with lines and shapes; the arrows going
  from note to note.
- Hated: features behind modifier keys only; no drum note names until 2025;
  straight shapes only for controllers.

### Dorico (Key Editor)
- Loved: it docks under the score in Write mode and follows what is selected in
  it; a written and a played length per note, both drawn; ties, beams and rests
  decided by the program, whatever the input; any number of lanes, resizable.
- Hated: missing which length is being edited; transposed tablature notes moving
  to other strings unless each has its string set, open strings preferred;
  velocity edits that do nothing on sounds driven by controllers; dynamics edited
  in the lanes becoming hidden dynamics in the score.

### MuseScore
- Loved (MuseScore 3): a velocity per note, as an offset from the dynamics or as
  a value of its own; a played start and length that leave the notation alone,
  which let-ring plugins for guitar relied on; tuplets on the grid.
- Hated: unstable, by its own handbook; one staff at a time, no copy and paste;
  removed from MuseScore 4, which stopped playing the played lengths saved by 3.
  A new one was planned for 2025; as of 4.7 it had not come back.

### Sibelius, Guitar Pro, TuxGuitar, Notion
- Sibelius has no piano roll: a played velocity, start and length per note are
  typed as numbers. A plugin that draws them was praised and found slow to use.
- Guitar Pro has no piano roll. Its MIDI capture takes one channel per string;
  its fret choice spreads notes over the neck.
- TuxGuitar's matrix toggles cells a measure at a time, useful mainly for drums.
- Notion draws a bar over each note on the staff, dragged for the played start
  and length, with a command that puts them back to the notation; players found
  it more intuitive than a piano roll.

## 4. What Ghostnote takes from it

The tasks are in `docs/roadmap.md`, "The piano roll". In short:

- **One panel under the score, on the song's time axis**, as Dorico's and Pro
  Tools' editors dock under their main view: the notes over stacked lanes for
  volume, pan and dynamics, each lane named, its height kept.
- **The score is the truth.** The piano roll edits the written notes; starts
  and lengths snap to written values, tuplets among them, and the score writes
  the ties, rests and beams. Nothing is shown that the score does not hold, and
  nothing is reinterpreted later.
- **What plays is drawn with what is written.** A note's bar is what it plays;
  where let ring or staccato make that differ from its written length,
  the written length is marked too, so the two never look alike by surprise.
- **Pitch edits keep the hand.** A note keeps its string and changes fret when it
  can, otherwise goes where the hand already is: the fretting Ghostnote has
  (ADR-0196) already keeps tied and legato notes on their strings, keeps written
  fingers and weighs open strings against shifts.
- **Velocity comes from the score.** Ghostnote plays velocities from dynamics,
  accents, ghost notes and hairpins (ADR-0045, ADR-0078). The dynamics lane shows
  the velocity each note gets and edits the dynamics and hairpins that make it,
  so nothing lives only in the lane, unlike Dorico's hidden dynamics.
- **Editing without tools to switch**, every command with keys the player can
  change (Edit ▸ Keys…, ADR-0202), notes heard as they are placed, one undo step
  per gesture.
- **Other tracks as ghosts in their hues**, the key's notes shaded but never
  hidden, names spelled as the key spells them (flats too), drums as rows named
  after the kit's pieces with the empty ones folded away.
- **The view stays where the player put it**: it opens on the caret's notes,
  follows playback as the score does, and never jumps otherwise.

## 5. Beyond the first piano roll

Planned too, each a task of its own in `docs/roadmap.md`:

- **A played start and length apart from the written ones** (Dorico, MuseScore
  3, Notion, Sibelius). It needs two lengths per note in the model and the
  native format. The piano roll draws both and always says which one it edits,
  since missing that is what surprises Dorico's players; a command puts the
  notes back to their notation, as Notion's does. A MIDI file's notes keep
  where they were played while the score shows them on the grid.
- **A velocity of its own per note**, beyond dynamics and accents: an offset
  from them or a value of its own, as MuseScore 3 kept them, marked on the
  note's stalk. A MIDI file's velocities are kept note by note.
- **One MIDI channel per string** for MIDI guitars (Guitar Pro, Cubase before
  14, Logic). Ghostnote's MIDI export uses one channel per track, so it drops the
  strings, bends, slides and vibrato; a channel per string keeps the strings
  and writes each string's bends as pitch bend.

Left out: **chance, repeats and other variations per note** (Ableton, Bitwig,
Logic's Step Sequencer) do not belong in a score.

## 6. Sources

- FL Studio: https://forum.image-line.com/viewtopic.php?p=2058410,
  https://forum.ableton.com/viewtopic.php?p=1769595
- Ableton Live: https://www.soundonsound.com/reviews/ableton-live-12,
  https://www.kvraudio.com/forum/viewtopic.php?p=8032267
- Logic Pro: https://musicradar.com/reviews/apple-logic-pro-x-105,
  https://www.kvraudio.com/forum/viewtopic.php?p=8533609,
  https://support.apple.com/guide/logicpro/lgcp204e230e/mac
- Bitwig Studio: https://bitwig.com/userguide/latest/working_with_note_events,
  https://www.kvraudio.com/forum/viewtopic.php?p=7474957
- Cubase: https://www.soundonsound.com/reviews/steinberg-cubase-pro-13,
  https://forums.steinberg.net/t/key-editor-it-needs-to-be-reviewed/678864,
  https://forums.steinberg.net/t/what-you-hear-and-what-you-see-in-the-score-editor/1026031,
  https://www.scoringnotes.com/reviews/cubase-14-score-editor/
- Studio One: https://www.soundonsound.com/techniques/studio-one-music-editor-tricks,
  https://www.kvraudio.com/forum/viewtopic.php?p=8532732
- REAPER: https://www.soundonsound.com/techniques/set-reapers-midi-editor-drums,
  https://www.kvraudio.com/forum/viewtopic.php?p=6935076,
  https://www.kvraudio.com/forum/viewtopic.php?p=6466509
- Pro Tools: https://www.soundonsound.com/techniques/midi-editing-pro-tools,
  https://duc.avid.com/showthread.php?t=287940
- Dorico: https://www.scoringnotes.com/reviews/dorico-4-review,
  https://forums.steinberg.net/t/tablature-transposition-issue/776147
- MuseScore: https://github.com/orgs/musescore/discussions/16925,
  https://musescore.org/en/4.5-and-beyond
- Sibelius: https://www.scoringnotes.com/reviews/graphical-midi-tools-plug-in-brings-sequencer-like-capabilities-to-sibelius/
- Guitar Pro: https://www.guitar-pro.com/docs/gp8/tools/midi-capture,
  https://kvraudio.com/forum/viewtopic.php?p=8817777
- TuxGuitar: https://sources.debian.org/src/tuxguitar/1.2-25/TuxGuitar/share/help/edit_matrix.html
- Notion: https://www.manualsdir.com/manuals/854655/presonus-notion-6-notation-software-boxed.html?page=55
