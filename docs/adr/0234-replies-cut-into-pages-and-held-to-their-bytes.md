# 0234. Replies cut into pages and held to their bytes

- Status: Accepted
- Date: 2026-12-02

## Context

The chat's tools are `ghostnote-cli`'s commands in another wrapper
(`docs/chat-study.md`, section 5): a tool's reply is under 4 KB unless the
agent asks for more, up to 32 KB, and says how much more there is, with a
cursor for the rest. `read` (ADR-0231) printed every line asked for: four
measures of the 20 tracks of the large song are 6 KB, the whole song 724 KB.
`find` printed every match, and `edit --changes` (ADR-0232) every issue the
steps raised: changing the time signature of a song of 128 measures and four
tracks raises 512, about 40 KB. Nothing held the bytes of the help either:
the list of commands was 5.6 KB, `render --help` 4.9 KB.

## Decision

1. **Pages.** `read` and `find` print what fits in 4096 bytes and end with
   how many lines or matches are left, their bytes and the cursor:
   `more: 437 lines, 23172 bytes: --from 78`; with `--json`, the field
   `"more": {"count", "bytes", "from"}`, there only when there is more.
   `--max-bytes N` (512 to 32768) asks for more or less, `--from N` starts at
   the line or match the cursor names; the same arguments give the same
   items, so the pages joined are the whole. `find` still counts every
   match (`"count"`). A page holds whole lines and matches, one at least,
   and keeps 96 bytes for the line that says more; the bytes are of the
   text, UTF-8, a line's end counted as one. The arithmetic is
   `replyPage()` in `ghostnote_cli_steps`, for the chat's tools to share.
2. **The issues of an edit.** `edit --changes` lists the issues raised, then
   those cleared, while they fit in 4096 bytes (`--max-bytes` up to 32768,
   with `--changes` only), and counts the rest: `more: 467 raised, 0
   cleared, not listed (find --issues lists the song's)`; with `--json`,
   `"issues": {"raised", "cleared", "more": {"raised", "cleared"}}`. The
   raised ones are in the song, where `find --issues` pages them; what an
   edit changed besides (measures as spans, tracks, the rest of the song)
   is not cut.
3. **The help.** The list of commands gives each the first part of its
   description, up to a colon; the command's own `--help` has the whole.
   The help's columns are narrower (26 characters for the names, 70 for the
   descriptions), and the longest descriptions of `render`'s options shorter.
4. **Held by a test.** `tests/cli/reply_bytes.py` writes a song of 128
   measures and four tracks with edit steps and checks: each page of `read`,
   `find --notes` and `find --issues`, with and without `--json`, under 4096
   bytes, and under 32768 with `--max-bytes 32768`, the pages of both sizes
   joined into the same items; `edit --changes` with 512 issues raised under
   4096 and 32768 bytes, saying how many it leaves out; the help of `edit`
   and of each of its sections, the list of commands and every command's
   help under 4096 bytes. The bytes of all the pages joined, of `edit`'s
   help and its sections and of the list of commands are held at the
   figures of `tests/cli/reply_bytes.json`: one that grows fails until its
   figure is raised there (`reply_bytes.py BUILD OUT --record`), and the
   commit that raises it says why. A page's own bytes depend on where it
   cuts, so only the limit holds them.

## Consequences

- On 2026-12-02, on that song: `read` 27,397 bytes in all, 4,023 on its
  first page (the debug build's `ghostnote-cli read` takes about 0.1 s
  either way, most of it opening the file); `--json read` 28,884;
  `find --notes 6:0` 4,452 in two pages; `find --issues` 22,371 in six;
  `edit --changes` with 512 issues raised 4,054 bytes, 45 of them listed.
  `edit --help` 2,614 bytes, its sections 172 to 1,382; the list of
  commands 3,323 (was 5,581); `render --help`, the longest, 4,005 (was
  4,876).
- Paging costs a pass over the items' bytes: with `--json`, each line read
  is escaped once more to count it. Reading the whole large song already
  builds every line (78 ms in the release build), so the cursor saves the
  agent's tokens, not Ghostnote's time; an agent that wants little asks
  for a range.
- A song of 32 KB of lines or more is read in pages whatever is asked:
  `read_budget.py`, which writes a whole song back, asks for 32768 bytes and
  fails when that is not one page.
- `edit` without `--changes` still replies with the song's summary and
  every issue, for scripts; the chat's `edit` tool replies as
  `--changes` does.
- A new step or command grows the help: its figure in `reply_bytes.json`
  is raised with it, and the commit says so.
