# SPDX-License-Identifier: AGPL-3.0-or-later
"""Holds the replies of ghostnote-cli an agent reads to the limits of
docs/chat-study.md, section 5 (ADR-0234), on a song of 128 measures and four
tracks that it writes with edit steps:

- read, find and edit --changes, with or without --json: under 4096 bytes a
  page by default, under 32768 with --max-bytes 32768, and the pages joined
  by their cursors (--from) the same as the whole;
- the help of edit and of each of its sections, the list of commands and the
  help of each: under 4096 bytes.

The bytes of all the pages of each paged reply joined, of the help of edit and
its sections and of the list of commands are held at the figures recorded in
reply_bytes.json: one that grows fails until its figure is raised there, and
the commit that raises it says why. (A page holds what fits, so its own bytes
are held to the limit alone.) The bytes are of the text, UTF-8, a line's end
counted as one.

    reply_bytes.py BUILD OUT [--record]

Prints the bytes of each reply; with --record, writes them to
reply_bytes.json. Exits with 1 when a reply is over its limit or its record,
or the pages do not join into the whole."""

import json
import pathlib
import re
import subprocess
import sys

PAGE = 4096
MOST = 32768
RECORD = pathlib.Path(__file__).with_name("reply_bytes.json")


def cli_path(build: pathlib.Path) -> pathlib.Path:
    for name in ("ghostnote-cli.exe", "ghostnote-cli"):
        path = build / "bin" / name
        if path.is_file():
            return path
    raise SystemExit(f"no ghostnote-cli in {build / 'bin'}")


def run(cli: pathlib.Path, *args: str) -> str:
    done = subprocess.run([str(cli), *args], capture_output=True, check=False)
    if done.returncode != 0:
        raise SystemExit(f"ghostnote-cli {' '.join(args)} failed: {done.stderr.decode()}"
                         f"{done.stdout.decode()}")
    return done.stdout.decode("utf-8").replace("\r\n", "\n")


def size(text: str) -> int:
    return len(text.encode("utf-8"))


def write_song(cli: pathlib.Path, out: pathlib.Path) -> tuple[pathlib.Path, pathlib.Path]:
    """A song of four tracks and 128 measures, each track's first measure
    copied to the others; and the same in 5/4, every voice short."""
    song = out / "reply-bytes.ghost"
    steps = [
        "add-track electric-guitar", "add-track electric-bass", "add-track electric-guitar",
        "add-track drum-kit", "append-measures 1",
        "write 0 0 8 6:0/pm 6:0/pm 6:3 6:5 5:2/h 5:3 4:2 3:2/b=bend:200",
        "write 1 0 8 4:0 4:0 4:3 4:5 3:2 3:3 2:2 2:2",
        "write 2 0 4 3:2+2:3+1:2 r 3:4+2:5+1:4 r",
        "write 3 0 8 d42+d36 d42 d42+d38 d42 d42+d36 d42 d42+d38 d42",
    ]
    count = 1
    while count < 128:
        steps += [f"copy 0 {count}", f"paste {count} insert"]
        count *= 2
    run(cli, "edit", "--out", str(song), *steps)
    short = out / "reply-bytes-short.ghost"
    run(cli, "edit", "--in", str(song), "--out", str(short), "time 0 5/4")
    return song, short


MORE_TEXT = re.compile(r"more: (\d+) \w+, (\d+) bytes: --from (\d+)\n$")


def pages(cli: pathlib.Path, args: list[str], json_reply: bool, field: str,
          most: int) -> tuple[list[str], list[str]]:
    """Every page of a paged reply, following its cursor, and the items of all
    of them: the lines (text) or the values of `field` (JSON, a list of
    arrays' names for find). Checks each page's bytes and what it says is
    left."""
    texts: list[str] = []
    items: list[str] = []
    start = 0
    while True:
        cursor = ["--from", str(start)] if start else []
        prefix = ["--json"] if json_reply else []
        text = run(cli, *prefix, *args, "--max-bytes", str(most), *cursor)
        texts.append(text)
        if size(text) > most:
            raise AssertionError(f"{' '.join(args)}: a page of {size(text)} bytes, over {most}")
        if json_reply:
            reply = json.loads(text)
            for name in field.split(","):
                items += [json.dumps(value) for value in reply.get(name, [])]
            more = reply.get("more")
            left = (more["count"], more["bytes"], more["from"]) if more else None
        else:
            found = MORE_TEXT.search(text)
            body = text[:found.start()] if found else text
            lines = body.splitlines()
            if field == "matches":  # find's last line counts the matches
                lines = lines[:-1]
            items += lines
            left = tuple(int(group) for group in found.groups()) if found else None
        if left is None:
            return texts, items
        if left[2] <= start:
            raise AssertionError(f"{' '.join(args)}: the cursor does not move on from {start}")
        start = left[2]


def main(build: str, out: str, *flags: str) -> int:
    cli = cli_path(pathlib.Path(build))
    song, short = write_song(cli, pathlib.Path(out))
    measured: dict[str, int] = {}  # held at the figures recorded
    pages_seen: dict[str, int] = {}  # held to the limit alone
    problems: list[str] = []

    def held(name: str, text: str, limit: int = PAGE, recorded: bool = True) -> None:
        (measured if recorded else pages_seen)[name] = size(text)
        if size(text) > limit:
            problems.append(f"{name}: {size(text)} bytes, over the limit of {limit}")

    # The paged replies: the first page by default, then every page of 4 KB
    # and of 32 KB joined into the same items.
    paged = [
        ("read", ["read", str(song)], "lines"),
        ("find --notes", ["find", str(song), "--notes", "6:0"], "beats"),
        ("find --issues", ["find", str(short), "--issues"], "issues"),
    ]
    for name, args, field in paged:
        for json_reply in (False, True):
            label = ("--json " if json_reply else "") + name
            text_field = field if json_reply else ("matches" if name.startswith("find") else "lines")
            small, small_items = pages(cli, args, json_reply, text_field, PAGE)
            large, large_items = pages(cli, args, json_reply, text_field, MOST)
            held(label + ", the first page", small[0], recorded=False)
            held(label + " --max-bytes 32768, the first page", large[0], MOST, recorded=False)
            if len(small) < 2:
                problems.append(f"{label}: one page; the song should take more than {PAGE} bytes")
            if small_items != large_items:
                problems.append(f"{label}: the pages of {PAGE} and of {MOST} bytes differ")
            measured[label + " (all pages)"] = sum(size(text) for text in small)

    # edit --changes with more issues raised than fit.
    for json_reply in (False, True):
        prefix = ["--json"] if json_reply else []
        label = ("--json " if json_reply else "") + "edit --changes"
        text = run(cli, *prefix, "edit", "--in", str(song), "--changes", "time 0 5/4")
        held(label, text, recorded=False)
        if ('"more":{"raised"' if json_reply else "\nmore: ") not in text:
            problems.append(f"{label}: does not say how many issues it leaves out")
        text = run(cli, *prefix, "edit", "--in", str(song), "--changes", "--max-bytes",
                   str(MOST), "time 0 5/4")
        held(label + " --max-bytes 32768", text, MOST, recorded=False)

    # The help of the steps, the commands and each command.
    help_text = run(cli, "edit", "--help")
    held("edit --help", help_text)
    sections = json.loads(run(cli, "--json", "edit", "--help"))["sections"]
    for section in sections:
        held(f"edit --help {section['name']}", run(cli, "edit", "--help", section["name"]))
        held(f"--json edit --help {section['name']}",
             run(cli, "--json", "edit", "--help", section["name"]))
    commands = run(cli, "--help")
    held("--help", commands)
    names = re.findall(r"^  ([a-z][a-z-]*) ", commands.split("SUBCOMMANDS:")[1], re.MULTILINE)
    for name in names:
        text = run(cli, name, "--help")
        if size(text) > PAGE:
            problems.append(f"{name} --help: {size(text)} bytes, over the limit of {PAGE}")

    record = json.loads(RECORD.read_text(encoding="utf-8")) if RECORD.is_file() else {}
    if "--record" in flags:
        RECORD.write_text(json.dumps(measured, indent=2) + "\n", encoding="utf-8", newline="\n")
        record = measured
    for name, bytes_now in measured.items():
        recorded = record.get(name)
        note = ""
        if recorded is None:
            problems.append(f"{name}: no figure in {RECORD.name} (reply_bytes.py --record)")
        elif bytes_now > recorded:
            problems.append(f"{name}: {bytes_now} bytes, {bytes_now - recorded} more than the "
                            f"{recorded} recorded; if it must grow, raise its figure in "
                            f"{RECORD.name} and say why in the commit")
        elif bytes_now < recorded:
            note = f" (recorded {recorded})"
        print(f"{name}: {bytes_now}{note}")
    for name in record:
        if name not in measured:
            problems.append(f"{name}: recorded but not measured")
    for name, bytes_now in pages_seen.items():
        print(f"{name}: {bytes_now}")
    for problem in problems:
        print(f"FAIL {problem}")
    print(f"{len(names)} commands' help under {PAGE} bytes")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
