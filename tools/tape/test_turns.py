"""Tests for tools/tape/turns.py: what it reads out of a file, and what it refuses.

  python3 -I -m unittest discover -s tools/tape

The files here are made by hand from the format's description, with invented values.
"""
import contextlib
import io
import math
import pathlib
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import turns  # noqa: E402

HEAD = turns.MAGIC + struct.pack("<II", 1, 16)


def look(ms, heading, stage=4, marks=1):
    return struct.pack("<BIBBf", turns.LOOK, ms, marks, stage, heading)


def one_pass(which=2, heading=190.0):
    return struct.pack("<BBf5I", turns.PASS, which, heading, 900, 3, 40, 0, 1)


def node(k, parent, word, depth):
    return struct.pack("<BIIHB", turns.NODE, k, parent, word, depth)


def number(k, offset, form=0, way=0, read=(-400.0, -760.0, -1120.0, -404.0)):
    return struct.pack("<BIHBB4f", turns.NUMBER, k, offset, form, way, *read)


def moves(ones):
    return struct.pack("<BH", turns.MOVES, len(ones)) + b"".join(struct.pack("<Hf", *one) for one in ones)


def still(k, ones):
    return struct.pack("<BIH", turns.STILL, k, len(ones)) + b"".join(struct.pack("<HBi", *one) for one in ones)


# (Node 0 is the third part of the HUD's object: its words are counted from 0x1000.)
WAYS = node(0, turns.ROOT, 4, 0) + node(4, 0, 67, 1) + node(9, 4, 8, 2) + node(9, 0, 12, 2)


def turning(by=10):
    data = HEAD + look(0, 100.0, 0) + one_pass() + WAYS + number(9, 0x20) + number(9, 0x40, read=(0.98, -0.17, -0.9, 0.97))
    data += struct.pack("<BHIH", turns.ALSO, 0, 4, 0x120) + still(4, [(0x30, 0, 19200), (0x40, 2, -6250)])
    for i in range(80):
        h = (100.0 + by * i) % 360
        data += look(100 * (i + 1), h) + moves([(0, -4.0 * h), (1, round(math.sin(math.radians(h)), 6))])
    return data


class Reads(unittest.TestCase):
    def test_a_file(self):
        f = turns.File(turning())
        self.assertEqual(f.way(9), (0, 0x1218, 64))
        self.assertEqual(turns.said(f, f.numbers[0]), "hud 0x1218 0x40 +0x20 f32")
        own = turns.File(HEAD + WAYS + node(1, turns.ROOT, 1, 0) + number(0, 0x74) + number(1, 0x74))
        self.assertEqual([turns.said(own, n) for n in own.numbers], ["hud  +0x1074 f32", "menus  +0x74 f32"])
        self.assertEqual(f.numbers[0].second, (4, 0x120))
        self.assertEqual(f.still[4], [(0x30, 0, 960.0), (0x40, 2, -312.5)])
        by, share, steps, jump = turns.fit(f.numbers[0])
        self.assertAlmostEqual(by, -4.0, 4)
        self.assertGreater(share, 0.95)
        self.assertEqual(steps, 79)
        self.assertAlmostEqual(jump, 1440.0, 2)
        self.assertLess(turns.fit(f.numbers[1])[1], 0.6)

    def test_a_double_that_turned_by_less_than_is_kept(self):
        same = (-56.59,) * 4  # as two of round 71 did: the file holds four bytes of each reading
        self.assertEqual(len(turns.File(HEAD + look(0, 1.0) + WAYS + number(9, 0x40, 2, read=same)).numbers), 1)
        with self.assertRaisesRegex(turns.TurnsError, "^a number that turned"):
            turns.File(HEAD + look(0, 1.0) + WAYS + number(9, 0x40, 0, read=same))

    def test_a_view_that_turns_fast(self):
        for by in (5, 25, 50, 85, -85):
            fit = turns.fit(turns.File(turning(by)).numbers[0])
            self.assertAlmostEqual(fit[0], -4.0, 4)
            self.assertAlmostEqual(fit[3], 1440.0, 2)
        self.assertIsNone(turns.fit(turns.File(turning(1)).numbers[0])[3])  # not yet once round

    def test_gone(self):
        f = turns.File(HEAD + look(0, 100.0) + WAYS + number(9, 0x20) + moves([(0, turns.GONE)]))
        self.assertEqual(f.numbers[0].values, [None])
        self.assertIsNone(turns.fit(f.numbers[0]))

    def test_the_commands(self):
        with tempfile.TemporaryDirectory() as d:
            path = pathlib.Path(d) / "t.bin"
            path.write_bytes(turning())
            for args, code, words in ((["check"], 0, "turns: ok"), (["info"], 0, "pass 2"), (["fit"], 0, "1 of 2 numbers"),
                                      (["fit", "0"], 0, "2 of 2 numbers"), (["still", "4"], 0, "+0x30 f32 960.00"),
                                      (["still"], 2, ""), (["info", "1"], 2, ""), (["what"], 2, "")):
                with self.subTest(args=args), contextlib.redirect_stdout(io.StringIO()) as out, \
                        contextlib.redirect_stderr(io.StringIO()):
                    self.assertEqual(turns.main(["turns.py", args[0], str(path)] + args[1:]), code)
                    self.assertIn(words, out.getvalue())
            path.write_bytes(turning() + b"\xff")
            with contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(turns.main(["turns.py", "check", str(path)]), 1)


MARKER = turns.MAGIC + struct.pack("<II", 2, 16)


def stirs(k, rows):
    return struct.pack("<BIH", 9, k, len(rows)) + b"".join(struct.pack("<HBI", *r) for r in rows)


def stands(k, rows):
    return struct.pack("<BIH", 10, k, len(rows)) + b"".join(struct.pack("<HBI", *r) for r in rows)


def marked():
    """A list of five: the marker on the lines 1, 2, 3 and 1, then past the first line to the last; the shop; closed."""
    out = MARKER + look(0, 1.0, marks=2) + WAYS
    for k, line in enumerate((1.0, 2.0, 3.0, 1.0)):
        out += look(k * 100, line, k + 1, k + 2) + one_pass(k + 1, line)
    out += number(9, 0x40, 1, read=(0, 1, 2, 0)) + number(9, 0x28, 5, read=(0, 64, 128, 0)) + \
        number(9, 0x48, 0, read=(312, 348.5, 385, 312)) + number(4, 0x12, 4, read=(1, 0, 0, 1))
    out += stands(9, [(0x54, 0, 5), (0x88, 1, 0x140)])
    out += look(500, 1.0, 4, 5) + moves([(0, 0.0), (1, 0.0), (2, 312.0), (3, 1.0)])
    out += look(600, 1.0, 5, 6) + moves([(0, 4.0), (1, 256.0), (2, 458.0), (3, 0.0)])
    out += look(700, 1.0, 5, 7) + stirs(4, [(0x50, 0, 0x100), (0x50, 0, 0), (0x54, 1, 0x3F800000), (0x54, 0, 0)])
    return out + look(800, 1.0, 5, 8) + moves([(0, turns.GONE)]) + stirs(4, [(0, 3, 0)])


def key(which, v):
    return struct.pack("<BHI", 13, which, v)


def shop(first, last, met, beside=0, rows=1296, places=40):
    return struct.pack("<BIIHHII", 14, first, last, met, beside, rows, places)


def keyed(extra=b"", schema=5, of=b""):
    """The same list of a shop's goods, with each good's own number: a row's at +0x80, a thing's at +0x84."""
    out = turns.MAGIC + struct.pack("<II", schema, 16) + look(0, 1.0, marks=2) + WAYS
    for k, line in enumerate((1.0, 2.0, 3.0, 1.0)):
        out += look(k * 100, line, k + 1, k + 2) + of * (k == 3) + one_pass(k + 1, line)
    out += key(0, 3) + b"".join(key(k + 1, v) for k, v in enumerate((4100525, 4100526, 4100527, 0x400006A4, 50000000, 0x200003E8)))
    out += number(9, 0x40, 1, read=(0, 1, 2, 0)) + number(9, 0x80, 8, read=(1, 2, 3, 1)) + number(9, 0x84, 8, 1, read=(4, 5, 6, 4))
    return out + look(500, 1.0, 5, 6) + key(7, 4100530) + moves([(1, 7.0), (2, 0.0)]) + look(600, 1.0, 5, 7) + moves([(1, -1.0)]) + extra


class Keys(unittest.TestCase):
    def test_a_file(self):
        f = turns.File(keyed())
        self.assertEqual((len(f.keys), f.keys[6], f.keys_more), (7, 4100530, 3))
        self.assertEqual((f.numbers[1].values, f.lines), ([7.0, -1.0], True))

    def test_the_command(self):
        with tempfile.TemporaryDirectory() as d:
            path = pathlib.Path(d) / "t.bin"
            path.write_bytes(keyed())
            with contextlib.redirect_stdout(io.StringIO()) as out:
                self.assertEqual(turns.main(["turns.py", "marker", str(path)]), 0)
            for words in ("an entry's own number: node 9, menus 0x1218 0x40 +0x80 key: 4100525 4100526 4100527 4100525; then 6:4100530 7:-1",
                          "node 9, menus 0x1218 0x40 +0x84 key (by its way): 1073743524 50000000 536871912 1073743524; then 6:0",
                          "3 more places", "by one a line: node 9"):
                self.assertIn(words, out.getvalue())

    def test_what_it_does_not_allow(self):
        for what, data in (
                [("an entry's own number", keyed(key(8, v))) for v in (
                    591, 4100525, 0x80001000, 0x30000000, 0x40100000, 0x08000000, *(struct.unpack("<I", raw)[0] for raw in (
                        b"WALK", b"Wal\0", "Wa".encode("utf-16-le"), "\u0416\u0430".encode("utf-16-le"))))] +
                [("an entry's own number", keyed(key(9, 4100531))), ("how many more places", keyed(key(0, 1))),
                 ("a move", keyed(moves([(1, 8.0)]))), ("a move", keyed(moves([(1, 1.5)]))),
                 ("an entry's own number", keyed(number(9, 0x88, 8, read=(1, 2, 0, 1)))),
                 ("an entry's own number", keyed(b"".join(number(9, 0x88 + 4 * k, 8, read=(1, 2, 3, 1)) for k in range(15)))),
                 ("a number's place", marked() + number(9, 0x80, 8, read=(1, 2, 3, 1))),
                 ("a record of no kind", marked() + key(1, 4100525))]):
            with self.subTest(what=what), self.assertRaisesRegex(turns.TurnsError, "^" + what):
                turns.File(data)
        self.assertEqual(len(turns.File(keyed(key(8, 0x400FFFFF))).keys), 8)
        self.assertEqual(len(turns.File(keyed(key(8, struct.unpack("<I", b"Wa\0\0")[0]))).keys), 8)  # (beside a plain one)


class Shop(unittest.TestCase):
    HIS = shop(4100525, 4100542, 18, 2)
    STILL = number(9, 0xA0, 8, read=(2, 2, 2, 2)) + number(9, 0xB0, 8, read=(4, 4, 4, 4))

    def test_the_command(self):
        with tempfile.TemporaryDirectory() as d:
            path = pathlib.Path(d) / "t.bin"
            path.write_bytes(keyed(self.STILL + moves([(3, 2.0), (4, -1.0)]), 6, self.HIS))
            with contextlib.redirect_stdout(io.StringIO()) as out:
                self.assertEqual(turns.main(["turns.py", "marker", str(path)]), 0)
            for words in ("rows 4100525 to 4100542, 18 met, 2 of another stretch, of 1296 in the table; 40 places held",
                          "key: 4100525 (row) 4100526 (row) 4100527 (row) 4100525 (row); then 6:4100530 (row) 7:-1",
                          "key (by its way): 1073743524 (thing) 50000000 (thing)",
                          "a good's number that stands still: node 9, menus 0x1218 0x40 +0xA0 key: 4100526 (row) 4100526 (row)",
                          "+0xB0 key: 1073743524 (thing) 1073743524 (thing) 1073743524 (thing) 1073743524 (thing); then 7:-1"):
                self.assertIn(words, out.getvalue())
            # No merchant told: his rows are not named, and no number is called one.
            path.write_bytes(keyed(b"", 6, shop(0, 0, 3, 1)))
            with contextlib.redirect_stdout(io.StringIO()) as out:
                self.assertEqual(turns.main(["turns.py", "marker", str(path)]), 0)
            self.assertIn("rows 0 to 0, 3 met, 1 of another", out.getvalue())
            self.assertNotIn("(row)", out.getvalue())

    def test_what_it_does_not_allow(self):
        many = b"".join(number(9, 0x100 + 4 * k, 8, read=(2, 2, 2, 2)) for k in range(78))
        self.assertEqual(len(turns.File(keyed(many, 6, self.HIS)).numbers), 81)  # two of the lit one's, and 78
        for what, data in (
                [("a shop's rows", keyed(b"", 6, one)) for one in (
                    shop(0, 0, 18, 2), shop(4100525, 4100542, 3), shop(4100525, 4100542, 18, 10), shop(4100525, 4100625, 18),
                    shop(4100542, 4100525, 18), shop(4100525, 4100530, 18), shop(4100525, 4100542, 18, 2, 19),
                    shop(4100525, 4100542, 18, 2, 1296, 0), shop(0, 0, 2, 3))] +
                [("a record of no kind", keyed(b"", 5, self.HIS)), ("a record of no kind", keyed(b"", 6, self.HIS * 2)),
                 ("a number that turned", keyed(self.STILL)), ("a number that turned", keyed(self.STILL, 6)),
                 ("a number that turned", keyed(self.STILL, 6, shop(0, 0, 3))),
                 ("a number that turned", keyed(number(9, 0xA0, 1, read=(2, 2, 2, 2)), 6, self.HIS)),
                 ("an entry's own number", keyed(many + number(9, 0x80 + 0x100, 8, read=(2, 2, 2, 2)) * 2, 6, self.HIS))]):
            with self.subTest(what=what), self.assertRaisesRegex(turns.TurnsError, "^" + what):
                turns.File(data)


def bag(used, known, *things):
    return struct.pack("<BIBH", 15, used, known, len(things)) + b"".join(struct.pack("<HIIIB", *one) for one in things)


class Own(unittest.TestCase):
    """The same list on a page of the player's own things: the second and the third are two of one weapon."""
    BAG = bag(4, 3, (7, 0x80800031, 3000000, 1, 1), (12, 0xB0000834, 0x40000834, 14, 0), (41, 0x80800032, 3000000, 1, 0),
              (150, 0x90800033, 0x10002710, 1, 0))

    def file(self, extra=b"", of=None, seen=None, schema=7):
        out = turns.MAGIC + struct.pack("<II", schema, 16) + (self.BAG if of is None else of) + look(0, 1.0, marks=2) + WAYS
        for k, line in enumerate((1.0, 2.0, 3.0, 1.0)):
            out += look(k * 100, line, k + 1, k + 2) + (shop(0, 0, 3, 0, 4, 9) if seen is None else seen) * (k == 3) + one_pass(k + 1, line)
        out += b"".join(key(k + 1, v) for k, v in enumerate((0x90800033, 0x80800032, 0x80800031, 3000000)))
        out += number(9, 0x80, 10, read=(150, 41, 7, 150)) + number(9, 0x88, 8, read=(1, 2, 3, 1)) + number(9, 0x8C, 9, read=(150, 41, 7, 150))
        out += number(4, 0x20, 10, read=(12, 12, 12, 12)) + number(4, 0x28, 8, read=(4, 4, 4, 4))
        return out + look(500, 1.0, 5, 6) + moves([(0, 12.0), (1, 0.0), (2, 12.0)]) + extra

    def test_a_file(self):
        f = turns.File(self.file(look(600, 1.0, 5, 7) + bag(3, 1, (7, 0x80800031, 3000000, 1, 0), (12, 0, 0, 0, 0)) +
                                 bag(4, 3, (3, 0xC0800040, 0x80002710, 1, 0)) + key(5, 0xC0800040) + moves([(0, 3.0), (1, 5.0), (0, -1.0)])))
        self.assertEqual(sorted(f.things), [3, 7, 41, 150])
        self.assertEqual([b[:5] for b in f.bags], [(0, 0, 4, True, True), (600, 7, 3, True, False), (600, 7, 4, True, True)])
        self.assertEqual(f.bags[1][5][1], (12, (0xB0000834, 0x40000834, 14, False), None))
        self.assertEqual([f.key_is(v) for v in (0x80800032, 3000000, 0xB0000834, 4100525)],
                         [" (the handle of row 41)", " (the number of rows 7 41)", " (once the handle or number of row 12)", ""])

    def test_the_command(self):
        with tempfile.TemporaryDirectory() as d:
            path = pathlib.Path(d) / "t.bin"
            path.write_bytes(self.file(bag(4, 3, (12, 0xB0000834, 0x40000834, 13, 0))))
            with contextlib.redirect_stdout(io.StringIO()) as out:
                self.assertEqual(turns.main(["turns.py", "marker", str(path)]), 0)
            for words in ("4 rows in use: 2 weapons, 1 armour, 0 talismans, 1 goods, 0 ashes; 1 worn",
                          "press 6, 0.5 s: 4 rows in use; row 12 14 before, of goods, 13",
                          "3 of the 4 rows are named by the page where it stands still; 9 places",
                          "the lit row: node 9, menus 0x1218 0x40 +0x80 row's ptr: 150(armour) 41(weapons) 7(weapons, worn) 150(armour); "
                          "then 6:12(goods)",
                          "the lit row: node 9, menus 0x1218 0x40 +0x8C row: 150(armour)", "a row that stands still: node 4, ",
                          "+0x88 key: 2424307763 (the handle of row 150) 2155872306 (the handle of row 41)",
                          "a good's number that stands still: node 4, menus 0x1218 +0x28 key: 3000000 (the number of rows 7 41)"):
                with self.subTest(words=words):
                    self.assertIn(words, out.getvalue())

    def test_what_it_does_not_allow(self):
        for what, data in [
                ("a record of no kind", keyed(self.BAG, 6, Shop.HIS)),
                ("an entry's own number", self.file(key(5, 0x80800033))),  # a handle that the list never had
                ("a move", self.file(moves([(2, 13.0)]))), ("a move", self.file(moves([(2, -1.0)]))),  # a row that is free; no pointer
                ("a number that turned", self.file(number(9, 0xA0, 9, read=(7, 7, 7, 7)))),  # a small number that stands still
                ("the player's rows met", self.file(seen=shop(7, 41, 3, 0, 4))), ("the player's rows met", self.file(seen=shop(0, 0, 5, 0, 4))),
                ("a number that turned", self.file(seen=b"")),
                *(("a row of what the player carries", self.file(bag(4, 3, one))) for one in (
                    (12, 0xB0000834, 0x40000834, 14, 0), (12, 0xB0000834, 0, 0, 0), (13, 0, 0, 0, 0), (5000, 1, 1, 1, 0), (13, 1, 1, 1, 2))),
                ("what the player carries", self.file(bag(5000, 3))), ("what the player carries", self.file(bag(4, 4)))]:
            with self.subTest(what=what), self.assertRaisesRegex(turns.TurnsError, "^" + what):
                turns.File(data)


class Marker(unittest.TestCase):
    def test_a_file(self):
        f = turns.File(marked())
        self.assertEqual([turns.rank(f, n) for n in f.numbers], [0, 1, 2, 3])
        self.assertEqual(turns.said(f, f.numbers[1]), "menus 0x1218 0x40 +0x28 ptr")
        self.assertEqual((f.numbers[0].values, f.numbers[0].marks), ([0.0, 4.0, None], [5, 6, 8]))
        self.assertEqual([s[1:] for s in f.stands[9]], [(5, [(0x54, 0, 5), (0x88, 1, 0x140)])])
        self.assertEqual([turns.stir(*s[3:]) for s in f.stirs[4]], ["0 1 0 0", "0 0 0 0", "1.000", "0 0 0 0", "the object is gone"])

    def test_the_words_on_the_way_end_before_the_numbers(self):
        self.assertIsNone(turns.File(marked()).stirs_over)
        over = marked() + look(900, 1.0, 5, 8) + stirs(0xFFFFFFFF, [])
        f = turns.File(over + look(1000, 1.0, 5, 8) + moves([(0, 1.0)]))
        self.assertEqual((f.stirs_over, f.numbers[0].values[-1], len(f.stirs[4])), (900, 1.0, 5))
        for more in (stirs(4, [(0x50, 0, 1)]), stirs(0xFFFFFFFF, [])):
            with self.assertRaisesRegex(turns.TurnsError, "^a stir after the last"):
                turns.File(over + more)
        with self.assertRaisesRegex(turns.TurnsError, "^an object that stirs"):
            turns.File(marked() + stirs(4, []))

    def test_a_number_that_goes_to_minus_0(self):
        f = turns.File(MARKER + look(0, 1.0) + WAYS + number(9, 0x40, read=(0.0, 0.0, -0.0, 0.0)))  # as one of round 66 did
        self.assertEqual([math.copysign(1, v) for v in f.numbers[0].read], [1, 1, -1, 1])

    def test_the_command(self):
        with tempfile.TemporaryDirectory() as d:
            path = pathlib.Path(d) / "t.bin"
            for data, args, code, words in ((marked(), [], 0, "by one a line: node 9, menus 0x1218 0x40 +0x40 i32: 0 1 2 0; then "
                                             "press 5: 0; press 6: 4; press 8: gone"), (marked(), ["4"], 0, "press 7, 0.7 s: +0x50 0 1 0 0"),
                                            (marked(), ["9"], 0, "press 5, 0.3 s: +0x54 5 0 0 0, +0x88 320 bytes to the next"),
                                            (turning(), [], 1, "not a marker's file")):
                path.write_bytes(data)
                with self.subTest(args=args), contextlib.redirect_stdout(io.StringIO()) as out:
                    self.assertEqual(turns.main(["turns.py", "marker", str(path)] + args), code)
                    self.assertIn(words, out.getvalue())

    def test_what_it_does_not_allow(self):
        text, wide = struct.unpack("<I", b"WALK")[0], struct.unpack("<I", "Wa".encode("utf-16-le"))[0]
        start = MARKER + look(0, 1.0) + WAYS
        for what, data in (
                ("a heading", MARKER + look(0, 1.5)), ("a heading", MARKER + look(0, 17.0)), ("a pass", MARKER + one_pass(1, 20.0)),
                ("a number that turned", start + number(9, 0x40, 1, read=(0, 1, 40, 0))),
                ("a number that turned", start + number(9, 0x41, 4, read=(97, 98, 99, 97))),
                ("a number that turned", start + number(9, 0x28, 5, read=(0, 1 << 21, 1 << 22, 0))),
                ("a number that turned", start + number(9, 0x40, 1, read=(0, 0, 0, 0))),
                ("a number that turned", start + number(9, 0x40, 0, read=(0, struct.unpack("<f", b"WALK")[0], 1, 0))),
                ("a stir", start + stirs(4, [(0x50, 0, text)])), ("a stir", start + stirs(4, [(0x50, 0, wide)])),
                ("a stir", start + stirs(4, [(0x50, 1, text)])), ("a stir", start + stirs(4, [(0x50, 2, 7)])),
                ("a stir", start + stirs(4, [(0x51, 0, 1)])), ("an object that stirs", start + stirs(77, [(0x50, 0, 1)])),
                ("what stands", start + stands(4, [(0x50, 0, text)])), ("what stands", start + stands(4, [(0x50, 0, wide)])),
                ("what stands", start + stands(4, [(0x50, 0, 0)])), ("what stands", start + stands(4, [(0x54, 1, 64)])),
                ("what stands", start + stands(4, [(0x50, 1, 0x4008)])), ("what stands", start + stands(4, [(0x50, 1, 0)])),
                ("what stands", start + stands(4, [(0x50, 2, 1)])), ("an object that stands", start + stands(77, [(0x50, 0, 1)])),
                ("an object that stands", start + stands(4, [(0x50, 0, 1)] * 258)),
                ("a record of no kind", HEAD + look(0, 1.0) + WAYS + stands(4, [(0x50, 0, 1)])),
                ("a record of no kind", HEAD + look(0, 1.0) + WAYS + stirs(4, [(0x50, 0, 1)]))):
            with self.subTest(what=what), self.assertRaisesRegex(turns.TurnsError, "^" + what):
                turns.File(data)


def switched(numbers=None, again=b"\x0c"):
    """The view's file, then the same objects with the HUD shown and away, twice; and the map after it."""
    out = turns.MAGIC + struct.pack("<II", 4, 16) + look(0, 100.0) + WAYS + one_pass() + number(9, 0x24) + \
        still(4, [(0x30, 0, 19200)]) + again
    for k in range(4):
        out += look(5000 + k * 100, 1.0 + k % 2, k + 6, k + 3) + one_pass(k + 1, 1.0 + k % 2)
    out += numbers or number(9, 0x31, 6, read=(2, -2, 2, -2)) + number(4, 0x40, 7, read=(1, 0, 1, 0)) + number(4, 0x48, 1, read=(2, 5, 2, 5))
    out += still(4, [(0x30, 0, 19200)]) + look(5500, 2.0, 9, 6) + moves([(0, -2.0), (1, 0.0), (2, 5.0)])
    return out + look(5600, 2.0, 10, 7) + moves([(0, 2.0), (1, turns.GONE)]) + stirs(4, [(0x48, 0, 5), (0x48, 0, 2)])


class Switch(unittest.TestCase):
    def test_a_file(self):
        f = turns.File(switched())
        self.assertEqual((len(f.before[0]), len(f.before[1]), len(f.before[2]), len(f.passes), len(f.numbers)), (1, 1, 1, 4, 3))
        self.assertEqual((f.numbers[0].values, f.numbers[0].marks), ([-2.0, 2.0], [6, 7]))
        self.assertEqual(sorted(f.stages), [4, 6, 7, 8, 9, 10])

    def test_the_commands(self):
        with tempfile.TemporaryDirectory() as d:
            path = pathlib.Path(d) / "t.bin"
            for data, args, code, words in (
                    (switched(), ["switch"], 0, "3 numbers went with the switch, 1 of them in an object that holds one that turned\n"
                     "  node 9 (1 turn in it), hud 0x1218 0x40 +0x31 bit: 2 shown, -2 away; then press 6: -2; press 7: 2\n"),
                    (switched(), ["switch", "4"], 0, "press 7, 5.6 s: +0x48 2 0 0 0"), (switched(), ["check"], 0, "turns: ok"),
                    (switched(), ["info"], 0, "pass 4 at 5.3 s, heading 2.0"), (switched(), ["still", "4"], 0, "+0x30 f32 960.00"),
                    (turning(), ["switch"], 1, "no switch's search in the file"), (marked(), ["switch"], 1, "no switch's search")):
                path.write_bytes(data)
                with self.subTest(args=args), contextlib.redirect_stdout(io.StringIO()) as out:
                    self.assertEqual(turns.main(["turns.py", args[0], str(path)] + args[1:]), code)
                    self.assertIn(words, out.getvalue())

    def test_what_it_does_not_allow(self):
        for what, data in (
                ("a number that turned", switched(number(9, 0x31, 6, read=(2, -2, 2, -3)))),
                ("a number that turned", switched(number(9, 0x31, 6, read=(9, -9, 9, -9)))),
                ("a number that turned", switched(number(4, 0x40, 7, read=(1, 2, 1, 2)))),
                ("a number's place", switched(number(4, 0x44, 7, read=(1, 0, 1, 0)))),
                ("a number's place", switched(number(4, 0x40, 2, read=(1, 0, 1, 0)))),
                ("a record of no kind", switched(again=b"\x0c\x0c")), ("a number's place", switched(again=b"")),
                ("a record of no kind", turning() + b"\x0c"), ("a record of no kind", marked() + b"\x0c"),
                ("a look", HEAD + look(0, 1.0, 6)), ("a look", switched() + look(9000, 1.0, 11))):
            with self.subTest(what=what), self.assertRaisesRegex(turns.TurnsError, "^" + what):
                turns.File(data)


def place(k, first, second, form=0, unit=1):
    return struct.pack("<BIHHBB", turns.PLACE, k, first, second, form, unit)


def placed(extra=b""):
    data = turns.MAGIC + struct.pack("<II", 3, 16) + look(0, 100.0, 0) + WAYS + place(9, 0x7C, 0x8C) + place(4, 0x20, 0x18, 2, 0)
    data += look(5000, 100.0, 5) + still(9, [(0x7C, 0, -2800), (0x34, 0, 1085)]) + still(4, [(0x18, 2, -8700)])
    return data + look(8000, 100.0, 5, 2) + still(9, [(0x7C, 0, -2800)]) + extra


class Place(unittest.TestCase):
    def test_a_file(self):
        f = turns.File(placed())
        self.assertEqual([(9, 0x7C, 0x8C, 0, 1), (4, 0x20, 0x18, 2, 0)], f.places)
        self.assertEqual([(1, {(0x7C, 0): -140.0, (0x34, 0): 54.25}), (2, {(0x7C, 0): -140.0})], f.told[9])

    def test_the_commands(self):
        with tempfile.TemporaryDirectory() as folder:
            path = pathlib.Path(folder) / "t.bin"
            path.write_bytes(placed())
            for command, says in (("check", "places=2"), ("places", "after press 2: +0x34 f32 None, before it 54.25")):
                out = io.StringIO()
                with contextlib.redirect_stdout(out):
                    self.assertEqual(0, turns.main(["turns.py", command, str(path)]))
                self.assertIn(says, out.getvalue())
            path.write_bytes(turning())
            with contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(1, turns.main(["turns.py", "places", str(path)]))

    def test_what_it_does_not_allow(self):
        for name, extra in (("an unknown object", place(5, 0, 4)), ("too far apart", place(9, 0, 0x44)),
                            ("one number", place(9, 8, 8)), ("whole pixels", place(9, 0, 4, 1, 0)), ("whole pixels from the corner", place(9, 0, 4, 1, 2)),
                            ("a unit nobody knows", place(9, 0, 4, 0, 9)),
                            ("whole pixels at twice the size", place(9, 0, 4, 1, 7)),
                            ("another object's numbers", still(0, [(0x10, 0, 200)])), ("a number", number(9, 0x20)),
                            ("a pass", one_pass())):
            with self.subTest(name), self.assertRaises(turns.TurnsError):
                turns.File(placed(extra))


class Refuses(unittest.TestCase):
    def test_what_the_format_does_not_allow(self):
        text = struct.unpack("<f", b"WALK")[0]
        for what, data in (
                ("the head", b"ENPTS\0\0\1" + HEAD[8:]), ("the schema", turns.MAGIC + struct.pack("<II", 8, 16)),
                ("the end", HEAD + look(0, 1.0)[:-1]), ("a heading", HEAD + look(0, 361.0)), ("a look", HEAD + look(0, 1.0, 6)),
                ("a look", HEAD + look(5, 1.0) + look(4, 1.0)), ("a pass", HEAD + one_pass(5)),
                ("a node", HEAD + node(3, 0, 9, 13)), ("a node", HEAD + node(3, turns.ROOT, 64, 0)),
                ("a number's place", HEAD + number(9, 0x20)), ("a number's place", HEAD + WAYS + number(9, 0x22)),
                ("a number that turned", HEAD + WAYS + number(9, 0x20, read=(1.0, 2.0, 1.0, 1.0))),
                ("a number that turned", HEAD + WAYS + number(9, 0x20, read=(1.0, text, 3.0, 1.0))),
                ("a number that turned", HEAD + WAYS + number(9, 0x20, 1, read=(1.5, 2.0, 3.0, 1.0))),
                ("a move", HEAD + WAYS + number(9, 0x20) + moves([(1, 2.0)])),
                ("a move", HEAD + WAYS + number(9, 0x20) + moves([(0, text)])),
                ("a number that stands still", HEAD + WAYS + still(4, [(0x200, 0, 40)])),
                ("a number that stands still", HEAD + WAYS + still(4, [(0x10, 0, 0)])),
                ("a number that stands still", HEAD + WAYS + still(4, [(0x10, 1, 40)])),
                ("an object that stands still", HEAD + WAYS + still(4, []) + still(4, [])),
                ("a record of no kind", HEAD + b"\x09")):
            with self.subTest(what=what), self.assertRaisesRegex(turns.TurnsError, "^" + what):
                turns.File(data)


if __name__ == "__main__":
    unittest.main()
