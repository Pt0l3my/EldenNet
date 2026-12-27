"""Tests for tools/tape/points.py: what it reads out of a file, and what it refuses.

  python3 -I -m unittest discover -s tools/tape

The files here are made by hand from the format's description, with invented values.
"""
import contextlib
import io
import pathlib
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import points  # noqa: E402

HEAD = points.MAGIC + struct.pack("<II", 1, 16)


def look(ms, marks=0):
    return struct.pack("<BIB", points.LOOK, ms, marks)


def subject(number=0, slot=0):
    return struct.pack("<BBBII", points.SUBJECT, number, slot, 30001, 0)


def node(k, parent, word, depth, number=0):
    return struct.pack("<BBIIHB", points.NODE, number, k, parent, word, depth)


def held(k, places, number=0):
    return struct.pack("<BBIH", points.POINTS, number, k, len(places)) + b"".join(
        struct.pack("<HB", at // 4, shape) for at, shape in places)


def moves(ones, number=0):
    return struct.pack("<BBH", points.MOVES, number, len(ones)) + b"".join(struct.pack("<H3h", *one) for one in ones)


def pose(turn=(0, 0, 0, 1), feet=(10.0, 5.0, -3.0), number=0):
    return struct.pack("<BB7fi", points.POSE, number, *feet, *turn, 21)


def walked(number=0):
    return struct.pack("<BBIIBI", points.WALKED, number, 900, 3, 1, 0)


WALK = subject() + node(5, 0, 7, 1) + node(9, 5, 4, 2) + node(9, 0, 12, 2) + held(9, [(0x44, 8), (0x60, 1)]) + walked()


def spans():
    data = HEAD + look(0) + WALK + look(100) + pose() + moves([(0, 50, 1700, -50), (1, 0, 400, 0)])
    return data + look(5000, 1) + pose() + moves([(0, 50, 950, -50)]) + look(9000, 1)


class Reads(unittest.TestCase):
    def test_a_file(self):
        f = points.File(spans())
        self.assertEqual(f.marks, [(0, 0), (5000, 1)])
        s = f.subjects[0]
        self.assertEqual(s.key(s.points[0]), ((0x38, 0x20), 0x44, 8))
        self.assertEqual(s.points[0].at(50), None)
        self.assertEqual(s.points[0].at(100), (50, 1700, -50))
        self.assertEqual(s.points[0].at(9000), (50, 950, -50))
        self.assertEqual(s.poses[0][3], 21)
        self.assertEqual(points.height(s.points[0], 0, 4000), (1700, 0))
        self.assertEqual(points.said(s.key(s.points[1])), "0x38 0x20 +0x60 turn-after")

    def test_the_second_object_and_a_broken_way(self):
        data = HEAD + look(0) + WALK + struct.pack("<BBHIH", points.ALSO, 0, 1, 5, 0x20)
        data += struct.pack("<BBIIH", points.BROKEN, 0, 9, 5, 4)
        s = points.File(data).subjects[0]
        self.assertEqual(s.second_key(s.points[1]), ((0x38,), 0x80, 1))
        self.assertIsNone(s.second_key(s.points[0]))
        self.assertEqual(s.broken, [(0, 9, 5, 4)])

    def test_gone(self):
        data = HEAD + look(0) + WALK + moves([(0, points.GONE, points.GONE, points.GONE)])
        self.assertIsNone(points.File(data).subjects[0].points[0].at(0))

    def test_the_commands(self):
        with tempfile.TemporaryDirectory() as folder:
            path = pathlib.Path(folder) / "p.bin"
            path.write_bytes(spans())
            for args, code, word in ((["check"], 0, "ok"), (["info"], 0, "2 points"),
                                     (["lift", "0", "4", "5", "9"], 0, "1700 mm high,   750 lower: 0x38 0x20 +0x44")):
                out = io.StringIO()
                with contextlib.redirect_stdout(out):
                    self.assertEqual(points.main(["points.py", args[0], str(path)] + args[1:]), code)
                self.assertIn(word, out.getvalue())
            path.write_bytes(spans()[:-1])
            with contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(points.main(["points.py", "check", str(path)]), 1)


class Refuses(unittest.TestCase):
    def test_what_the_format_does_not_allow(self):
        good = HEAD + look(0) + WALK
        points.File(good)
        for what, data in {
            "not a file of points": b"ENTAPE\x00\x01" + good[8:],
            "a schema": points.MAGIC + struct.pack("<II", 2, 16),
            "ends in a record": good[:-1],
            "of no kind": good + bytes((66, 0)),  # text would begin so
            "before the first look": HEAD + subject(),
            "a look out of its turn": HEAD + look(50) + look(40),
            "a record of no subject": good + pose(number=1),
            "a node": good + node(11, 0, 1, 1),  # the walk is over
            "a way that was not told": good + struct.pack("<BBIIH", points.BROKEN, 0, 9, 5, 5),
            "no way to the body": HEAD + look(0) + subject() + node(5, 6, 1, 2) + held(5, [(4, 8)]),
            "a point": HEAD + look(0) + subject() + node(5, 0, 1, 1) + held(5, [(4, 7)]),
            "a move of no point": good + moves([(2, 0, 0, 0)]),
            "half gone": good + moves([(0, 1, points.GONE, 1)]),
            "a turn": good + pose(turn=(0, 0, 0, 2)),
            "a pose": good + pose(feet=(1e9, 0, 0)),
            "a slot": good + struct.pack("<BBB", points.SLOT, 0, 3),
        }.items():
            with self.subTest(what):
                with self.assertRaisesRegex(points.PointsError, what):
                    points.File(data)


if __name__ == "__main__":
    unittest.main()
