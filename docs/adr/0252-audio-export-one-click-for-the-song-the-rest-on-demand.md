# 0252. Audio export: one click for the song, the rest on demand

- Status: Accepted
- Date: 2026-12-02

## Context

File > Export as audio… asked for a file and wrote the whole song in the
format its name says (ADR-0250, ADR-0251). Most exports are that: the song
as the mixer has it, to hear elsewhere or to send. Some need more, and the
CLI already had part of it (ADR-0210): a range, a sample rate, stems. The
roadmap adds the rest for the window: the range as the score shows it (the
selection, the A-B loop, a saved loop), with or without the master's chain,
and normalised to a peak or to a loudness. Asking all of it every time would
slow the common case down; hiding it would leave the rest to the CLI.

The master's chain today is the soft limiter every mix goes through, in
playback and in the render (`detail::limit`): linear up to 0.75 of full
scale, bending toward it above. Each stem goes through it alone, so stems
summed are not quite the mix when the mix is loud.

## Decision

- **Simple**: File > Export as audio (WAV) writes, without a dialog, the
  whole song as the mixer has it, through the master's chain, at 48 kHz,
  into `exportFile()`'s file (beside the song, or in Documents for a song
  without a file) in the last format chosen, WAV of 16 bits until another
  is; the menu item names it. A file of that name is replaced once the new
  one is whole, as a second export of the same song would be. Its command,
  `file.exportAudioNow`, takes keys like any other.
- **Deep**: File > Export as audio… opens a dialog, then the file dialog
  with the format chosen:
  - the format (WAV of 16 or 24 bits or floats, FLAC of 16 or 24 bits, MP3,
    Ogg Vorbis) and, for the lossy two, the quality; remembered as the last
    format chosen, with the sound when `rememberSound` is on;
  - the range: the song, the selection's measures, the A-B loop, or a saved
    loop by name. The A-B loop is marked in what plays, at the practice
    speed; it is carried to the song as written (`carriedPosition()`), the
    same place in the music, as the measures of a saved loop are
    (`--measures` and `--loop-named` in the CLI);
  - the sample rate: 44.1, 48, 88.2 or 96 kHz (MP3 up to 48);
  - a file a track heard, named after the mix's (`stemPath()`);
  - the master's chain, on or off (`RenderOptions::master`): off, the tracks
    are summed and nothing else, overs kept in floats and clipped in
    integers unless normalised;
  - normalised: off, to a peak (dBFS, -1 by default) or to a loudness (LUFS,
    -14 by default, as most streaming services play).
- **Loudness** is ITU-R BS.1770-4's, integrated as EBU R 128 gates it
  (`LoudnessMeter`): K-weighted, blocks of 400 ms every 100 ms, gated at
  -70 LUFS and 10 LU below. It holds a number every 100 ms, not the audio,
  and measures on the render's writer thread, beside the render. Normalised
  to a loudness, the gain stops where the sample peak reaches -1 dBFS: the
  file is then quieter than asked, and the report says how loud.
- **Normalising takes two passes without a second render**: the render goes
  to a scratch file of floats beside the file, measured as it is made, then
  is read back, scaled and encoded, on a writer thread of its own as the
  render is. The render is the costly part (minutes through a large
  SoundFont), the scratch file is read in a fraction of a second; memory
  stays flat. Stems are scaled by one gain, the mix's, so that they keep
  their balance and still sum to the mix; the mix is measured alongside them
  and not written.
- Every file is written under a temporary name and renamed once every one is
  whole, so that a stop or a failure leaves no file, stems included.
- It lives in `ghostnote_audio` (`exportAudio()`, `exportFiles()`,
  `Normalisation`, `ExportProgress`) so that the window and the CLI share it.
  The CLI takes the same choices: `--no-master`, `--normalize peak|loudness`
  and `--target`.
- The report tells the files a track was written to and the gain normalising
  took, with the loudness or the peak it reached.

## Consequences

- One click covers the common case; every choice is one dialog away, and
  only the format is remembered.
- A normalised export writes the render's floats to disk for a moment (384
  MB for the large song's 1000 s at 48 kHz in stereo) and reads them back:
  on the large song it takes 1.0 s more, to a peak or to a loudness, than
  the plain export's 2.8 s, at the same peak memory of 71 MiB
  (`docs/performance.md`). Normalised stems render the mix once more,
  measured only: a minute's 20 stems take twice as long.
- The master's chain is one limiter today; when the roadmap's master chain
  comes, "with or without" switches all of it.
- A sound that is not the same twice (none today) would make the stems sum
  to a mix other than the one measured; the built-in synthesizer and the
  SoundFonts render the same notes the same way.
