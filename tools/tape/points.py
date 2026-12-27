#!/usr/bin/env python3
"""The reader and the checker of a head's job's points (probe\\lodestar-points.bin; package 64).

The file is written by EldenNet's read round (src/en-gal: lodestar_trial.hpp's PointsSeek gives the format). For the
player's body and those nearest it holds the ways, by offsets, to every place within a body's reach that a walk from
the body met, and how each place moved. This file reads that format from its description alone, with nothing of the
round's code, so that the two can be held against each other.

    python3 -I tools/tape/points.py check <file>  fails (exit 1) if anything in the file is not what the format allows:
                                                  offsets, small numbers, millimetres, a body's own few numbers
    python3 -I tools/tape/points.py info <file>   counts by body
    python3 -I tools/tape/points.py lift <file> <from s> <to s> <from s> <to s>
                                                  the ways whose place is lower in the second span than in the first,
                                                  for the player: by how much, and how high they stand in the first;
                                                  numbers for the review's own folder

A `way` is the words' offsets (in bytes) from the body to the object, then the place's own offset in it; a shape says
whether the place is in the world (told from the feet) or in the body's own axes, and what stands beside it.
Standard library only.
"""
import math
import statistics
import struct
import sys

MAGIC = b"ENPTS\x00\x00\x01"
(LOOK, SUBJECT, NODE, POINTS, POSE, MOVES, BROKEN, WALKED, SLOT, ALSO) = range(1, 11)
GONE = 32767
SLOTS, SUBJECTS, NONE = 5, 24, 0xFF
SPAN = 0x4000        # no copy reaches further into an object
FORMS = {0: "plain", 1: "turn-after", 2: "turn-before", 3: "rows", 4: "column"}
WORLD = 8


class PointsError(Exception):
    pass


class Point:
    __slots__ = ("node", "offset", "shape", "second", "times", "places")

    def __init__(self, node, offset, shape):
        self.node, self.offset, self.shape, self.second = node, offset, shape, None
        self.times, self.places = [], []

    def at(self, ms):
        """Its last place told by then, or None (none yet, or no number there)."""
        lo, hi = 0, len(self.times)
        while lo < hi:
            mid = (lo + hi) // 2
            if self.times[mid] <= ms:
                lo = mid + 1
            else:
                hi = mid
        return self.places[lo - 1] if lo else None


class Subject:
    def __init__(self, number, slot, kind, entity):
        self.number, self.slot, self.kind, self.entity = number, slot, kind, entity
        self.ways = {}      # node: [(parent, word)], the first the shortest
        self.points = []
        self.poses = []     # (ms, feet, turn, animation)
        self.broken = []    # (ms, node, parent, word)
        self.walked = None  # (ms, objects, refused, 1 whole or 0 its room was full or 2 its time was up, beyond the cap)

    def way(self, node):
        words, seen = [], set()
        while node:
            if node in seen or node not in self.ways:
                raise PointsError("subject %d: a node with no way to the body" % self.number)
            seen.add(node)
            node, word = self.ways[node][0]
            words.append(word * 8)
        return tuple(reversed(words))

    def key(self, point):
        """The point by its way: the words' offsets, its own offset, its shape."""
        return self.way(point.node), point.offset, point.shape

    def second_key(self, point):
        if point.second is None:
            return None
        node, offset = point.second
        return self.way(node), offset, point.shape


class File:
    """The records of one file. Every rule of the format is held here: a file that opens is one that `check` passes."""

    def __init__(self, data):
        self.data, self.at = data, 0
        self.looks, self.marks, self.slots, self.subjects = [], [], [], []
        if data[:8] != MAGIC:
            raise PointsError("not a file of points")
        self.at = 8
        if self.take("<II") != (1, 16):
            raise PointsError("a schema this reader does not know")
        ms = 0
        while self.at < len(data):
            kind = self.one("<B")
            if kind == LOOK:
                now, marks = self.take("<IB")
                self.need(now >= ms and (not self.looks or marks >= self.looks[-1][1]), "a look out of its turn")
                ms = now
                if not self.looks or marks != self.looks[-1][1]:
                    self.marks.append((ms, marks))
                self.looks.append((ms, marks))
                continue
            self.need(self.looks, "a record before the first look")
            if kind == SLOT:
                slot, subject = self.take("<BB")
                self.need(slot < SLOTS and (subject == NONE or subject < len(self.subjects)), "a slot")
                self.slots.append((ms, slot, subject))
                continue
            self.record(kind, ms)
        for s in self.subjects:
            for p in s.points:
                s.key(p), s.second_key(p)

    def need(self, true, what):
        if not true:
            raise PointsError("byte %d: %s" % (self.at, what))

    def take(self, form):
        size = struct.calcsize(form)
        self.need(self.at + size <= len(self.data), "the file ends in a record")
        got = struct.unpack_from(form, self.data, self.at)
        self.at += size
        return got

    def one(self, form):
        return self.take(form)[0]

    def record(self, kind, ms):
        number = self.one("<B")
        if kind == SUBJECT:
            slot, npc, entity = self.take("<BII")
            self.need(number == len(self.subjects) < SUBJECTS and slot < SLOTS, "a subject")
            self.subjects.append(Subject(number, slot, npc, entity))
            return
        self.need(number < len(self.subjects), "a record of no subject")
        s = self.subjects[number]
        if kind == NODE:
            node, parent, word, depth = self.take("<IIHB")
            self.need(node != 0 and word * 8 < SPAN and 1 <= depth <= 16 and s.walked is None, "a node")
            s.ways.setdefault(node, []).append((parent, word))
        elif kind == POINTS:
            node, n = self.take("<IH")
            self.need(n != 0 and s.walked is None and (node == 0 or node in s.ways), "an object's points")
            for _ in range(n):
                offset, shape = self.take("<HB")
                self.need(offset * 4 < SPAN and shape & ~WORLD in FORMS, "a point")
                s.points.append(Point(node, offset * 4, shape))
        elif kind == ALSO:
            point, node, offset = self.take("<HIH")
            self.need(point < len(s.points) and node in s.ways and offset * 4 < SPAN, "a point's other object")
            s.points[point].second = (node, offset * 4)
        elif kind == POSE:
            v = self.take("<7fi")
            self.need(all(math.isfinite(x) for x in v[:7]) and all(abs(x) <= 1e5 for x in v[:3]), "a pose")
            length = sum(x * x for x in v[3:7])
            self.need(length == 0 or abs(length - 1) < 5e-3, "a turn")
            s.poses.append((ms, v[:3], v[3:7], v[7]))
        elif kind == MOVES:
            for _ in range(self.one("<H")):
                point, x, y, z = self.take("<H3h")
                self.need(point < len(s.points), "a move of no point")
                place = None if GONE in (x, y, z) else (x, y, z)
                self.need(place is not None or x == y == z, "a place half gone")
                s.points[point].times.append(ms)
                s.points[point].places.append(place)
        elif kind == BROKEN:
            node, parent, word = self.take("<IIH")
            self.need((parent, word) in s.ways.get(node, ()), "a way that was not told")
            s.broken.append((ms, node, parent, word))
        elif kind == WALKED:
            objects, refused, whole, more = self.take("<IIBI")
            self.need(s.walked is None and whole in (0, 1, 2), "a walk")
            s.walked = (ms, objects, refused, whole, more)
        else:
            self.need(False, "a record of no kind")


def said(key):
    way, offset, shape = key
    return "%s +0x%X %s%s" % (" ".join("0x%X" % w for w in way) or "body", offset, FORMS[shape & ~WORLD],
                              " world" if shape & WORLD else "")


def height(point, first, last):
    """The middle one of its heights in a span of the file, in millimetres, and how far it went; None where it is gone."""
    seen = [p for p in [point.at(first)] if p is not None]
    seen += [p for t, p in zip(point.times, point.places) if first < t <= last and p is not None]
    if not seen:
        return None
    up = sorted(p[1] for p in seen)
    return statistics.median_low(up), up[-1] - up[0]


def main(argv):
    if len(argv) < 3 or argv[1] not in ("check", "info", "lift") or (argv[1] == "lift") != (len(argv) == 7):
        print(__doc__, file=sys.stderr)
        return 2
    with open(argv[2], "rb") as f:
        data = f.read()
    try:
        file = File(data)
    except PointsError as e:
        print("points: refused: %s" % e)
        return 1
    if argv[1] == "check":
        print("points: ok bytes=%d looks=%d bodies=%d" % (len(data), len(file.looks), len(file.subjects)))
        return 0
    if argv[1] == "info":
        print("points: bytes=%d looks=%d last_ms=%d marks=%s" % (
            len(data), len(file.looks), file.looks[-1][0] if file.looks else 0,
            " ".join("%d@%.1fs" % (m, t / 1000) for t, m in file.marks)))
        for s in file.subjects:
            w = s.walked
            print("  body %d slot %d kind %d: %s, %d ways, %d points, %d moves, %d broken" % (
                s.number, s.slot, s.kind,
                "walked at %.1fs, %d objects, %d refused, %s, %d beyond" % (
                    w[0] / 1000, w[1], w[2], ("stopped at its room", "whole", "stopped by its time")[w[3]], w[4]) if w else "not walked",
                len(s.ways), len(s.points), sum(len(p.times) for p in s.points), len(s.broken)))
        return 0
    spans = [int(float(v) * 1000) for v in argv[3:7]]
    for s in file.subjects:
        if s.slot != 0:
            continue
        rows = []
        for p in s.points:
            up, down = height(p, spans[0], spans[1]), height(p, spans[2], spans[3])
            if up and down and up[0] - down[0] >= 100:
                rows.append((up[0] - down[0], up[0], said(s.key(p))))
        print("body %d: %d places lower by a tenth of a metre or more" % (s.number, len(rows)))
        for by, up, key in sorted(rows, key=lambda r: (-r[1], r[2])):
            print("  %5d mm high, %5d lower: %s" % (up, by, key))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
