"""Tests for tools/verify.py. Run: python3 -m unittest discover -s tools -p 'test_*.py'"""

import contextlib
import io
import json
import random
import unittest
from unittest import mock

import verify


class SummaryTests(unittest.TestCase):
    def test_parses_replay_line(self):
        line = ("SYNTHETIC setpulse-replay: records=10 corrupted=1 "
                "truncated_bytes=17 digest=123\n")
        self.assertEqual(verify.parse_summary(line),
                         {"records": 10, "corrupted": 1, "truncated": 17, "digest": 123})

    def test_parses_inspect_line_without_digest(self):
        line = "SYNTHETIC setpulse-inspect: records=5 corrupted=0 truncated_bytes=0\n"
        self.assertEqual(verify.parse_summary(line),
                         {"records": 5, "corrupted": 0, "truncated": 0})

    def test_missing_line_fails_the_check(self):
        with self.assertRaises(verify.CheckFailed):
            verify.parse_summary("setpulse-replay: cannot open journal\n")


class FlipBitTests(unittest.TestCase):
    def test_changes_exactly_one_bit(self):
        data = bytes(range(16))
        flipped = verify.flip_bit(data, 8)
        diff = [i for i, (a, b) in enumerate(zip(data, flipped)) if a != b]
        self.assertEqual(diff, [8])
        self.assertEqual(bin(data[8] ^ flipped[8]).count("1"), 1)

    def test_rejects_out_of_range(self):
        with self.assertRaises(ValueError):
            verify.flip_bit(b"ab", 2)


def fake_journal(count):
    header = bytes(verify.HEADER_BYTES)
    frames = b"".join(bytes(8) + bytes([i % 251]) * 44 for i in range(count))
    return header + frames


class ChaosCaseTests(unittest.TestCase):
    COUNT = 20

    def cases(self, fault, runs=200):
        data = fake_journal(self.COUNT)
        rng = random.Random(1)
        return data, [verify.chaos_case(fault, data, self.COUNT, rng) for _ in range(runs)]

    def test_truncation_counts_every_dropped_byte(self):
        data, cases = self.cases("truncate")
        for case in cases:
            kept = verify.HEADER_BYTES + verify.FRAME_BYTES * case["records"]
            self.assertEqual(len(case["bytes"]), kept + case["truncated"])
            self.assertLess(case["truncated"], verify.FRAME_BYTES)
            self.assertEqual(case["bytes"], data[:len(case["bytes"])])
            self.assertEqual(case["exit"], 0)

    def test_torn_write_keeps_whole_frames_and_adds_a_partial_one(self):
        data, cases = self.cases("torn")
        for case in cases:
            kept = verify.HEADER_BYTES + verify.FRAME_BYTES * case["records"]
            self.assertEqual(case["bytes"][:kept], data[:kept])
            self.assertTrue(0 < case["truncated"] < verify.FRAME_BYTES)

    def test_each_flip_changes_one_bit_in_its_own_field(self):
        spans = {"flip-size": (0, 4), "flip-crc": (4, 8), "flip-payload": (8, 52)}
        for fault, (low, high) in spans.items():
            data, cases = self.cases(fault)
            for case in cases:
                diff = [i for i, (a, b) in enumerate(zip(data, case["bytes"])) if a != b]
                self.assertEqual(len(diff), 1)
                self.assertEqual(bin(data[diff[0]] ^ case["bytes"][diff[0]]).count("1"), 1)
                within = (diff[0] - verify.HEADER_BYTES) % verify.FRAME_BYTES
                self.assertTrue(low <= within < high, (fault, within))
                lost = (diff[0] - verify.HEADER_BYTES) // verify.FRAME_BYTES
                self.assertEqual(list(case["kept"]),
                                 [i for i in range(self.COUNT) if i != lost])
                self.assertEqual((case["exit"], case["corrupted"]), (verify.EXIT_CORRUPTED, 1))

    def test_header_flip_stays_in_the_header(self):
        data, cases = self.cases("flip-header")
        for case in cases:
            diff = [i for i, (a, b) in enumerate(zip(data, case["bytes"])) if a != b]
            self.assertEqual(len(diff), 1)
            self.assertLess(diff[0], verify.HEADER_BYTES)

    def test_unknown_fault_and_wrong_length_are_refused(self):
        with self.assertRaises(ValueError):
            verify.chaos_case("melt", fake_journal(2), 2, random.Random(0))
        with self.assertRaises(ValueError):
            verify.chaos_case("truncate", fake_journal(2) + b"x", 2, random.Random(0))


class DigestModelTests(unittest.TestCase):
    def test_empty_journal_digest(self):
        value = verify.finish_digest(verify.FNV_OFFSET, 0, 0)
        expected = verify.FNV_OFFSET
        for _ in range(2):
            expected = (expected * verify.FNV_PRIME) & verify.MASK64
        self.assertEqual(value, expected)

    def test_records_of_reads_payloads_in_order(self):
        records = verify.records_of(fake_journal(3))
        self.assertEqual(records, [bytes([0]) * 44, bytes([1]) * 44, bytes([2]) * 44])

    def test_hash_can_resume_from_a_prefix(self):
        records = verify.records_of(fake_journal(5))
        whole = verify.fnv_records(records)
        resumed = verify.fnv_records(records[2:], verify.fnv_records(records[:2]))
        self.assertEqual(whole, resumed)


class DoctorTests(unittest.TestCase):
    def test_unreadable_proc_file_is_not_a_crash(self):
        with mock.patch.object(verify.Path, "read_text", side_effect=PermissionError("root only")):
            result = verify.doctor(None)
        self.assertIn("tools", result)


class CliTests(unittest.TestCase):
    def run_cli(self, *argv):
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf):
            code = verify.main(list(argv))
        return code, buf.getvalue()

    def test_list_states_claim_and_limit_for_every_check(self):
        code, out = self.run_cli("list", "--json")
        self.assertEqual(code, 0)
        rows = json.loads(out)
        self.assertEqual([r["name"] for r in rows], list(verify.CHECK_NAMES))
        self.assertTrue(all(r["proves"] and r["does_not_prove"] for r in rows))

    def test_replay_and_corruption_reuse_the_release_build(self):
        code, out = self.run_cli("run", "release", "replay", "corruption",
                                 "--dry-run", "--json", "--out", "/nonexistent/v")
        self.assertEqual(code, 0)
        plan = json.loads(out)
        dirs = {name: steps[0].split(" -B ")[1].split()[0] for name, steps in plan.items()}
        self.assertEqual(len(set(dirs.values())), 1)
        self.assertFalse(any(s.startswith("ctest") for s in plan["replay"]))

    def test_unknown_check_lists_the_choices(self):
        with self.assertRaises(SystemExit) as caught:
            self.run_cli("run", "replya")
        for name in verify.CHECK_NAMES:
            self.assertIn(name, str(caught.exception))


class JournalFixtureTests(unittest.TestCase):
    """The answer key agrees with the files and with the Python model, without replay."""

    def setUp(self):
        import journal_fixtures
        self.fx = journal_fixtures
        self.expected = json.loads(journal_fixtures.EXPECTED.read_text())
        self.cases = {c["name"]: c for c in self.expected["cases"]}
        self.clean = (journal_fixtures.FIXTURES / "clean.spl").read_bytes()

    def data(self, name):
        return (self.fx.FIXTURES / self.cases[name]["file"]).read_bytes()

    def test_every_file_matches_its_recorded_hash(self):
        import hashlib
        for case in self.expected["cases"]:
            path = self.fx.FIXTURES / case["file"]
            if "sha256" in case:
                self.assertEqual(hashlib.sha256(path.read_bytes()).hexdigest(), case["sha256"], case["name"])
            else:
                self.assertFalse(path.exists(), case["name"])

    def test_clean_digest_is_the_models(self):
        records = verify.records_of(self.clean)
        self.assertEqual(len(records), self.expected["count"])
        self.assertEqual(self.cases["clean"]["digest"],
                         verify.finish_digest(verify.fnv_records(records), 0, 0))

    def test_each_bit_flip_changes_exactly_one_bit(self):
        for name in ("bitflip_payload", "bitflip_crc", "bitflip_size", "bitflip_header_version"):
            damaged = self.data(name)
            self.assertEqual(len(damaged), len(self.clean), name)
            diff = sum(bin(a ^ b).count("1") for a, b in zip(damaged, self.clean))
            self.assertEqual(diff, 1, name)

    def test_cut_files_are_prefixes(self):
        self.assertEqual(self.data("truncated_header"), self.clean[:10])
        torn = self.data("torn_tail_frame")
        self.assertEqual(torn[:len(self.clean)], self.clean)
        self.assertEqual(len(torn) - len(self.clean), self.cases["torn_tail_frame"]["truncated_bytes"])

    def test_missing_file_must_fail(self):
        self.assertEqual(self.cases["missing_file"]["exit"], self.fx.EXIT_ERROR)


if __name__ == "__main__":
    unittest.main()
