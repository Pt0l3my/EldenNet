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


def head(span=64, schema=2):
    roots = struct.pack("<8I", 0, 1010, 0, 0, 0, span, 0, 64) + (struct.pack("<I", 0xFFFF) if schema >= 2 else b"")
    return tape.MAGIC + struct.pack("<IIQQI", schema, 36 + len(roots), 0x140000000, 0x1000, 1) + roots


def arena(region):
    return struct.pack("<BH", tape.ARENA, region)


def keep(offset, size, root=0):
    return struct.pack("<BHHH", tape.KEEP, root, offset, size)


def spared(words, k=0):
    return struct.pack("<BHH", tape.SPARED, k, len(words)) + b"".join(struct.pack("<H", w) for w in words)


def near(ones):
    return struct.pack("<BB", tape.NEAR, len(ones)) + b"".join(struct.pack("<QQIIfB", *one) for one in ones)


def look(ms):
    return struct.pack("<BIB", tape.LOOK, ms, 0)


def at(k=0, address=0x7FF000001000, got=64):
    return struct.pack("<BHQIH", tape.AT, k, address, got, tape.NONE)


def changes(fields, k=0):
    return struct.pack("<BHH", tape.CHANGES, k, len(fields)) + b"".join(struct.pack("<HI", f, v) for f, v in fields)


def runs(found, k=0):
    return struct.pack("<BHH", tape.RUNS, k, len(found)) + b"".join(struct.pack("<HHB", *one) for one in found)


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


class Spared(unittest.TestCase):
    """The thirtieth round's rule (schema 2): named fields and spared pointers are no text and no part of a run."""

    POINTER = 0x000000104E2A30C0  # its two low units read as far-eastern; region 0x10, no text unit

    def pointer_fields(self, value=None):
        value = self.POINTER if value is None else value
        return [(4, value & 0xFFFFFFFF), (5, value >> 32)]

    def test_a_tape_of_the_first_schema_still_reads(self):
        data = head(schema=1) + look(0) + at() + changes([(2, EAST), (3, EAST)]) + end(100)
        _, counts = tape.check(data)
        self.assertEqual(counts["found"], 1)

    def test_a_spared_pointer_after_far_eastern_units_is_no_finding(self):
        # Two units before the word and the word's own two: a run of four without the sparing.
        fields = [(3, EAST)] + self.pointer_fields()
        bare = head() + look(0) + at() + changes(fields) + end(100)
        self.assertEqual(tape.check(bare)[1]["found"], 1)
        data = head() + arena(0x10) + look(0) + at() + changes(fields) + spared([2]) + end(100)
        table = {}
        findings, counts = tape.check(data, spared=table)
        self.assertEqual(findings, [])
        self.assertEqual((counts["spared_words"], counts["spared_targets"], counts["arenas"]), (1, 1, 1))
        self.assertEqual(table, {0: (1, 0, 0)})

    def test_a_spared_word_in_no_known_region_is_a_finding(self):
        fields = [(3, EAST)] + self.pointer_fields()
        data = head() + look(0) + at() + changes(fields) + spared([2]) + end(100)
        findings, _ = tape.check(data)
        self.assertEqual(findings, [(1, 0, 16, 8, 4)])

    def test_a_spared_word_that_is_no_multiple_of_eight_or_too_high_is_a_finding(self):
        for value in (self.POINTER + 4, self.POINTER | (1 << 48)):
            data = head() + arena(0x10) + look(0) + at() + changes(self.pointer_fields(value)) + spared([2]) + end(100)
            findings, _ = tape.check(data)
            self.assertEqual([f[4] for f in findings], [4])

    def test_a_spared_word_in_the_image_needs_no_region(self):
        value = 0x140000000 + 0xF08  # in the head's image
        fields = [(3, EAST), (4, value & 0xFFFFFFFF), (5, value >> 32)]
        data = head() + look(0) + at() + changes(fields) + spared([2]) + end(100)
        self.assertEqual(tape.check(data)[0], [])

    def test_text_beside_a_spared_word_is_still_a_finding(self):
        fields = [(2, EAST), (3, EAST)] + self.pointer_fields()
        data = head() + arena(0x10) + look(0) + at() + changes(fields) + spared([2]) + end(100)
        findings, _ = tape.check(data)
        self.assertEqual(findings, [(1, 0, 8, 4, 2)])

    def test_a_named_field_is_no_part_of_a_run(self):
        ascii4 = int.from_bytes(b"Erty", "little")
        fields = [(2, ascii4), (3, ascii4)]
        # Eight letters: a finding as ASCII (and as far-eastern units, which two letters often read as).
        self.assertGreaterEqual(tape.check(head() + look(0) + at() + changes(fields) + end(100))[1]["found"], 1)
        table = {}
        data = head() + keep(8, 4) + look(0) + at() + changes(fields) + end(100)
        findings, counts = tape.check(data, spared=table)
        self.assertEqual(findings, [])  # four letters alone are no run
        self.assertEqual(counts["kept_fields"], 1)
        self.assertEqual(table, {0: (0, 0, 1)})
        # The field beside it is not named: six letters there are a finding still.
        more = head() + keep(8, 4) + look(0) + at() + changes([(2, ascii4), (3, ascii4), (4, ascii4)]) + end(100)
        self.assertGreaterEqual(tape.check(more)[1]["found"], 1)

    def test_the_account_prefix_is_found_in_a_named_field_and_in_a_spared_word(self):
        prefix = 0x01100001
        data = head() + keep(8, 8) + look(0) + at() + changes([(3, prefix)]) + end(100)
        self.assertEqual([f[4] for f in tape.check(data)[0]], [3])

    def test_a_new_address_forgets_the_spared_words(self):
        fields = [(3, EAST)] + self.pointer_fields()
        data = (head() + arena(0x10) + look(0) + at() + changes(fields) + spared([2]) + look(100) +
                at(address=0x7FF000002000) + changes(fields) + end(200))
        self.assertEqual(tape.check(data)[1]["found"], 1)

    def test_in_a_region_whose_number_reads_as_text_the_word_must_point_into_a_held_page(self):
        value = 0x0000004100003600  # region 0x41: the letter A as a unit
        fields = [(4, value & 0xFFFFFFFF), (5, value >> 32)]
        self.assertTrue(tape.text_unit(0x41) and tape.text_unit(0x7FF4) and tape.text_unit(0x4141))
        self.assertTrue(tape.text_unit(0x1E5))
        self.assertFalse(tape.text_unit(0x10) or tape.text_unit(0x1) or tape.text_unit(0))
        data = head() + arena(0x41) + look(0) + at() + changes(fields) + spared([2]) + end(100)
        self.assertEqual([f[4] for f in tape.check(data)[0]], [4])
        # A second target on that page: the word is spared by the held page, and counted so.
        second = struct.pack("<BHHH", tape.TARGET, 1, 0, 0) + at(k=1, address=0x4100003000, got=0x800)
        table = {}
        data = head() + arena(0x41) + look(0) + second + at() + changes(fields) + spared([2]) + end(100)
        findings, counts = tape.check(data, spared=table)
        self.assertEqual(findings, [])
        self.assertEqual(counts["spared_by_page"], 1)
        self.assertEqual(table, {0: (1, 1, 0)})
        # Once that target is gone, a word told spared again is a finding.
        gone = at(k=1, address=0, got=0)
        data = (head() + arena(0x41) + look(0) + second + at() + changes(fields) + spared([2]) + look(100) + gone +
                spared([2]) + end(200))
        self.assertEqual([f[4] for f in tape.check(data)[0]], [4])

    def test_the_near_record_of_the_second_schema_reads(self):
        ones = [(0x1100000001, 0x7FF000003000, 7001, 30000001, 2.5, 1), (0x1100000002, 0x7FF000004000, 0, 0, -1.0, 2)]
        records = list(tape.Tape(head() + near(ones) + end(100)).records())
        self.assertEqual(records[0][0], tape.NEAR)
        self.assertEqual(records[0][1][0][4:], (2.5, 1))
        self.assertEqual(records[1][0], tape.END)


class Field(unittest.TestCase):
    """The `field` command: a field under a run of the text rule is taken, not nothing."""

    def tape(self):
        # A small number between two neighbours. While both of its halves are set the three read as a run of text
        # from an odd byte, and the round takes them whole: the tape then holds nothing in all three, and says so.
        return (head() + at() + look(0) + changes([(6, 0x00010101), (7, 0x00000020), (8, 0x00000101)]) +
                look(100) + changes([(7, 0)]) +
                look(200) + changes([(6, 0), (8, 0)]) + runs([(23, 6, 1)]) +
                look(300) +
                look(400) + changes([(6, 0x00010101), (8, 0x00000101)]) + runs([]) +
                look(500) + changes([(7, 0x00000010)]) + end(600))

    def test_a_field_under_a_run_is_taken_and_its_nothing_is_no_reading(self):
        rows = tape.field_series(self.tape(), 0, 0x1C)
        self.assertEqual(rows, [(0, 0, 0x20, None, False), (1, 100, 0, None, False), (2, 200, 0, (23, 6, 1), False),
                                (4, 400, 0, None, False), (5, 500, 0x10, None, False)])

    def test_the_neighbours_under_the_same_run_are_taken_too_and_a_field_beside_it_is_not(self):
        self.assertEqual([r[3] for r in tape.field_series(self.tape(), 0, 0x18)], [None, (23, 6, 1), None])
        self.assertEqual([r[3] for r in tape.field_series(self.tape(), 0, 0x20)], [None, (23, 6, 1), None])
        self.assertEqual(tape.field_series(self.tape(), 0, 0x24), [])
        # The run begins at an odd byte, the last of the field before: that field is under it too, by one byte.
        self.assertEqual([r[3] for r in tape.field_series(self.tape(), 0, 0x14)], [(23, 6, 1), None])
        self.assertEqual(tape.field_series(self.tape(), 0, 0x10), [])

    def test_an_ascii_run_counts_its_length_in_bytes(self):
        data = head() + at() + look(0) + changes([(2, 7)]) + runs([(4, 6, 0)]) + end(100)
        self.assertEqual([r[3] for r in tape.field_series(data, 0, 0x8)], [(4, 6, 0)])
        self.assertEqual(tape.field_series(data, 0, 0xC), [])

    def test_a_field_given_up_as_noise_says_so(self):
        data = head() + at() + look(0) + changes([(3, 5)]) + look(100) + noisy(3) + end(200)
        self.assertEqual(tape.field_series(data, 0, 0xC), [(0, 0, 5, None, False), (1, 100, 5, None, True)])

    def test_a_field_that_is_no_field_is_refused(self):
        with self.assertRaises(tape.TapeError):
            tape.field_series(self.tape(), 0, 0x1D)
        with self.assertRaises(tape.TapeError):
            tape.field_series(self.tape(), 0, 0x40)
        with self.assertRaises(tape.TapeError):
            tape.field_series(self.tape(), 9, 0)


if __name__ == "__main__":
    unittest.main()
