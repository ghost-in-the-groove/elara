# 0238. Every export on the export queue

- Status: Accepted
- Date: 2026-12-02

## Context

ADR-0107 moved saving and the PDF export to workers and left MusicXML and MIDI
on the interface thread, "quick next to PDF". The resource study of
2026-12-01 (UI-1, IO-1) found them not so quick on the large song of the
benchmarks (20 tracks, 500 measures, 160k notes): the window stopped drawing
and answering for 100 to 155 ms while MusicXML was written, 349 to 389 ms for
`.mxl` and about 30 ms for MIDI, before a slow disk adds its flush. The MIDI
file was also written by its own path (`QSaveFile`), while `io` writes every
other format whole or not at all through `writeFileAtomically`.

The export as audio (ADR-0210) will need a worker of its own too, and two
exports writing at once would only compete for the disk.

## Decision

- `exportMusicXml()` and `exportMidi()` work as `exportPdf()` does: they start
  the work on the export queue (one thread, in the order asked) and return.
  The song shown, an immutable snapshot, goes to the worker as it is, without
  a copy; edits made meanwhile are not in the file.
- On the interface thread, after the work: `report()` with what the format
  left out, or `editFailed()` with why the file could not be written, then
  `exportFinished(file, written)`. Work that cannot start, with no song,
  reports the same way once the call has returned. The two calls return
  nothing: the window never used what they returned.
- `io` writes both files (`exportMusicXmlFile`, `exportMidiFile`): flushed
  under a temporary name, then renamed over the file. The bytes are the same
  as before.
- Every later export, the audio export first, runs on this queue.

## Consequences

- An export holds the interface thread for about 20 µs (0.07 ms at most),
  however large the song; the work itself takes as long as before
  (`docs/performance.md`, 2026-12-02).
- A window closed while an export runs waits for it, as for a PDF: the
  document's queue finishes the jobs left in it before it goes.
- Tests wait for `exportFinished` instead of reading a returned value. The
  export benchmark (`bench -- "Export benchmarks"`) keeps the time held on
  the interface thread in view.
