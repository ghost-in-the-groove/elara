# SPDX-License-Identifier: AGPL-3.0-or-later
"""Tests of scripts/usage.py's reading of what the app reports and of its
process counters, run by `ghostnote.py check`."""

from __future__ import annotations

import io
import os
import subprocess
import sys
import tempfile
import threading
import time
import unittest
from pathlib import Path

import usage

HELD = """ui language: en
hold: 10 s
held: 5 s, 12 wake-ups, 0 frames
pages kept: 3
smoke-test: ok (3 pages, 3 painted, 1 layouts)
"""

KEYS = ("keys: 40 typed, 39 shown; to the frame: median 12.5 ms, 95th percentile 30.1 ms, "
        "worst 41.0 ms; to the layout: median 3.2 ms, 95th percentile 5.0 ms, worst 6.4 ms\n")

START = ("start: main 41.2 ms, application 120.5 ms, engine 160.0 ms, loaded 512.3 ms, "
         "first frame 690.4 ms (from the process)\n"
         "start: sound restored 830.1 ms (from the process)\n")


def _mark(private: float, threads: int, handles: int) -> dict:
    return {"ws_mib": private + 10.0, "private_mib": private, "threads": threads,
            "handles": handles, "gdi": 40, "user": 30}


class AppLines(unittest.TestCase):
    def test_held_counts_become_rates_over_the_span_counted(self) -> None:
        self.assertEqual(usage.parse_held(HELD), {"wake_ups_per_s": 2.4, "frames_per_s": 0.0})

    def test_no_held_line_gives_nothing(self) -> None:
        self.assertIsNone(usage.parse_held("hold: 10 s\nsmoke-test: ok\n"))

    def test_typed_notes_give_their_spread_to_the_frame_and_to_the_layout(self) -> None:
        self.assertEqual(usage.parse_keys("hold: 1 s\n" + KEYS), {
            "typed": 40, "shown": 39,
            "frame_median_ms": 12.5, "frame_p95_ms": 30.1, "frame_worst_ms": 41.0,
            "layout_median_ms": 3.2, "layout_p95_ms": 5.0, "layout_worst_ms": 6.4})
        self.assertIsNone(usage.parse_keys(HELD))

    def test_no_note_shown_gives_no_times(self) -> None:
        none = {"typed": 40, "shown": 0,
                "frame_median_ms": None, "frame_p95_ms": None, "frame_worst_ms": None,
                "layout_median_ms": None, "layout_p95_ms": None, "layout_worst_ms": None}
        self.assertEqual(usage.parse_keys("keys: 40 typed, 0 shown\n"), none)
        # As the app's lines come through the pipe on Windows.
        self.assertEqual(usage.parse_keys("hold: 1 s\r\nkeys: 40 typed, 0 shown\r\n"), none)

    def test_a_mark_that_cannot_be_read_does_not_stop_the_reading(self) -> None:
        def on_mark(name: str) -> None:
            raise OSError(name)

        lines: list[str] = []
        hold_seen = threading.Event()
        ready: list[float] = []
        usage._reader(io.BytesIO(b"mark: start\nhold: 1 s\nheld: 1 s, 1 wake-ups, 0 frames\n"),
                      lines, hold_seen, ready, on_mark)
        self.assertEqual(len(lines), 3)
        self.assertTrue(hold_seen.is_set())


class Switches(unittest.TestCase):
    def test_switches_are_counted_thread_by_thread(self) -> None:
        # Thread 2 ended between the readings, thread 3 started: its switches
        # all fall in between, thread 2's last ones are not seen.
        self.assertEqual(usage.switches_between({1: 10, 2: 500}, {1: 15, 3: 4}), 9)

    def test_a_thread_id_used_again_counts_from_nothing(self) -> None:
        self.assertEqual(usage.switches_between({7: 900}, {7: 30}), 30)
        # Threads are told apart by id and the time they started.
        self.assertEqual(usage.switches_between({(7, 100): 900}, {(7, 200): 950}), 950)


class StartLines(unittest.TestCase):
    def test_each_moment_of_the_start_is_read_from_the_process(self) -> None:
        self.assertEqual(usage.parse_start("hold: 3 s\n" + START), {
            "from": "the process", "main_ms": 41.2, "application_ms": 120.5, "engine_ms": 160.0,
            "loaded_ms": 512.3, "first_frame_ms": 690.4, "sound_restored_ms": 830.1})

    def test_a_start_counted_from_main_says_so(self) -> None:
        self.assertEqual(usage.parse_start("start: main 0.0 ms, application 52.5 ms (from main)\n"),
                         {"from": "main", "main_ms": 0.0, "application_ms": 52.5})

    def test_no_start_line_gives_nothing(self) -> None:
        self.assertIsNone(usage.parse_start(HELD))


@unittest.skipUnless(usage.can_start_cold(), "a copy is left out of the file cache on Windows "
                     "and where posix_fadvise is")
class ColdStarts(unittest.TestCase):
    def test_a_fresh_copy_holds_every_file_and_replaces_the_one_before(self) -> None:
        with tempfile.TemporaryDirectory() as folder:
            source = Path(folder) / "stage"
            (source / "bin").mkdir(parents=True)
            (source / "bin" / "ghostnote.txt").write_bytes(b"x" * 70000)
            (source / "share" / "sound").mkdir(parents=True)
            (source / "share" / "sound" / "font.sf3").write_bytes(b"y" * 5000)
            target = Path(folder) / "cold"
            usage.fresh_copy(source, target)
            (target / "left over").write_text("from the run before")
            copy = usage.fresh_copy(source, target)
            self.assertEqual(copy, target)
            self.assertEqual(sorted(f.relative_to(copy).as_posix() for f in copy.rglob("*")),
                             ["bin", "bin/ghostnote.txt", "share", "share/sound",
                              "share/sound/font.sf3"])
            self.assertEqual((copy / "bin" / "ghostnote.txt").stat().st_size, 70000)


class Marks(unittest.TestCase):
    def test_runs_are_merged_mark_by_mark_as_medians(self) -> None:
        runs = [[("start", _mark(100.0, 20, 300)), ("cycle 1 closed", _mark(110.0, 22, 310))],
                [("start", _mark(104.0, 21, 302)), ("cycle 1 closed", _mark(120.0, 24, 330))],
                [("start", _mark(102.0, 20, 301))]]
        merged = usage.merge_marks(runs)
        self.assertEqual([m["name"] for m in merged], ["start", "cycle 1 closed"])
        self.assertEqual(merged[0]["private_mib"], 102.0)
        self.assertEqual(merged[0]["threads"], 20)
        self.assertEqual(merged[1]["private_mib"], 115.0)
        self.assertEqual(merged[1]["handles"], 320)

    def test_growth_runs_from_the_second_closed_cycle_to_the_last(self) -> None:
        marks = [{"name": "start", **_mark(100.0, 20, 300)},
                 {"name": "cycle 1 open", **_mark(300.0, 30, 400)},
                 {"name": "cycle 1 closed", **_mark(130.0, 22, 320)},
                 {"name": "cycle 2 open", **_mark(310.0, 30, 400)},
                 {"name": "cycle 2 closed", **_mark(140.0, 23, 321)},
                 {"name": "cycle 3 open", **_mark(320.0, 30, 400)},
                 {"name": "cycle 3 closed", **_mark(141.5, 23, 324)}]
        self.assertEqual(usage.cycle_growth(marks), {
            "cycles": 3, "from": "cycle 2 closed", "to": "cycle 3 closed",
            "private_mib": 1.5, "threads": 0, "handles": 3, "gdi": 0, "user": 0,
            "over_start_mib": 41.5})

    def test_no_growth_without_two_closed_cycles(self) -> None:
        self.assertIsNone(usage.cycle_growth([{"name": "start", **_mark(100.0, 20, 300)}]))


@unittest.skipUnless(usage.WINDOWS or sys.platform.startswith("linux"),
                     "threads and handles are read on Windows and Linux")
class Counters(unittest.TestCase):
    def test_a_process_is_seen_with_its_threads_handles_and_switches(self) -> None:
        child = subprocess.Popen(
            [sys.executable, "-c", "import sys; print('ready', flush=True); sys.stdin.read()"],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        try:
            child.stdout.readline()
            # A process just started may not have been switched out yet: once
            # it waits on its input, it has.
            deadline = time.monotonic() + 5
            while True:
                counted = usage.process_counters(child)
                self.assertIsNotNone(counted)
                if sum(counted["switches"].values()) >= 1 or time.monotonic() > deadline:
                    break
                time.sleep(0.05)
            self.assertGreaterEqual(counted["threads"], 1)
            self.assertGreater(counted["handles"], 0)
            self.assertGreater(counted["ws_mib"], 0.0)
            self.assertGreaterEqual(sum(counted["switches"].values()), 1)
        finally:
            child.communicate(b"")

    def test_threads_are_keyed_by_id_and_start(self) -> None:
        class Own:
            pid = os.getpid()
            _handle = None

        keys = list(usage.process_counters(Own())["switches"])
        self.assertTrue(keys)
        self.assertTrue(all(isinstance(k, tuple) and len(k) == 2 for k in keys))

    def test_a_thread_started_is_counted(self) -> None:
        class Own:
            pid = os.getpid()
            _handle = None

        before = usage.process_counters(Own())["threads"]
        stop = threading.Event()
        extra = threading.Thread(target=stop.wait)
        extra.start()
        try:
            self.assertEqual(usage.process_counters(Own())["threads"], before + 1)
        finally:
            stop.set()
            extra.join()


class Tables(unittest.TestCase):
    def test_held_typing_and_cycles_each_get_a_table(self) -> None:
        results = [
            {"name": "cli: version", "runs": 1, "wall_s": 0.1, "cpu_s": 0.1, "peak_ws_mib": 10.0,
             "peak_private_mib": 5.0, "read_mib": 0.0, "written_mib": 0.0, "output_mib": None},
            {"name": "app: welcome pane, idle", "runs": 1, "wall_s": 11.0, "cpu_s": 1.0,
             "peak_ws_mib": 150.0, "peak_private_mib": 140.0, "read_mib": 1.0,
             "written_mib": 0.0, "output_mib": None, "hold_ready_s": 1.2,
             "hold_cpu_percent": 0.0, "hold_ws": 130.0, "hold_private": 120.0,
             "hold_wake_ups_per_s": 0.4, "hold_switches_per_s": 3.0,
             "hold_frames_per_s": 0.0, "hold_threads": 30, "hold_handles": 500},
            {"name": "app: type notes, one track", "runs": 1, "wall_s": 9.0, "cpu_s": 2.0,
             "peak_ws_mib": 260.0, "peak_private_mib": 300.0, "read_mib": 1.0,
             "written_mib": 0.0, "output_mib": None,
             **{f"keys_{k}": v for k, v in usage.parse_keys(KEYS).items()}},
            {"name": "app: cycles", "runs": 1, "wall_s": 90.0, "cpu_s": 40.0,
             "peak_ws_mib": 400.0, "peak_private_mib": 420.0, "read_mib": 30.0,
             "written_mib": 0.0, "output_mib": None,
             "marks": [{"name": "start", **_mark(100.0, 20, 300)},
                       {"name": "cycle 1 closed", **_mark(130.0, 22, 320)},
                       {"name": "cycle 2 closed", **_mark(131.0, 22, 320)}]},
        ]
        results.append({
            "name": "app: start as a person does, warm", "runs": 1, "wall_s": 3.9, "cpu_s": 1.1,
            "peak_ws_mib": 180.0, "peak_private_mib": 170.0, "read_mib": 40.0,
            "written_mib": 0.0, "output_mib": None, "start_from": "the process",
            **{"start_" + k: v for k, v in usage.parse_start(START).items() if k != "from"}})
        text = usage.markdown(results)
        self.assertIn("| app: start as a person does, warm | 41 | 120 | 160 | 512 | 690 | 830 |",
                      text)
        self.assertIn("| cli: version | 0.10 | 0.10 |", text)
        self.assertIn("| app: welcome pane, idle | 1.20 | 0.00 | 130.0 | 120.0 | 0.4 | 3.0 | 0.0 "
                      "| 30 | 500 |", text)
        self.assertIn("| app: type notes, one track | 39 / 40 | 12.5, 30.1, 41.0 | "
                      "3.2, 5.0, 6.4 |", text)
        self.assertIn("| app: cycles | cycle 2 closed | 131.0 | 141.0 | 22 | 320 | 40 | 30 |", text)


if __name__ == "__main__":
    unittest.main()
