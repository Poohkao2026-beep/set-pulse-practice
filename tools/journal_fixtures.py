#!/usr/bin/env python3
"""Golden damaged journals: fixed files with fixed, independently computed answers.

    python3 tools/journal_fixtures.py check build/release/setpulse-replay
    python3 tools/journal_fixtures.py make  build/release/setpulse-ingest   # rebuild the files

`make` writes a small clean journal with setpulse-ingest, damages copies of it
at fixed byte offsets, and records what replay must report for each one. The
expected counts and digests come from the Python model in tools/verify.py
(FNV-1a over the surviving records), not from running replay, so a reader bug
cannot write its own answer key.

`check` runs replay on every file and compares exit status, record count,
corrupted count, truncated bytes and digest. It also checks each file's
SHA-256, so a file changed without regenerating the answers fails loudly.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from verify import (  # noqa: E402
    EXIT_CORRUPTED, FRAME_BYTES, HEADER_BYTES, finish_digest, fnv_records, records_of,
)

FIXTURES = ROOT / "tests" / "fixtures" / "journal"
EXPECTED = FIXTURES / "expected.json"
SEED, COUNT = 42, 8
EXIT_ERROR = 2
LINE = re.compile(r"records=(\d+) corrupted=(\d+) truncated_bytes=(\d+) digest=(\d+)")


def frame(index: int) -> int:
    return HEADER_BYTES + FRAME_BYTES * index


def flip(data: bytes, offset: int, bit: int = 0) -> bytes:
    damaged = bytearray(data)
    damaged[offset] ^= 1 << bit
    return bytes(damaged)


def cases(clean: bytes, longer: bytes) -> list[dict]:
    """Each case: name, why, bytes (None for no file), and what replay must say."""
    all_records = list(range(COUNT))
    but = lambda i: [r for r in all_records if r != i]  # noqa: E731
    return [
        {"name": "clean", "why": "an undamaged journal of 8 trades",
         "bytes": clean, "exit": 0, "kept": all_records, "corrupted": 0, "truncated": 0},
        {"name": "torn_tail_frame",
         "why": "a crash part-way through appending a 9th trade: 30 of its 52 bytes reached the file",
         "bytes": longer[:frame(COUNT) + 30], "exit": 0, "kept": all_records, "corrupted": 0, "truncated": 30},
        {"name": "bitflip_payload", "why": "one bit flipped inside trade 3's payload; its CRC32C no longer matches",
         "bytes": flip(clean, frame(3) + 8 + 10), "exit": EXIT_CORRUPTED, "kept": but(3), "corrupted": 1,
         "truncated": 0},
        {"name": "bitflip_crc", "why": "one bit flipped in trade 5's stored checksum",
         "bytes": flip(clean, frame(5) + 4, 3), "exit": EXIT_CORRUPTED, "kept": but(5), "corrupted": 1,
         "truncated": 0},
        {"name": "bitflip_size", "why": "one bit flipped in trade 2's length field; the reader must step over "
         "that frame and keep the rest, not stop or misread what follows",
         "bytes": flip(clean, frame(2) + 1, 0), "exit": EXIT_CORRUPTED, "kept": but(2), "corrupted": 1,
         "truncated": 0},
        {"name": "bitflip_header_version", "why": "one bit flipped in the header's version field: counted as one "
         "corrupted record, and every trade still read",
         "bytes": flip(clean, 4, 1), "exit": EXIT_CORRUPTED, "kept": all_records, "corrupted": 1, "truncated": 0},
        {"name": "truncated_header", "why": "a crash while the file was being created: only 10 of the 16 header "
         "bytes were written, so there are no trades and nothing is lost",
         "bytes": clean[:10], "exit": 0, "kept": [], "corrupted": 0, "truncated": 10},
        {"name": "missing_file", "why": "the path does not exist; replay must fail, not report an empty journal",
         "bytes": None, "exit": EXIT_ERROR},
    ]


def make(ingest: str) -> int:
    with tempfile.TemporaryDirectory() as tmp:
        def journal(count: int) -> bytes:
            path = Path(tmp) / f"j{count}.spl"
            subprocess.run([ingest, "--seed", str(SEED), "--count", str(count), "--output", str(path)],
                           check=True, capture_output=True)
            return path.read_bytes()
        clean, longer = journal(COUNT), journal(COUNT + 1)
    if longer[:len(clean)][HEADER_BYTES:] != clean[HEADER_BYTES:]:
        raise SystemExit("ingest is not deterministic for a prefix; cannot build the torn case")
    records = records_of(clean)
    FIXTURES.mkdir(parents=True, exist_ok=True)
    expected = {"seed": SEED, "count": COUNT,
                "how": "written by tools/journal_fixtures.py make; answers come from the Python model",
                "cases": []}
    for case in cases(clean, longer):
        entry = {"name": case["name"], "why": case["why"], "exit": case["exit"]}
        if case["bytes"] is not None:
            path = FIXTURES / f"{case['name']}.spl"
            path.write_bytes(case["bytes"])
            kept = [records[i] for i in case["kept"]]
            entry.update({
                "file": path.name, "sha256": hashlib.sha256(case["bytes"]).hexdigest(),
                "records": len(kept), "corrupted": case["corrupted"], "truncated_bytes": case["truncated"],
                "digest": finish_digest(fnv_records(kept), case["corrupted"], case["truncated"]),
            })
        else:
            entry["file"] = f"{case['name']}.spl"
        expected["cases"].append(entry)
    EXPECTED.write_text(json.dumps(expected, indent=2) + "\n")
    print(f"wrote {len(expected['cases'])} cases to {FIXTURES.relative_to(ROOT)}")
    return 0


def check_cases(replay: str) -> list[tuple[dict, list[str]]]:
    """Run replay on every fixture; return each case with its list of problems."""
    expected = json.loads(EXPECTED.read_text())
    results = []
    for case in expected["cases"]:
        path = FIXTURES / case["file"]
        problems: list[str] = []
        if "sha256" in case:
            if not path.exists():
                problems.append("fixture file is missing")
            elif hashlib.sha256(path.read_bytes()).hexdigest() != case["sha256"]:
                problems.append("fixture bytes changed; rerun `make` and review the new answers")
        elif path.exists():
            problems.append("this case needs the file to be absent")
        if not problems:
            proc = subprocess.run([replay, "--input", str(path)], capture_output=True, text=True)
            if proc.returncode != case["exit"]:
                problems.append(f"exit {proc.returncode}, expected {case['exit']}")
            if "records" in case:
                match = LINE.search(proc.stdout)
                if not match:
                    problems.append(f"no result line in output: {proc.stdout.strip() or proc.stderr.strip()}")
                else:
                    got = dict(zip(("records", "corrupted", "truncated_bytes", "digest"), map(int, match.groups())))
                    for key, value in got.items():
                        if value != case[key]:
                            problems.append(f"{key} {value}, expected {case[key]}")
        results.append((case, problems))
    return results


def check(replay: str) -> int:
    results = check_cases(replay)
    failures = 0
    for case, problems in results:
        failures += bool(problems)
        status = "ok  " if not problems else "FAIL"
        print(f"{status} {case['name']:24} {'; '.join(problems) or case['why']}")
    print("ALL FIXTURES MATCH" if not failures else f"{failures} of {len(results)} fixtures differ")
    return 1 if failures else 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("action", choices=("make", "check"))
    parser.add_argument("executable", help="setpulse-ingest for make, setpulse-replay for check")
    args = parser.parse_args(argv)
    return make(args.executable) if args.action == "make" else check(args.executable)


if __name__ == "__main__":
    sys.exit(main())
