# SPDX-License-Identifier: AGPL-3.0-or-later
"""The end-to-end cases of ghostnote-cli, written as data (ADR-0213).

Every file in tests/cli/cases/ holds `[[case]]` tables. A case runs ghostnote-cli
with its arguments (or a helper script, or reads a file an earlier case wrote)
and checks its exit code and its output. CMake registers one CTest test per
case, named `cli.<name>`, so `ctest -R` selects them and they run in parallel.

    cli_cases.py generate --cases DIR --cmake FILE --config FILE --var NAME=VALUE...
    cli_cases.py run --config FILE --file CASES --case NAME --cli GHOSTNOTE_CLI

A case's keys:

    name      the test is cli.<name>; letters, digits and underscores
    run       the arguments of ghostnote-cli, quoted as in a POSIX shell
    script    instead of run: a Python helper next to this file and its arguments
    read      instead of run: a file an earlier case wrote, checked as the output
    size      the byte size the file of `read` must have
    exit      the exit code ghostnote-cli must give: 0 (the default), 1 (an error)
              or 2 (a bad argument)
    stdout    regular expressions (Python, `.` matching newlines too) that must
    stderr    be found in standard output, standard error, or both one after
    output    the other; a string or a list of strings
    absent    regular expressions that must not be found in the output
    json      a JSON value standard output must hold: objects may have more
              fields, arrays have the same length and hold the values in order
    json_has  JSON objects that some object anywhere in standard output must
              hold, as for `json`; a string or a list of strings
    makes     files under {out} that this case writes and other cases read: a
              case that names one of them runs after this one
    needs     CTest fixtures set up outside the cases (e.g. cli_sfz)

`run`, `script`, `read` and the expressions may use {corpus} (tests/corpus),
{out} (where the cases write their files), {src} (tests/cli), {build} (the build
directory) and {version} (the version of Ghostnote). In expressions the value is
matched literally.
"""

from __future__ import annotations

import argparse
import json
import pathlib
import re
import shlex
import subprocess
import sys
import tomllib
from dataclasses import dataclass, field
from typing import Any

PLACEHOLDERS = ("corpus", "out", "src", "build", "version")
NAME = re.compile(r"[a-z0-9_]+")
KEYS = {"name", "run", "script", "read", "size", "exit", "stdout", "stderr", "output",
        "absent", "json", "json_has", "makes", "needs"}
SOURCES = ("run", "script", "read")
MAX_SHOWN = 4000


class CaseError(Exception):
    """A case file that cannot be read, or a case that is not well formed."""


@dataclass
class Case:
    name: str
    file: pathlib.Path
    run: str | None = None
    script: str | None = None
    read: str | None = None
    size: int | None = None
    exit: int = 0
    stdout: list[str] = field(default_factory=list)
    stderr: list[str] = field(default_factory=list)
    output: list[str] = field(default_factory=list)
    absent: list[str] = field(default_factory=list)
    json: str | None = None
    json_has: list[str] = field(default_factory=list)
    makes: list[str] = field(default_factory=list)
    needs: list[str] = field(default_factory=list)

    @property
    def test(self) -> str:
        return f"cli.{self.name}"

    def mentioned(self) -> list[str]:
        """The paths under {out} the case names, relative to {out}."""
        found = []
        for text in (self.run, self.script, self.read):
            if text:
                found += re.findall(r"\{out\}/([^\s\"']+)", text)
        return found


def strings(value: Any, key: str, where: str) -> list[str]:
    if isinstance(value, str):
        return [value]
    if isinstance(value, list) and all(isinstance(item, str) for item in value):
        return list(value)
    raise CaseError(f"{where}: {key} must be a string or a list of strings")


def parse_case(table: dict[str, Any], file: pathlib.Path) -> Case:
    name = table.get("name")
    if not isinstance(name, str) or not NAME.fullmatch(name):
        raise CaseError(f"{file.name}: a case needs a name of letters, digits and underscores"
                        f" (got {name!r})")
    where = f"{file.name}: {name}"
    unknown = sorted(set(table) - KEYS)
    if unknown:
        raise CaseError(f"{where}: unknown key {', '.join(unknown)}")
    sources = [key for key in SOURCES if key in table]
    if len(sources) != 1:
        raise CaseError(f"{where}: needs exactly one of run, script and read")
    case = Case(name=name, file=file)
    for key in SOURCES:
        if key in table:
            if not isinstance(table[key], str) or not table[key].strip():
                raise CaseError(f"{where}: {key} must be a non-empty string")
            setattr(case, key, table[key])
    for key in ("size", "exit"):
        if key in table:
            if not isinstance(table[key], int) or isinstance(table[key], bool):
                raise CaseError(f"{where}: {key} must be a whole number")
            setattr(case, key, table[key])
    if case.size is not None and case.read is None:
        raise CaseError(f"{where}: size checks the file of read")
    if case.read is not None and case.exit != 0:
        raise CaseError(f"{where}: a case that reads a file has no exit code")
    for key in ("stdout", "stderr", "output", "absent", "json_has", "makes", "needs"):
        if key in table:
            setattr(case, key, strings(table[key], key, where))
    if "json" in table:
        if not isinstance(table["json"], str):
            raise CaseError(f"{where}: json must be a string holding JSON")
        case.json = table["json"]
    for text in ([case.json] if case.json else []) + case.json_has:
        try:
            value = json.loads(text)
        except json.JSONDecodeError as error:
            raise CaseError(f"{where}: not JSON ({error}): {text}") from None
        if text in case.json_has and not isinstance(value, dict):
            raise CaseError(f"{where}: json_has holds JSON objects: {text}")
    for pattern in case.stdout + case.stderr + case.output + case.absent:
        try:
            re.compile(pattern)
        except re.error as error:
            raise CaseError(f"{where}: not a regular expression ({error}): {pattern}") from None
    for made in case.makes:
        if made.startswith(("/", "{")) or ".." in pathlib.PurePosixPath(made).parts:
            raise CaseError(f"{where}: makes names files under {{out}}, relative to it: {made}")
    return case


def load_file(file: pathlib.Path) -> list[Case]:
    try:
        data = tomllib.loads(file.read_text(encoding="utf-8"))
    except (OSError, tomllib.TOMLDecodeError) as error:
        raise CaseError(f"{file.name}: {error}") from None
    unknown = sorted(set(data) - {"case"})
    if unknown:
        raise CaseError(f"{file.name}: only [[case]] tables belong here, not {', '.join(unknown)}")
    tables = data.get("case", [])
    if not isinstance(tables, list):
        raise CaseError(f"{file.name}: write each case as a [[case]] table")
    return [parse_case(table, file) for table in tables]


def load_all(directory: pathlib.Path) -> list[Case]:
    files = sorted(directory.glob("*.toml"))
    if not files:
        raise CaseError(f"no case files in {directory}")
    cases = [case for file in files for case in load_file(file)]
    seen: dict[str, Case] = {}
    for case in cases:
        if case.name in seen:
            raise CaseError(f"case {case.name} is in {seen[case.name].file.name}"
                            f" and in {case.file.name}")
        seen[case.name] = case
    return cases


def fixture(case: Case) -> str:
    return f"cli_case_{case.name}"


def dependencies(cases: list[Case]) -> dict[str, list[str]]:
    """For each case, the fixtures it requires: the cases that make a file it
    names, then the fixtures it needs from outside."""
    makers: dict[str, Case] = {}
    for case in cases:
        for made in case.makes:
            if made in makers:
                raise CaseError(f"{made} is made by both {makers[made].name} and {case.name}")
            makers[made] = case
    required: dict[str, list[str]] = {}
    for case in cases:
        names: list[str] = []
        for path in case.mentioned():
            for made, maker in makers.items():
                if maker is not case and (path == made or path.startswith(made + "/")):
                    if fixture(maker) not in names:
                        names.append(fixture(maker))
        required[case.name] = names + [need for need in case.needs if need not in names]
    return required


def cmake_bracket(text: str) -> str:
    level = 0
    while f"]{'=' * level}]" in text:
        level += 1
    return f"[{'=' * level}[{text}]{'=' * level}]"


def generate(cases: list[Case], runner: pathlib.Path, config: pathlib.Path) -> str:
    required = dependencies(cases)
    lines = ["# Written by tests/cli/cli_cases.py from tests/cli/cases/*.toml: edit those.", ""]
    for case in cases:
        command = " ".join([
            cmake_bracket(pathlib.Path(sys.executable).as_posix()),
            cmake_bracket(runner.as_posix()), "run",
            "--config", cmake_bracket(config.as_posix()),
            "--file", cmake_bracket(case.file.as_posix()),
            "--case", case.name,
            "--cli", '"$<TARGET_FILE:ghostnote-cli>"'])
        lines.append(f"add_test(NAME {case.test} COMMAND {command})")
        properties = []
        if case.makes:
            properties.append(f"FIXTURES_SETUP {fixture(case)}")
        if required[case.name]:
            properties.append(f"FIXTURES_REQUIRED {cmake_bracket(';'.join(required[case.name]))}")
        if properties:
            lines.append(f"set_tests_properties({case.test} PROPERTIES {' '.join(properties)})")
    return "\n".join(lines) + "\n"


# Running a case.

def substitute(text: str, values: dict[str, str], literal: bool = False) -> str:
    def value(match: re.Match[str]) -> str:
        found = values[match.group(1)]
        return re.escape(found) if literal else found
    return re.sub(r"\{(" + "|".join(PLACEHOLDERS) + r")\}", value, text)


def contains(expected: Any, actual: Any) -> str | None:
    """None when `actual` holds `expected`, else where and how they differ."""
    def walk(want: Any, have: Any, path: str) -> str | None:
        if isinstance(want, dict):
            if not isinstance(have, dict):
                return f"{path}: expected an object, got {json.dumps(have, ensure_ascii=False)}"
            for key, item in want.items():
                if key not in have:
                    return f"{path}: no field {json.dumps(key, ensure_ascii=False)}"
                if (difference := walk(item, have[key], f"{path}.{key}")) is not None:
                    return difference
            return None
        if isinstance(want, list):
            if not isinstance(have, list):
                return f"{path}: expected an array, got {json.dumps(have, ensure_ascii=False)}"
            if len(want) != len(have):
                return f"{path}: expected {len(want)} items, got {len(have)}"
            for index, (item, other) in enumerate(zip(want, have)):
                if (difference := walk(item, other, f"{path}[{index}]")) is not None:
                    return difference
            return None
        same_kind = (isinstance(want, bool) == isinstance(have, bool)
                     and isinstance(want, (int, float)) == isinstance(have, (int, float)))
        if not same_kind or want != have:
            return (f"{path}: expected {json.dumps(want, ensure_ascii=False)},"
                    f" got {json.dumps(have, ensure_ascii=False)}")
        return None
    return walk(expected, actual, "$")


def objects(value: Any):
    """Every object in a JSON value, outermost first."""
    if isinstance(value, dict):
        yield value
        for item in value.values():
            yield from objects(item)
    elif isinstance(value, list):
        for item in value:
            yield from objects(item)


def held_somewhere(fragment: dict[str, Any], actual: Any) -> bool:
    return any(contains(fragment, item) is None for item in objects(actual))


def closest(fragment: dict[str, Any], actual: Any) -> str:
    """How the object that holds most of the fragment's fields differs from it."""
    def held(item: dict[str, Any]) -> int:
        return sum(1 for key, value in fragment.items()
                   if key in item and contains(value, item[key]) is None)
    best = max(objects(actual), key=held, default=None)
    return "stdout holds no object" if best is None else contains(fragment, best) or ""


@dataclass
class Outcome:
    exit: int | None
    stdout: str
    stderr: str = ""


def check(case: Case, outcome: Outcome, values: dict[str, str]) -> list[str]:
    """What is wrong with the outcome of the case; empty when it passes."""
    problems = []
    if case.read is None and outcome.exit != case.exit:
        problems.append(f"exit code {outcome.exit}, expected {case.exit}")
    output = outcome.stdout + outcome.stderr
    for key, text in (("stdout", outcome.stdout), ("stderr", outcome.stderr), ("output", output)):
        for pattern in getattr(case, key):
            if not re.search(substitute(pattern, values, literal=True), text, re.DOTALL):
                problems.append(f"{key} does not match: {pattern}")
    for pattern in case.absent:
        if re.search(substitute(pattern, values, literal=True), output, re.DOTALL):
            problems.append(f"the output has what it must not: {pattern}")
    if case.json is not None or case.json_has:
        try:
            actual = json.loads(outcome.stdout)
        except json.JSONDecodeError as error:
            return problems + [f"stdout is not JSON: {error}"]
        if case.json is not None:
            want = json.loads(substitute(case.json, values_for_json(values)))
            if (difference := contains(want, actual)) is not None:
                problems.append(f"json differs at {difference}")
        for text in case.json_has:
            want = json.loads(substitute(text, values_for_json(values)))
            if not held_somewhere(want, actual):
                problems.append(f"no object in stdout holds {text}"
                                f" (the closest: {closest(want, actual)})")
    return problems


def values_for_json(values: dict[str, str]) -> dict[str, str]:
    return {key: json.dumps(value)[1:-1] for key, value in values.items()}


def execute(case: Case, values: dict[str, str], cli: str) -> Outcome:
    out = pathlib.Path(values["out"])
    if case.read is not None:
        path = pathlib.Path(substitute(case.read, values))
        if not path.is_file():
            return Outcome(exit=None, stdout="", stderr=f"no file {path}")
        data = path.read_bytes()
        if case.size is not None and len(data) != case.size:
            return Outcome(exit=None, stdout="",
                           stderr=f"{path} has {len(data)} bytes, expected {case.size}")
        return Outcome(exit=None, stdout=data.decode("utf-8", errors="replace"))
    if case.run is not None:
        command = [cli] + [substitute(arg, values) for arg in shlex.split(case.run)]
    else:
        script, *rest = [substitute(arg, values) for arg in shlex.split(case.script or "")]
        command = [sys.executable, str(pathlib.Path(values["src"]) / script)] + rest
    done = subprocess.run(command, capture_output=True, cwd=out, check=False)

    def text(data: bytes) -> str:
        return data.decode("utf-8", errors="replace").replace("\r\n", "\n")
    return Outcome(exit=done.returncode, stdout=text(done.stdout), stderr=text(done.stderr))


def shown(text: str) -> str:
    return text if len(text) <= MAX_SHOWN else text[:MAX_SHOWN] + f"\n... {len(text) - MAX_SHOWN} more"


def run_case(args: argparse.Namespace) -> int:
    values = json.loads(pathlib.Path(args.config).read_text(encoding="utf-8"))
    cases = [case for case in load_file(pathlib.Path(args.file)) if case.name == args.case]
    if not cases:
        print(f"no case {args.case} in {args.file}", file=sys.stderr)
        return 1
    case = cases[0]
    outcome = execute(case, values, args.cli)
    if case.read is not None and outcome.exit is None and outcome.stderr:
        print(outcome.stderr, file=sys.stderr)
        return 1
    problems = check(case, outcome, values)
    if not problems:
        return 0
    what = case.read or case.run or case.script
    print(f"{case.test} ({case.file.name}): {what}")
    for problem in problems:
        print(f"  - {problem}")
    print(f"--- stdout ---\n{shown(outcome.stdout)}")
    if outcome.stderr:
        print(f"--- stderr ---\n{shown(outcome.stderr)}")
    return 1


def generate_files(args: argparse.Namespace) -> int:
    values = dict(item.split("=", 1) for item in args.var)
    missing = [name for name in PLACEHOLDERS if name not in values]
    if missing:
        print(f"missing --var {', '.join(missing)}", file=sys.stderr)
        return 2
    try:
        cases = load_all(pathlib.Path(args.cases))
        text = generate(cases, pathlib.Path(__file__).resolve(), pathlib.Path(args.config))
    except CaseError as error:
        print(error, file=sys.stderr)
        return 1
    for path, content in ((pathlib.Path(args.config), json.dumps(values, indent=1) + "\n"),
                          (pathlib.Path(args.cmake), text)):
        if not path.is_file() or path.read_text(encoding="utf-8") != content:
            path.write_text(content, encoding="utf-8", newline="\n")
    return 0


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    commands = parser.add_subparsers(dest="command", required=True)
    make = commands.add_parser("generate", help="write the CTest tests of the cases")
    make.add_argument("--cases", required=True)
    make.add_argument("--cmake", required=True)
    make.add_argument("--config", required=True)
    make.add_argument("--var", action="append", default=[])
    one = commands.add_parser("run", help="run one case")
    one.add_argument("--config", required=True)
    one.add_argument("--file", required=True)
    one.add_argument("--case", required=True)
    one.add_argument("--cli", required=True)
    args = parser.parse_args(argv)
    return generate_files(args) if args.command == "generate" else run_case(args)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
