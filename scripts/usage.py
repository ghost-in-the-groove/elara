#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
"""Measure Ghostnote under heavy use, as a person would run it.

The micro-benchmarks (`ghostnote.py bench`) time one function on a song built in
memory. This runs the real programs on large songs written to disk and reports
what each run cost the machine: wall time, processor time (all threads), peak
memory (working set and committed private bytes), bytes read and written, and
the size of what it wrote. It also sizes the programs and, given a package's
install folder, what that folder holds.

    python scripts/ghostnote.py usage                       # build, then measure
    python scripts/usage.py --bin build/release/bin     # measure these programs
    python scripts/usage.py --bin build/package/stage/bin --stage build/package/stage

The songs are written by this script (self-made, see tests/corpus/README.md):
guitar tracks of eighth-note pairs and quarter notes on varied frets, with
articulations, dynamics and rests, so that files compress as real ones do.
Only the standard library is used; counters come from the operating system
(Windows: GetProcessMemoryInfo, GetProcessTimes, GetProcessIoCounters; elsewhere
wait4's rusage, where the peak is the resident set and private bytes are not
reported).

Beyond one process and one sample, the app reports what only it can see, and
only when a check asks: while held (`--hold`) when each moment of its start
came, and the wake-ups of its event loop and the frames it shows over the
second half; notes typed at the caret, each timed from its key to the frame
that shows it (`--type-notes`); and cycles of open, edit, every view, undo and
close (`--cycles`), with a `mark:` line at each step this script samples
memory, threads and handles at. A start as a person's (`--settings`, ADR-0246)
is measured warm and, from a fresh copy of the package, cold. Threads,
handles and the context switches of each of the process's threads are read
from outside (Windows: NtQuerySystemInformation and GetGuiResources; Linux:
/proc); the switches over a span are those of the threads alive at its end.
"""
from __future__ import annotations

import argparse
import json
import os
import platform
import re
import shutil
import statistics
import struct
import subprocess
import sys
import tempfile
import threading
import time
from collections.abc import Callable
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
WINDOWS = os.name == "nt"
EXE = ".exe" if WINDOWS else ""
MIB = 1024 * 1024  # sizes are reported in MiB
# What the app opens, for the cycles through a folder of songs.
SONGS = (".ghost", ".gp", ".gpx", ".gp5", ".gp4", ".gp3", ".musicxml", ".mxl", ".xml", ".mid")

# ---------------------------------------------------------------------------
# Process counters


@dataclass
class Run:
    exit_code: int
    wall: float                      # seconds
    cpu: float                       # seconds of processor time, user and kernel
    peak_ws: float                   # MiB: peak working set (resident set elsewhere)
    peak_private: float | None       # MiB: peak committed private bytes (Windows)
    read: float | None               # MiB read (all I/O on Windows, block input elsewhere)
    written: float | None            # MiB written
    hold: dict[str, float] = field(default_factory=dict)  # a window while the app held
    output: str = ""
    marks: list[tuple[str, dict]] = field(default_factory=list)  # counters at each mark


if WINDOWS:
    import ctypes
    import ctypes.wintypes as wt

    class _MemoryCounters(ctypes.Structure):
        _fields_ = [("cb", wt.DWORD), ("PageFaultCount", wt.DWORD),
                    ("PeakWorkingSetSize", ctypes.c_size_t), ("WorkingSetSize", ctypes.c_size_t),
                    ("QuotaPeakPagedPoolUsage", ctypes.c_size_t),
                    ("QuotaPagedPoolUsage", ctypes.c_size_t),
                    ("QuotaPeakNonPagedPoolUsage", ctypes.c_size_t),
                    ("QuotaNonPagedPoolUsage", ctypes.c_size_t),
                    ("PagefileUsage", ctypes.c_size_t), ("PeakPagefileUsage", ctypes.c_size_t),
                    ("PrivateUsage", ctypes.c_size_t)]

    class _IoCounters(ctypes.Structure):
        _fields_ = [(name, ctypes.c_ulonglong) for name in (
            "ReadOperationCount", "WriteOperationCount", "OtherOperationCount",
            "ReadTransferCount", "WriteTransferCount", "OtherTransferCount")]

    _psapi = ctypes.WinDLL("psapi")
    _kernel32 = ctypes.WinDLL("kernel32")

    def _memory(handle: int) -> _MemoryCounters:
        counters = _MemoryCounters()
        counters.cb = ctypes.sizeof(counters)
        _psapi.GetProcessMemoryInfo(wt.HANDLE(handle), ctypes.byref(counters), counters.cb)
        return counters

    def _cpu(handle: int) -> float:
        times = [wt.FILETIME() for _ in range(4)]
        _kernel32.GetProcessTimes(wt.HANDLE(handle), *[ctypes.byref(t) for t in times])
        return sum((t.dwHighDateTime << 32 | t.dwLowDateTime) for t in times[2:]) / 1e7

    def _io(handle: int) -> _IoCounters:
        counters = _IoCounters()
        _kernel32.GetProcessIoCounters(wt.HANDLE(handle), ctypes.byref(counters))
        return counters

    _ntdll = ctypes.WinDLL("ntdll")
    _user32 = ctypes.WinDLL("user32")
    _kernel32.OpenProcess.restype = wt.HANDLE
    _QUERY_LIMITED = 0x1000  # PROCESS_QUERY_LIMITED_INFORMATION

    def _threads_handles_switches(
            pid: int) -> tuple[int, int, dict[tuple[int, int], int]] | None:
        """A process's threads, handles and the context switches of each of
        its threads so far, by thread id and creation time (ids are used
        again), from the system's list of processes
        (the x64 layout of SYSTEM_PROCESS_INFORMATION and
        SYSTEM_THREAD_INFORMATION: None on another)."""
        if ctypes.sizeof(ctypes.c_void_p) != 8:
            return None
        size = 1 << 20
        while True:
            buffer = ctypes.create_string_buffer(size)
            needed = wt.ULONG(0)
            status = _ntdll.NtQuerySystemInformation(5, buffer, size, ctypes.byref(needed))
            if status & 0xFFFFFFFF == 0xC0000004:  # STATUS_INFO_LENGTH_MISMATCH
                size = max(size * 2, needed.value + 65536)
                continue
            if status != 0:
                return None
            break
        data = buffer.raw
        offset = 0
        while True:
            following, threads = struct.unpack_from("<II", data, offset)
            if struct.unpack_from("<Q", data, offset + 80)[0] == pid:
                handles = struct.unpack_from("<I", data, offset + 96)[0]
                switches = {}
                for i in range(threads):
                    thread = offset + 256 + 80 * i
                    created = struct.unpack_from("<q", data, thread + 16)[0]
                    tid = struct.unpack_from("<Q", data, thread + 48)[0]
                    switches[(tid, created)] = struct.unpack_from("<I", data, thread + 64)[0]
                return threads, handles, switches
            if following == 0:
                return None
            offset += following


def process_counters(proc) -> dict | None:
    """What a running process holds now: working set and private bytes (MiB),
    threads, handles (open files elsewhere), GDI and USER objects (Windows),
    and the context switches of each of its threads so far, by thread id and
    start: each is a thread woken up. None where the system does not say."""
    if WINDOWS:
        counted = _threads_handles_switches(proc.pid)
        if counted is None:
            return None
        handle = getattr(proc, "_handle", None)
        opened = None
        if handle is None:
            opened = _kernel32.OpenProcess(_QUERY_LIMITED, False, proc.pid)
            handle = opened
        try:
            memory = _memory(int(handle))
            gdi = _user32.GetGuiResources(wt.HANDLE(int(handle)), 0)
            user = _user32.GetGuiResources(wt.HANDLE(int(handle)), 1)
        finally:
            if opened:
                _kernel32.CloseHandle(opened)
        threads, handles, switches = counted
        return {"ws_mib": memory.WorkingSetSize / MIB, "private_mib": memory.PrivateUsage / MIB,
                "threads": threads, "handles": handles, "gdi": gdi, "user": user,
                "switches": switches}
    folder = Path("/proc") / str(proc.pid)
    if not folder.is_dir():
        return None
    try:
        status = dict(line.split(":", 1) for line in
                      (folder / "status").read_text().splitlines() if ":" in line)
        switches: dict[tuple[int, int], int] = {}
        for task in (folder / "task").iterdir():
            try:
                lines = (task / "status").read_text().splitlines()
                # The start time, field 22, after the name in parentheses.
                started = int((task / "stat").read_text().rsplit(")", 1)[1].split()[19])
            except OSError:
                continue  # the thread ended while the list was read
            switches[(int(task.name), started)] = sum(
                int(line.split(":", 1)[1]) for line in lines if "ctxt_switches:" in line)
        return {"ws_mib": int(status["VmRSS"].split()[0]) / 1024,
                "private_mib": int(status.get("RssAnon", "0 kB").split()[0]) / 1024,
                "threads": int(status["Threads"]), "handles": len(list((folder / "fd").iterdir())),
                "gdi": None, "user": None, "switches": switches}
    except (OSError, KeyError, ValueError):
        return None


def switches_between(before: dict, after: dict) -> int:
    """The context switches between two readings of process_counters(), thread
    by thread: those of a thread that started in between all count, those of
    one that ended in between since the first reading are not seen. A count
    lower than before is a thread used again, counted from nothing."""
    total = 0
    for tid, count in after.items():
        was = before.get(tid, 0)
        total += count - was if count >= was else count
    return total


def _reader(stream, lines: list[str], hold_seen: threading.Event, ready: list[float],
            on_mark) -> None:
    for raw in iter(stream.readline, b""):
        line = raw.decode("utf-8", "replace")
        lines.append(line)
        if line.startswith("mark:"):
            # A mark not read is a mark missing; the app's output is still
            # read to its end, or the app would block on a full pipe.
            try:
                on_mark(line[len("mark:"):].strip())
            except Exception as error:  # noqa: BLE001
                print(f"[usage] {line.strip()}: not read ({error})", file=sys.stderr)
        if line.startswith("hold:") and not hold_seen.is_set():
            ready.append(time.perf_counter())
            hold_seen.set()
    stream.close()


def measure(cmd: list[str], *, env: dict[str, str] | None = None, hold: float = 0.0,
            timeout: float = 900.0) -> Run:
    """Runs cmd to its end. With hold, the app prints `hold: N s` once it is
    ready and stays open N seconds: the processor time and memory over the
    second half of that time, once what opening started (pages painting) has
    settled, are reported apart. At each `mark:` line the app prints, the
    process's counters are read (process_counters())."""
    lines: list[str] = []
    hold_seen = threading.Event()
    ready: list[float] = []
    marks: list[tuple[str, dict]] = []
    start = time.perf_counter()
    proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env)

    def on_mark(name: str) -> None:
        counters = process_counters(proc)
        if counters is not None:
            marks.append((name, counters))

    reader = threading.Thread(target=_reader, args=(proc.stdout, lines, hold_seen, ready,
                                                    on_mark), daemon=True)
    reader.start()
    window: dict[str, float] = {}
    # Not proc.poll() elsewhere: it would reap the child before wait4 reads its usage.
    if hold > 0 and hold_seen.wait(timeout) and (not WINDOWS or proc.poll() is None):
        settle = hold / 2
        span = max(hold - settle - 0.5, 0.5)
        time.sleep(settle)
        before = process_counters(proc)
        if WINDOWS:
            handle = int(proc._handle)  # noqa: SLF001 - the process handle Popen holds
            cpu0, t0 = _cpu(handle), time.perf_counter()
            time.sleep(span)
            cpu1, t1 = _cpu(handle), time.perf_counter()
            memory = _memory(handle)
            window = {"cpu_percent": 100.0 * (cpu1 - cpu0) / (t1 - t0),
                      "ws": memory.WorkingSetSize / MIB, "private": memory.PrivateUsage / MIB}
        else:
            t0 = time.perf_counter()
            time.sleep(span)
            t1 = time.perf_counter()
        after = process_counters(proc)
        if before is not None and after is not None:
            window["switches_per_s"] = (switches_between(before["switches"], after["switches"])
                                        / (t1 - t0))
            window["threads"] = after["threads"]
            window["handles"] = after["handles"]
        window["ready_s"] = ready[0] - start
    if WINDOWS:
        try:
            proc.wait(timeout)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait()
        wall = time.perf_counter() - start
        handle = int(proc._handle)  # noqa: SLF001
        memory, io = _memory(handle), _io(handle)
        run = Run(proc.returncode, wall, _cpu(handle), memory.PeakWorkingSetSize / MIB,
                  memory.PeakPagefileUsage / MIB, io.ReadTransferCount / MIB,
                  io.WriteTransferCount / MIB, window)
    else:
        _, status, usage = os.wait4(proc.pid, 0)
        wall = time.perf_counter() - start
        proc.returncode = os.waitstatus_to_exitcode(status)
        peak = usage.ru_maxrss / (MIB if sys.platform == "darwin" else 1024)
        run = Run(proc.returncode, wall, usage.ru_utime + usage.ru_stime, peak, None,
                  usage.ru_inblock * 512 / MIB, usage.ru_oublock * 512 / MIB, window)
    reader.join(5)
    run.output = "".join(lines)
    run.marks = marks
    return run


# ---------------------------------------------------------------------------
# What the app reports


_HELD = re.compile(r"^held: ([0-9.]+) s, (\d+) wake-ups, (\d+) frames", re.MULTILINE)
_SPREAD = r"median ([0-9.]+) ms, 95th percentile ([0-9.]+) ms, worst ([0-9.]+) ms"
_KEYS = re.compile(rf"^keys: (\d+) typed, (\d+) shown; to the frame: {_SPREAD}; "
                   rf"to the layout: {_SPREAD}", re.MULTILINE)
_NONE_SHOWN = re.compile(r"^keys: (\d+) typed, 0 shown\r?$", re.MULTILINE)
_KEY_TIMES = ("frame_median_ms", "frame_p95_ms", "frame_worst_ms", "layout_median_ms",
              "layout_p95_ms", "layout_worst_ms")


def parse_held(output: str) -> dict | None:
    """The app's `held:` line as rates: wake-ups of its event loop and frames
    shown, a second, over the span it counted."""
    found = _HELD.search(output)
    if found is None or float(found[1]) <= 0:
        return None
    span = float(found[1])
    return {"wake_ups_per_s": int(found[2]) / span, "frames_per_s": int(found[3]) / span}


def parse_keys(output: str) -> dict | None:
    """The app's `keys:` line: notes typed and shown, and how the time from a
    key to its layout and to the frame showing it spread, in milliseconds
    (None when no note was shown)."""
    found = _KEYS.search(output)
    if found is None:
        none = _NONE_SHOWN.search(output)
        if none is None:
            return None
        return {"typed": int(none[1]), "shown": 0, **dict.fromkeys(_KEY_TIMES)}
    values = [float(v) for v in found.groups()[2:]]
    return {"typed": int(found[1]), "shown": int(found[2]), **dict(zip(_KEY_TIMES, values))}


_START = re.compile(r"^start: (.*) \(from (the process|main)\)\s*$", re.MULTILINE)
_MOMENT = re.compile(r"([a-z ]+) ([0-9.]+) ms")
START_MOMENTS = ("main", "application", "engine", "loaded", "first frame", "sound restored")


def moment_key(moment: str) -> str:
    """The key of a moment of the start: `first frame` is `first_frame_ms`."""
    return moment.replace(" ", "_") + "_ms"


def parse_start(output: str) -> dict | None:
    """The app's `start:` lines (under `--hold`): when each moment of its start
    came, in milliseconds from the process's creation, or from main where the
    system does not tell it, as `<moment>_ms` with spaces as underscores."""
    found = list(_START.finditer(output))
    if not found:
        return None
    start: dict = {"from": found[0][2]}
    for line in found:
        for name, value in _MOMENT.findall(line[1]):
            name = name.strip()
            if name in START_MOMENTS:
                start[moment_key(name)] = float(value)
    return start


_MARK_KEYS = ("ws_mib", "private_mib", "threads", "handles", "gdi", "user")


def merge_marks(runs: list[list[tuple[str, dict]]]) -> list[dict]:
    """The marks of several runs, mark by mark in the order of the first run
    that has each, every counter the median of the runs that reached it."""
    names: list[str] = []
    seen: dict[str, list[dict]] = {}
    for marks in runs:
        for name, counters in marks:
            if name not in seen:
                names.append(name)
                seen[name] = []
            seen[name].append(counters)
    merged = []
    for name in names:
        row: dict = {"name": name}
        for key in _MARK_KEYS:
            row[key] = _median([c.get(key) for c in seen[name]])
        merged.append(row)
    return merged


def cycle_growth(marks: list[dict]) -> dict | None:
    """How much the app held more after its last cycle than after the second,
    each counted once the song closed: flat is what the cycles look for. Also
    the private bytes after the last against those before the first."""
    closed = [m for m in marks if re.fullmatch(r"cycle \d+ closed", m["name"])]
    if len(closed) < 2:
        return None
    second, last = closed[1], closed[-1]
    growth: dict = {"cycles": len(closed), "from": second["name"], "to": last["name"]}
    for key in ("private_mib", "threads", "handles", "gdi", "user"):
        before, after = second.get(key), last.get(key)
        growth[key] = None if before is None or after is None else after - before
    start = next((m for m in marks if m["name"] == "start"), None)
    growth["over_start_mib"] = (None if start is None or start.get("private_mib") is None
                                or last.get("private_mib") is None
                                else last["private_mib"] - start["private_mib"])
    return growth


# ---------------------------------------------------------------------------
# Songs

_TUNING = (40, 45, 50, 55, 59, 64)  # E2 A2 D3 G3 B3 E4, string 6 to string 1
_STEPS = (("C", 0), ("C", 1), ("D", 0), ("D", 1), ("E", 0), ("F", 0), ("F", 1), ("G", 0),
          ("G", 1), ("A", 0), ("A", 1), ("B", 0))


def _pitch(midi: int) -> str:
    step, alter = _STEPS[midi % 12]
    alter_text = f"<alter>{alter}</alter>" if alter else ""
    return f"<pitch><step>{step}</step>{alter_text}<octave>{midi // 12 - 1}</octave></pitch>"


def _note(string: int, fret: int, duration: int, kind: str, *, chord: bool = False,
          extra: str = "") -> str:
    midi = _TUNING[6 - string] + fret
    return (f"<note>{'<chord/>' if chord else ''}{_pitch(midi)}<duration>{duration}</duration>"
            f"<voice>1</voice><type>{kind}</type><notations>{extra}<technical>"
            f"<string>{string}</string><fret>{fret}</fret></technical></notations></note>")


def write_song(path: Path, tracks: int, measures: int) -> int:
    """Writes a MusicXML song of guitar tracks; returns its number of notes."""
    seed = 12345

    def rand(n: int) -> int:
        nonlocal seed
        seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF
        return (seed >> 16) % n

    tuning = "".join(
        f'<staff-tuning line="{line}"><tuning-step>{_STEPS[m % 12][0]}</tuning-step>'
        + (f"<tuning-alter>{_STEPS[m % 12][1]}</tuning-alter>" if _STEPS[m % 12][1] else "")
        + f"<tuning-octave>{m // 12 - 1}</tuning-octave></staff-tuning>"
        for line, m in enumerate(_TUNING, start=1))
    dynamics = ("p", "mp", "mf", "f")
    notes = 0
    with path.open("w", encoding="utf-8", newline="\n") as out:
        out.write('<?xml version="1.0" encoding="UTF-8"?>\n<score-partwise version="4.0">\n'
                  "<work><work-title>Usage Song</work-title></work>\n<part-list>\n")
        for t in range(tracks):
            out.write(f'<score-part id="P{t + 1}"><part-name>Guitar {t + 1}</part-name>'
                      f"</score-part>\n")
        out.write("</part-list>\n")
        for t in range(tracks):
            out.write(f'<part id="P{t + 1}">\n')
            for m in range(measures):
                out.write(f'<measure number="{m + 1}">')
                if m == 0:
                    out.write("<attributes><divisions>2</divisions><key><fifths>0</fifths></key>"
                              "<time><beats>4</beats><beat-type>4</beat-type></time>"
                              "<clef><sign>G</sign><line>2</line>"
                              "<clef-octave-change>-1</clef-octave-change></clef>"
                              f"<staff-details><staff-lines>6</staff-lines>{tuning}"
                              "</staff-details></attributes>")
                    if t == 0:
                        out.write('<direction placement="above"><direction-type><metronome>'
                                  "<beat-unit>quarter</beat-unit><per-minute>120</per-minute>"
                                  '</metronome></direction-type><sound tempo="120"/></direction>')
                if m % 8 == 0:
                    out.write('<direction placement="below"><direction-type><dynamics>'
                              f"<{dynamics[(m // 8 + t) % 4]}/></dynamics></direction-type>"
                              "</direction>")
                shape = (m + t) % 4
                if shape == 3 and rand(4) == 0:
                    out.write("<note><rest/><duration>8</duration><voice>1</voice>"
                              "<type>whole</type></note>")
                elif shape == 2:
                    for _ in range(4):
                        string = 1 + rand(6)
                        extra = "<articulations><accent/></articulations>" if rand(5) == 0 else ""
                        out.write(_note(string, rand(13), 2, "quarter", extra=extra))
                        notes += 1
                else:
                    for _ in range(8):
                        low = 4 + rand(3)
                        fret = rand(13)
                        extra = ("<articulations><staccato/></articulations>"
                                 if rand(6) == 0 else "")
                        out.write(_note(low, fret, 1, "eighth", extra=extra))
                        out.write(_note(low - 2, min(fret + 2, 15), 1, "eighth", chord=True))
                        notes += 2
                out.write("</measure>\n")
            out.write("</part>\n")
        out.write("</score-partwise>\n")
    return notes


# ---------------------------------------------------------------------------
# Cold starts


def can_start_cold() -> bool:
    """Whether fresh_copy() can leave a copy out of the file cache here."""
    return WINDOWS or hasattr(os, "posix_fadvise")


def fresh_copy(source: Path, target: Path) -> Path:
    """Copies the folder source to target so that the file cache holds none
    of it, as on the first start after installing or after a restart: on
    Windows written unbuffered (robocopy /J), elsewhere copied, then each
    file's pages dropped from the cache (posix_fadvise). Returns target."""
    if target.exists():
        shutil.rmtree(target)
    if WINDOWS:
        done = subprocess.run(["robocopy", str(source), str(target), "/E", "/J", "/NFL", "/NDL",
                               "/NJH", "/NJS", "/NP"], capture_output=True, text=True)
        if done.returncode >= 8:  # robocopy: 0 to 7 is success
            raise OSError(f"robocopy failed ({done.returncode}): {done.stdout[-500:]}")
        return target
    shutil.copytree(source, target, symlinks=True)
    for file in target.rglob("*"):
        if file.is_file() and not file.is_symlink():
            fd = os.open(file, os.O_RDONLY)
            try:
                os.fsync(fd)  # written pages are dropped only once on disk
                os.posix_fadvise(fd, 0, 0, os.POSIX_FADV_DONTNEED)
            finally:
                os.close(fd)
    return target


# ---------------------------------------------------------------------------
# Scenarios


@dataclass
class Scenario:
    name: str
    cmd: list[str]
    output: Path | None = None    # a file the run writes, sized after it
    hold: float = 0.0
    app: bool = False
    runs: int | None = None  # in place of --runs: the cycles are one long run each
    # The command of each run in place of cmd, given its number: the cold
    # starts make a fresh copy of the package for each.
    prepare: Callable[[int], list[str]] | None = None


def _median(values: list[float | None]) -> float | None:
    present = [v for v in values if v is not None]
    return statistics.median(present) if present else None


def run_scenarios(scenarios: list[Scenario], runs: int, env: dict[str, str]) -> list[dict]:
    results = []
    for scenario in scenarios:
        samples: list[Run] = []
        size = None
        for number in range(scenario.runs or runs):
            if scenario.output is not None and scenario.output.exists():
                scenario.output.unlink()
            cmd = scenario.prepare(number) if scenario.prepare else scenario.cmd
            run = measure(cmd, env=env, hold=scenario.hold)
            if run.exit_code != 0:
                print(f"[usage] {scenario.name}: exit {run.exit_code}\n{run.output[-2000:]}",
                      file=sys.stderr)
                break
            samples.append(run)
            if scenario.output is not None and scenario.output.exists():
                size = scenario.output.stat().st_size / MIB
        if not samples:
            results.append({"name": scenario.name, "failed": True})
            continue
        row = {
            "name": scenario.name,
            "runs": len(samples),
            "wall_s": _median([r.wall for r in samples]),
            "cpu_s": _median([r.cpu for r in samples]),
            "peak_ws_mib": _median([r.peak_ws for r in samples]),
            "peak_private_mib": _median([r.peak_private for r in samples]),
            "read_mib": _median([r.read for r in samples]),
            "written_mib": _median([r.written for r in samples]),
            "output_mib": size,
        }
        if scenario.hold:
            held = [parse_held(r.output) or {} for r in samples]
            for key in ("ready_s", "cpu_percent", "ws", "private", "switches_per_s", "threads",
                        "handles"):
                row[f"hold_{key}"] = _median([r.hold.get(key) for r in samples])
            for key in ("wake_ups_per_s", "frames_per_s"):
                row[f"hold_{key}"] = _median([h.get(key) for h in held])
        starts = [m for m in (parse_start(r.output) for r in samples) if m is not None]
        if starts:
            row["start_from"] = starts[0]["from"]
            for moment in START_MOMENTS:
                key = moment_key(moment)
                row[f"start_{key}"] = _median([m.get(key) for m in starts])
        keys = [k for k in (parse_keys(r.output) for r in samples) if k is not None]
        if keys:
            for key in keys[0]:
                row[f"keys_{key}"] = _median([k[key] for k in keys])
        if any(r.marks for r in samples):
            row["marks"] = merge_marks([r.marks for r in samples])
            row["cycle_growth"] = cycle_growth(row["marks"])
        results.append(row)
        print(f"[usage] {_line(row)}", flush=True)
    return results


def _fmt(value: float | None, digits: int = 1) -> str:
    return "-" if value is None else f"{value:.{digits}f}"


def _line(row: dict) -> str:
    if row.get("failed"):
        return f"{row['name']}: failed"
    text = (f"{row['name']}: {_fmt(row['wall_s'], 2)} s, cpu {_fmt(row['cpu_s'], 2)} s, "
            f"peak {_fmt(row['peak_ws_mib'])} MiB ws / "
            f"{_fmt(row['peak_private_mib'])} MiB private, "
            f"read {_fmt(row['read_mib'])} MiB, wrote {_fmt(row['written_mib'])} MiB")
    if row.get("output_mib") is not None:
        text += f", file {_fmt(row['output_mib'], 2)} MiB"
    if "hold_cpu_percent" in row:
        text += (f"; ready after {_fmt(row['hold_ready_s'], 2)} s, held: "
                 f"cpu {_fmt(row['hold_cpu_percent'], 2)} % of a core, "
                 f"{_fmt(row['hold_ws'])} MiB ws / {_fmt(row['hold_private'])} MiB private, "
                 f"{_fmt(row.get('hold_wake_ups_per_s'))} wake-ups/s, "
                 f"{_fmt(row.get('hold_switches_per_s'))} switches/s, "
                 f"{_fmt(row.get('hold_frames_per_s'))} frames/s")
    if "start_from" in row:
        text += "; start: " + ", ".join(
            f"{m} {_fmt(row['start_' + moment_key(m)], 0)} ms" for m in START_MOMENTS
            if row.get("start_" + moment_key(m)) is not None)
    if "keys_typed" in row:
        text += (f"; {row['keys_shown']:g} of {row['keys_typed']:g} notes shown, to the frame "
                 f"{_fmt(row['keys_frame_median_ms'])} / {_fmt(row['keys_frame_p95_ms'])} / "
                 f"{_fmt(row['keys_frame_worst_ms'])} ms (median / 95th / worst)")
    if row.get("cycle_growth"):
        growth = row["cycle_growth"]
        text += (f"; from {growth['from']} to {growth['to']}: "
                 f"private {_signed(growth['private_mib'])} MiB, "
                 f"threads {_signed(growth['threads'], 0)}, "
                 f"handles {_signed(growth['handles'], 0)}")
    return text


def _signed(value: float | None, digits: int = 1) -> str:
    return "-" if value is None else f"{value:+.{digits}f}"


def _count(value: float | None) -> str:
    return "-" if value is None else f"{value:.0f}"


def markdown(results: list[dict]) -> str:
    """The results as Markdown tables: every scenario's cost, then the held
    windows, the notes typed and the cycles, each where some scenario has
    them."""
    head = ("| Scenario | Wall s | CPU s | Peak working set MiB | Peak private MiB | Read MiB "
            "| Written MiB | File MiB |\n"
            "|---|---|---|---|---|---|---|---|\n")
    rows = []
    for row in results:
        if row.get("failed"):
            rows.append(f"| {row['name']} | failed ||||||| ")
            continue
        rows.append(f"| {row['name']} | {_fmt(row['wall_s'], 2)} | {_fmt(row['cpu_s'], 2)} | "
                    f"{_fmt(row['peak_ws_mib'])} | {_fmt(row['peak_private_mib'])} | "
                    f"{_fmt(row['read_mib'])} | {_fmt(row['written_mib'])} | "
                    f"{_fmt(row['output_mib'], 2)} |")
    text = head + "\n".join(rows) + "\n"
    held = [r for r in results if "hold_cpu_percent" in r]
    if held:
        text += ("\n| Held | Ready s | CPU % of a core | Working set MiB | Private MiB "
                 "| Wake-ups/s (event loop) | Context switches/s (all threads) | Frames/s "
                 "| Threads | Handles |\n|---|---|---|---|---|---|---|---|---|---|\n")
        text += "".join(
            f"| {r['name']} | {_fmt(r['hold_ready_s'], 2)} | {_fmt(r['hold_cpu_percent'], 2)} | "
            f"{_fmt(r['hold_ws'])} | {_fmt(r['hold_private'])} | "
            f"{_fmt(r.get('hold_wake_ups_per_s'))} | {_fmt(r.get('hold_switches_per_s'))} | "
            f"{_fmt(r.get('hold_frames_per_s'))} | {_count(r.get('hold_threads'))} | "
            f"{_count(r.get('hold_handles'))} |\n" for r in held)
    started = [r for r in results if "start_from" in r]
    if started:
        text += ("\n| Start-up, ms from the process | Main | Application made | Engine loading "
                 "| Window loaded | First frame | Sound restored |\n|---|---|---|---|---|---|---|\n")
        text += "".join(
            f"| {r['name']}{'' if r['start_from'] == 'the process' else ' (from main)'} | "
            + " | ".join(_fmt(r.get("start_" + moment_key(m)), 0) for m in START_MOMENTS)
            + " |\n" for r in started)
    typing = [r for r in results if "keys_typed" in r]
    if typing:
        text += ("\n| Typing | Notes shown / typed | Key to frame ms: median, 95th percentile, "
                 "worst | Key to layout ms: median, 95th percentile, worst |\n"
                 "|---|---|---|---|\n")
        text += "".join(
            f"| {r['name']} | {r['keys_shown']:g} / {r['keys_typed']:g} | "
            f"{_fmt(r['keys_frame_median_ms'])}, {_fmt(r['keys_frame_p95_ms'])}, "
            f"{_fmt(r['keys_frame_worst_ms'])} | {_fmt(r['keys_layout_median_ms'])}, "
            f"{_fmt(r['keys_layout_p95_ms'])}, {_fmt(r['keys_layout_worst_ms'])} |\n"
            for r in typing)
    cycled = [r for r in results if r.get("marks")]
    if cycled:
        text += ("\n| Cycles | At | Private MiB | Working set MiB | Threads | Handles "
                 "| GDI objects | USER objects |\n|---|---|---|---|---|---|---|---|\n")
        for r in cycled:
            closed = [m for m in r["marks"] if m["name"].endswith(" closed")]
            shown = [m for m in r["marks"] if m["name"] == "start"] + closed[:2] + closed[-1:]
            if r["marks"][-1] not in shown:
                shown.append(r["marks"][-1])
            for m in {id(m): m for m in shown}.values():
                text += (f"| {r['name']} | {m['name']} | {_fmt(m['private_mib'])} | "
                         f"{_fmt(m['ws_mib'])} | {_count(m['threads'])} | "
                         f"{_count(m['handles'])} | {_count(m['gdi'])} | "
                         f"{_count(m['user'])} |\n")
    return text


# ---------------------------------------------------------------------------
# Sizes


def _tree_size(path: Path) -> int:
    return sum(f.stat().st_size for f in path.rglob("*") if f.is_file())


def _stage_part(relative: str) -> str:
    name = relative.lower()
    base = name.rsplit("/", 1)[-1]
    if "/soundfonts/" in name or name.endswith((".sf2", ".sf3")):
        return "SoundFont"
    if "/sfz/" in name:
        return "guitar SFZ"
    if base in (f"ghostnote{EXE}", f"ghostnote-cli{EXE}"):
        return "Ghostnote programs"
    if "/fonts/" in name:
        return "fonts for the CLI"
    if name.startswith(("qml/", "lib/qml/")) or "/qml/" in name:
        return "Qt QML modules"
    if name.startswith("plugins/") or "/plugins/" in name:
        return "Qt plugins"
    if base.startswith(("qt6", "libqt6")) or "qt6" in base:
        return "Qt libraries"
    if base.startswith(("d3dcompiler", "dxcompiler", "dxil", "opengl32sw")):
        return "graphics shader compilers"
    if base.startswith(("msvcp", "vcruntime", "concrt", "vccorlib")):
        return "C++ runtime"
    if base.endswith((".dll", ".so", ".dylib")) or ".so." in base:
        return "other libraries"
    if "translations/" in name:
        return "Qt translations"
    return "other"


def sizes(bin_dir: Path, stage: Path | None) -> dict:
    report: dict = {"programs": {}}
    for name in (f"ghostnote{EXE}", f"ghostnote-cli{EXE}"):
        path = bin_dir / name
        if path.exists():
            report["programs"][name] = path.stat().st_size / MIB
    if stage is not None and stage.is_dir():
        parts: dict[str, float] = {}
        files: list[tuple[float, str]] = []
        for f in stage.rglob("*"):
            if f.is_file():
                relative = f.relative_to(stage).as_posix()
                size = f.stat().st_size / MIB
                parts[_stage_part(relative)] = parts.get(_stage_part(relative), 0.0) + size
                files.append((size, relative))
        report["stage_mib"] = sum(parts.values())
        report["stage_files"] = len(files)
        report["stage_parts"] = dict(sorted(parts.items(), key=lambda kv: -kv[1]))
        report["largest"] = [(round(s, 2), n) for s, n in sorted(files, reverse=True)[:25]]
        archives = sorted(stage.parent.glob("Ghostnote-*.zip")) + sorted(stage.parent.glob("*.msi"))
        report["archives"] = {a.name: a.stat().st_size / MIB for a in archives}
    return report


# ---------------------------------------------------------------------------


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--bin", type=Path, default=ROOT / "build" / "release" / "bin",
                        help="folder holding ghostnote and ghostnote-cli")
    parser.add_argument("--stage", type=Path, help="a package's install folder, to size it")
    parser.add_argument("--work", type=Path, help="folder for the songs and outputs "
                        "(default: a temporary one)")
    parser.add_argument("--tracks", type=int, default=20)
    parser.add_argument("--measures", type=int, default=500,
                        help="measures of the large song the app opens")
    parser.add_argument("--huge-measures", type=int, default=1500,
                        help="measures of the song the CLI works on")
    parser.add_argument("--runs", type=int, default=3, help="runs per scenario (median)")
    parser.add_argument("--hold", type=float, default=10.0,
                        help="seconds the app stays open for the idle and playback scenarios")
    parser.add_argument("--notes", type=int, default=40,
                        help="notes the typing scenarios type, one every 200 ms")
    parser.add_argument("--cycles", type=int, default=20,
                        help="cycles of open, edit, views, undo and close in the cycle scenarios")
    parser.add_argument("--songs", type=Path, default=ROOT / "tests" / "corpus" / "gp",
                        help="a folder of songs the app also cycles through (default: the "
                             "Guitar Pro corpus)")
    parser.add_argument("--only", help="run only scenarios whose name contains this text")
    parser.add_argument("--no-app", action="store_true", help="measure the CLI only")
    parser.add_argument("--offscreen", action="store_true",
                        help="run the app without a screen (Qt's offscreen platform)")
    parser.add_argument("--json", type=Path, help="also write the results here")
    args = parser.parse_args(argv)

    bin_dir = args.bin.resolve()
    cli = bin_dir / f"ghostnote-cli{EXE}"
    app = bin_dir / f"ghostnote{EXE}"
    if not cli.exists():
        print(f"[usage] {cli} is missing: build it first (ghostnote.py usage does)", file=sys.stderr)
        return 1
    env = dict(os.environ)
    qt_root = env.get("QT_ROOT_DIR")
    if WINDOWS and qt_root:
        env["PATH"] = env.get("PATH", "") + os.pathsep + str(Path(qt_root) / "bin")
    if args.offscreen:
        env["QT_QPA_PLATFORM"] = "offscreen"

    temporary = None
    if args.work is None:
        temporary = tempfile.TemporaryDirectory(prefix="ghostnote-usage-")
        work = Path(temporary.name)
    else:
        work = args.work.resolve()
        work.mkdir(parents=True, exist_ok=True)

    report: dict = {"machine": {"system": platform.platform(), "processor": platform.processor(),
                                "cpus": os.cpu_count(), "python": platform.python_version()},
                    "bin": str(bin_dir)}
    try:
        large_xml = work / "large.musicxml"
        huge_xml = work / "huge.musicxml"
        report["songs"] = {
            "large": {"tracks": args.tracks, "measures": args.measures,
                      "notes": write_song(large_xml, args.tracks, args.measures),
                      "musicxml_mib": large_xml.stat().st_size / MIB},
            "huge": {"tracks": args.tracks, "measures": args.huge_measures,
                     "notes": write_song(huge_xml, args.tracks, args.huge_measures),
                     "musicxml_mib": huge_xml.stat().st_size / MIB},
        }
        large, huge = work / "large.ghost", work / "huge.ghost"
        for xml, song in ((large_xml, large), (huge_xml, huge)):
            done = subprocess.run([str(cli), "import", str(xml), "--out", str(song), "--force"],
                                  env=env, capture_output=True, text=True)
            if done.returncode != 0:
                print(done.stdout + done.stderr, file=sys.stderr)
                return 1
        huge_mid = work / "huge.mid"
        subprocess.run([str(cli), "export", str(huge), str(huge_mid), "--force"], env=env,
                       check=True, capture_output=True)
        for key, song in (("large", large), ("huge", huge)):
            report["songs"][key]["ghostnote_mib"] = song.stat().st_size / MIB

        out = work / "out"
        out.mkdir(exist_ok=True)
        c = str(cli)
        transposes = [f"transpose {1 if i % 2 == 0 else -1}" for i in range(20)]
        scenarios = [
            Scenario("cli: version (start and quit)", [c, "--json", "version"]),
            Scenario("cli: import huge MusicXML, save .ghost",
                     [c, "import", str(huge_xml), "--out", str(out / "i.ghost"), "--force"],
                     out / "i.ghost"),
            Scenario("cli: import huge MIDI", [c, "import", str(huge_mid)]),
            Scenario("cli: open huge .ghost, save again",
                     [c, "edit", "--in", str(huge), "--out", str(out / "s.ghost")],
                     out / "s.ghost"),
            Scenario("cli: transpose huge song 20 times",
                     [c, "edit", "--in", str(huge), *transposes]),
            Scenario("cli: export huge as MusicXML",
                     [c, "export", str(huge), str(out / "e.musicxml"), "--force"],
                     out / "e.musicxml"),
            Scenario("cli: export huge as MXL",
                     [c, "export", str(huge), str(out / "e.mxl"), "--force"], out / "e.mxl"),
            Scenario("cli: export huge as MIDI",
                     [c, "export", str(huge), str(out / "e.mid"), "--force"], out / "e.mid"),
            Scenario("cli: sequence huge", [c, "sequence", str(huge)]),
            Scenario("cli: render large to audio (built-in synth)",
                     [c, "render-audio", str(large)]),
            Scenario("cli: one track of large as PDF pages",
                     [c, "render", str(large), "--layout", "page", "--pdf",
                      str(out / "t.pdf")], out / "t.pdf"),
        ]
        share = bin_dir.parent / "share" / "ghostnote"
        soundfonts = sorted((share / "soundfonts").glob("*.sf[23]")) if share.is_dir() else []
        sfzs = sorted((share / "sfz").rglob("*.sfz")) if share.is_dir() else []
        if soundfonts:
            scenarios.append(Scenario("cli: render large to audio (included SoundFont)",
                                      [c, "render-audio", str(large), "--soundfont",
                                       str(soundfonts[0])]))
        if sfzs:
            scenarios.append(Scenario("cli: read the included guitar SFZ",
                                      [c, "sfz", str(sfzs[0])]))
        if not args.no_app and app.exists():
            a = str(app)
            size = ["--size", "1280x860"]
            shot = str(out / "shot.png")
            scenarios += [
                Scenario("app: start, show the welcome pane, quit",
                         [a, *size, "--screenshot", shot], app=True),
                Scenario("app: open large song, first track", [a, str(large), *size,
                                                               "--screenshot", shot], app=True),
                Scenario("app: open large song, all tracks",
                         [a, str(large), *size, "--track", "all", "--screenshot", shot],
                         app=True),
                Scenario("app: open large song, continuous view",
                         [a, str(large), *size, "--continuous", "--screenshot", shot],
                         app=True),
                Scenario("app: open large song, notation only",
                         [a, str(large), *size, "--view", "notation", "--screenshot", shot],
                         app=True),
                Scenario("app: open large song, tablature only",
                         [a, str(large), *size, "--view", "tab", "--screenshot", shot],
                         app=True),
                Scenario("app: smoke-test session on large song (edits, views, PDF, export)",
                         [a, str(large), *size, "--smoke-test"], app=True),
            ]
            help_text = subprocess.run([a, "--help"], env=env, capture_output=True,
                                       text=True).stdout
            if "--hold" in help_text:
                hold = f"{args.hold:g}"
                scenarios += [
                    Scenario("app: welcome pane, idle", [a, *size, "--hold", hold],
                             hold=args.hold, app=True),
                    Scenario("app: large song open and idle", [a, str(large), *size, "--hold",
                                                               hold], hold=args.hold, app=True),
                ]
                if "--every-view" in help_text:
                    # One view of every track kept laid out, then the six of them
                    # (ADR-0175, ADR-0242).
                    scenarios += [
                        Scenario("app: large song, every track shown, idle",
                                 [a, str(large), *size, "--track", "all", "--hold", hold],
                                 hold=args.hold, app=True),
                        Scenario("app: large song, every track shown in its six views, idle",
                                 [a, str(large), *size, "--track", "all", "--every-view", "--hold",
                                  hold], hold=args.hold, app=True),
                    ]
                scenarios += [
                    Scenario("app: large song playing (built-in synth)",
                             [a, str(large), *size, "--hold", hold, "--play"], hold=args.hold,
                             app=True),
                ]
                if soundfonts:
                    scenarios.append(Scenario(
                        "app: large song playing (included SoundFont)",
                        [a, str(large), *size, "--hold", hold, "--play", "--included-soundfont"],
                        hold=args.hold, app=True))
                if sfzs:
                    scenarios.append(Scenario(
                        "app: large song playing (included guitar SFZ)",
                        [a, str(large), *size, "--hold", hold, "--play",
                         "--included-guitar-sfz"], hold=args.hold, app=True))
                if "--lower-panel" in help_text:
                    # The lower panel (ADR-0265) open over the large and the
                    # huge song, still and following playback, beside the huge
                    # song without it.
                    scenarios += [
                        Scenario("app: huge song open and idle", [a, str(huge), *size, "--hold",
                                                                  hold], hold=args.hold, app=True),
                        Scenario("app: huge song playing (built-in synth)",
                                 [a, str(huge), *size, "--hold", hold, "--play"],
                                 hold=args.hold, app=True),
                    ]
                    for key, song in (("large", large), ("huge", huge)):
                        scenarios += [
                            Scenario(f"app: {key} song open and idle, lower panel open",
                                     [a, str(song), *size, "--lower-panel", "--hold", hold],
                                     hold=args.hold, app=True),
                            Scenario(f"app: {key} song playing (built-in synth), lower panel open",
                                     [a, str(song), *size, "--lower-panel", "--hold", hold,
                                      "--play"], hold=args.hold, app=True),
                        ]
                scenarios += [
                    Scenario("app: large song after 3 s of playback, stopped",
                             [a, str(large), *size, "--hold", hold, "--play", "--stop-after",
                              "3"], hold=args.hold, app=True),
                    Scenario("app: large song open, window minimised",
                             [a, str(large), *size, "--hold", hold, "--minimised"],
                             hold=args.hold, app=True),
                    Scenario("app: large song playing, window minimised",
                             [a, str(large), *size, "--hold", hold, "--play", "--minimised"],
                             hold=args.hold, app=True),
                ]
            if "--settings" in help_text:
                # A person's start: settings of its own, the sound of the
                # last session restored (with none saved, the included
                # SoundFont). Warm: the settings kept from run to run, none
                # at the first. Cold: from a fresh copy of the package for
                # each run, where the cache can be left out, and settings of
                # its own, so that the sound it restores is the copy's.
                settings = work / "settings"
                shutil.rmtree(settings, ignore_errors=True)
                scenarios.append(Scenario(
                    "app: start as a person does, warm",
                    [a, *size, "--hold", "3", "--settings", str(settings)], hold=3.0, app=True))
                stage = args.stage.resolve() if args.stage else None
                if stage is not None and can_start_cold() and bin_dir.is_relative_to(stage):
                    inside = bin_dir.relative_to(stage) / app.name

                    def cold(person: bool):
                        def prepare(number: int) -> list[str]:
                            copy = fresh_copy(stage, work / f"cold-{number}")
                            extra = ["--hold", "3"]
                            if person:
                                own = work / f"cold-{number}-settings"
                                shutil.rmtree(own, ignore_errors=True)
                                extra += ["--settings", str(own)]
                            return [str(copy / inside), *size, *extra]
                        return prepare

                    scenarios += [
                        Scenario("app: start as a person does, cold", [], hold=3.0, app=True,
                                 prepare=cold(True)),
                        Scenario("app: start for the checks (welcome pane), cold", [], hold=3.0,
                                 app=True, prepare=cold(False)),
                    ]
            if "--type-notes" in help_text:
                notes = str(args.notes)
                for where, track in (("one track", []), ("all tracks", ["--track", "all"])):
                    for state, play in (("idle", []), ("playing", ["--play"])):
                        scenarios.append(Scenario(
                            f"app: type {notes} notes into the large song, {where}, {state}",
                            [a, str(large), *size, *track, *play, "--type-notes", notes],
                            app=True))
                if "--lower-panel" in help_text:
                    scenarios.append(Scenario(
                        f"app: type {notes} notes into the large song, one track, idle, "
                        "lower panel open",
                        [a, str(large), *size, "--lower-panel", "--type-notes", notes], app=True))
            if "--cycles" in help_text:
                songs = sorted(f for f in args.songs.glob("*") if f.suffix.lower() in SONGS) \
                    if args.songs and args.songs.is_dir() else []
                scenarios.append(Scenario(
                    f"app: {args.cycles} cycles of open, edit, views, undo, close "
                    "(generated songs)",
                    [a, *size, "--cycles", str(args.cycles), str(large), str(huge)],
                    app=True, runs=1))
                if songs:
                    scenarios.append(Scenario(
                        f"app: {args.cycles} cycles of open, edit, views, undo, close "
                        f"({args.songs.name}, {len(songs)} songs)",
                        [a, *size, "--cycles", str(args.cycles), *map(str, songs)],
                        app=True, runs=1))
        if args.only:
            scenarios = [s for s in scenarios if args.only in s.name]
        report["results"] = run_scenarios(scenarios, args.runs, env)
        report["sizes"] = sizes(bin_dir, args.stage.resolve() if args.stage else None)
    finally:
        if temporary is not None:
            temporary.cleanup()

    print()
    print("Songs: " + "; ".join(
        f"{k} {v['tracks']} tracks x {v['measures']} measures, {v['notes']} notes, "
        f"{_fmt(v['musicxml_mib'])} MiB MusicXML, {_fmt(v['ghostnote_mib'], 2)} MiB .ghost"
        for k, v in report["songs"].items()))
    print()
    print(markdown(report["results"]))
    sz = report["sizes"]
    print("Programs: " + ", ".join(f"{k} {_fmt(v, 2)} MiB" for k, v in sz["programs"].items()))
    if "stage_mib" in sz:
        print(f"Install folder: {_fmt(sz['stage_mib'])} MiB in {sz['stage_files']} files; "
              + ", ".join(f"{k} {_fmt(v)} MiB" for k, v in sz["stage_parts"].items()))
        if sz["archives"]:
            print("Archives: " + ", ".join(f"{k} {_fmt(v)} MiB" for k, v in sz["archives"].items()))
    if args.json:
        args.json.write_text(json.dumps(report, indent=2), encoding="utf-8")
    return 1 if any(r.get("failed") for r in report["results"]) else 0


if __name__ == "__main__":
    sys.exit(main())
