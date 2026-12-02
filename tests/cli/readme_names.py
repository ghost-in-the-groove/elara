# SPDX-License-Identifier: AGPL-3.0-or-later
"""Holds src/cli/README.md to what ghostnote-cli declares: every subcommand is
in the synopsis at its top with every option it takes, and every form of every
edit step is written out in backticks as `edit --help` lists it.

    readme_names.py BUILD README

Prints how many subcommands, options and forms it found; exits with 1 and says
which when the README lacks any.
"""

from __future__ import annotations

import json
import pathlib
import re
import subprocess
import sys

# Options every subcommand takes from the command line as a whole.
GLOBAL = {"--help", "--json"}
OPTION = re.compile(r"^\s+(?:-\w, )?(--[a-z][a-z0-9-]*)", re.MULTILINE)
SUBCOMMAND = re.compile(r"^  ([a-z][a-z0-9-]*)\s", re.MULTILINE)


def cli_path(build: pathlib.Path) -> pathlib.Path:
    for name in ("ghostnote-cli.exe", "ghostnote-cli"):
        path = build / "bin" / name
        if path.is_file():
            return path
    raise SystemExit(f"no ghostnote-cli in {build / 'bin'}")


def run(cli: pathlib.Path, *args: str) -> str:
    done = subprocess.run([str(cli), *args], capture_output=True, check=False)
    if done.returncode != 0:
        raise SystemExit(f"ghostnote-cli {' '.join(args)} failed: {done.stderr.decode()}")
    return done.stdout.decode("utf-8").replace("\r\n", "\n")


def section(help_text: str, title: str) -> str:
    """The lines of a --help section ("OPTIONS:"), up to the next one."""
    start = help_text.find(f"\n{title}\n")
    if start < 0:
        return ""
    rest = help_text[start + len(title) + 2:]
    end = re.search(r"\n[A-Z][A-Z ]+:\n", rest)
    return rest[:end.start()] if end else rest


def synopsis(readme: str) -> dict[str, str]:
    """The README's first text block, the lines of each subcommand joined,
    without their comments."""
    block = readme.split("```text\n", 1)[1].split("```", 1)[0]
    commands: dict[str, str] = {}
    current = None
    for line in block.splitlines():
        found = re.match(r"ghostnote-cli (?:\[--json\] )?([a-z][a-z0-9-]*)", line)
        if found:
            current = found.group(1)
            commands.setdefault(current, "")
        if current:
            commands[current] += line.split("#", 1)[0] + "\n"
    return commands


def holds(text: str, option: str) -> bool:
    return re.search(re.escape(option) + r"(?![a-z0-9-])", text) is not None


def main() -> int:
    cli, readme_path = cli_path(pathlib.Path(sys.argv[1])), pathlib.Path(sys.argv[2])
    readme = readme_path.read_text(encoding="utf-8")
    written = synopsis(readme)
    missing: list[str] = []

    commands = SUBCOMMAND.findall(section(run(cli, "--help"), "SUBCOMMANDS:"))
    options = 0
    for command in commands:
        if command not in written:
            missing.append(f"{command}: not in the synopsis")
            continue
        for option in OPTION.findall(section(run(cli, command, "--help"), "OPTIONS:")):
            if option in GLOBAL:
                continue
            options += 1
            if not holds(written[command], option):
                missing.append(f"{command}: {option} not in the synopsis")

    # The forms in backticks anywhere in the README, wherever its lines wrap.
    prose = " ".join(readme.split())
    forms = 0
    for part in json.loads(run(cli, "--json", "edit", "--help"))["sections"]:
        for form in json.loads(run(cli, "--json", "edit", "--help", part["name"]))["forms"]:
            forms += 1
            if f"`{form}`" not in prose:
                missing.append(f"edit step: `{form}` not written out")

    print(f"{len(commands)} subcommands, {options} options, {forms} step forms")
    for line in missing:
        print(line)
    return 1 if missing else 0


if __name__ == "__main__":
    sys.exit(main())
