# SPDX-License-Identifier: AGPL-3.0-or-later
"""Tests of cli_cases.py: reading cases, matching outcomes, chaining files."""

from __future__ import annotations

import json
import pathlib
import sys
import tempfile
import textwrap
import unittest

import cli_cases
from cli_cases import Case, CaseError, Outcome

VALUES = {"corpus": "/c", "out": "/o", "src": "/s", "build": "/b", "version": "1.2.3"}


def cases_from(text: str, name: str = "x.toml") -> list[Case]:
    with tempfile.TemporaryDirectory() as folder:
        file = pathlib.Path(folder) / name
        file.write_text(textwrap.dedent(text), encoding="utf-8")
        return cli_cases.load_file(file)


def case(**keys) -> Case:
    return Case(name=keys.pop("name", "c"), file=pathlib.Path("x.toml"), **keys)


class Reading(unittest.TestCase):
    def test_a_case_with_every_kind_of_key(self):
        [read] = cases_from("""
            [[case]]
            name = "dump_song"
            run = '--json dump {out}/song.ghost'
            exit = 1
            stderr = 'error: .*'
            json_has = ['{"a":1}', '{"b":[2]}']
            makes = 'song.ghost'
            needs = ['cli_sfz']
            """)
        self.assertEqual(read.test, "cli.dump_song")
        self.assertEqual(read.exit, 1)
        self.assertEqual(read.stderr, ["error: .*"])
        self.assertEqual(read.json_has, ['{"a":1}', '{"b":[2]}'])
        self.assertEqual((read.makes, read.needs), (["song.ghost"], ["cli_sfz"]))

    def test_refuses_what_is_not_a_case(self):
        refused = {
            "unknown key": '[[case]]\nname = "a"\nrun = "x"\nstdin = "y"\n',
            "no source": '[[case]]\nname = "a"\nstdout = "y"\n',
            "two sources": '[[case]]\nname = "a"\nrun = "x"\nread = "y"\n',
            "bad name": '[[case]]\nname = "A-b"\nrun = "x"\n',
            "size without read": '[[case]]\nname = "a"\nrun = "x"\nsize = 3\n',
            "bad json": '[[case]]\nname = "a"\nrun = "x"\njson = "{oops"\n',
            "json_has not an object": '[[case]]\nname = "a"\nrun = "x"\njson_has = "[1]"\n',
            "bad expression": '[[case]]\nname = "a"\nrun = "x"\nstdout = "(("\n',
            "makes outside out": '[[case]]\nname = "a"\nrun = "x"\nmakes = "../x"\n',
            "a table that is not a case": '[cases]\nname = "a"\n',
        }
        for why, text in refused.items():
            with self.subTest(why), self.assertRaises(CaseError):
                cases_from(text)

    def test_a_name_in_two_files_is_refused(self):
        with tempfile.TemporaryDirectory() as folder:
            for file in ("a.toml", "b.toml"):
                (pathlib.Path(folder) / file).write_text('[[case]]\nname = "same"\nrun = "version"\n',
                                                         encoding="utf-8")
            with self.assertRaisesRegex(CaseError, "same is in a.toml and in b.toml"):
                cli_cases.load_all(pathlib.Path(folder))


class Chaining(unittest.TestCase):
    def test_a_case_runs_after_the_case_that_makes_a_file_it_names(self):
        maker = case(name="write", run="edit --out {out}/song.ghost", makes=["song.ghost"])
        reader = case(name="read", run="dump {out}/song.ghost", needs=["cli_sfz"])
        folder = case(name="pages", run="render x --svg {out}/pages/p.svg", makes=["pages"])
        page = case(name="page", read="{out}/pages/p-1.svg")
        alone = case(name="alone", run="version")
        required = cli_cases.dependencies([maker, reader, folder, page, alone])
        self.assertEqual(required["read"], ["cli_case_write", "cli_sfz"])
        self.assertEqual(required["page"], ["cli_case_pages"])
        self.assertEqual(required["write"], [])
        self.assertEqual(required["alone"], [])

    def test_two_cases_making_one_file_is_refused(self):
        with self.assertRaisesRegex(CaseError, "made by both"):
            cli_cases.dependencies([case(name="a", run="x", makes=["f"]),
                                    case(name="b", run="y", makes=["f"])])

    def test_generated_tests_carry_the_fixtures(self):
        maker = case(name="write", run="edit --out {out}/s.ghost", makes=["s.ghost"])
        reader = case(name="read", run="dump {out}/s.ghost")
        text = cli_cases.generate([maker, reader], pathlib.Path("/r/cli_cases.py"), pathlib.Path("/r/c.json"))
        self.assertIn("add_test(NAME cli.write COMMAND", text)
        self.assertIn("set_tests_properties(cli.write PROPERTIES FIXTURES_SETUP cli_case_write)", text)
        self.assertIn("set_tests_properties(cli.read PROPERTIES FIXTURES_REQUIRED [[cli_case_write]])", text)
        self.assertIn('"$<TARGET_FILE:ghostnote-cli>"', text)


class Matching(unittest.TestCase):
    def test_json_holds_fields_and_arrays_of_the_same_length(self):
        actual = {"a": 1, "b": {"c": [1, {"d": "x", "e": 2}]}, "f": True}
        self.assertIsNone(cli_cases.contains({"b": {"c": [1, {"d": "x"}]}}, actual))
        self.assertIsNone(cli_cases.contains({"a": 1.0}, actual))
        self.assertEqual(cli_cases.contains({"b": {"c": [1]}}, actual), "$.b.c: expected 1 items, got 2")
        self.assertEqual(cli_cases.contains({"b": {"c": [1, {"d": "y"}]}}, actual),
                         '$.b.c[1].d: expected "y", got "x"')
        self.assertEqual(cli_cases.contains({"g": 1}, actual), '$: no field "g"')
        self.assertIsNotNone(cli_cases.contains({"f": 1}, actual), "true is not 1")
        self.assertIsNotNone(cli_cases.contains({"a": True}, actual), "1 is not true")

    def test_json_has_looks_into_every_object(self):
        actual = {"tracks": [{"name": "A", "notes": 2}, {"name": "B", "notes": 3}]}
        self.assertTrue(cli_cases.held_somewhere({"name": "B", "notes": 3}, actual))
        self.assertFalse(cli_cases.held_somewhere({"name": "B", "notes": 2}, actual))
        actual["tracks"][1]["voices"] = 1
        self.assertEqual(cli_cases.closest({"name": "B", "voices": 1, "notes": 2}, actual),
                         "$.notes: expected 2, got 3")

    def test_the_exit_code_and_each_stream(self):
        outcome = Outcome(exit=2, stdout="saved 3\n", stderr="error: no such track\n")
        self.assertEqual(cli_cases.check(case(run="x", exit=2, stdout=["^saved"], stderr=["no such"]),
                                         outcome, VALUES), [])
        problems = cli_cases.check(case(run="x", stdout=["no such"], absent=["error"]), outcome, VALUES)
        self.assertEqual(problems, ["exit code 2, expected 0", "stdout does not match: no such",
                                    "the output has what it must not: error"])
        self.assertEqual(cli_cases.check(case(run="x", exit=2, output=["saved 3\nerror"]), outcome, VALUES), [])

    def test_placeholders_match_literally(self):
        outcome = Outcome(exit=0, stdout='ghostnote 1.2.3 {"file":"/o/a.ghost"}')
        self.assertEqual(cli_cases.check(case(run="x", stdout=["^ghostnote {version}"]), outcome, VALUES), [])
        self.assertNotEqual(cli_cases.check(case(run="x", stdout=["^ghostnote {version}"]),
                                            Outcome(exit=0, stdout="ghostnote 1x2y3"), VALUES), [])

    def test_json_of_stdout(self):
        outcome = Outcome(exit=0, stdout='{"file":"/o/a.ghost","song":{"tracks":[{"name":"A"}]}}\n')
        self.assertEqual(cli_cases.check(case(run="x", json='{"file":"{out}/a.ghost"}',
                                              json_has=['{"name":"A"}']), outcome, VALUES), [])
        self.assertEqual(cli_cases.check(case(run="x", json='{"song":{"tracks":[]}}'), outcome, VALUES),
                         ["json differs at $.song.tracks: expected 0 items, got 1"])
        self.assertEqual(cli_cases.check(case(run="x", json='{}'), Outcome(exit=0, stdout="no"), VALUES)[0][:18],
                         "stdout is not JSON")


class Running(unittest.TestCase):
    def test_runs_the_program_with_the_arguments_quoted_as_in_a_shell(self):
        with tempfile.TemporaryDirectory() as folder:
            fake = pathlib.Path(folder) / "fake_cli.py"
            fake.write_text("import sys, json\nprint(json.dumps(sys.argv[1:]))\nsys.exit(3)\n", encoding="utf-8")
            values = dict(VALUES, out=folder)
            ran = cli_cases.execute(case(script=f'{fake.name} edit "add-track piano" {{out}}/s.ghost'),
                                    dict(values, src=folder), cli="unused")
            self.assertEqual(ran.exit, 3)
            self.assertEqual(json.loads(ran.stdout), ["edit", "add-track piano", f"{folder}/s.ghost"])

    def test_reads_a_file_and_its_size(self):
        with tempfile.TemporaryDirectory() as folder:
            (pathlib.Path(folder) / "a.svg").write_text("<svg/>", encoding="utf-8")
            values = dict(VALUES, out=folder)
            read = cli_cases.execute(case(read="{out}/a.svg", size=6), values, cli="unused")
            self.assertEqual(read.stdout, "<svg/>")
            self.assertIn("has 6 bytes, expected 7",
                          cli_cases.execute(case(read="{out}/a.svg", size=7), values, cli="unused").stderr)
            self.assertIn("no file", cli_cases.execute(case(read="{out}/b.svg"), values, cli="unused").stderr)


if __name__ == "__main__":
    sys.exit(unittest.main())
