"""Tests for tools/tape/tape.py's checker: what is a finding, and what is a mixture of two looks.

  python3 -I -m unittest discover -s tools/tape

The tapes here are made by hand from the format's description, with invented values.
"""
import pathlib
import struct
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import tape  # noqa: E402

EAST = 0x30A130A0  # two units of the far-eastern ranges at even bytes, and nothing the rule knows at odd ones


def head(span=64):
    roots = struct.pack("<8I", 0, 1010, 0, 0, 0, span, 0, 64)
    return tape.MAGIC + struct.pack("<IIQQI", tape.SCHEMA, 36 + len(roots), 0x140000000, 0x1000, 1) + roots


def look(ms):
    return struct.pack("<BIB", tape.LOOK, ms, 0)


def at(k=0, address=0x7FF000001000, got=64):
    return struct.pack("<BHQIH", tape.AT, k, address, got, tape.NONE)


def changes(fields, k=0):
    return struct.pack("<BHH", tape.CHANGES, k, len(fields)) + b"".join(struct.pack("<HI", f, v) for f, v in fields)


def noisy(field, k=0):
    return struct.pack("<BHH", tape.NOISY, k, field)


def end(ms):
    return struct.pack("<BIB", tape.END, ms, 0)


class Checker(unittest.TestCase):
    def test_a_run_written_in_one_look_is_a_finding(self):
        data = head() + look(0) + at() + changes([(2, EAST), (3, EAST)]) + end(100)
        findings, counts = tape.check(data)
        self.assertEqual(counts["found"], 1)
        self.assertEqual(counts["mixed"], 0)
        self.assertEqual(findings, [(1, 0, 8, 4, 2)])

    def test_a_run_over_two_looks_of_fields_that_are_no_noise_is_a_finding(self):
        # A field that was not written again is unchanged: the rebuilt bytes are the game's at that look.
        data = head() + look(0) + at() + changes([(2, EAST)]) + look(100) + at() + changes([(3, EAST)]) + end(200)
        _, counts = tape.check(data)
        self.assertEqual((counts["found"], counts["mixed"]), (1, 0))

    def test_a_run_over_a_field_given_up_as_noise_is_a_mixture(self):
        # Field 2 turned to noise holding two such units (no finding alone); its value on the tape is that look's
        # for good. A look later the field beside it holds two more: a run in the rebuilt bytes that no copy held.
        data = (head() + look(0) + at() + changes([(2, EAST)]) + noisy(2) + look(100) + at() + changes([(3, EAST)]) +
                look(200) + at() + changes([(4, EAST)]) + end(300))
        findings, counts = tape.check(data)
        self.assertEqual(findings, [])
        self.assertNotIn("found", counts)
        self.assertEqual(counts["mixed"], 2)

    def test_the_look_a_field_turns_to_noise_is_still_tested_whole(self):
        # The value written in the look a field turns to noise is that look's: a run over it then is a finding.
        data = head() + look(0) + at() + changes([(2, EAST), (3, EAST)]) + noisy(2) + end(100)
        _, counts = tape.check(data)
        self.assertEqual((counts["found"], counts["mixed"]), (1, 0))

    def test_a_run_beside_a_field_of_noise_is_a_finding(self):
        data = (head() + look(0) + at() + changes([(1, 7)]) + noisy(1) + look(100) + at() +
                changes([(2, EAST), (3, EAST)]) + end(200))
        _, counts = tape.check(data)
        self.assertEqual((counts["found"], counts["mixed"]), (1, 0))

    def test_an_account_prefix_in_a_field_of_its_own_is_a_finding(self):
        prefix, = struct.unpack("<I", tape.ACCOUNT_PREFIX)
        data = head() + look(0) + at() + changes([(5, prefix)]) + end(100)
        findings, counts = tape.check(data)
        self.assertEqual(counts["found"], 1)
        self.assertEqual(findings[0][4], 3)


if __name__ == "__main__":
    unittest.main()
