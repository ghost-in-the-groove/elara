# SPDX-License-Identifier: AGPL-3.0-or-later
"""Holds `ghostnote-cli read` to its budget (ADR-0231): for each file, the bytes
read prints for the whole song and for one measure are at most a third of what
`dump --json` prints of the same measures, and the lines read prints,
run as edit steps on the song they were read from, change nothing.

    read_budget.py BUILD OUT FILE...

Prints one line of figures per file and exits with 1 when a file is over its
budget or is changed by its own lines."""

import json
import pathlib
import subprocess
import sys

BUDGET = 1 / 3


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
    return done.stdout.decode("utf-8")


def compact(value: object) -> int:
    return len(json.dumps(value, separators=(",", ":"), ensure_ascii=False).encode("utf-8"))


def dump_bytes(song: dict, first: int, last: int) -> int:
    """What dump --json prints of measures first to last: the song with only
    those measures (its tempo, its tracks and their staves, each with those
    measures), without the credits, which read does not print either."""
    part = {key: value for key, value in song.items() if key != "info"}
    part["measures"] = song["measures"][first:last + 1]
    part["tracks"] = [
        {**track, "staves": [{**staff, "measures": staff.get("measures", [])[first:last + 1]}
                             for staff in track["staves"]]}
        for track in song["tracks"]]
    return compact(part)


def check(cli: pathlib.Path, out: pathlib.Path, source: pathlib.Path) -> bool:
    ghost = out / f"budget-{source.stem}.ghost"
    run(cli, "import", str(source), "--out", str(ghost), "--force")
    song = json.loads(run(cli, "--json", "dump", str(ghost)))["song"]
    count = len(song["measures"])
    ranges = [(0, count - 1)] + ([(1, 1)] if count > 1 else [])
    good = True
    figures = []
    for first, last in ranges:
        read = run(cli, "read", str(ghost), "--measures", str(first), str(last))
        written = len(read.replace("\r\n", "\n").encode("utf-8"))
        dumped = dump_bytes(song, first, last)
        ratio = written / dumped
        figures.append(f"measures {first}-{last}: read {written} bytes, dump {dumped} "
                       f"({ratio:.2f})")
        good = good and ratio <= BUDGET
    lines = run(cli, "read", str(ghost), "--max-bytes", "32768").splitlines()
    if lines and lines[-1].startswith("more: "):
        raise SystemExit(f"{source.name}: read takes more than one page of 32768 bytes")
    edited = json.loads(run(cli, "--json", "edit", "--in", str(ghost), *lines))
    unchanged = edited["undo"]["count"] == 0
    figures.append("written back unchanged" if unchanged else
                   f"written back with {edited['undo']['count']} changes")
    print(f"{source.name}: " + "; ".join(figures))
    return good and unchanged


def main(build: str, out: str, *files: str) -> int:
    cli = cli_path(pathlib.Path(build))
    results = [check(cli, pathlib.Path(out), pathlib.Path(file)) for file in files]
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
