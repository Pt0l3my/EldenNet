#!/usr/bin/env python3
"""The reader and the checker of the numbers that turn with the view (probe\\lodestar-turns.bin; package 70, the compass),
and of those that go with the marker of a person's list (the same file of package 73, its schema 2); and of what holds a
place on the screen, by its two numbers (package 75, its schema 3); and of a view's file that goes on with what a switch
puts away, over the same objects (its schema 4).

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
    python3 -I tools/tape/turns.py marker <file> [node]
                                                 of a list's marker: each number that went with its lines, the likeliest first,
                                                 and what it read after each press; with a node, the small numbers that
                                                 changed in that object, by the press and the second
    python3 -I tools/tape/turns.py switch <file> [node]
                                                 of a file with a switch: each number that was one thing with the HUD shown and
                                                 another with it away, with what turned with the view in the same object; and
                                                 what it read after each press; with a node as above
    python3 -I tools/tape/turns.py places <file>
                                                 of a place's file: each object that holds it, by its way, where in it and in
                                                 what form; how many numbers stand still in it, and which of them were others
                                                 at a later telling, by the press before it

Of a marker's file the headings are the lines it stood on, and the root is the menus' object alone. A pointer is told by how
far it had moved, in bytes; no address stands in the file, and no number that could be letters. Schema 5 is a marker's file
that holds the entries' own numbers as well (a shop's row, a thing's): each is told once, and `marker` prints them first.
Schema 6 is one that knew the game's table of shops: it says between which two rows the goods on the page stand, and also
holds their numbers that stood still; `marker` says of each number whether it is one of those rows or a thing. Schema 7
knew what the player carries instead: the list at first and each change of it, and beside the numbers the rows of that list
by their place and by a pointer to them; `marker` says which row's handle or number each of them is.

A `way` is the root (0 the HUD's object, 1 the menus') and the words' offsets (in bytes) from it to the object, then the
number's own offset in it. A root's own object is told in parts of 2 KB; an offset in it is counted from its beginning.
Standard library only.
"""
import math
import statistics
import struct
import sys

MAGIC = b"ENTRN\x00\x00\x01"
(LOOK, PASS, NODE, NUMBER, HEADING, MOVES, ALSO, STILL, STIRS, STANDS, PLACE, AGAIN, KEYS_TOLD, SHOP, BAG) = range(1, 16)
ROOT = 0xFFFFFFFF
GONE = -1e30
STAGES, DEPTH, SPAN, HOLDER, FOLLOWED = 5, 12, 0x1000, 0x200, 8192
ROOTS, PART, PARTS = 2, 0x800, 32
FORMS = ("f32", "i32", "f64", "i16", "u8", "ptr", "bit", "there", "key",  # from the fifth: a marker's; then two: a switch's;
         "row", "row's ptr")  # of the player's list: its place, and a pointer to it, told by the place
SIZES = (4, 4, 8, 2, 1, 8, 1, 8, 4, 4, 8)  # the ninth: an entry's own number, told by which of the file's `keys` it is, from 1
ROW, ROW_AT, ROOMS = 9, 10, 4096
KEY, LEAST_KEY, KEYS, KEYS_ONE, KEYS_MET = 8, 592, 256, 16, 1024
STILL_ONE, RUN_SPAN, LEAST_ROWS = 64, 100, 4  # of a shop's rows: the still numbers told of one object, and who he is
OF_ENTRY = (KEY, ROW, ROW_AT)
LINES, SMALL, APART = 16, 32, 0x100000
BYTES, SHARE, OTHER, NONE = range(4)
KINDS = {0: "weapons", 1: "armour", 2: "talismans", 4: "goods", 8: "ashes"}  # by a thing's four highest bits
PLACES, NEAR = 64, 64  # of a place's search: the objects told, and how far its two numbers stand apart at most
APART_BY, MOST_STANDS, BETWEEN = 1, 256, 0x4000  # of what stands: BYTES, or how far a pointer is from the next one


class TurnsError(Exception):
    pass


class Number:
    __slots__ = ("node", "offset", "form", "way", "read", "second", "headings", "values", "marks")

    def __init__(self, node, offset, form, way, read):
        self.node, self.offset, self.form, self.way, self.read, self.second = node, offset, form, way, read, None
        self.headings, self.values = [], []  # what it read, by the heading told last before it
        self.marks = []  # and by the marks passed then


class File:
    def __init__(self, data):
        self.data, self.at = data, 0
        self.looks, self.passes, self.ways, self.numbers, self.still = [], [], {}, [], {}
        self.stages = {}  # by the stage reached: when
        self.stirs = {}  # by an object on the way to a marker's: (when, marks, offset, kind, value)
        self.stirs_over = None  # when they ended, where they had half of the file's room before its end
        self.places = []  # of a place's file: (node, the first number's offset, the second's, form, unit)
        self.told = {}  # by such an object: (marks, {(offset, form): number}), each time its still numbers were told
        self.stands = {}  # by the same: (when, marks, [(offset, kind, value)]), as it was first seen and as it came back
        self.need(data[:8] == MAGIC and len(data) >= 16, "the head")
        self.at = 8
        self.schema, size = self.take("<II")
        self.need(self.schema in range(1, 8) and size == 16, "the schema")
        self.keys, self.keys_more = [], 0  # of a marker's with the entries' own numbers: these, as they were met
        self.shop = None  # the page's goods by the table of shops: first and last row, met, met beside, all rows, places
        self.bags = []  # of the player's own things: (when, marks, rows in use, whole, worn is known, [(row, was, is)])
        self.things, self.rows_had = {}, set()  # by row: (handle, number with its kind, how many, worn), now; and ever
        self.known = {}  # by a handle or a thing's number: the rows that had it
        self.lines = self.schema in (2, 5, 6, 7)  # the headings are lines: a marker's, and a switch's once its search has begun
        self.before = None  # of a file with a switch, then: the view's (numbers, still, passes)
        self.roots = ("hud", "menus") if not self.lines else ("menus", "-")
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
        self.need(h == -1.0 or (0.0 <= h <= 360.0 if not self.lines else h in range(1, LINES + 1)), "a heading")
        self.heading = h

    def record(self):
        (kind,) = self.take("<B")
        if kind == LOOK:
            ms, marks, stage = self.take("<IBB")
            self.need(ms >= self.ms and stage <= STAGES * (2 if self.schema == 4 else 1), "a look")
            self.a_heading()
            self.ms = ms
            self.looks.append((ms, marks, stage, self.heading))
            self.stages.setdefault(stage, ms)
        elif kind == PASS and self.schema != 3:
            which, heading, objects, refused, go_on, more, moved = self.take("<Bf5I")
            self.need(1 <= which < STAGES and (0.0 <= heading <= 360.0 if not self.lines else heading in range(1, LINES + 1)),
                      "a pass")
            self.passes.append((which, heading, objects, refused, go_on, more, moved, self.ms))
        elif kind == NODE:
            node, parent, word, depth = self.take("<IIHB")
            self.need(depth <= DEPTH and (word < ROOTS * PARTS and depth == 0 if parent == ROOT else
                                          word * 8 < SPAN and depth > 0), "a node")
            self.ways.setdefault(node, []).append((parent, word))
        elif kind == NUMBER and self.schema != 3:
            node, offset, form, way = self.take("<IHBB")
            read = self.take("<4f")
            forms = (0, 1, 2, 3) if not self.lines else {2: (0, 1, 2, 3, 4, 5), 5: (0, 1, 2, 3, 4, 5, KEY), 6: (0, 1, 2, 3, 4, 5, KEY),
                                                            7: (0, 1, 2, 3, 4, 5, KEY, ROW, ROW_AT)}.get(
                self.schema, (0, 1, 4, 5, 6, 7))
            self.need(form in forms and way < 2 and node in self.ways and offset % SIZES[form] == 0 and
                      offset + SIZES[form] <= SPAN and len(self.numbers) < FOLLOWED, "a number's place")
            # (Told by its bytes: round 66 had one that went from 0 to minus 0, which are the same in Python.)
            # (And a double's may differ in digits that are not kept here: round 71 had two such.)
            others = len(set(struct.pack("<f", v) for v in read))
            turned = form == 2 or (len(set(read[:3])) >= (3 if not self.lines else 1) and others > 1)
            self.need(all(self.could_be(v, form) for v in read) and (turned or self.a_still_key(form, read)) and
                      (self.before is None or read[:2] == read[2:]), "a number that turned")
            if form in OF_ENTRY:
                of = [n.node for n in self.numbers if n.form in OF_ENTRY]
                self.need(min(read) >= (form == KEY) and len(of) < KEYS and of.count(node) < KEYS_ONE + STILL_ONE * (self.schema >= 6),
                          "an entry's own number")
            self.numbers.append(Number(node, offset, form, bool(way), read))
        elif kind == HEADING:
            self.a_heading()
        elif kind == MOVES:
            (n,) = self.take("<H")
            for _ in range(n):
                k, v = self.take("<Hf")
                self.need(k < len(self.numbers) and (v <= GONE * 0.99 or self.could_be(v, self.numbers[k].form)), "a move")
                self.numbers[k].headings.append((self.ms, self.heading))
                self.numbers[k].marks.append(self.looks[-1][1] if self.looks else 0)
                self.numbers[k].values.append(None if v <= GONE * 0.99 else v)
        elif kind == ALSO:
            k, node, offset = self.take("<HIH")
            self.need(k < len(self.numbers) and node in self.ways and offset < SPAN, "a number's other object")
            self.numbers[k].second = (node, offset)
        elif kind == STILL:
            node, n = self.take("<IH")
            self.need(node in self.ways and (node not in self.still or self.schema == 3), "an object that stands still")
            held = self.still[node] = []
            for _ in range(n):
                offset, form, v = self.take("<HBi")
                self.need(form in (0, 2) and offset % SIZES[form] == 0 and offset + SIZES[form] <= HOLDER and
                          1 <= abs(v) <= 2000000, "a number that stands still")
                held.append((offset, form, v / 20))
            if self.schema == 3:
                self.need(any(p[0] == node for p in self.places), "an object that holds the place")
                self.told.setdefault(node, []).append((self.looks[-1][1], {(o, f): v for o, f, v in held}))
        elif kind == PLACE and self.schema == 3:
            node, first, second, form, unit = self.take("<IHHBB")
            self.need(node in self.ways and form < 3 and unit < 9 and (form != 1 or unit in (1, 3, 5)) and (unit < 6 or form == 0) and first != second and
                      abs(first - second) <= NEAR and max(first, second) + SIZES[form] <= SPAN + NEAR and
                      first % SIZES[form] == 0 and second % SIZES[form] == 0, "a place")
            self.places.append((node, first, second, form, unit))
            self.need(len({p[0] for p in self.places}) <= PLACES, "more objects than are told")
        elif kind == STIRS and self.lines:
            node, n = self.take("<IH")
            self.need(self.stirs_over is None, "a stir after the last")
            if (node, n) == (0xFFFFFFFF, 0):  # half of the file's room is used: the rest is the followed numbers'
                self.stirs_over = self.ms
                return
            self.need(node in self.ways and n > 0, "an object that stirs")
            for _ in range(n):
                offset, what, v = self.take("<HBI")
                self.need(offset % 4 == 0 and offset < SPAN and what <= NONE, "a stir")
                raw = struct.pack("<I", v)
                if what == BYTES:
                    self.need(max(raw) < SMALL, "a stir")
                elif what == SHARE:
                    self.need(1e-3 <= struct.unpack("<f", raw)[0] <= 1.0 and not letters(raw), "a stir")
                else:
                    self.need(v == 0, "a stir")
                self.stirs.setdefault(node, []).append((self.ms, self.looks[-1][1] if self.looks else 0, offset, what, v))
        elif kind == STANDS and self.lines:
            node, n = self.take("<IH")
            # (One more in a file of round 74's build: it looked at how many there were only before each pair of words.)
            self.need(node in self.ways and 0 < n <= MOST_STANDS + 1, "an object that stands")
            held = []
            for _ in range(n):
                offset, what, v = self.take("<HBI")
                self.need(offset % (8 if what == APART_BY else 4) == 0 and offset < SPAN and
                          (what == BYTES and 0 < max(struct.pack("<I", v)) < SMALL or
                           what == APART_BY and v % 8 == 0 and 0 < v <= BETWEEN), "what stands")
                held.append((offset, what, v))
            self.stands.setdefault(node, []).append((self.ms, self.looks[-1][1] if self.looks else 0, held))
        elif kind == AGAIN and self.schema == 4 and self.before is None:
            self.before = (self.numbers, self.still, self.passes)
            self.numbers, self.still, self.passes, self.lines = [], {}, [], True
        elif kind == KEYS_TOLD and self.schema in (5, 6, 7):
            which, v = self.take("<HI")
            if which == 0:
                self.need(self.keys_more == 0 and v > 0, "how many more places")
                self.keys_more = v
            else:
                self.need(which == len(self.keys) + 1 <= KEYS_MET and (v in self.known if v >> 31 else is_key(v, True)) and v not in self.keys, "an entry's own number")
                self.keys.append(v)
        elif kind == SHOP and self.schema == 6 and self.shop is None:
            first, last, met, beside, rows, places = self.take("<IIHHII")
            told = met >= LEAST_ROWS and met >= 2 * beside
            self.need((0 < first <= last < first + RUN_SPAN and met <= last - first + 1 if told else first == last == 0) and
                      met <= RUN_SPAN and beside <= met and met + beside <= rows and (places > 0 or met == 0), "a shop's rows")
            self.shop = (first, last, met, beside, rows, places)
        elif kind == SHOP and self.schema == 7 and self.shop is None:
            first, last, met, beside, rows, places = self.take("<IIHHII")
            self.need(first == last == beside == 0 and met <= rows <= ROOMS and (places > 0 or met == 0), "the player's rows met")
            self.shop = (first, last, met, beside, rows, places)
        elif kind == BAG and self.schema == 7:
            used, told, n = self.take("<IBH")
            self.need(used <= ROOMS and told < 4 and n <= ROOMS, "what the player carries")
            changed = []
            for _ in range(n):
                row, handle, thing, many, worn = self.take("<HIIIB")
                was, now = self.things.pop(row, None), (handle, thing, many, worn == 1) if thing else None
                self.need(row < ROOMS and worn < 2 and was != now and (thing or handle == many == worn == 0) and
                          all(row != c[0] for c in changed), "a row of what the player carries")
                changed.append((row, was, now))
                if now:
                    self.things[row] = now
                    self.rows_had.add(row)
                    for v in (handle, thing):
                        self.known.setdefault(v, set()).add(row)
            self.bags.append((self.ms, self.looks[-1][1] if self.looks else 0, used, bool(told & 1), bool(told & 2), changed))
        else:
            self.need(False, "a record of no kind")

    def a_still_key(self, form, read):
        """Whether it is a good's own number that stood still: told only where the merchant is known by his rows."""
        known = self.shop is not None and (self.shop[0] > 0 or self.schema == 7)
        return form in ((KEY, ROW_AT) if self.schema == 7 else (KEY,)) and len(set(read)) == 1 and known

    def key_is(self, v):
        """What an entry's own number is: a row of the merchant's, or a thing; of a file without his rows, "". Of the
        player's own things: whose handle or number, by the row in their list."""
        if self.schema == 7:
            rows = sorted(self.known.get(v, ()))
            held = [self.things[r] for r in rows if r in self.things]
            what = "" if not rows else "the handle" if any(v == h[0] for h in held) else "the number" if held else "once the handle or number"
            return " (%s of row%s %s)" % (what, "s" * (len(rows) > 1), " ".join(map(str, rows[:6]))) if rows else ""
        return "" if not self.shop or not self.shop[0] else " (row)" if self.shop[0] <= v <= self.shop[1] else " (thing)"

    def could_be(self, v, form):
        if self.lines:
            if form == 6:
                return abs(v) in range(1, 9)
            if form == 7:
                return v in (0, 1)
            if form == KEY:
                return v == int(v) and -1 <= v <= len(self.keys)
            if form in (ROW, ROW_AT):
                return v in self.rows_had or v == -1 and form == ROW_AT
            if form in (1, 4):
                return v == int(v) and -1 <= v < SMALL
            if form == 5:
                return v == int(v) and abs(v) <= APART
            return form != 3 and math.isfinite(v) and (v == 0 or 0.99e-3 <= abs(v) <= 1.01e7) and not (
                form == 0 and letters(struct.pack("<f", v)))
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


def is_key(v, two=False):
    """Whether it may be told as an entry's own number: a table's row, or a thing with its kind in the four highest bits.
    `two`: two letters of a byte each pass, for the writer lets them through where another line has a plain number."""
    kind, rest, units = v >> 28, v & 0xFFFFFFF, struct.unpack("<2H", struct.pack("<I", v))
    return v >= LEAST_KEY and kind in (0, 1, 2, 4) and rest < (1 << 20 if kind == 4 else 1 << 27) and not (
        all(0x20 <= u < 0x600 for u in units)) and (two and v < 0x10000 or not letters(struct.pack("<I", v).rstrip(b"\0")))


def letters(raw):
    return all(0x20 <= b < 0x7F for b in raw)


def rank(file, n):
    """How likely a marker's number is the line's own: 0 a whole number that goes by one a line, 1 a pointer that goes by the
    same step, 2 a place in the picture, 3 one line apart from the rest."""
    lines = [p[1] for p in file.passes[:4]]
    if len(lines) < 4:
        return 3
    step = (n.read[1] - n.read[0]) / (lines[1] - lines[0])
    whole = n.form in (1, 4, 5)
    if step and all(abs(n.read[i] - n.read[0] - step * (lines[i] - lines[0])) <= (0 if whole else 0.02 * abs(step)) for i in range(4)):
        return {1: 0, 4: 0, 5: 1}.get(n.form, 2)
    return 3


def stir(what, v):
    raw = struct.pack("<I", v)
    return " ".join(map(str, raw)) if what == BYTES else "%.3f" % struct.unpack("<f", raw)[0] if what == SHARE else \
        "something else" if what == OTHER else "the object is gone"


def marker(file, node=None):
    if node is not None:
        for ms, marks, held in file.stands.get(node, []):
            print("  press %d, %.1f s: %s" % (marks, ms / 1000, ", ".join("+0x%X %s" % (
                file.base(node) + offset, "%d bytes to the next" % v if what == APART_BY else stir(what, v))
                for offset, what, v in held)))
        for ms, marks, offset, what, v in file.stirs.get(node, []):
            print("  press %d, %.1f s: +0x%X %s" % (marks, ms / 1000, file.base(node) + offset, stir(what, v)))
        return
    print("%d numbers went with the marker; objects that stir: %s" % (
        len(file.numbers), " ".join("%d(%d)" % (k, len(v)) for k, v in sorted(file.stirs.items()))))
    for ms, marks, used, whole, worn, changed in file.bags:
        kinds = lambda of: ", ".join("%d %s" % (sum(is_[1] >> 28 == k for _, _, is_ in of if is_), name) for k, name in KINDS.items())
        print("  press %d, %.1f s: %d rows in use%s%s" % (marks, ms / 1000, used, "" if whole else ", not read whole",
                                                         "" if worn else ", what is worn is not known"), end="")
        if (ms, changed) == (file.bags[0][0], file.bags[0][5]):
            print(": %s; %d worn" % (kinds(changed), sum(bool(is_ and is_[3]) for _, _, is_ in changed)))
        else:
            print("".join("; row %d %s" % (row, "is free" if not is_ else "%s of %s, %d%s" % (
                "new," if not was else "%d before," % was[2], KINDS.get(is_[1] >> 28, "no kind"), is_[2], ", worn" * is_[3]))
                for row, was, is_ in changed[:12]))
    if file.shop and file.schema == 7:
        print("  %d of the %d rows are named by the page where it stands still; %d places held such numbers" % (
            file.shop[2], file.shop[4], file.shop[5]))
    elif file.shop:
        print("  the page's goods: rows %d to %d, %d met, %d of another stretch, of %d in the table; %d places held such numbers" % file.shop)
    still = lambda n: len(set(n.read)) == 1
    for n in sorted((n for n in file.numbers if n.form == KEY), key=lambda n: (still(n), len(file.way(n.node)), said(file, n))):
        own = lambda v: file.keys[int(v) - 1]
        key = lambda v: "gone" if v is None else "%d%s" % (own(v), file.key_is(own(v))) if v > 0 else "%d" % v
        print("  " + ("a good's number that stands still: " if still(n) else "an entry's own number: ") + "node %d, %s: %s; then %s" % (
            n.node, said(file, n), " ".join(map(key, n.read)),
            " ".join("%d:%s" % (m, key(v)) for m, v in list(zip(n.marks, n.values))[:24])))
    for n in sorted((n for n in file.numbers if n.form in (ROW, ROW_AT)), key=lambda n: (still(n), len(file.way(n.node)), said(file, n))):
        row = lambda v: "gone" if v is None else "none" if v < 0 else "%d%s" % (v, "(%s%s)" % (
            KINDS.get(file.things[v][1] >> 28, "no kind"), ", worn" * file.things[v][3]) if v in file.things else "")
        print("  %s: node %d, %s: %s; then %s" % ("a row that stands still" if still(n) else "the lit row", n.node, said(file, n),
                                                  " ".join(map(row, n.read)),
                                                  " ".join("%d:%s" % (m, row(v)) for m, v in list(zip(n.marks, n.values))[:24])))
    if file.keys_more:
        print("  (%d more places held such numbers)" % file.keys_more)
    for k, n in sorted(((rank(file, n), n) for n in file.numbers if n.form not in OF_ENTRY), key=lambda x: (x[0], len(file.way(x[1].node)), said(file, x[1]))):
        by = {}
        for m, v in zip(n.marks, n.values):
            by.setdefault(m, []).append("gone" if v is None else "%g" % v)
        print("  %s: node %d, %s: %s; then %s" % (
            ("by one a line", "a pointer by a step", "a place by a step", "one line apart")[k], n.node, said(file, n),
            " ".join("%g" % v for v in n.read), "; ".join("press %d: %s" % (m, " ".join(v[:12])) for m, v in sorted(by.items()))))


def switch(file):
    """The view's numbers by their objects, and beside them what the switch changed there and elsewhere."""
    turned_in = {}
    for n in file.before[0]:
        turned_in.setdefault(n.node, []).append(n)
    print("%d numbers went with the switch, %d of them in an object that holds one that turned" % (
        len(file.numbers), sum(n.node in turned_in for n in file.numbers)))
    for n in sorted(file.numbers, key=lambda n: (n.node not in turned_in, len(file.way(n.node)), said(file, n))):
        by = {}
        for m, v in zip(n.marks, n.values):
            by.setdefault(m, []).append("gone" if v is None else "%g" % v)
        print("  node %d%s, %s: %g shown, %g away; then %s" % (
            n.node, " (%d turn in it)" % len(turned_in[n.node]) if n.node in turned_in else "", said(file, n), n.read[0], n.read[1],
            "; ".join("press %d: %s" % (m, " ".join(v[:12])) for m, v in sorted(by.items()))))


def places(file):
    for node in sorted({p[0] for p in file.places}, key=lambda k: (len(file.way(k)), k)):
        way, told = file.way(node), file.told.get(node, [])
        print("node %d: %s %s, %d ways to it, told %d times" % (
            node, file.roots[way[0]], " ".join("0x%X" % w for w in way[1:]), len(file.ways[node]), len(told)))
        for _, first, second, form, unit in (p for p in file.places if p[0] == node):
            print("  +0x%X and +0x%X, %s, %s" % (file.base(node) + first, file.base(node) + second, FORMS[form],
                                                 ("pixels", "twentieths", "pixels from the corner", "twentieths from the corner",
                                                  "pixels from the upper edge", "twentieths from the upper edge",
                                                  "pixels at twice the size", "pixels from the corner, at twice the size",
                                                  "pixels from the upper edge, at twice the size")[unit]))
        if not told:
            continue
        print("  %d numbers stand in its first %d bytes" % (len(told[0][1]), HOLDER))
        for (_, was), (marks, now) in zip(told, told[1:]):
            for at in sorted(k for k in was.keys() | now.keys() if was.get(k) != now.get(k)):
                print("  after press %d: +0x%X %s %s, before it %s" % (marks, at[0], FORMS[at[1]], now.get(at), was.get(at)))


def said(file, n):
    way = file.way(n.node)
    return "%s %s +0x%X %s%s" % (file.roots[way[0]], " ".join("0x%X" % w for w in way[1:]),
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
    if len(argv) < 3 or argv[1] not in ("check", "info", "fit", "still", "marker", "places", "switch") or \
            len(argv) > (4 if argv[1] in ("fit", "still", "marker", "switch") else 3) or (argv[1] == "still") != (len(argv) == 4 and argv[1] == "still"):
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
        print("turns: ok bytes=%d looks=%d %s" % (
            len(data), len(file.looks), "places=%d" % len(file.places) if file.schema == 3 else "numbers=%d" % len(file.numbers)))
        return 0
    if argv[1] == "info":
        print("turns: bytes=%d looks=%d last_ms=%d numbers=%d objects_on_the_way=%d holders=%d" % (
            len(data), len(file.looks), file.ms, len(file.numbers), len(file.ways), len(file.still)))
        print("  stages: " + " ".join("%d@%.1fs" % (s, t / 1000) for s, t in sorted(file.stages.items())))
        for which, heading, objects, refused, go_on, more, moved, ms in (file.before[2] if file.before else []) + file.passes:
            print("  pass %d at %.1f s, heading %.1f: %d objects, %d refused, %d go on, %d beyond, %d moved" % (
                which, ms / 1000, heading, objects, refused, go_on, more, moved))
        return 0
    if argv[1] == "marker":
        if file.schema not in (2, 5, 6, 7):
            print("turns: not a marker's file")
            return 1
        marker(file, int(argv[3], 0) if len(argv) == 4 else None)
        return 0
    if argv[1] == "switch":
        if file.before is None:
            print("turns: no switch's search in the file")
            return 1
        marker(file, int(argv[3], 0)) if len(argv) == 4 else switch(file)
        return 0
    if argv[1] == "places":
        if file.schema != 3:
            print("turns: not a place's file")
            return 1
        places(file)
        return 0
    if argv[1] == "still":
        node = int(argv[3], 0)
        for offset, form, v in file.still.get(node, file.before[1].get(node, []) if file.before else []):
            print("  +0x%X %s %.2f" % (file.base(node) + offset, FORMS[form], v))
        return 0
    least = float(argv[3]) if len(argv) == 4 else 0.8
    rows = [(f, n) for n in (file.before[0] if file.before else file.numbers) for f in [fit(n)] if f and f[1] >= least]
    print("%d of %d numbers go with the heading" % (len(rows), len(file.before[0] if file.before else file.numbers)))
    for (by, share, steps, jump), n in sorted(rows, key=lambda r: (-round(r[0][1], 2), len(file.way(r[1].node)), said(file, r[1]))):
        print("  %.2f of %d steps, %+.5g a degree%s: node %d, %s" % (
            share, steps, by, ", again after %.5g" % jump if jump else "", n.node, said(file, n)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
