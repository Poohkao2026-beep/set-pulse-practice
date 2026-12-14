"""Tests for tools/verify.py. Run: python3 -m unittest discover -s tools -p 'test_*.py'"""

import contextlib
import io
import json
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


if __name__ == "__main__":
    unittest.main()
