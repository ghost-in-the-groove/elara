# Architecture

## Modules

```mermaid
flowchart TD
    app["app (Qt Quick / QML)"] --> core
    app --> audio_juce
    app -.-> io
    app -.-> notation
    cli["cli (elara-cli, headless)"] --> core
    cli --> audio_juce
    cli --> audio_fluid
    cli -.-> io
    cli -.-> notation
    cli --> update
    app --> update
    audio_juce["audio/backend_juce (JUCE)"] --> audio
    audio_fluid["audio/backend_fluid (FluidSynth)"] --> audio
    audio["audio (sequencer, synth, WAV)"] --> core
    io["io (importers/exporters)"] -.-> core
    notation["notation (layout engine)"] -.-> core
    update["update (newer Elara on GitHub)"] --> core
    core["core (musical model)"]
```

Dashed modules do not exist yet. Boundaries are enforced twice: CMake target
links (a module can only use what it links) and `scripts/verify_architecture.py`
(include rules, run by `scripts/elara.py check`).

| Module | Target | Responsibility | Milestone |
|---|---|---|---|
| `src/core` | `elara_core` | Musical model, commands with undo/redo | 1 |
| `src/io` | `elara_io` | Native `.elara` format (ADR-0006), MusicXML import and export (ADR-0007, ADR-0008), MIDI import and export (ADR-0009), Guitar Pro 3-8 import (ADR-0010), text tablature import (ADR-0209) | 1, 2 |
| `src/notation` | `elara_notation` | SMuFL font metrics (ADR-0011); layout of standard notation and tablature into a display list, staves aligned in systems, line breaking and pages, or strips of one endless page for a continuous view, SVG output (ADR-0012, ADR-0013, ADR-0014, ADR-0057), PDF output with the glyphs drawn from the font's outlines (ADR-0074); where the keyboard entry caret shows and the caret a click picks (ADR-0032) | 3 |
| `src/audio` | `elara_audio` | Sequencer: songs as played, in seconds (ADR-0017); the built-in synthesizer, offline rendering (ADR-0018) and real-time playback (ADR-0019); WAV and FLAC reading (ADR-0067), WAV writing; the tuner's pitch detection (ADR-0028); what a foot pedal's MIDI messages ask for (ADR-0199); sound banks (ADR-0043), SFZ instruments through its own sampler (ADR-0066), with a drive for overdriven guitars (ADR-0203) | 0, 4, 6 |
| `src/audio/backend_juce` | `elara_audio_juce` | System audio devices via JUCE: output, the input the tuner listens to (ADR-0029), and the MIDI inputs foot pedals send through (ADR-0199) | 0, 4, 6 |
| `src/audio/backend_fluid` | `elara_audio_fluid` | SoundFonts (SF2, SF3) as sound banks, through FluidSynth (ADR-0043), in stereo (ADR-0207) | 4 |
| `src/update` | `elara_update` | Whether a newer Elara is out: what to ask GitHub's API and what its answers say, the releases or, while none is published, the commits on `main` since the build; the commit the build was made from, read at every build (ADR-0192) | 7 |
| `src/cli` | `elara-cli`, `elara_cli_steps` | Headless access to every feature, JSON output; the steps of `elara-cli edit` in a library of their own, on core and notation only, that unit tests run against a song: each step declared once in a table, its verb, forms and the function that runs it (ADR-0218) | 0+ |
| `src/app` | `elara` | Qt Quick UI; paints the notation display list into page textures for the Qt scene graph, opens and lays out scores on worker threads (ADR-0015), saves, exports PDF and keeps recovery copies of unsaved songs on workers too (ADR-0106, ADR-0107); edits the song, enters notes and edits measures at a caret, toggles note effects and sets their kinds, bends and beat effects, selects, copies, pastes and transposes measures, also from one song open to another, a tab each (ADR-0160) (ADR-0031, ADR-0032, ADR-0033, ADR-0036, ADR-0038, ADR-0055, ADR-0056, ADR-0058, ADR-0060) | 0+ |

## Key decisions

- **One model, many views.** Tablature, staff, piano roll and timeline read the
  same `elara_core` objects (`Song > Track > Staff > Measure > Voice > Beat >
  Note`, ADR-0004). A live song is a `Document`: every edit is a reversible
  command, so undo/redo is uniform (ADR-0005).
- **Notation is a pure function.** `elara_notation` turns the model into a
  display list (glyphs, lines, positions) without Qt. The app paints that list
  into page textures for the Qt scene graph (ADR-0015); tests snapshot it as
  SVG/JSON and check the app's pixels without a screen. Systems are laid out
  independently of each other (in parallel), so re-layout can be incremental
  per system.
- **Qt draws, JUCE plays** (ADR-0002). JUCE is used as a headless library inside
  `elara_audio_juce`; nothing else sees JUCE types.
- **Headless first** (ADR-0003). Every feature is reachable from `elara-cli` and
  verifiable by tests without a screen or speakers.

## Threads

| Thread | Owner | Rules |
|---|---|---|
| Main / GUI | Qt event loop (also JUCE's message thread) | Owns the model; all edits happen here |
| Audio callback | JUCE device | No allocation, locks, I/O or logging; reads immutable snapshots / lock-free queues |
| Workers | `core::WorkerPool::shared()`, one thread fewer than the cores (ADR-0053) | Jobs of `forEachIndex`: layout, import, export, sequencing, offline render; the calling thread takes jobs too. Never used by the audio callback |

Open question (milestone 4): on Linux, Qt's event loop does not service JUCE's
message queue. Device-change notifications may need a dedicated JUCE message
thread there. Tracked in ADR-0002.
