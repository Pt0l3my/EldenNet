#!/usr/bin/env python3
"""The reader and the checker of the numbers that turn with the view (probe\\lodestar-turns.bin; package 70, the compass).

The file is written by EldenNet's read round (src/en-gal: lodestar_trial.hpp's TurnSeek gives the format). It holds the
numbers behind the HUD's and the menus' pointers that were another in three directions of the view and came back with it,
the ways to them by offsets, how each went on as the view turned, and the numbers that stand still in what holds them.
This file reads that format from its description alone, with nothing of the round's code, so that the two can be held
against each other.

    python3 -I tools/tape/turns.py check <file>  fails (exit 1) if anything in the file is not what the format allows:
                                                 offsets, small numbers, a heading, and numbers a place could have
    python3 -I tools/tape/turns.py info <file>   the passes, and counts
    python3 -I tools/tape/turns.py fit <file> [least share]
                                                 the numbers that go with the heading in a line (least share: of the steps
                                                 that do, 0.8 unless told), the closest first: by how much a degree, and
                                                 after how much they begin again; numbers for the review's own folder
    python3 -I tools/tape/turns.py still <file> <node>
                                                 the numbers that stand still in an object on the way

A `way` is the root (0 the HUD's object, 1 the menus') and the words' offsets (in bytes) from it to the object, then the
number's own offset in it. A root's own object is told in parts of 2 KB; an offset in it is counted from its beginning.
Standard library only.
"""
import math
import statistics
import struct
import sys

MAGIC = b"ENTRN\x00\x00\x01"
(LOOK, PASS, NODE, NUMBER, HEADING, MOVES, ALSO, STILL) = range(1, 9)
ROOT = 0xFFFFFFFF
GONE = -1e30
STAGES, DEPTH, SPAN, HOLDER, FOLLOWED = 5, 12, 0x1000, 0x200, 8192
ROOTS, PART, PARTS = 2, 0x800, 32
FORMS = ("f32", "i32", "f64", "i16")
SIZES = (4, 4, 8, 2)


class TurnsError(Exception):
    pass


class Number:
    __slots__ = ("node", "offset", "form", "way", "read", "second", "headings", "values")

    def __init__(self, node, offset, form, way, read):
        self.node, self.offset, self.form, self.way, self.read, self.second = node, offset, form, way, read, None
        self.headings, self.values = [], []  # what it read, by the heading told last before it


class File:
    def __init__(self, data):
        self.data, self.at = data, 0
        self.looks, self.passes, self.ways, self.numbers, self.still = [], [], {}, [], {}
        self.stages = {}  # by the stage reached: when
        self.need(data[:8] == MAGIC and len(data) >= 16, "the head")
        self.at = 8
        self.need(self.take("<II") == (1, 16), "the schema")
        self.ms, self.heading = 0, -1.0
        while self.at < len(data):
            self.record()

    def need(self, ok, what):
        if not ok:
            raise TurnsError("%s, at byte %d" % (what, self.at))

    def take(self, form):
        size = struct.calcsize(form)
        self.need(self.at + size <= len(self.data), "the end of the file")
        out = struct.unpack_from(form, self.data, self.at)
        self.at += size
        return out

    def a_heading(self):
        (h,) = self.take("<f")
        self.need(h == -1.0 or 0.0 <= h <= 360.0, "a heading")
        self.heading = h

    def record(self):
        (kind,) = self.take("<B")
        if kind == LOOK:
            ms, marks, stage = self.take("<IBB")
            self.need(ms >= self.ms and stage <= STAGES, "a look")
            self.a_heading()
            self.ms = ms
            self.looks.append((ms, marks, stage, self.heading))
            self.stages.setdefault(stage, ms)
        elif kind == PASS:
            which, heading, objects, refused, go_on, more, moved = self.take("<Bf5I")
            self.need(1 <= which < STAGES and 0.0 <= heading <= 360.0, "a pass")
            self.passes.append((which, heading, objects, refused, go_on, more, moved, self.ms))
        elif kind == NODE:
            node, parent, word, depth = self.take("<IIHB")
            self.need(depth <= DEPTH and (word < ROOTS * PARTS and depth == 0 if parent == ROOT else
                                          word * 8 < SPAN and depth > 0), "a node")
            self.ways.setdefault(node, []).append((parent, word))
        elif kind == NUMBER:
            node, offset, form, way = self.take("<IHBB")
            read = self.take("<4f")
            self.need(form < len(FORMS) and way < 2 and node in self.ways and offset % SIZES[form] == 0 and
                      offset + SIZES[form] <= SPAN and len(self.numbers) < FOLLOWED, "a number's place")
            self.need(all(self.could_be(v, form) for v in read) and len(set(read[:3])) == 3, "a number that turned")
            self.numbers.append(Number(node, offset, form, bool(way), read))
        elif kind == HEADING:
            self.a_heading()
        elif kind == MOVES:
            (n,) = self.take("<H")
            for _ in range(n):
                k, v = self.take("<Hf")
                self.need(k < len(self.numbers) and (v <= GONE * 0.99 or self.could_be(v, self.numbers[k].form)), "a move")
                self.numbers[k].headings.append((self.ms, self.heading))
                self.numbers[k].values.append(None if v <= GONE * 0.99 else v)
        elif kind == ALSO:
            k, node, offset = self.take("<HIH")
            self.need(k < len(self.numbers) and node in self.ways and offset < SPAN, "a number's other object")
            self.numbers[k].second = (node, offset)
        elif kind == STILL:
            node, n = self.take("<IH")
            self.need(node in self.ways and node not in self.still, "an object that stands still")
            held = self.still.setdefault(node, [])
            for _ in range(n):
                offset, form, v = self.take("<HBi")
                self.need(form in (0, 2) and offset % SIZES[form] == 0 and offset + SIZES[form] <= HOLDER and
                          1 <= abs(v) <= 2000000, "a number that stands still")
                held.append((offset, form, v / 20))
        else:
            self.need(False, "a record of no kind")

    @staticmethod
    def could_be(v, form):
        if form == 1:
            return v == int(v) and abs(v) <= 1000000
        if form == 3:
            return v == int(v) and -32768 <= v <= 32767
        return math.isfinite(v) and (v == 0 or 0.99e-3 <= abs(v) <= 1.01e7)

    def base(self, node):
        """Where a part of a root's own object begins in it; 0 for any other object."""
        parent, word = self.ways[node][0]
        return word // ROOTS * PART if parent == ROOT else 0

    def way(self, node):
        """The root and the words' offsets from it to an object, by the first way told of each step."""
        words = []
        for _ in range(DEPTH + 1):
            parent, word = self.ways[node][0]
            if parent == ROOT:
                return (word % ROOTS,) + tuple(reversed(words))
            self.need(parent in self.ways, "a way")
            words.append(self.base(parent) + word * 8)
            node = parent
        raise TurnsError("a way without an end")


def said(file, n):
    way = file.way(n.node)
    return "%s %s +0x%X %s%s" % (("hud", "menus")[way[0]], " ".join("0x%X" % w for w in way[1:]),
                                 file.base(n.node) + n.offset, FORMS[n.form],
                                 " (by its way)" if n.way else "")


def turned(a, b):
    d = (b - a) % 360.0
    return d - 360.0 if d > 180.0 else d


def fit(n):
    """How a number goes with the heading: by how much a degree, the share of its steps that do so, how many steps, and by
    how much it jumps where it begins again (None: it never does). None where there is too little to tell."""
    steps = []
    last = None
    for (_, h), v in zip(n.headings, n.values):
        if v is None or h < 0:
            last = None
            continue
        if last is not None and 0.5 <= abs(turned(last[0], h)) <= 90:
            steps.append((turned(last[0], h), v - last[1]))
        last = (h, v)
    if len(steps) < 20:
        return None
    by = statistics.median(dv / dh for dh, dv in steps)
    if by == 0:
        return None
    good = [abs(dv - by * dh) <= max(0.15 * abs(by * dh), 1.0 if n.form in (1, 3) else 0.0) for dh, dv in steps]
    # (A view that turns fast between two looks steps by up to 90 degrees: the jump is held against the degree too.)
    jumps = [dv - by * dh for (dh, dv), ok in zip(steps, good) if not ok and
             abs(dv - by * dh) > max(3 * abs(by * dh), 10 * abs(by))]
    return by, sum(good) / len(steps), len(steps), statistics.median(abs(j) for j in jumps) if jumps else None


def main(argv):
    if len(argv) < 3 or argv[1] not in ("check", "info", "fit", "still") or len(argv) > (4 if argv[1] in ("fit", "still") else 3) \
            or (argv[1] == "still") != (len(argv) == 4 and argv[1] == "still"):
        print(__doc__, file=sys.stderr)
        return 2
    with open(argv[2], "rb") as f:
        data = f.read()
    try:
        file = File(data)
        for node in file.ways:
            file.way(node)
    except TurnsError as e:
        print("turns: refused: %s" % e)
        return 1
    if argv[1] == "check":
        print("turns: ok bytes=%d looks=%d numbers=%d" % (len(data), len(file.looks), len(file.numbers)))
        return 0
    if argv[1] == "info":
        print("turns: bytes=%d looks=%d last_ms=%d numbers=%d objects_on_the_way=%d holders=%d" % (
            len(data), len(file.looks), file.ms, len(file.numbers), len(file.ways), len(file.still)))
        print("  stages: " + " ".join("%d@%.1fs" % (s, t / 1000) for s, t in sorted(file.stages.items())))
        for which, heading, objects, refused, go_on, more, moved, ms in file.passes:
            print("  pass %d at %.1f s, heading %.1f: %d objects, %d refused, %d go on, %d beyond, %d moved" % (
                which, ms / 1000, heading, objects, refused, go_on, more, moved))
        return 0
    if argv[1] == "still":
        node = int(argv[3], 0)
        for offset, form, v in file.still.get(node, []):
            print("  +0x%X %s %.2f" % (file.base(node) + offset, FORMS[form], v))
        return 0
    least = float(argv[3]) if len(argv) == 4 else 0.8
    rows = [(f, n) for n in file.numbers for f in [fit(n)] if f and f[1] >= least]
    print("%d of %d numbers go with the heading" % (len(rows), len(file.numbers)))
    for (by, share, steps, jump), n in sorted(rows, key=lambda r: (-round(r[0][1], 2), len(file.way(r[1].node)), said(file, r[1]))):
        print("  %.2f of %d steps, %+.5g a degree%s: node %d, %s" % (
            share, steps, by, ", again after %.5g" % jump if jump else "", n.node, said(file, n)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
