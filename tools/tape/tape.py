#!/usr/bin/env python3
"""The reader and the checker of the read round's tape (probe\\lodestar-tape.bin; the twenty-ninth round on).

The tape is written by EldenNet's read round (src/en-gal: lodestar_trial.hpp's TapeSeek gives the format). It holds,
look by look, the 32-bit fields that changed in what the round copied, with their values, after every text, the
character's name and the account id were taken out. A look reads the round's key objects and, of the rest, as many
as its time allows, in turn; each look says which targets it read. This file reads that format from its description
alone, with nothing of the round's code, so that the two can be held against each other.

    python3 -I tools/tape/tape.py check <tape>    fails (exit 1) if anything on the tape reads as text, or as the
                                                  prefix of an account id: by place and length, never by content
    python3 -I tools/tape/tape.py info <tape>     the tape's counts
    python3 -I tools/tape/tape.py spared <tape>   check, and then for each target the words spared as pointers and
                                                  the fields the layout names: counts only
    python3 -I tools/tape/tape.py field <tape> <target> <offset>
                                                  one 32-bit field of a target, look by look where it changed: its
                                                  value, or "taken" where a run of the round's text rule lay over
                                                  it (the tape then holds nothing there, which is no reading of
                                                  the game's nothing); a number of the game's state, for the
                                                  tester's PC and the review's own folder alone

The checker's rule is the round's: text is UTF-16 of three units or more with a letter among them, ASCII of six bytes
or more with three letters, eight digits on end in either, or four units or more of the far-eastern ranges or of
Hebrew, Arabic, Devanagari or Thai. (The round takes a run out whole, from the zero before it to the zero that ends
it, so that a part in a script the rule does not know goes with the part it knows.) It rebuilds each target's bytes
from the tape and tests every target after each look that changed it.

A field the tape gave up as noise keeps its last written value, so the rebuilt bytes there are older than the bytes
beside them: a mixture of two looks that the game never held at once. A run that lies over such a field is no
finding (the twenty-ninth round's tape was refused for 117 of them, every one over a stale field, and none was
left with those fields out). It is counted as `mixed` and the tape passes: each of its values went through the
round's rule in its own copy, and was tested here in the look that wrote it, the look a field turned to noise
included.

From the thirtieth round (the tape's schema 2; Engine's ruling K81, WHY§1146) two things are no text and no part of
a run. A field that the round's layout names as a number or a pointer, in a root: the tape names each once, at its
start. And a word that the rule would take out and that is a pointer: the tape says which words of a target it
spared, whenever that set changes. The checker takes both from the tape, zeroes them as the round did, and tests the
rest by the rule; and it tests each spared word itself: its upper 16 bits zero, its value a multiple of 8, and in
the game's image or in a region (address >> 32) that the tape had read a target in by then. Where that region's
number itself reads as text (it is the address's third UTF-16 unit; Engine's K82), the word must point into a page
on which the tape's records hold a target at that moment. A spared word that fails any of this is a finding.
(Whether the address read, the ruling's third condition, only the round could know.) The account id's prefix is
looked for in everything, spared or not. Standard library only.
"""
import re
import struct
import sys

MAGIC = b"ENTAPE\x00\x01"
SCHEMAS = (1, 2)
CHILD_SPAN = 0x800
(LOOK, MARK, TARGET, AT, CHANGES, RUNS, NEAR, SUMMONS, NOISY, RESTLESS, END, TOOK, STILL, STIRS, LEAN,
 READ, ARENA, KEEP, SPARED) = range(1, 20)
ACCOUNT_PREFIX = struct.pack("<I", 0x01100001)
NONE = 0xFFFF


class TapeError(Exception):
    pass


class Target:
    __slots__ = ("index", "span", "parent", "word", "root", "at", "got", "alias", "data", "noisy", "restless", "runs",
                 "moves", "spared", "keeps")

    def __init__(self, index, span, parent=NONE, word=0, root=None):
        self.index, self.span, self.parent, self.word, self.root = index, span, parent, word, root
        self.at, self.got, self.alias = 0, 0, NONE
        self.data = bytearray(span)
        self.noisy = set()
        self.restless = False
        self.runs = []
        self.moves = 0
        self.spared = ()  # the words spared as pointers, as last told
        self.keeps = []   # a root's named fields: (offset, size)


class Tape:
    """The tape's head, and its records one by one (`records()`), each applied to the targets as it is given."""

    def __init__(self, data):
        if len(data) < 40 or data[:8] != MAGIC:
            raise TapeError("not a tape: the first eight bytes are not the tape's")
        schema, head, self.image_base, self.image_size, n_roots = struct.unpack_from("<IIQQI", data, 8)
        if schema not in SCHEMAS:
            raise TapeError("the tape's schema is %d, this reader knows %s" % (schema, " and ".join(map(str, SCHEMAS))))
        self.schema = schema
        each = 32 if schema == 1 else 36
        if head != 36 + n_roots * each or head > len(data):
            raise TapeError("the tape's head does not hold its roots")
        self.roots = []
        self.targets = []
        self.arenas = set()  # the regions (address >> 32) the tape has read a target in, as told so far
        self.held = {}       # by page (address >> 12): the targets that the tape's records hold there
        for r in range(n_roots):
            kind, ident, rva, part, offset, span, depth, share = struct.unpack_from("<8I", data, 36 + r * each)
            hot = struct.unpack_from("<I", data, 36 + r * each + 32)[0] if schema >= 2 else 0
            root = {"kind": kind, "id": ident, "rva": rva, "part": part, "offset": offset, "span": span,
                    "depth": depth, "share": share, "hot": hot}
            self.roots.append(root)
            self.targets.append(Target(r, span, root=r))
        self.data = data
        self.at = head
        self.cut = False  # the tape's last record is not whole (the game was quit as it was written)
        self.lean = False  # from some look on only the core roots were followed (the tape was three quarters full)

    def records(self):
        data, i, size = self.data, self.at, len(self.data)
        targets = self.targets

        def need(n):
            if i + n > size:
                raise EOFError
        try:
            while i < size:
                kind = data[i]
                start = i
                i += 1
                if kind == LOOK or kind == MARK:
                    need(5)
                    ms, n = struct.unpack_from("<IB", data, i)
                    i += 5
                    yield (kind, ms, n)
                elif kind == TARGET:
                    need(6)
                    index, parent, word = struct.unpack_from("<HHH", data, i)
                    i += 6
                    if index != len(targets) or parent >= len(targets):
                        raise TapeError("a target out of order at byte %d" % start)
                    targets.append(Target(index, CHILD_SPAN, parent, word, targets[parent].root))
                    yield (kind, index, parent, word)
                elif kind == AT:
                    need(16)
                    k, address, got, alias = struct.unpack_from("<HQIH", data, i)
                    i += 16
                    t = self._target(k, start)
                    if address != t.at:
                        t.data[:] = bytes(t.span)
                        t.runs = []
                        t.spared = ()
                        t.moves += 1
                    self._hold(t.at, t.got, -1)
                    self._hold(address, got, 1)
                    t.at, t.got, t.alias = address, got, alias
                    yield (kind, k, address, got, alias)
                elif kind == CHANGES:
                    need(4)
                    k, n = struct.unpack_from("<HH", data, i)
                    i += 4
                    need(n * 6)
                    t = self._target(k, start)
                    changes = []
                    for c in range(n):
                        field, value = struct.unpack_from("<HI", data, i + c * 6)
                        if field * 4 + 4 > t.span:
                            raise TapeError("a field past its target at byte %d" % start)
                        t.data[field * 4:field * 4 + 4] = data[i + c * 6 + 2:i + c * 6 + 6]
                        changes.append((field, value))
                    i += n * 6
                    yield (kind, k, changes)
                elif kind == RUNS:
                    need(4)
                    k, n = struct.unpack_from("<HH", data, i)
                    i += 4
                    need(n * 5)
                    t = self._target(k, start)
                    t.runs = [struct.unpack_from("<HHB", data, i + c * 5) for c in range(n)]
                    i += n * 5
                    yield (kind, k, t.runs)
                elif kind == NEAR:
                    need(1)
                    n = data[i]
                    i += 1
                    # Schema 2: the list's distance (negative: none) and a byte of bits as well (1 on screen, 2 dead, 4
                    # summoned; since package 78: 8 the near list leaves it out, 16 the job looks for it).
                    each, shape = (24, "<QQII") if self.schema == 1 else (29, "<QQIIfB")
                    need(n * each)
                    nears = [struct.unpack_from(shape, data, i + c * each) for c in range(n)]
                    i += n * each
                    yield (kind, nears)
                elif kind == SUMMONS:
                    need(10)
                    flags, groups, count, n = struct.unpack_from("<BIIB", data, i)
                    i += 10
                    need(n * 8)
                    handles = list(struct.unpack_from("<%dQ" % n, data, i))
                    i += n * 8
                    yield (kind, flags, groups, count, handles)
                elif kind == NOISY:
                    need(4)
                    k, field = struct.unpack_from("<HH", data, i)
                    i += 4
                    self._target(k, start).noisy.add(field)
                    yield (kind, k, field)
                elif kind in (STILL, STIRS):
                    need(4)
                    k, field = struct.unpack_from("<HH", data, i)
                    i += 4
                    if field not in self._target(k, start).noisy:
                        raise TapeError("a stop or a start of a field that is no noise, at byte %d" % start)
                    yield (kind, k, field)
                elif kind == LEAN:
                    self.lean = True
                    yield (kind,)
                elif kind == READ:
                    need(2)
                    n, = struct.unpack_from("<H", data, i)
                    i += 2
                    need(n * 2)
                    seen = struct.unpack_from("<%dH" % n, data, i)
                    i += n * 2
                    if seen and max(seen) >= len(targets):
                        raise TapeError("a reading of a target that was not made, at byte %d" % start)
                    yield (kind, seen)
                elif kind == RESTLESS:
                    need(2)
                    k, = struct.unpack_from("<H", data, i)
                    i += 2
                    self._target(k, start).restless = True
                    yield (kind, k)
                elif kind == END:
                    need(5)
                    ms, why = struct.unpack_from("<IB", data, i)
                    i += 5
                    yield (kind, ms, why)
                elif kind == TOOK:
                    need(4)
                    us, = struct.unpack_from("<I", data, i)
                    i += 4
                    yield (kind, us)
                elif kind == ARENA and self.schema >= 2:
                    need(2)
                    region, = struct.unpack_from("<H", data, i)
                    i += 2
                    self.arenas.add(region)
                    yield (kind, region)
                elif kind == KEEP and self.schema >= 2:
                    need(6)
                    root, offset, length = struct.unpack_from("<HHH", data, i)
                    i += 6
                    if root >= len(self.roots) or length == 0 or offset >= self.roots[root]["span"]:
                        raise TapeError("a named field outside its root, at byte %d" % start)
                    targets[root].keeps.append((offset, min(length, self.roots[root]["span"] - offset)))
                    yield (kind, root, offset, length)
                elif kind == SPARED and self.schema >= 2:
                    need(4)
                    k, n = struct.unpack_from("<HH", data, i)
                    i += 4
                    need(n * 2)
                    t = self._target(k, start)
                    words = struct.unpack_from("<%dH" % n, data, i)
                    i += n * 2
                    if words and max(words) * 8 + 8 > t.span:
                        raise TapeError("a spared word past its target, at byte %d" % start)
                    t.spared = words
                    yield (kind, k, words)
                else:
                    raise TapeError("a record of no known kind (%d) at byte %d" % (kind, start))
        except EOFError:
            self.cut = True

    def _hold(self, at, got, by):
        if at == 0 or got == 0:
            return
        for page in range(at >> 12, ((at + got - 1) >> 12) + 1):
            n = self.held.get(page, 0) + by
            if n > 0:
                self.held[page] = n
            else:
                self.held.pop(page, None)

    def _target(self, k, start):
        if k >= len(self.targets):
            raise TapeError("a record names a target that was not made, at byte %d" % start)
        return self.targets[k]


# ---- The checker's rule, on bytes ------------------------------------------------------------------------------

def _table(pairs):
    table = bytearray(256)
    for lo, hi, code in pairs:
        for b in range(lo, hi + 1):
            table[b] = code
    return bytes(table)


_L, _D, _O, _N, _E = b"LDONE"
# By the unit's upper byte: which upper bytes belong to the group, and the class each lower byte then has.
_GROUPS = [
    (_table([(0x00, 0x00, 0xFF)]),
     _table([(0x20, 0x7E, _O), (0x30, 0x39, _D), (0x41, 0x5A, _L), (0x61, 0x7A, _L), (0xA0, 0xBF, _O),
             (0xC0, 0xFF, _L), (0x0A, 0x0A, _N)])),
    (_table([(0x01, 0x01, 0xFF), (0x04, 0x04, 0xFF)]), _table([(0x00, 0xFF, _L)])),
    (_table([(0x02, 0x02, 0xFF)]), _table([(0x00, 0x4F, _L)])),
    (_table([(0x03, 0x03, 0xFF)]), _table([(0x70, 0xFF, _L)])),
    (_table([(0x05, 0x05, 0xFF)]), _table([(0x00, 0x2F, _L), (0x90, 0xFF, _E)])),
    (_table([(0x06, 0x06, 0xFF), (0xFC, 0xFD, 0xFF)]), _table([(0x00, 0xFF, _E)])),
    (_table([(0x07, 0x07, 0xFF)]), _table([(0x50, 0x7F, _E)])),
    (_table([(0x09, 0x09, 0xFF), (0x0E, 0x0E, 0xFF)]), _table([(0x00, 0x7F, _E)])),
    (_table([(0xFB, 0xFB, 0xFF)]), _table([(0x1D, 0xFF, _E)])),
    (_table([(0xFE, 0xFE, 0xFF)]), _table([(0x70, 0xFF, _E)])),
    (_table([(0x20, 0x20, 0xFF)]), _table([(0x10, 0x27, _O), (0x30, 0x3A, _O)])),
    (_table([(0x30, 0x30, 0xFF), (0x4E, 0x9F, 0xFF), (0xAC, 0xD6, 0xFF)]), _table([(0x00, 0xFF, _E)])),
    (_table([(0xD7, 0xD7, 0xFF)]), _table([(0x00, 0xA3, _E)])),
    (_table([(0xFF, 0xFF, 0xFF)]), _table([(0x00, 0xEF, _E)])),
]
_WIDE = re.compile(rb"[LDO][LDON]*")
_WIDE_DIGITS = re.compile(rb"D{8,}")
_EAST = re.compile(rb"E{4,}")
_NARROW = re.compile(rb"[\x20-\x7E]+")
_NARROW_DIGITS = re.compile(rb"[0-9]{8,}")
_LETTERS = re.compile(rb"[A-Za-z]")


def text_unit(u):
    """Whether a region's number reads as text: a unit the rule counts as text, or two bytes of ASCII that print."""
    lo, hi = u & 0xFF, (u >> 8) & 0xFF
    return (unit_classes(struct.pack("<H", u & 0xFFFF), 0) != b"\x00" or
            (0x20 <= lo <= 0x7E and 0x20 <= hi <= 0x7E))


def unit_classes(data, parity):
    """One byte for each UTF-16 unit of `data` from `parity`: L a letter, D a digit, O other text, N a new line, E
    of the far-eastern ranges or of Hebrew, Arabic, Devanagari or Thai, and a zero byte for anything else."""
    lo, hi = bytes(data[parity::2]), bytes(data[parity + 1::2])
    n = min(len(lo), len(hi))
    if n == 0:
        return b""
    lo, hi = lo[:n], hi[:n]
    out = 0
    for mask, classes in _GROUPS:
        out |= int.from_bytes(hi.translate(mask), "little") & int.from_bytes(lo.translate(classes), "little")
    return out.to_bytes(n, "little")


def text_runs(data):
    """What in `data` reads as text by the round's rule, or as an account id's prefix: (offset, length, kind), with
    kind 0 ASCII (bytes), 1 UTF-16 (units), 2 UTF-16 of the far-eastern and the other scripts that start a run of
    their own (units), 3 the account's prefix. The round takes a run out from zero to zero, so nothing of one is
    left for this to find; what it finds is what the round's rule would have found. `whole`: the same bytes with
    what the round spared still in them, for the account's prefix, which nothing is spared from."""
    return _text_runs(data, data)


def _text_runs(data, whole):
    found = []
    data, whole = bytes(data), bytes(whole)
    at = whole.find(ACCOUNT_PREFIX)
    while at >= 0:
        found.append((at, 4, 3))
        at = whole.find(ACCOUNT_PREFIX, at + 1)
    for parity in (0, 1):
        classes = unit_classes(data, parity)
        for m in _WIDE.finditer(classes):
            run = m.group()
            if (len(run) >= 3 and b"L" in run) or _WIDE_DIGITS.search(run):
                found.append((parity + m.start() * 2, len(run), 1))
        for m in _EAST.finditer(classes):
            found.append((parity + m.start() * 2, len(m.group()), 2))
    for m in _NARROW.finditer(data):
        run = m.group()
        if (len(run) >= 6 and len(_LETTERS.findall(run)) >= 3) or _NARROW_DIGITS.search(run):
            found.append((m.start(), len(run), 0))
    return sorted(found)


def check(data, most=20, spared=None):
    """The tape's findings, each (look, target, offset, length, kind), and its counts. Kind 4: a word the tape
    spared that is no pointer by the rule. `spared`, where given, is filled by target: the most words spared in it
    at once, and its named fields."""
    tape = Tape(data)
    findings = []
    counts = {"looks": 0, "marks": 0, "changes": 0, "targets": 0, "checked": 0, "ended": False, "why": None,
              "mixed": 0, "spared_words": 0, "spared_by_page": 0, "spared_targets": 0, "kept_fields": 0, "arenas": 0}
    touched = set()
    fresh = {}  # by target: the fields that turned to noise in this look (their values are this look's still)
    most_spared = {}
    by_page = {}
    image_end = tape.image_base + tape.image_size

    def find(k, offset, length, kind):
        if len(findings) < most:
            findings.append((counts["looks"], k, offset, length, kind))
        counts["found"] = counts.get("found", 0) + 1

    def test():
        for k in sorted(touched):
            t = tape.targets[k]
            counts["checked"] += 1
            stale = t.noisy - fresh.get(k, set()) if t.noisy else None
            whole = t.data[:t.got]
            rest = whole
            if t.spared or t.keeps:
                # What the round spared is zeroed, as the round had it while its rule ran; and each spared word
                # is tested itself.
                rest = bytearray(whole)
                for offset, length in t.keeps:
                    rest[offset:offset + length] = bytes(min(length, max(0, len(rest) - offset)))
                n = 0
                for w in t.spared:
                    if w * 8 + 8 > len(rest):
                        continue
                    n += 1
                    rest[w * 8:w * 8 + 8] = bytes(8)
                most_spared[k] = max(most_spared.get(k, 0), n)
            for offset, length, kind in _text_runs(rest, whole):
                size = length * 2 if kind in (1, 2) else length
                if stale and not stale.isdisjoint(range(offset // 4, (offset + size - 1) // 4 + 1)):
                    counts["mixed"] += 1
                    continue
                find(k, offset, length, kind)
        touched.clear()
        fresh.clear()

    def test_spared(k):
        # Each spared word itself, as it stands when the tape tells the set (after that look's values).
        t = tape.targets[k]
        stale = t.noisy - fresh.get(k, set()) if t.noisy else None
        pages = 0
        for w in t.spared:
            if w * 8 + 8 > t.got:
                continue
            if stale and not stale.isdisjoint((w * 2, w * 2 + 1)):
                counts["mixed"] += 1
                continue
            value, = struct.unpack_from("<Q", t.data, w * 8)
            if value >> 48 or value % 8:
                find(k, w * 8, 8, 4)
            elif tape.image_base <= value < image_end:
                pass
            elif (value >> 32) not in tape.arenas:
                find(k, w * 8, 8, 4)
            elif text_unit(value >> 32):
                if (value >> 12) in tape.held:
                    pages += 1
                else:
                    find(k, w * 8, 8, 4)
        by_page[k] = max(by_page.get(k, 0), pages)

    for record in tape.records():
        kind = record[0]
        if kind == LOOK:
            test()
            counts["looks"] += 1
        elif kind == MARK:
            counts["marks"] += 1
        elif kind == CHANGES:
            counts["changes"] += len(record[2])
            touched.add(record[1])
        elif kind == AT:
            touched.add(record[1])
        elif kind == SPARED:
            touched.add(record[1])
            test_spared(record[1])
        elif kind == NOISY:
            fresh.setdefault(record[1], set()).add(record[2])
        elif kind == END:
            counts["ended"], counts["why"] = True, record[2]
    test()
    counts["targets"] = len(tape.targets)
    counts["roots"] = len(tape.roots)
    counts["cut"] = tape.cut
    counts["arenas"] = len(tape.arenas)
    counts["spared_words"] = sum(most_spared.values())
    counts["spared_by_page"] = sum(by_page.values())
    counts["spared_targets"] = sum(1 for n in most_spared.values() if n)
    counts["kept_fields"] = sum(len(t.keeps) for t in tape.targets)
    if spared is not None:
        for k, t in enumerate(tape.targets):
            if most_spared.get(k) or t.keeps:
                spared[k] = (most_spared.get(k, 0), by_page.get(k, 0), len(t.keeps))
    return findings, counts


def field_series(data, target, offset):
    """One 32-bit field of a target, look by look: rows of (look, ms, value, run, noise), one for each look in which
    any of the three changed. `value`: what the tape holds there, or None before the target was first read and after
    it moved. `run`: the (offset, length, kind) of a run of the round's text rule that lies over any of the field's
    four bytes in that look, or None: under a run the tape holds nothing whatever the game held, so the value is
    then no reading. `noise`: the round gave the field up as noise, and its value is its last written one."""
    if offset % 4 != 0:
        raise TapeError("a field's offset is a multiple of four")
    tape = Tape(data)
    field = offset // 4
    rows = []
    look, ms = -1, 0
    state = (None, None, False)
    told = state

    def close():
        nonlocal told
        if state != told and look >= 0:
            rows.append((look, ms) + state)
            told = state

    def over(runs):
        for at, length, kind in runs:
            size = length if kind == 0 else length * 2
            if at < offset + 4 and offset < at + size:
                return (at, length, kind)
        return None

    for record in tape.records():
        kind = record[0]
        if kind == LOOK:
            close()
            look, ms = look + 1, record[1]
        elif kind == END:
            close()
        elif kind == AT and record[1] == target:
            t = tape.targets[target]
            if offset + 4 > t.span:
                raise TapeError("a field past its target")
            if not t.runs and not any(t.data):  # a new address: nothing of the old one stands
                state = (None, None, field in t.noisy)
        elif kind == CHANGES and record[1] == target:
            for f, value in record[2]:
                if f == field:
                    state = (value, state[1], state[2])
        elif kind == RUNS and record[1] == target:
            state = (state[0], over(record[2]), state[2])
        elif kind == NOISY and record[1] == target and record[2] == field:
            state = (state[0], state[1], True)
    close()
    if target >= len(tape.targets):
        raise TapeError("no such target")
    return rows


def main(argv):
    if len(argv) == 5 and argv[1] == "field":
        try:
            with open(argv[2], "rb") as f:
                rows = field_series(f.read(), int(argv[3], 0), int(argv[4], 0))
        except (OSError, TapeError, ValueError) as e:
            print("tape: %s" % e, file=sys.stderr)
            return 1
        for look, ms, value, run, noise in rows:
            what = "not read" if value is None else "0x%08X" % value
            if run is not None:
                what = "taken (a run of the text rule at offset 0x%X, length %d, kind %d): no reading" % run
            print("tape: look %d, %d ms: %s%s" % (look, ms, what, ", given up as noise" if noise else ""))
        print("tape: %d row(s)" % len(rows))
        return 0
    if len(argv) != 3 or argv[1] not in ("check", "info", "spared"):
        print(__doc__.strip(), file=sys.stderr)
        return 2
    try:
        with open(argv[2], "rb") as f:
            data = f.read()
        table = {} if argv[1] == "spared" else None
        findings, counts = check(data, spared=table) if argv[1] != "info" else ([], None)
        if argv[1] == "info":
            tape = Tape(data)
            counts = {"looks": 0, "marks": 0, "changes": 0, "noisy": 0, "turns": 0, "restless": 0, "ended": False}
            for record in tape.records():
                kind = record[0]
                counts["looks"] += kind == LOOK
                counts["marks"] += kind == MARK
                counts["changes"] += len(record[2]) if kind == CHANGES else 0
                counts["noisy"] += kind == NOISY
                counts["turns"] += kind in (STILL, STIRS)
                counts["restless"] += kind == RESTLESS
                counts["ended"] = counts["ended"] or kind == END
            counts.update(roots=len(tape.roots), targets=len(tape.targets), cut=tape.cut, lean=tape.lean,
                          bytes=len(data))
    except (OSError, TapeError) as e:
        print("tape: %s" % e, file=sys.stderr)
        return 1
    print("tape: " + ", ".join("%s %s" % (k, int(v) if isinstance(v, bool) else v) for k, v in sorted(counts.items())))
    for k, (words, pages, fields) in sorted((table or {}).items()):
        print("tape: target %d: %d word(s) spared as pointers at the most, %d of them by a held page, %d named field(s)"
              % (k, words, pages, fields))
    for look, target, offset, length, kind in findings:
        what = ("ASCII text", "UTF-16 text", "far-eastern text", "an account id's prefix",
                "a spared word that is no pointer by the rule")[kind]
        print("tape: look %d, target %d, offset 0x%X: %s, length %d" % (look, target, offset, what, length),
              file=sys.stderr)
    if findings:
        print("tape: REFUSED: %d finding(s). Do not read this tape further." % counts.get("found", len(findings)),
              file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
