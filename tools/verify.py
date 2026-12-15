#!/usr/bin/env python3
"""One command that proves SET-PULSE Practice does what its README claims.

    python3 tools/verify.py doctor             # can this machine verify?
    python3 tools/verify.py list               # what each check proves
    python3 tools/verify.py run replay         # one check
    python3 tools/verify.py run --all --json   # everything, machine-readable

Every run writes build/verify/report.json with the commit, the toolchain, and
for each check its verdict, duration, log path and the log's SHA-256. CI runs
the same commands. Standard library only. Exit status is 0 only when every
check ends as expected.
"""

from __future__ import annotations

import argparse
import dataclasses
import datetime as _dt
import hashlib
import json
import os
import platform
import random
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from typing import Callable

SCHEMA_VERSION = 1
ROOT = Path(__file__).resolve().parent.parent
DEFAULT_OUT = ROOT / "build" / "verify"
EXE = ".exe" if os.name == "nt" else ""

SANITIZER_ENV = {
    "ASAN_OPTIONS": "detect_leaks=1:abort_on_error=1:strict_string_checks=1",
    "UBSAN_OPTIONS": "halt_on_error=1:print_stacktrace=1",
    "TSAN_OPTIONS": "halt_on_error=1:second_deadlock_stack=1",
}

# The golden run. These values were produced by GCC 13.3 and Clang 18.1 on
# x86-64 Linux and agree byte for byte. If an intentional format change moves
# them, update them here and in docs/verification.md in the same commit.
GOLDEN_SEED = 42
GOLDEN_COUNT = 100_000
GOLDEN_JOURNAL_SHA256 = "e9d0dcf689e1948ebd7489125d12cf288c6df515d056820d62a63f4793be3aa1"
GOLDEN_DIGEST = 7387416633502481878

EXIT_CORRUPTED = 3

# Journal layout, from src/journal.cpp: a 16-byte file header (magic, version,
# record size, reserved), then fixed frames of an 8-byte frame header (size,
# CRC32C) and a 44-byte record.
HEADER_BYTES = 16
FRAME_BYTES = 52

# The chaos check: CHAOS_RUNS seeded runs, each damaging a fresh copy of one
# clean journal in every way in CHAOS_FAULTS, plus one SIGKILL of a live ingest.
CHAOS_RUNS = 50
CHAOS_SEED = 20261214
CHAOS_COUNT = 2_000
CHAOS_KILL_COUNT = 2_000_000
CHAOS_FAULTS = ("truncate", "torn", "flip-payload", "flip-crc", "flip-size", "flip-header")
SUMMARY = re.compile(
    r"records=(?P<records>\d+) corrupted=(?P<corrupted>\d+) "
    r"truncated_bytes=(?P<truncated>\d+)(?: digest=(?P<digest>\d+))?")


class CheckFailed(Exception):
    """A scenario step saw the wrong result. The message says which and why."""


@dataclasses.dataclass(frozen=True)
class Check:
    name: str
    proves: str
    does_not_prove: str
    configure: tuple[str, ...]
    ctest: bool = True
    scenario: str | None = None  # key into SCENARIOS


def _cfg(*cache: str) -> tuple[str, ...]:
    return tuple(f"-D{c}" for c in cache)


RELEASE = _cfg("CMAKE_BUILD_TYPE=Release")

CHECKS: tuple[Check, ...] = (
    Check("release",
          "Release build with warnings as errors and every unit, property and "
          "concurrency test.",
          "Absence of races or memory errors.",
          RELEASE),
    Check("asan-ubsan",
          "No out-of-bounds access, use-after-free, leak or undefined behaviour "
          "on any path the tests reach.",
          "Paths the tests never run.",
          _cfg("CMAKE_BUILD_TYPE=Debug", "SETPULSE_SANITIZERS=ON")),
    Check("tsan",
          "No data race in the 4-producer/4-consumer ring test or a one-run "
          "pipeline benchmark under ThreadSanitizer.",
          "Every interleaving; TSan observes executions, it is not a model checker.",
          _cfg("CMAKE_BUILD_TYPE=Debug", "SETPULSE_TSAN=ON"),
          scenario="tsan_pipeline"),
    Check("replay",
          f"Ingest of seed {GOLDEN_SEED} x {GOLDEN_COUNT:,} trades writes a journal "
          "whose SHA-256 matches the pinned golden value, replay gives the pinned "
          "digest twice in a row, and inspect finds no corrupt or truncated bytes.",
          "Determinism on big-endian or non-x86 targets, which no CI job runs.",
          RELEASE, ctest=False, scenario="replay_golden"),
    Check("corruption",
          "A single flipped bit inside the journal is caught by CRC32C: replay and "
          f"inspect exit {EXIT_CORRUPTED} and lose exactly one record. A torn tail "
          "is reported as truncated bytes, exits 0, and keeps every complete record.",
          "Damage outside a record's payload; the chaos check covers the size field and header.",
          RELEASE, ctest=False, scenario="corruption"),
    Check("chaos",
          f"{CHAOS_RUNS} seeded runs, each damaging a clean journal by truncation, a "
          "torn write, and a bit flip in a record, its CRC, its size field and the "
          "file header, plus a SIGKILL of a live ingest (POSIX only). Every damaged "
          f"record makes replay exit {EXIT_CORRUPTED} and costs only that record; a torn "
          "or killed tail exits 0 and keeps every complete record; the surviving "
          "records replay to the same digest as an undamaged journal holding exactly "
          "them; and two replays of the same file print the same line.",
          "Damage that keeps a valid CRC32C (a collision), damage to more than one "
          "place at once, or durability: ofstream::flush is not fsync.",
          RELEASE, ctest=False, scenario="chaos"),
    Check("fixtures",
          "Eight fixed journals in tests/fixtures/journal, each damaged one known way "
          "(a torn tail, a bit flipped in a payload, a CRC, a size field and the "
          "header, a cut header) plus a missing file, give replay's pinned exit code, "
          "counts and digest. The answers come from the Python model, not from replay.",
          "Damage the eight files do not show; the chaos check varies where it lands.",
          RELEASE, ctest=False, scenario="fixtures"),
    Check("lint",
          "Every tracked C++ file matches .clang-format, and clang-tidy finds no "
          "bugprone-* or clang-analyzer-* issue with warnings treated as errors.",
          "Anything outside those check families.",
          RELEASE, ctest=False, scenario="lint"),
)
CHECK_NAMES = tuple(c.name for c in CHECKS)


# --------------------------------------------------------------------------
# Pure helpers, tested in tools/test_verify.py


def parse_summary(text: str) -> dict[str, int]:
    match = SUMMARY.search(text)
    if not match:
        raise CheckFailed(f"No summary line in program output: {text.strip()!r}")
    return {k: int(v) for k, v in match.groupdict().items() if v is not None}


def flip_bit(data: bytes, offset: int) -> bytes:
    if not 0 <= offset < len(data):
        raise ValueError(f"offset {offset} outside {len(data)} bytes")
    out = bytearray(data)
    out[offset] ^= 0x01
    return bytes(out)


FNV_OFFSET = 14695981039346656037
FNV_PRIME = 1099511628211
MASK64 = (1 << 64) - 1


def records_of(data: bytes) -> list[bytes]:
    """The 44-byte records of a clean journal, in order."""
    return [data[HEADER_BYTES + FRAME_BYTES * i + 8: HEADER_BYTES + FRAME_BYTES * (i + 1)]
            for i in range((len(data) - HEADER_BYTES) // FRAME_BYTES)]


def fnv_records(records, start: int = FNV_OFFSET) -> int:
    """FNV-1a over record bytes, as src/replay.cpp hashes each decoded trade.

    The record layout is the trade's fields in order, little-endian, so the
    hash of the decoded fields is the hash of the record bytes."""
    value = start
    for record in records:
        for byte in record:
            value = ((value ^ byte) * FNV_PRIME) & MASK64
    return value


def finish_digest(value: int, corrupted: int, truncated: int) -> int:
    """The last two steps of replay_digest: fold in the two counts."""
    value = ((value ^ corrupted) * FNV_PRIME) & MASK64
    return ((value ^ truncated) * FNV_PRIME) & MASK64


def chaos_case(fault: str, data: bytes, count: int, rng: random.Random) -> dict:
    """Damage one copy of a clean journal of `count` records.

    Returns the damaged bytes and what replay must report: its exit status,
    the record, corrupted and truncated counts, and which undamaged bytes the
    surviving records must replay like (`reference`)."""
    if len(data) != HEADER_BYTES + FRAME_BYTES * count:
        raise ValueError("data is not a clean journal of count records")
    def frame(i: int) -> int:
        return HEADER_BYTES + FRAME_BYTES * i
    if fault == "truncate":
        cut = rng.randrange(HEADER_BYTES, len(data))
        kept = (cut - HEADER_BYTES) // FRAME_BYTES
        return {"bytes": data[:cut], "exit": 0, "records": kept, "corrupted": 0,
                "truncated": (cut - HEADER_BYTES) % FRAME_BYTES, "kept": range(kept),
                "where": f"cut at byte {cut}"}
    if fault == "torn":
        kept = rng.randrange(0, count)
        tail = bytes(rng.randrange(256) for _ in range(rng.randrange(1, FRAME_BYTES)))
        return {"bytes": data[:frame(kept)] + tail, "exit": 0, "records": kept, "corrupted": 0,
                "truncated": len(tail), "kept": range(kept),
                "where": f"{len(tail)} random bytes after record {kept}"}
    if fault == "flip-header":
        offset = rng.randrange(HEADER_BYTES)
        damaged = bytearray(data)
        damaged[offset] ^= 1 << rng.randrange(8)
        return {"bytes": bytes(damaged), "exit": EXIT_CORRUPTED, "records": count, "corrupted": 1,
                "truncated": 0, "kept": range(count), "where": f"header byte {offset}"}
    spans = {"flip-size": (0, 4), "flip-crc": (4, 8), "flip-payload": (8, FRAME_BYTES)}
    if fault not in spans:
        raise ValueError(f"unknown fault {fault!r}")
    index = rng.randrange(count)
    low, high = spans[fault]
    offset = frame(index) + rng.randrange(low, high)
    damaged = bytearray(data)
    damaged[offset] ^= 1 << rng.randrange(8)
    return {"bytes": bytes(damaged), "exit": EXIT_CORRUPTED, "records": count - 1, "corrupted": 1,
            "truncated": 0, "kept": [i for i in range(count) if i != index],
            "where": f"record {index}, byte {offset}"}


def expect(condition: bool, message: str) -> None:
    if not condition:
        raise CheckFailed(message)


# --------------------------------------------------------------------------
# Scenarios: run after the build, against its executables


def _run(argv: list[str], log, env=None) -> subprocess.CompletedProcess:
    log.write(f"$ {' '.join(argv)}\n")
    proc = subprocess.run(argv, capture_output=True, text=True, env=env)
    log.write(proc.stdout + proc.stderr + f"(exit {proc.returncode})\n")
    log.flush()
    return proc


def _tool(build: Path, name: str) -> str:
    return str(build / f"setpulse-{name}{EXE}")


def scenario_replay_golden(build: Path, work: Path, log) -> str:
    journal = work / "golden.spl"
    ingest = _run([_tool(build, "ingest"), "--seed", str(GOLDEN_SEED),
                   "--count", str(GOLDEN_COUNT), "--output", str(journal)], log)
    expect(ingest.returncode == 0, f"ingest exited {ingest.returncode}")
    sha = hashlib.sha256(journal.read_bytes()).hexdigest()
    expect(sha == GOLDEN_JOURNAL_SHA256,
           f"Journal bytes changed: SHA-256 {sha}, expected {GOLDEN_JOURNAL_SHA256}. "
           "Either the encoding changed (update the golden values on purpose) "
           "or generation is no longer deterministic.")
    digests = []
    for attempt in (1, 2):
        replay = _run([_tool(build, "replay"), "--input", str(journal)], log)
        expect(replay.returncode == 0, f"replay {attempt} exited {replay.returncode}")
        summary = parse_summary(replay.stdout)
        expect(summary["records"] == GOLDEN_COUNT and summary["corrupted"] == 0
               and summary["truncated"] == 0, f"replay {attempt} summary {summary}")
        digests.append(summary["digest"])
    expect(digests[0] == digests[1], f"Two replays disagree: {digests}")
    expect(digests[0] == GOLDEN_DIGEST, f"Replay digest {digests[0]}, expected {GOLDEN_DIGEST}.")
    inspect = _run([_tool(build, "inspect"), "--input", str(journal)], log)
    expect(inspect.returncode == 0, f"inspect exited {inspect.returncode}")
    expect(parse_summary(inspect.stdout) ==
           {"records": GOLDEN_COUNT, "corrupted": 0, "truncated": 0},
           f"inspect summary {inspect.stdout.strip()!r}")
    return f"Journal SHA-256 and digest {GOLDEN_DIGEST} match the golden run, twice."


def scenario_corruption(build: Path, work: Path, log) -> str:
    count = 10_000
    clean = work / "clean.spl"
    ingest = _run([_tool(build, "ingest"), "--seed", "7", "--count", str(count),
                   "--output", str(clean)], log)
    expect(ingest.returncode == 0, f"ingest exited {ingest.returncode}")
    data = clean.read_bytes()

    flipped = work / "flipped.spl"
    flipped.write_bytes(flip_bit(data, len(data) // 2))
    for tool in ("replay", "inspect"):
        proc = _run([_tool(build, tool), "--input", str(flipped)], log)
        expect(proc.returncode == EXIT_CORRUPTED,
               f"{tool} on a flipped bit exited {proc.returncode}, expected {EXIT_CORRUPTED}. "
               "Corruption must be visible to scripts without parsing output.")
        summary = parse_summary(proc.stdout)
        expect(summary["corrupted"] == 1 and summary["records"] == count - 1,
               f"{tool} on a flipped bit reported {summary}")

    torn = work / "torn.spl"
    torn.write_bytes(data[: len(data) - 5])
    proc = _run([_tool(build, "replay"), "--input", str(torn)], log)
    expect(proc.returncode == 0, f"replay on a torn tail exited {proc.returncode}, expected 0")
    summary = parse_summary(proc.stdout)
    expect(summary["truncated"] > 0 and summary["corrupted"] == 0
           and summary["records"] == count - 1,
           f"replay on a torn tail reported {summary}")
    return "Flipped bit caught (exit 3, one record lost); torn tail reported and tolerated."


def scenario_chaos(build: Path, work: Path, log) -> str:
    replay = _tool(build, "replay")
    clean = work / "chaos-clean.spl"
    proc = _run([_tool(build, "ingest"), "--seed", "11", "--count", str(CHAOS_COUNT),
                 "--output", str(clean)], log)
    expect(proc.returncode == 0, f"ingest exited {proc.returncode}")
    data = clean.read_bytes()

    def replay_twice(path: Path) -> tuple[int, dict[str, int], str]:
        first = _run([replay, "--input", str(path)], log)
        second = _run([replay, "--input", str(path)], log)
        if (first.returncode, first.stdout) != (second.returncode, second.stdout):
            return -1, {}, "two replays of the same file disagree"
        return first.returncode, parse_summary(first.stdout), ""

    records = records_of(data)
    prefix_hash = [FNV_OFFSET]
    for record in records:
        prefix_hash.append(fnv_records([record], prefix_hash[-1]))
    code, summary, error = replay_twice(clean)
    expect(code == 0 and not error and summary["digest"] == finish_digest(prefix_hash[-1], 0, 0),
           f"the digest model does not match replay on a clean journal: {code} {summary} {error}")

    def expected_digest(kept, corrupted: int, truncated: int) -> int:
        kept = list(kept)
        # Kept records are a prefix with at most one record missing.
        gap = next((i for i, k in enumerate(kept) if k != i), len(kept))
        value = fnv_records((records[k] for k in kept[gap:]), prefix_hash[gap])
        return finish_digest(value, corrupted, truncated)

    failures: dict[str, list[str]] = {}
    cases = 0
    rng = random.Random(CHAOS_SEED)
    damaged_path = work / "chaos-damaged.spl"
    for run in range(CHAOS_RUNS):
        for fault in CHAOS_FAULTS:
            case = chaos_case(fault, data, CHAOS_COUNT, rng)
            damaged_path.write_bytes(case["bytes"])
            code, summary, error = replay_twice(damaged_path)
            cases += 1
            got = {k: summary.get(k) for k in ("records", "corrupted", "truncated")}
            want = {k: case[k] for k in ("records", "corrupted", "truncated")}
            if error:
                failures.setdefault(fault, []).append(f"run {run}, {case['where']}: {error}")
            elif code != case["exit"] or got != want:
                failures.setdefault(fault, []).append(
                    f"run {run}, {case['where']}: exit {code}, {got}; "
                    f"expected exit {case['exit']}, {want}")
            elif summary["digest"] != expected_digest(case["kept"], case["corrupted"],
                                                      case["truncated"]):
                failures.setdefault(fault, []).append(
                    f"run {run}, {case['where']}: digest is not that of the surviving records")
    kills = 0
    if hasattr(signal, "SIGKILL") and os.name == "posix":
        big = work / "chaos-kill-clean.spl"
        proc = _run([_tool(build, "ingest"), "--seed", "13", "--count", str(CHAOS_KILL_COUNT),
                     "--output", str(big)], log)
        expect(proc.returncode == 0, f"ingest exited {proc.returncode}")
        big_bytes = big.read_bytes()
        big_hash = [FNV_OFFSET]
        for record in records_of(big_bytes):
            big_hash.append(fnv_records([record], big_hash[-1]))
        killed = work / "chaos-killed.spl"
        for run in range(CHAOS_RUNS):
            killed.unlink(missing_ok=True)
            child = subprocess.Popen([_tool(build, "ingest"), "--seed", "13", "--count",
                                      str(CHAOS_KILL_COUNT), "--output", str(killed)],
                                     stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            time.sleep(rng.uniform(0.005, 0.15))
            child.send_signal(signal.SIGKILL)
            child.wait()
            if child.returncode != -signal.SIGKILL or not killed.exists():
                continue  # finished or never started: nothing was killed mid-batch
            kills += 1
            cases += 1
            size = killed.stat().st_size
            kept = max(0, (size - HEADER_BYTES) // FRAME_BYTES)
            prefix = HEADER_BYTES + FRAME_BYTES * kept
            body = killed.read_bytes()
            code, summary, error = replay_twice(killed)
            where = f"run {run}, killed at {size} bytes"
            if size < HEADER_BYTES:
                ok = code == 0 and summary.get("records") == 0
            else:
                ok = (not error and code == 0 and summary["records"] == kept
                      and summary["corrupted"] == 0
                      and summary["truncated"] == size - prefix
                      and body[:prefix] == big_bytes[:prefix]
                      and summary["digest"] == finish_digest(big_hash[kept], 0, size - prefix))
            if not ok:
                failures.setdefault("sigkill", []).append(
                    f"{where}: exit {code}, {summary or error}; expected exit 0 with "
                    f"{kept} records identical to a clean journal")
            killed.unlink(missing_ok=True)
        big.unlink(missing_ok=True)
    if failures:
        lines = [f"{fault}: {len(items)} of {CHAOS_RUNS} runs wrong; first: {items[0]}"
                 for fault, items in failures.items()]
        raise CheckFailed("Journal chaos found wrong results.\n  " + "\n  ".join(lines))
    kill_note = (f"{kills} SIGKILLs mid-ingest" if os.name == "posix"
                 else "SIGKILL skipped: not a POSIX system")
    return (f"{cases} damaged journals across {CHAOS_RUNS} runs, all as expected, "
            f"replayed twice each with identical output; {kill_note}.")


def scenario_fixtures(build: Path, work: Path, log) -> str:
    import journal_fixtures  # imported here: it imports this module's helpers

    results = journal_fixtures.check_cases(_tool(build, "replay"))
    failed = []
    for case, problems in results:
        log.write(f"{case['name']}: {'; '.join(problems) or 'ok'}\n")
        if problems:
            failed.append(f"{case['name']} ({'; '.join(problems)})")
    log.flush()
    expect(not failed, f"{len(failed)} of {len(results)} fixtures differ: " + ", ".join(failed))
    return f"All {len(results)} fixed journals give their pinned exit code, counts and digest."


def scenario_tsan_pipeline(build: Path, work: Path, log) -> str:
    env = {**os.environ, **SANITIZER_ENV}
    proc = _run([_tool(build, "pipeline-benchmark"), "1"], log, env=env)
    expect(proc.returncode == 0, f"pipeline benchmark under TSan exited {proc.returncode}")
    expect("ThreadSanitizer" not in proc.stdout + proc.stderr, "ThreadSanitizer reported")
    return "Unit tests and the pipeline benchmark ran clean under TSan."


def scenario_lint(build: Path, work: Path, log) -> str:
    for tool in ("clang-format", "clang-tidy"):
        expect(shutil.which(tool) is not None,
               f"{tool} not found. Install LLVM's tools (Ubuntu: `sudo apt-get install "
               "clang-format clang-tidy`) or skip this check.")
    files = subprocess.run(["git", "ls-files", "*.cpp", "*.hpp"], cwd=ROOT,
                           capture_output=True, text=True, check=True).stdout.split()
    expect(bool(files), "git ls-files found no C++ sources; run from a git checkout.")
    paths = [str(ROOT / f) for f in files]
    fmt = _run(["clang-format", "--dry-run", "-Werror", *paths], log)
    expect(fmt.returncode == 0, "clang-format would change files. Run "
           "`clang-format -i $(git ls-files '*.cpp' '*.hpp')` and commit the result.")
    sources = [p for p in paths if p.endswith(".cpp")]
    tidy = _run(["clang-tidy", "--quiet", *sources, "--", "-std=c++20",
                 f"-I{ROOT / 'include'}", "-Wall", "-Wextra", "-Wpedantic",
                 "-Wconversion", "-Wshadow"], log)
    expect(tidy.returncode == 0, "clang-tidy reported issues; see the log.")
    return f"clang-format and clang-tidy clean on {len(files)} files."


SCENARIOS: dict[str, Callable[[Path, Path, object], str]] = {
    "replay_golden": scenario_replay_golden,
    "corruption": scenario_corruption,
    "chaos": scenario_chaos,
    "fixtures": scenario_fixtures,
    "tsan_pipeline": scenario_tsan_pipeline,
    "lint": scenario_lint,
}


# --------------------------------------------------------------------------
# Toolchain


def _version(cmd: list[str]) -> str | None:
    if not shutil.which(cmd[0]):
        return None
    try:
        out = subprocess.run(cmd, capture_output=True, text=True, timeout=20)
    except (OSError, subprocess.TimeoutExpired):
        return None
    lines = (out.stdout or out.stderr).strip().splitlines()
    return lines[0] if lines else cmd[0]


def _git(*args: str) -> str | None:
    try:
        out = subprocess.run(["git", *args], cwd=ROOT, capture_output=True, text=True, timeout=20)
    except (OSError, subprocess.TimeoutExpired):
        return None
    return out.stdout.strip() if out.returncode == 0 else None


def probe_sanitizer(compiler: str, flag: str) -> bool:
    with tempfile.TemporaryDirectory() as tmp:
        src = Path(tmp) / "probe.cpp"
        src.write_text("int main() { return 0; }\n", encoding="utf-8")
        try:
            out = subprocess.run([compiler, flag, str(src), "-o", str(Path(tmp) / "probe")],
                                 capture_output=True, timeout=60)
        except (OSError, subprocess.TimeoutExpired):
            return False
        return out.returncode == 0


def doctor(cxx: str | None) -> dict:
    compiler = cxx or os.environ.get("CXX") or "c++"
    tools = {
        "cmake": _version(["cmake", "--version"]),
        "ninja": _version(["ninja", "--version"]),
        "ctest": _version(["ctest", "--version"]),
        "cxx": _version([compiler, "--version"]),
        "git": _version(["git", "--version"]),
    }
    problems: list[str] = []
    if not tools["cmake"]:
        problems.append("cmake not found. Install CMake 3.28 or newer and put it on PATH.")
    if not tools["ctest"]:
        problems.append("ctest not found. It ships with CMake; check your PATH.")
    if not tools["cxx"]:
        problems.append(f"C++ compiler {compiler!r} not found. Pass --cxx g++ or --cxx clang++.")
    sanitizers: dict[str, bool] = {}
    if tools["cxx"] and platform.system() != "Windows":
        for name, flag in (("thread", "-fsanitize=thread"),
                           ("address,undefined", "-fsanitize=address,undefined")):
            sanitizers[name] = probe_sanitizer(compiler, flag)
            if not sanitizers[name]:
                problems.append(
                    f"{compiler} cannot link {flag}. Install the sanitizer runtime "
                    "(Ubuntu clang: `sudo apt-get install libclang-rt-18-dev`, matching your "
                    "clang version), or use --cxx g++. The asan-ubsan and tsan checks need it.")
    rnd = Path("/proc/sys/vm/mmap_rnd_bits")
    if rnd.exists():
        try:
            bits = int(rnd.read_text().strip())
        except (OSError, ValueError):
            # Root-only on some kernels (GitHub's runners among them).
            bits = None
        if bits is not None and bits > 28:
            problems.append(
                f"vm.mmap_rnd_bits is {bits}; older ThreadSanitizer runtimes crash above 28. "
                "Run `sudo sysctl vm.mmap_rnd_bits=28` before the tsan check.")
    return {"ok": not problems, "tools": tools, "sanitizers": sanitizers,
            "problems": problems, "platform": platform.platform(),
            "python": platform.python_version()}


# --------------------------------------------------------------------------
# Running


def build_dir_for(check: Check, out: Path) -> Path:
    # release, replay and corruption share one Release build.
    return out / ("release" if check.configure == RELEASE else check.name)


def plan(check: Check, out: Path, cxx: str | None, jobs: int) -> list[list[str]]:
    build = build_dir_for(check, out)
    configure = ["cmake", "-S", str(ROOT), "-B", str(build), *check.configure]
    if shutil.which("ninja"):
        configure += ["-G", "Ninja"]
    if cxx:
        configure.append(f"-DCMAKE_CXX_COMPILER={cxx}")
    steps = [configure, ["cmake", "--build", str(build), "--parallel", str(jobs)]]
    if check.ctest:
        steps.append(["ctest", "--test-dir", str(build), "--output-on-failure",
                      "--no-tests=error"])
    if check.scenario:
        steps.append([f"<scenario {check.scenario}>"])
    return steps


def run_check(check: Check, out: Path, cxx: str | None, jobs: int) -> dict:
    out.mkdir(parents=True, exist_ok=True)
    log_path = out / f"{check.name}.log"
    env = {**os.environ, **SANITIZER_ENV}
    started = time.monotonic()
    status, reason, codes = "passed", "All tests passed.", []
    with log_path.open("w", encoding="utf-8") as log:
        for argv in plan(check, out, cxx, jobs):
            if argv[0].startswith("<scenario"):
                work = out / f"{check.name}-work"
                shutil.rmtree(work, ignore_errors=True)
                work.mkdir(parents=True)
                try:
                    reason = SCENARIOS[check.scenario](build_dir_for(check, out), work, log)
                except CheckFailed as failure:
                    status, reason = "failed", str(failure)
                break
            log.write(f"$ {' '.join(argv)}\n")
            log.flush()
            proc = subprocess.run(argv, cwd=ROOT, env=env, stdout=log, stderr=subprocess.STDOUT)
            codes.append(proc.returncode)
            if proc.returncode != 0:
                step = ("CMake configure", "Build", "ctest")[len(codes) - 1]
                status, reason = "failed", f"{step} exited {proc.returncode}; see the log."
                break
        if status == "failed":
            log.write(f"FAILED: {reason}\n")
    return {
        "name": check.name,
        "status": status,
        "reason": reason,
        "exit_codes": codes,
        "seconds": round(time.monotonic() - started, 2),
        "log": os.path.relpath(log_path, ROOT),
        "log_sha256": hashlib.sha256(log_path.read_bytes()).hexdigest(),
    }


def select(names: list[str], everything: bool) -> list[Check]:
    if everything:
        return list(CHECKS)
    if not names:
        raise SystemExit("Name at least one check, or pass --all. See `verify.py list`.")
    unknown = [n for n in names if n not in CHECK_NAMES]
    if unknown:
        raise SystemExit(f"Unknown check(s): {', '.join(unknown)}. "
                         f"Choose from: {', '.join(CHECK_NAMES)}.")
    by_name = {c.name: c for c in CHECKS}
    return [by_name[n] for n in dict.fromkeys(names)]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="verify.py", description=__doc__.split("\n\n")[0])
    sub = parser.add_subparsers(dest="command", required=True)
    p_doc = sub.add_parser("doctor", help="check the toolchain this machine has")
    p_doc.add_argument("--cxx")
    p_doc.add_argument("--json", action="store_true")
    p_list = sub.add_parser("list", help="show every check and what it proves")
    p_list.add_argument("--json", action="store_true")
    p_run = sub.add_parser("run", help="run checks and write build/verify/report.json")
    p_run.add_argument("checks", nargs="*", metavar="CHECK", help=", ".join(CHECK_NAMES))
    p_run.add_argument("--all", action="store_true", help="run every check")
    p_run.add_argument("--cxx", help="C++ compiler, e.g. g++ or clang++")
    p_run.add_argument("--jobs", type=int, default=os.cpu_count() or 2)
    p_run.add_argument("--out", type=Path, default=DEFAULT_OUT)
    p_run.add_argument("--dry-run", action="store_true", help="print the steps, run nothing")
    p_run.add_argument("--keep-going", action="store_true")
    p_run.add_argument("--json", action="store_true")
    args = parser.parse_args(argv)

    if args.command == "doctor":
        result = doctor(args.cxx)
        if args.json:
            print(json.dumps(result, indent=2))
        else:
            for tool, version in result["tools"].items():
                print(f"{tool:6} {version or 'MISSING'}")
            for problem in result["problems"]:
                print(f"problem: {problem}")
            print("ready" if result["ok"] else "not ready")
        return 0 if result["ok"] else 1

    if args.command == "list":
        rows = [{"name": c.name, "proves": c.proves, "does_not_prove": c.does_not_prove}
                for c in CHECKS]
        if args.json:
            print(json.dumps(rows, indent=2))
        else:
            for r in rows:
                print(f"{r['name']}\n  proves:         {r['proves']}\n"
                      f"  does not prove: {r['does_not_prove']}")
        return 0

    checks = select(args.checks, args.all)
    out = args.out.resolve()
    if args.dry_run:
        dry = {c.name: [" ".join(s) for s in plan(c, out, args.cxx, args.jobs)] for c in checks}
        print(json.dumps(dry, indent=2) if args.json else
              "\n".join(f"[{n}]\n  " + "\n  ".join(s) for n, s in dry.items()))
        return 0

    report = {
        "schema_version": SCHEMA_VERSION,
        "tool": "tools/verify.py",
        "commit": _git("rev-parse", "HEAD"),
        "dirty": bool(_git("status", "--porcelain")),
        "started_at": _dt.datetime.now(_dt.timezone.utc).isoformat(timespec="seconds"),
        "doctor": doctor(args.cxx),
        "checks": [],
    }
    for check in checks:
        if not args.json:
            print(f"[{check.name}] running...", flush=True)
        result = run_check(check, out, args.cxx, args.jobs)
        report["checks"].append(result)
        if not args.json:
            print(f"[{check.name}] {result['status']} in {result['seconds']}s: {result['reason']}")
        if result["status"] != "passed" and not args.keep_going:
            break
    ran = {r["name"] for r in report["checks"]}
    report["skipped"] = [c.name for c in checks if c.name not in ran]
    report["ok"] = not report["skipped"] and all(r["status"] == "passed" for r in report["checks"])
    out.mkdir(parents=True, exist_ok=True)
    (out / "report.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    if args.json:
        print(json.dumps(report, indent=2))
    else:
        print(f"report: {out / 'report.json'}")
        print("VERIFIED" if report["ok"] else "NOT VERIFIED")
    return 0 if report["ok"] else 1


if __name__ == "__main__":
    sys.exit(main())
