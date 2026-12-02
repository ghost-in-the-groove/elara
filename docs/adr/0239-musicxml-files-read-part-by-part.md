# 0239. MusicXML files read part by part

- Status: Accepted
- Date: 2026-12-02

## Context

ADR-0007 reads a MusicXML document as one pugixml tree and reads the parts
after the first on several threads from it. The text is parsed in place and
each element keeps its text (`parse_embed_pcdata`), which took the import of
the huge song of `scripts/usage.py` (20 parts, 1500 measures, 73.3 MiB of
XML) from 579 to 412 MiB. The resource study of 2026-12-01 (IO-4) found that
peak still the highest of any file: the whole tree, about three and a half
times the text, lives until the last part is read, though each part only
ever reads its own elements. The tree is also built on one thread before any
part is read.

## Decision

- A file, and the score unpacked from an `.mxl` archive, is scanned once for
  the `<part>` elements that are children of the root
  (`detail::partSpans`). Outside the parts the scan passes over comments,
  processing instructions, CDATA sections and quoted attribute values as the
  parser does. A part ends at the first `</part>` after its start, found by
  the standard library's search for that text: walking through every tag of
  a part cost ten times as much (32 ms for the 33 MB of the large song of
  the benchmarks, against 3 ms).
- The text without the parts is parsed first: the part list, the work, the
  identification, the credits. Each part is then parsed in place as a
  document of its own, on the thread that reads it, and freed once the part
  is read. The first part is still read before the others, since it writes
  the measure headers they read.
- At most four parts are in flight. Each holds its tree until it is read, so
  this bound sets the peak, not the number of cores (huge song: 159 MiB with
  two in flight, 179 with four, 232 with eight, 379 with all twenty).
- The text is parsed whole, as before, when the scan cannot follow it (no
  part, a document type with an internal subset, a second root, a part left
  open), when it is not UTF-8, or when the text without its parts is not a
  `score-partwise` document. Nothing has been parsed in place by then, so the
  text is parsed as it is.
- When a part does not parse, the text is read again (the file, or the score
  unpacked again from the archive) and parsed whole, which says where it
  breaks. That is also what happens to a part cut short by a `</part>` in one
  of its comments or attribute values. So the song, the warnings and the
  errors are always those of the text parsed whole.
- Text the caller keeps (`importMusicXml(std::string_view)`) is still parsed
  whole: splitting it would need a copy first. It is the reference the tests
  compare the files against.

## Consequences

- The huge song imports in 176 MiB of private memory instead of 408, and the
  large song's file in about 90 ms instead of about 115, the parsing now
  spread over up to four threads (`docs/performance.md`, 2026-12-02).
- The text of a file stays in memory until the import ends, since every
  part's strings point into it.
- A part that does not parse costs a second read of the file; only broken
  files pay it.
- `bench -- "MusicXML import benchmarks"` times both the text parsed whole
  and a file read part by part.
