# Roadmap

Milestones from `docs/SCOPE.md`. Each task should fit in one working session and
one pull request, with a test that proves it. Tick the box in the same PR.

## Milestone 0 - Foundation

- [x] Repository layout, contributor guide, ADRs, glossary
- [x] CMake presets, vcpkg manifest, pinned JUCE, Qt 6.12 install script
- [x] Task runner `scripts/elara.py` (doctor, check, build, test, format, guard, cli, app)
- [x] Architecture guard and clang-format check
- [x] `elara-cli`: `version`, `render-tone`, `devices`, `tone`
- [x] Every test but the app's under AddressSanitizer and UndefinedBehaviorSanitizer:
      the `sanitize` preset and CI job (ADR-0105)
- [x] Qt Quick window with a test-tone button through JUCE; `--smoke-test`
- [x] CI workflow for Windows, macOS and Linux
- [x] First green build on Windows (MSVC 19.44, Qt 6.12.1, JUCE 9.0.6)
- [x] First green CI run on GitHub (Windows, macOS, Linux)

## Milestone 1 - Musical model (`elara_core`)

Done when a song can be built, edited, undone and saved/loaded from the CLI.

- [x] Rational durations (`Fraction`) and time positions; tuplet arithmetic
- [x] Pitch and spelling (step, alter, octave), MIDI number conversion
- [x] Tuning and fret/string <-> pitch mapping, capo
- [x] Song > Track > Staff > Measure > Voice > Beat > Note hierarchy
- [x] Time and key signatures, tempo map
  - [x] A tempo change from any measure, with the CLI `tempo-from` step and the
        app's measure popup (ADR-0042)
  - [x] Gradual tempo changes, accelerando and ritardando (ADR-0082)
    - [x] In the model and playback, read from Guitar Pro 6-8, kept by the
          native format
    - [x] Drawn after the tempo mark
    - [x] Typed in the CLI and the measure popup
    - [x] Written in MusicXML (words and dashes, both ways) and MIDI (steps)
- [x] Signs and jumps (segno, coda, D.C., D.S., Fine, To Coda) in the play order,
      `.elara` and the CLI (ADR-0049)
  - [x] Read from Guitar Pro 5 and GPIF, read and written in MusicXML
  - [x] Drawn in the score
  - [x] Set from the measure popup in the app
- [x] Sections of a song (intro, verse, chorus) named where they start
  - [x] In the model, `.elara` and the CLI `section` step; read from Guitar
        Pro 3-8, read and written in MusicXML and MIDI (ADR-0062)
  - [x] Drawn in the score, boxed above the first staff (ADR-0063)
  - [x] Named from the measure popup in the app
- [x] Note articulations and effects (bend curve, slide, hammer/pull, palm mute,
      dead note, harmonics, vibrato, ties) as data
- [x] Measure validation (voice fills its measure), rests auto-fill
- [x] Command pattern with undo/redo
- [x] Native format v1 (zip container + JSON), round-trip tests
- [x] `elara-cli new`, `elara-cli dump --json` (model snapshot used by later tests)

## Milestone 2 - Importers (`elara_io`)

- [x] Self-made test corpus with `SOURCES.md`
- [x] Guitar Pro 7-8 (`.gp`) import with `elara-cli import`
- [x] Guitar Pro 6 (`.gpx`) import
  - [x] Arpeggios of Guitar Pro 6-8 as rolled chords: a strum spread from the
        lowest note upwards, from the highest downwards (ADR-0025, ADR-0076)
  - [x] Drum notes that name an element of the program's kit and a variation,
        as the General MIDI key of that piece (ADR-0177)
- [x] Guitar Pro 3/4/5 (binary) import
  - [x] Keyboards reaching into both clefs on a grand staff, split at middle C
        (ADR-0075)
- [x] MusicXML import (partwise, `.mxl`) with `elara-cli import`
  - [x] Chord symbols and words between beats split the held note into tied
        notes instead of being dropped (ADR-0096)
- [x] MusicXML export (text and `.mxl`) with `elara-cli export`, tested by round trip
- [x] MIDI import/export with `elara-cli import`/`export`, tested by round trip
  - [x] Played velocities as a dynamic per measure, accents and ghost notes (ADR-0045)
- [x] `elara-cli import <file> --json` snapshot tests per corpus file
- [x] Export as MusicXML… and Export as MIDI… in the app, beside Export as PDF…,
      telling what the format leaves out
- [x] Import warnings in the app: what opening a file approximated or dropped,
      told when it opens and listed from the status bar while it is open
- [x] Guitar Pro files checked against the losses players report in other
      editors' importers, a corpus file and a test for each: consecutive bends
      kept apart, a harmonic with vibrato, accented titles and names from
      Guitar Pro 3-5, tenutos from Guitar Pro 6-8 (`reported-losses.gp`,
      `reported-losses-v5.gp5`, `reported-losses-v4.gp4`)

## Milestone 3 - Notation engine (`elara_notation`)  -> usable as a viewer

- [x] SMuFL metadata loading (Bravura), glyph metrics
- [x] Horizontal spacing, beaming, stems, accidentals for one staff
- [x] Tablature staff layout with effects notation
- [x] Systems and pages: line breaking, justification, multi-track scores
  - [x] Grand staves (a piano's treble and bass staves): a brace and barlines
        through both (ADR-0073)
  - [x] Rolled chords of keyboards and other instruments without frets: an
        arpeggio line left of the chord (ADR-0076)
- [x] Repeat barlines, repeat counts and alternate endings (ADR-0016)
- [x] Double barlines: two thin lines closing a section (ADR-0103)
  - [x] In the model and kept by the native format; drawn on every staff
  - [x] Read from Guitar Pro 3-8, read and written in MusicXML
  - [x] Set at the caret: a chip in the measure popup and the CLI `barline`
        step, one undo step
- [x] Triplet feel: pairs of eighths or sixteenths played long and short (ADR-0104)
  - [x] In the model and kept by the native format; heard in playback and MIDI export
  - [x] Read from Guitar Pro 3-8, read and written in MusicXML
  - [x] Changed from a measure on with the CLI `feel` step, one undo step
  - [x] Drawn above the staff where it changes
  - [x] Set in the measure popup
- [x] Tuplet numbers, with a bracket when no beam shows the group (ADR-0040)
- [x] Rhythm under tablature shown without standard notation (ADR-0041)
- [x] Tablature read from arm's length: larger fret numbers and technique
      texts; the time signature only on a tablature that stands alone (ADR-0113)
- [x] Chord diagrams large enough to read at 100 %: wider strings and frets,
      larger dots and marks (ADR-0113)
- [x] Tempo marks at the start and at every tempo change (ADR-0042)
- [x] Dynamics marks under the staff where the loudness changes (ADR-0044)
- [x] Hairpins (crescendo, diminuendo; ADR-0078)
  - [x] In the model, read from Guitar Pro 6-8 and kept by the native format
  - [x] Read and written in MusicXML
  - [x] Drawn under the staff
  - [x] Played as a velocity ramp
  - [x] Typed at the caret
- [x] Whammy bar curves and depths, and tapping, slap and pop, above the staff
      (ADR-0061)
- [x] Grace notes (ADR-0079)
  - [x] In the model, read from Guitar Pro 3-8 and kept by the native format
  - [x] Read and written in MusicXML
  - [x] Drawn as small notes and fret numbers
  - [x] Played by borrowing time
  - [x] Typed at the caret
- [x] Chord symbols: names and diagrams above the staff (ADR-0080)
  - [x] In the model, read from Guitar Pro 3-8 and kept by the native format
  - [x] Read and written in MusicXML
  - [x] Drawn above the staff, with diagrams on fretted staves
  - [x] Typed at the caret
  - [x] Transposed with the notes
- [x] Incremental relayout (only the systems an edit touches)
  - [x] Pages an edit leaves as they were keep their textures instead of being
        painted again
  - [x] Only the measures and systems an edit changed are measured and laid out
        again; the rest is reused (ADR-0052)
- [x] `elara-cli render --svg` snapshot tests: every corpus file on pages
- [x] PDF export: `elara-cli render --pdf` and Export as PDF… in the app, the
      glyphs drawn from the music font's outlines (ADR-0074)
- [x] Score view in the app: pages painted on worker threads and shown as scene
      graph textures, open-file dialog and drag and drop, track and view selection,
      smooth zoom (ADR-0015)
  - [x] Continuous view: the music as one scroll, cut into strips of whole
        systems between them (ADR-0057)
  - [x] Recent scores on the welcome pane and in an Open recent menu, kept for
        the next start (ADR-0071)
- [x] Beat text: words above the beat, "let it ring", "ad lib." (ADR-0081)
  - [x] In the model, read from Guitar Pro 3-8, MusicXML both ways and kept by
        the native format
  - [x] Drawn above the staff
  - [x] Typed at the caret
- [x] Lyrics: a syllable per verse under the beats that sing it (ADR-0084)
  - [x] In the model, read from Guitar Pro 4-8 and kept by the native format;
        verses typed as text placed on the beats with notes
  - [x] Read and written in MusicXML
  - [x] Drawn under the staff
  - [x] Typed at the caret
- [x] Fermatas: short, normal and long holds on notes and rests (ADR-0085)
  - [x] In the model, held in the timeline, playback and MIDI export
  - [x] Read and written in MusicXML and kept by the native format
  - [x] Drawn above the staff, under it for a lower voice
  - [x] Set at the caret
- [x] Slurs: beats slurred to the next, drawn over the notes they join (ADR-0086)
  - [x] Hammer-ons, pull-offs and legato slides slurred on the standard staff, grace notes too (ADR-0097)
  - [x] Slides drawn on the standard staff: lines between notes, into and out of a note (ADR-0098)
- [x] Ghost notes: noteheads between parentheses on the standard staff (ADR-0099)
- [x] Natural harmonics: diamond noteheads on the standard staff (ADR-0100)
- [x] Tremolo picking: slashes through the stem on the standard staff (ADR-0101)
- [x] Clef changes: a measure changes its staff's clef, drawn smaller before the barline (ADR-0087)
- [x] Measure repeats: a measure plays the measure, or the two measures, before it (ADR-0102)
  - [x] In the model and kept by the native format; heard in playback and MIDI export
  - [x] Read from Guitar Pro 6-8 simile marks
  - [x] Drawn on standard notation and tablature
  - [x] Read and written in MusicXML
  - [x] Set at the caret
- [x] Tenuto and portato: held notes, drawn by the notehead, beyond the staccato dot (ADR-0088)
- [x] Staccatissimo: a quarter of the note's length, a wedge in the place of the staccato dot (ADR-0094)
- [x] Breath marks and caesuras: a little off the end of the beat, drawn after it (ADR-0095)
  - [x] In the model and kept by the native format
  - [x] Read and written in MusicXML
  - [x] Drawn on standard notation, clear of the notes, across lines
  - [x] Set at the caret
- [x] Octave lines: 8va, 8vb, 15ma and 15mb over the beats whose notes they write nearer the staff (ADR-0089)
  - [x] In the model and kept by the native format
  - [x] Read and written in MusicXML, read from Guitar Pro 6-8
  - [x] Drawn on standard notation, over barlines, cut and repeated at system breaks
  - [x] Set at the caret
- [x] Trills: notes alternated with the next step of the key, or any note up to an octave away, at their speed (ADR-0090)
  - [x] In the model, played and kept by the native format
  - [x] Read and written in MusicXML, read from Guitar Pro 3-8
  - [x] Drawn on standard notation with a wavy line, and in a lane over tablature
  - [x] Set at the caret
- [x] Mordents and turns: quick notes on the steps of the key at the start of a note (ADR-0091)
  - [x] In the model, played and kept by the native format
  - [x] Read and written in MusicXML, read from Guitar Pro 6-8
  - [x] Drawn on standard notation and in a lane over tablature
  - [x] Set at the caret
- [x] Sustain pedal: beats under the pedal ring on until it comes up (ADR-0092)
  - [x] In the model, played and kept by the native format
  - [x] Read and written in MusicXML and in MIDI files (controller 64)
  - [x] Drawn under standard notation: "Ped.", a line with notches at the changes and a hook
  - [x] Set at the caret
- [x] Fingerings: the finger that plays each note and, on strings, the one that plucks it (ADR-0093)
  - [x] In the model and kept by the native format
  - [x] Read and written in MusicXML, read from Guitar Pro 3-5
  - [x] Drawn over or under the notes, small and left of them for a fretting hand
  - [x] Set at the caret

## Milestone 4 - Playback  -> usable as a player

- [x] Sequencer: model -> timed events, tempo map, repeats (ADR-0017)
- [x] FluidSynth integration, MuseScore General SF3
  - [x] SoundFont playback through FluidSynth: sound banks in the renderer and the
        player, `elara-cli soundfont`, `render-audio`/`play --soundfont` (ADR-0043)
  - [x] A SoundFont chosen in the app (any SF2 or SF3, such as MuseScore
        General), kept for the next start, `--soundfont FILE`
  - [x] MuseScore General in the packages, played until another sound is
        chosen, `--included-soundfont` (ADR-0069)
  - [x] The SoundFont in stereo: a drum kit's drums and stereo samples keep
        their place, the track's pan balancing the two sides (ADR-0207)
- [x] SFZ instruments and a guitar SFZ library
  - [x] SFZ instruments through Elara's own sampler, each note bent on its own:
        `elara-cli sfz`, `render-audio`/`play --sfz` (ADR-0066)
  - [x] SFZ instruments for the guitars and the basses: chosen in the app and
        kept for the next start, `--guitar-sfz`/`--bass-sfz`, and
        `--sfz guitars=FILE`/`basses=FILE` in `elara-cli`
  - [x] FLAC samples, read by the sampler like WAV ones (ADR-0067)
  - [x] Takes picked at random for each note (`lorand`/`hirand`), as many
        free guitar libraries do
  - [x] Guitar techniques mapped to a library's keyswitches and controllers:
        palm mutes, dead notes and harmonics, found by name (ADR-0068)
  - [x] A library's legato samples for hammer-ons and pull-offs: a keyswitch
        named for legato or `trigger=legato` regions (ADR-0070)
  - [x] A clean electric guitar SFZ (FreePats, CC0) in the packages: "Use the
        included guitar" and `--included-guitar-sfz` (ADR-0072)
- [x] Articulation rendering (bends, slides, legato, palm mute, harmonics, strums, tremolo picking; ADR-0022, ADR-0023, ADR-0025)
- [x] Overdriven and distortion guitar tracks keep their drive when an SFZ
      library plays them: a drive stage after the sampler, chosen by the
      track's instrument, in `render-audio` and the app (ADR-0203)
- [x] A track's sound changed after it is made: its General MIDI program
  - [x] The model, one undo step "Change sound", the 128 programs named, the
        `edit` step `program` (ADR-0206)
  - [x] In the app: the sound of each track chosen in the song panel and in
        Sound > Track sound, the programs by family, named in each language
  - [x] Changing during the song, as a mix change of the program: in the
        model, playback and the native format, `edit` step
        `mix-change <track> <m> program <n>` (ADR-0208)
  - [x] Sound changes read from Guitar Pro 3-8: a mix table's instrument, a
        Sound automation naming one of the track's sounds (ADR-0208)
  - [x] Sound changes read from and written to MIDI (program changes) and
        MusicXML (a `<sound>`'s MIDI program) (ADR-0208)
  - [x] Sound changes shown in the score: the program's name above the
        track's first staff (ADR-0208)
  - [x] Sound changes set in the app: Sound > Sound from here, at the
        caret's beat, and Remove the sound change here (ADR-0208)
- [x] Mixer (volume, pan, mute, solo): playback (ADR-0020) and the app, in the song panel (ADR-0039)
  - [x] Volume and pan changing during the song: in the model, playback and the
        native format, read from Guitar Pro 3-8, `edit` step `mix-change`
        (ADR-0191)
  - [x] Read from and written to MIDI as channel volume and pan (ADR-0191)
  - [x] MusicXML changes read and written, as a MIDI instrument's volume and
        pan in a `<sound>` (ADR-0191)
  - [x] Guitar Pro 3-5 transitions as gradual changes, reached over the
        table's beats (ADR-0194)
  - [x] The changes shown in the song panel and edited at the caret (ADR-0193)
- [x] `elara-cli render-audio` offline render + event-log tests, with a built-in synthesizer (ADR-0018)
- [x] Real-time playback through the built-in synthesizer, `elara-cli play` (ADR-0019)
  - [x] A device that restarts at another sample rate gets a player made at that
        rate, from the same place in the music
- [x] Transport, playback cursor and click-to-seek in the app, `elara-cli render --cursor-at`
  and `--time-at`

## Milestone 5 - Editor

- [x] Selection model and keyboard-driven entry (fret numbers, durations)
  - [x] Drum entry: lanes for the kit pieces, hits toggled at the caret, in the
        CLI and the app (ADR-0035)
  - [x] Keyboard entry in the app: a caret on the score, frets (two digits as one
        undo step), note values and dots, rests, delete, clicks that place the
        caret (ADR-0032)
  - [x] Note names at the caret on any pitched staff, chords, semitone moves, in
        the CLI and the app (ADR-0034)
  - [x] Note effects toggled at the caret: ties, legato, slides, bends, vibrato,
        palm mutes, dead and ghost notes, let ring, harmonics, accents,
        staccato, in the CLI and the app: one key each and a panel in the entry
        bar (ADR-0037, ADR-0038)
  - [x] Dynamics at the caret, holding until the next change; new notes take
        the dynamic in force (ADR-0047)
  - [x] Tuplets at the caret: a triplet button and menu in the entry bar,
        Ctrl+2 to Ctrl+9 (ADR-0050)
  - [x] Voices 1 to 4 at the caret: `voice` in the CLI, Alt+1 to Alt+4 and a
        voice button in the app (ADR-0032)
  - [x] An edit the song refuses says why, in words of the app's and a name
        of the CLI's, and changes nothing (ADR-0180)
- [x] Copy/paste of measures, insert/delete measures, transposition (ADR-0026, ADR-0027)
  - [x] Measures at the caret in the app: insert before or after, delete, time
        and key signatures from that measure on (ADR-0033)
  - [x] Measure selection in the app: Shift+arrows, select all, copy, paste over
        or insert, transpose (ADR-0036)
- [x] Tuning and capo changes, keeping the pitches or the frets
  - [x] `makeRetune()` and the CLI `tuning` step (ADR-0046)
  - [x] Tuning presets and capo in the song panel
- [x] A tuning that changes within a track, as from standard tuning to drop D
  - [x] The model, the native format, the edit step `tuning ... from` and the
        song report (ADR-0201)
  - [x] Read and written in MusicXML, drawn above the staff where the tuning
        changes (ADR-0201)
  - [x] Changed from the measure popup, and followed by the tuner (ADR-0201)
- [x] Edit every element of milestone 1 from the UI
  - [x] Song panel: new song, title, artist, tempo, time and key signatures,
        length, tracks of any instrument, undo and redo, saving (ADR-0031)
  - [x] Every line of the credits (subtitle, album, words, music, copyright,
        transcriber, notes): the CLI `credit` step and the song panel (ADR-0059)
  - [x] Bends of any form at the caret: bend, bend and release, pre-bend,
        pre-bend and release, 1/4 to 2 steps, in the CLI and the effects panel
        (ADR-0055)
  - [x] Strums, pick strokes and tremolo picking on the caret's beat, in the
        CLI and the effects panel (ADR-0056)
  - [x] Kinds of note effects at the caret: slides in and out, harmonics of
        every kind, wide vibrato and marcato, in the CLI and the effects panel
        (ADR-0058)
  - [x] Whammy bar (dives, dips, pre-dives, returns) and tapping, slap and pop
        on the caret's beat, in the CLI and the effects panel (ADR-0060)
  - [x] Dynamics, ppp to fff, from the caret's notes to the next change, in
        the effects panel (ADR-0047)
  - [x] Techniques of strings (hammer-ons, palm mutes, dead notes, harmonics)
        on fretted staves only; the effects panel shows what the caret's
        instrument plays (ADR-0077)
  - [x] Repeats and alternate endings at the caret's measure
    - [x] One undo step, "Change repeats", and the CLI `repeat` and `ending`
          steps (ADR-0016)
- [x] Spanish and English translations (Qt Linguist, ADR-0030)
- [ ] More languages: at least German, French, Italian, Portuguese
      (Brazil), Russian, Japanese, Simplified Chinese and Korean, each
      musical term checked against the words Guitar Pro, MuseScore and Dorico
      use in that language, so players find the names they already know
- [x] Unsaved changes kept through a crash: a copy written a few seconds after
      each change, offered back at the next start (ADR-0106)
- [x] Saving and PDF export on workers: the window goes on while they are
      written, and edits made meanwhile stay unsaved (ADR-0107)
- [x] One layout and one sequence at a time, only the newest request waiting,
      with counts the smoke test prints (ADR-0110)
- [x] Edits say what they change: a mix change runs no layout or sequence,
      credits, chords, texts, lyrics and sections no sequence (ADR-0111)
- [x] The player prepared on a worker after edits, a new song or a new sound
      bank: events, buffers and new sounds off the interface thread (ADR-0112)
  - [x] The first Play and a device's new sample rate too: playback starts once
        the song's sounds are made, a second with MuseScore General (ADR-0148)
- [x] Layout adjustments: the automatic layout first, then what a writer may
      change where it is not enough, stored on what it adjusts
  - [x] Layout issues: overlapping noteheads, accidentals, fret numbers,
        syllables, chord names and dynamics, and measures wider than the page,
        found on finished pages and reported by `render --issues` (ADR-0150)
  - [x] Two voices on one staff a second apart or in unison do not collide
        (ADR-0151)
  - [x] No layout issue over the corpus and songs made at random (ADR-0150)
  - [x] System and page breaks stored per measure, in files and the CLI (ADR-0152)
  - [x] The line breaker keeps the stored breaks; the cache follows them (ADR-0152)
  - [x] Lock the breaks of a range, and unlock them (ADR-0152)
  - [x] Layout settings of a song: staff size, margins, spacing, in the CLI (ADR-0153)
  - [x] The app and PDF export read the layout settings; a dialog sets them
  - [x] Room before a beat (ADR-0152)
  - [x] Room survives edits, copy and paste (ADR-0152)
  - [x] A measure looser or tighter (ADR-0152)
  - [x] Clear the layout adjustments of a range (ADR-0152)
  - [x] A Layout menu: the commands at the caret, with their keys (ADR-0152)
  - [x] Marks on the score where the layout is adjusted (ADR-0152)
  - [x] Layout issues found on the worker and shown in the status bar (ADR-0150)
  - [x] The caret's system keeps its place on screen after an edit
  - [x] Grips to drag room and spacing on the score; breaks stay with the
        keys and the Layout menu (ADR-0152)
  - Offsets of single marks are not planned: room, spacing and the rules
    cover what the layout gets wrong (ADR-0152)
- [x] Several songs open at once, in tabs, with measures copied between them
      (ADR-0160)
  - [x] One clipboard for every song open: measures copied in one song are
        pasted in another, shared with the song they came from; the CLI
        `edit --from` and `copy ... from` steps
  - [x] Songs in tabs: new, open, close and switch; files opened together
        load in parallel; the transport follows the song shown
- [x] Measures that add up: the app says which measures are short or long and
      by how much, fills them with rests, and types without overwriting what
      follows
  - [x] How much a voice is short or long, and the rests that fill it, in the
        CLI's issues
  - [x] Fill the short voices of a range of measures with rests, one undo step
  - [x] The app counts and lists the short and long measures of the tracks
        shown, found again only where an edit changed them; Fill with rests in
        the Edit menu
  - [x] A mark at a short measure's gap on the page, never printed
  - [x] Insert mode: typing a note on a beat puts a new beat before it, pushing
        what follows on; a measure pushed past its barline runs long (ADR-0021)
- [x] Typing at anyone's pace: the second digit of a fret within 0.7 s, 1.5 s
      or until another key (Edit menu, kept with the window's settings)
- [x] Strings and frets that keep the hand from jumping, suggested for a
      passage and left to the player to change
  - [x] The search, `elara-cli fretting` and the edit step (ADR-0196)
  - [x] Edit ▸ Choose strings and frets (Ctrl+Shift+F) in the app, for the
        selected measures or the caret's
  - [x] A note moved to the string above or below, keeping its pitch and its
        ties (Ctrl+Up/Down, the edit step `string <up|down>`)
- [x] Notes put with the mouse, a way in besides the keyboard
  - [x] The note a click puts where the staff writes it: `enterWritten()`,
        `notePlaceAt()`, the edit step `pitch E5`, `render --note-at` (ADR-0200)
  - [x] Edit ▸ Notes by click (Ctrl+Shift+N) in the app: the note under the
        pointer with its ledger lines, a click puts it, Shift and a click adds
        it to the chord
- [x] Keys the player chooses: every command's keys changed in one dialog,
      a clash named before it is kept, the defaults restored, kept with the
      window's settings; the default keys checked on AZERTY, QWERTZ and
      Spanish layouts
  - [x] Edit ▸ Keys…: every menu command's keys given, taken away and
        restored, a clash named before the key moves, the keys that type in
        the score refused, kept with the window's settings (ADR-0202)
  - [x] The default keys checked on AZERTY, QWERTZ and Spanish layouts: no
        AltGr key, shifted digits and signs kept as Qt matches them
        (ADR-0204)
- [x] Help ▸ Keyboard guide… (F1): the score's own keys with what they do, the
      note effects with theirs and the commands used most while typing with
      the keys the player gave them, held by tests to the keys the score keeps
      (ADR-0205)
- [ ] Keys from other programs: Edit ▸ Keys… offers sets of default keys
      like Guitar Pro's, MuseScore's and Dorico's for the commands Elara
      shares with them, taken from their published shortcut lists; the keys
      the player chose always win over the set's

## The interface

The window redrawn around the score (`docs/interface.md`), after looking at how
Guitar Pro, MuseScore and Dorico lay out the same job.

- [x] The window's bands: the command bar with the menus and the transport, the
      song string, the tool row and the status bar; one set of colours, sizes
      and icons (ADR-0108)
- [x] The note effects as a palette docked at the left of the score, lit with
      the caret's note, each key in the corner of its tile; the zoom keeps
      fitting when a panel opens (ADR-0109)
- [x] The song panel, the popups, the tuner and the dialogs in the interface's
      own controls, each track in its own hue; the measure popup fits a short
      window
- [x] The welcome pane as a home: what to do at the left, the recent scores
      beside it
- [x] The page in the dark theme: dark paper and light ink, black on white
      when it leaves the program (ADR-0114); the staves' lines dimmer than the
      notes and the fret numbers on them (ADR-0174)
- [x] After a review of the whole window: one look for whatever is chosen, the
      paper the brightest surface, the palette's signs from the music font, the
      tuner docked beside the score, measure ticks on the song string, one side
      panel at a time in a narrow window
- [x] The window remembers its size, its panels, its zoom and the dark page
      from one run to the next (ADR-0137)
- [x] A command palette: every command by name, with its keys; recent ones
      first, a measure number, a section, "tempo 90" or "3/4" typed into it
      (ADR-0135)
- [x] Following playback a system at a time, held off by a scroll by hand; the
      caret marks where playback starts while it is stopped, and the measure
      playing or the caret's is shaded across every staff (ADR-0170)
- [x] Every track at once at a smaller staff size, two systems a page where
      the staves allow it (ADR-0171)
- [x] A track or a view shown before comes back with its pages instead of being laid
      out again (ADR-0175)
- [x] Nothing runs past the right margin: a measure wider than the page gets smaller
      staves, and a section's name, a beat's text and a tempo mark end with their
      system (ADR-0176)
- [x] The A-B loop as a band over its measures on the score (ADR-0172)
- [x] The caret's cell frames the fret number or the note instead of covering it, the
      playback cursor hides while the score is worked on, and a song opens from its top
      (ADR-0173)

## Milestone 6 - Practice tools

- [x] Metronome with count-in, A-B loop, speed 25-200 %
  - [x] Speed and metronome in the sequencer, the CLI and the app's transport; playback keeps its place in the music when the speed changes (ADR-0024)
  - [x] Count-in and A-B loop in the player and the CLI (ADR-0024)
  - [x] Count-in and A-B loop in the app's transport; the loop keeps its place in the music when the speed changes
- [x] Tuner: pitch detection, microphone input, the app panel, `elara-cli tune` and `listen` (ADR-0028, ADR-0029)
- [x] Practice that users ask for by name
  - [x] The speed in steps of 1 %: the slider, − and + beside it, and the Sound
        menu (Ctrl+Shift+Down and Up)
  - [x] Play, pause and turn pages with a MIDI pedal
    - [x] The map of triggers learned from the pedal, the MIDI input,
          `elara-cli midi-inputs` and `pedal` (ADR-0199)
    - [x] In the app: Sound ▸ MIDI pedal…, to choose the input and learn each
          action; Page Down and Page Up turn the pages
  - [x] A speed trainer that raises or lowers the speed of the loop pass after pass
    - [x] The schedule, the next pass's song taken as the loop goes back to A,
          and `elara-cli trainer` (ADR-0195)
    - [x] In the app: the speed popup and the Sound menu; marking B goes back to A
  - [x] Named loops, saved with the song
    - [x] The model, the native format, the edit steps `loop` and `unloop`, and
          `--loop-named` for `play` and `trainer` (ADR-0197)
    - [x] In the app: Sound ▸ Saved loops, to choose one, save the A-B loop or
          the selected measures by name, and remove one
  - [x] The measure playback goes to after a repeat, an ending or a sign,
        outlined while the measure before it plays (ADR-0198)

## Milestone 7 - Distribution

- [x] Installers: MSIX/MSI (Windows), DMG (macOS), AppImage/Flatpak (Linux)
  - [x] Portable packages built and smoke-tested by CI: ZIP (Windows), disk image
        (macOS), tarball (Linux), `elara.py package` (ADR-0048)
  - [x] The app icon on the window, `elara.exe`, the macOS bundle and a Linux
        desktop entry, drawn from its SVG at build time (ADR-0064)
  - [x] An MSI installer (Windows) and an AppImage (Linux), built and
        smoke-tested by CI with `elara.py package --installers` (ADR-0065)
- [x] Packages built with the vcpkg that CI tests, at the manifest's baseline
- [x] Update check: the app asks GitHub at start and from the Help menu whether
      a newer Elara is out, the releases or, while none is published, `main`;
      it tells, never installs (`elara-cli update-check`, ADR-0192)
- [ ] Release automation and 1.0
  - [x] Releases drafted from a version tag: the version checked across the
        sources, a changelog, the packages and their checksums on a draft
        that is published by hand (`elara.py release`, ADR-0138)
  - [ ] 1.0
