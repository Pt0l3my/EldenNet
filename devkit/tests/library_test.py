"""The devkit's library through its C interface (devkit/library/eldennet_devkit.h), on an invented game folder this test
writes with cli_test.py's own helpers: from C++ by library_check, which loads and lets go of it, and from Python by
ctypes, as DataPiler's helper process does. Every text has to come back as it was written, and nothing may be printed.

With --wine the Windows build's library_check runs under it, and the ctypes half is left out."""
import argparse
import collections
import ctypes
import importlib.util
import math
import os
import random
import shutil
import struct
import subprocess
import sys

OK, NOT_FOUND, MALFORMED, UNSUPPORTED, TOO_LARGE, NO_OODLE, STOPPED, WRONG_CALL = 0, 1, 4, 7, 6, 9, 10, 100
MASK = 2 ** 64 - 1
MAP, BAD_MAP, LATER_MAP, OTHER_MAP, OLDER_MAP = 60433900, 11000000, 12050000, 12060000, 12070000
ONLY_MAP, WHOLE = 0, 1                                                                  # what of a tile
FIRST, SECOND = (0xF800, 0x07E0, 0x001F, 0xFFFF), (0x8410, 0x0000, 0x4208, 0x1234)  # the colours of two tiles


def helpers():
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "cli_test.py")
    spec = importlib.util.spec_from_file_location("en_devkit_cli_test", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class About(ctypes.Structure):
    _fields_ = [("has_version", ctypes.c_uint32), ("version", ctypes.c_uint32 * 4), ("archives", ctypes.c_uint32),
                ("usable", ctypes.c_uint32), ("oodle", ctypes.c_uint32)]


class Place(ctypes.Structure):
    _fields_ = [("type", ctypes.c_uint32), ("model", ctypes.c_int32), ("entity", ctypes.c_uint32),
                ("character", ctypes.c_uint32), ("row", ctypes.c_int32), ("talk", ctypes.c_int32),
                ("position", ctypes.c_float * 3), ("turn", ctypes.c_float * 3)]


class PlaceCount(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in (
        "version", "parts", "given", "odd", "through", "models", "characters", "models_amiss", "parts_amiss", "strange")]

    def numbers(self):
        return tuple(int(getattr(self, n)) for n, _ in self._fields_)


TAKE_PLACE = ctypes.CFUNCTYPE(ctypes.c_int32, ctypes.c_void_p, ctypes.POINTER(Place))


def placement(models, parts, version=73):
    """A placement file with two lists. A part is (type, model, entity, None or (row, talk), position, turn) and, for a
    character, the groups it belongs to; without them its record has no room for any."""
    def wide(text):
        return text.encode("utf-16-le") + b"\0\0"

    turns = collections.Counter()

    def turn_of(what, type_):
        turns[what, type_] += 1
        return turns[what, type_] - 1

    def record(model):
        type_, name = model if isinstance(model, tuple) else (2, model)
        return struct.pack("<QIIQIIQ", 0x28, type_, turn_of("model", type_), 0, 1, 0, 0) + wide(name)

    def part(p):
        type_, model, entity, character, position, turn, *groups = p
        character_at = 0x108 if groups else 0xD0
        out = struct.pack("<QIIIiQ", 0xB8, 7, type_, turn_of("part", type_), model, 0) + struct.pack("<9f", *position, *turn, 1, 1, 1)
        out += bytes(0x60 - len(out)) + struct.pack("<QQ", 0xC8, character_at if character else 0)
        out += bytes(0xB8 - len(out)) + wide("part")
        out += bytes(0xC8 - len(out)) + struct.pack("<II", entity, 0)
        if groups:
            out += bytes(0xE4 - len(out)) + struct.pack("<8I", *groups[0])
            out += bytes(character_at - len(out))
        return out + (struct.pack("<IIIiiI", 0, 0, 55, *character, 0) if character else b"")

    out = bytearray(b"MSB " + struct.pack("<IIBBBB", 1, 0x10, 0, 0, 1, 0xFF))
    lists = [("MODEL_PARAM_ST", [record(m) for m in models]), ("PARTS_PARAM_ST", [part(p) for p in parts])]
    for i, (name, records) in enumerate(lists):
        at, places = len(out), []
        out += bytes(0x10 + 8 * (len(records) + 1))
        name_at = len(out)
        for piece in [wide(name), *records]:
            places.append(len(out))
            out += piece + bytes(-len(piece) % 8)
        places.append(len(out) if i == 0 else 0)
        struct.pack_into("<IIQ%dQ" % (len(records) + 1), out, at, version, len(records) + 1, name_at, *places[1:])
    return bytes(out)


class Fight(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ("what", "kind", "event", "entity", "number", "after")]


class FightCount(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in (
        "version", "events", "steps", "amiss", "shared", "shared_amiss", "given", "runs", "lost", "short_of", "odd",
        "nameless", "hidden", "falls", "cut_short")] + [("header", ctypes.c_uint32 * 16)]

    def numbers(self):
        return tuple(int(getattr(self, n)) for n, _ in self._fields_[:-1])


class Flag(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ("flag", "event", "sets", "how", "kind", "first", "last")]


class FlagCount(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in (
        "version", "events", "steps", "amiss", "shared", "shared_amiss", "given", "runs", "lost", "short_of", "odd",
        "cut_short", "alone", "ranges", "odd_ranges", "own")] + [("header", ctypes.c_uint32 * 16)]

    def numbers(self):
        return tuple(int(getattr(self, n)) for n, _ in self._fields_[:-1])


class Body(ctypes.Structure):
    _fields_ = [("entity", ctypes.c_uint32), ("row", ctypes.c_int32), ("type", ctypes.c_uint32),
                ("groups", ctypes.c_uint32 * 8)]


class BodyCount(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ("version", "characters", "given", "grouped", "cramped")]

    def numbers(self):
        return tuple(int(getattr(self, n)) for n, _ in self._fields_)


class Switch(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ("body", "event", "on", "after", "asks", "ways")] + [
        (n, ctypes.c_uint32 * 8) for n in ("flags", "set", "clear")]


class SwitchCount(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in (
        "version", "events", "steps", "amiss", "shared", "shared_amiss", "given", "runs", "lost", "short_of", "odd",
        "cut_short", "switches", "unreached", "jumps", "lost_jumps", "passed_over")] + [("header", ctypes.c_uint32 * 16)]

    def numbers(self):
        return tuple(int(getattr(self, n)) for n, _ in self._fields_[:-1])


class TalkStep(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ("talk", "step", "flag", "on", "ways", "asks", "ask", "set", "clear")]


class Set(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ("step", "flag", "event", "on", "how", "after", "ways", "asks", "ask", "set", "clear")]


class TalkFlag(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ("talk", "turn", "flag", "does")]


class TalkCount(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in (
        "files", "talks", "unread", "why", "amiss", "given", "begun", "states", "unreached", "calls", "lost", "words",
        "odd", "sets", "unsettled", "elsewhere", "cut_short")] + [
        ("takers", ctypes.c_uint32 * 24), ("odd_at", ctypes.c_uint32 * 16), ("head", ctypes.c_uint32 * 27),
        ("differs", ctypes.c_uint32 * 10), ("came_to", ctypes.c_uint32 * 6)]

    def numbers(self):
        return tuple(int(getattr(self, n)) for n, _ in self._fields_[:-5])


TAKE_TALK = ctypes.CFUNCTYPE(ctypes.c_int32, ctypes.c_void_p, ctypes.POINTER(TalkStep))
TAKE_SET = ctypes.CFUNCTYPE(ctypes.c_int32, ctypes.c_void_p, ctypes.POINTER(Set))
TAKE_TALK_FLAG = ctypes.CFUNCTYPE(ctypes.c_int32, ctypes.c_void_p, ctypes.POINTER(TalkFlag))
SETS, CLEARS_IT, ASKS = 1, 2, 3
TAKE_BODY = ctypes.CFUNCTYPE(ctypes.c_int32, ctypes.c_void_p, ctypes.POINTER(Body))
TAKE_SWITCH = ctypes.CFUNCTYPE(ctypes.c_int32, ctypes.c_void_p, ctypes.POINTER(Switch))


class Movement(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ("number", "file", "entry", "lasts", "by")]


class MovementCount(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ("binders", "split", "by_set", "unread", "why", "files", "agree", "tables",
                                               "tables_amiss", "entries", "looked", "silent")]

    def numbers(self):
        return tuple(int(getattr(self, n)) for n, _ in self._fields_)


class Turning(ctypes.Structure):
    _fields_ = [("number", ctypes.c_uint32), ("named", ctypes.c_uint32), ("says", ctypes.c_uint32),
                ("turns", ctypes.c_int32), ("moves", ctypes.c_uint32), ("lasts", ctypes.c_uint32)]


class TurningCount(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ("binders", "unread", "why", "files", "other", "still", "unclear", "read",
                                               "again", "agree", "turned")] + [
        ("to_one", ctypes.c_uint32 * 4), ("to_other", ctypes.c_uint32 * 4)]

    def numbers(self):
        return (*(int(getattr(self, n)) for n, _ in self._fields_[:-2]), *self.to_one, *self.to_other)


class Play(ctypes.Structure):
    _fields_ = [("body", ctypes.c_uint32), ("event", ctypes.c_uint32), ("bank", ctypes.c_uint32), ("kind", ctypes.c_uint32),
                ("movement", ctypes.c_int32), ("target", ctypes.c_uint32)]


class PlayCount(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in (
        "version", "events", "steps", "amiss", "shared", "shared_amiss", "given", "runs", "lost", "short_of", "odd",
        "cut_short", "played", "turned", "named")] + [("header", ctypes.c_uint32 * 16)]

    def numbers(self):
        return tuple(int(getattr(self, n)) for n, _ in self._fields_[:-1])


TAKE_MOVEMENT = ctypes.CFUNCTYPE(ctypes.c_int32, ctypes.c_void_p, ctypes.POINTER(Movement))
TAKE_TURNING = ctypes.CFUNCTYPE(ctypes.c_int32, ctypes.c_void_p, ctypes.POINTER(Turning))
TAKE_PLAY = ctypes.CFUNCTYPE(ctypes.c_int32, ctypes.c_void_p, ctypes.POINTER(Play))
SOMETHING = 2                                                # what an event waited for
TAKE_FLAG = ctypes.CFUNCTYPE(ctypes.c_int32, ctypes.c_void_p, ctypes.POINTER(Flag))
ALONE, RANGE, ONE_OF_RANGE = 1, 2, 3
TAKE_FIGHT = ctypes.CFUNCTYPE(ctypes.c_int32, ctypes.c_void_p, ctypes.POINTER(Fight))
BAR, FALL, NO_MAP = 1, 2, 0x7FFFFFFF


def script(events):
    """An event script. An event is (number, steps, puts), a step (bank, kind, its numbers as they stand in the file), a
    put (the step it goes into, to which place, from which, how many bytes)."""
    steps = [s for _, all_, _ in events for s in all_]
    puts = [p for _, _, all_ in events for p in all_]
    data = b"".join(s[2] for s in steps)
    at = 0x90
    places = []
    for size in (0x30 * len(events), 0x20 * len(steps), 0, 0, 0x20 * len(puts), 0, len(data), 0):
        places.append(at)
        at += size
    counts = (len(events), len(steps), 0, 0, len(puts), 0, len(data), 0)
    out = b"EVD\0" + struct.pack("<BBBBII", 0, 0xFF, 1, 0xFF, 0xCD, at)
    out += b"".join(struct.pack("<QQ", *x) for x in zip(counts, places))
    step = put = 0
    for number, steps_, puts_ in events:
        out += struct.pack("<QQQQQII", number, len(steps_), 0x20 * step, len(puts_), 0x20 * put if puts_ else MASK, 0, 0)
        step, put = step + len(steps_), put + len(puts_)
    at = 0
    for bank, kind, numbers in steps:
        out += struct.pack("<IIQIIQ", bank, kind, len(numbers), at if numbers else 0xFFFFFFFF, 0, MASK)
        at += len(numbers)
    return out + b"".join(struct.pack("<QQQII", *p, 0) for p in puts) + data


# The map's first event starts one of its own, which shows a bar, and one that every map shares, which settles the death
# of the character it is handed and sets a flag of the same number before it, and one of its own after it, which it takes
# back at last with every flag around it.
SCRIPT = [(0, [(2000, 0, struct.pack("<3I", 0, 50, 800)), (2000, 6, struct.pack("<3I", 0, 90_000_100, 800)),
               (2000, 0, struct.pack("<2I", 0, 51))], []),
          (50, [(1001, 0, bytes(4)), (2003, 11, struct.pack("<IIII", 1, 9, 0, 904_000_001)),
                (2003, 11, struct.pack("<IIII", 0, 9, 0, 904_000_001))], [(1, 4, 0, 4), (2, 4, 0, 4)])]
SHARED = [(90_000_100, [(2003, 66, struct.pack("<III", 0, 1, 1)), (2003, 12, struct.pack("<II", 1, 0)),
                        (2003, 69, struct.pack("<III", 0, 9_100, 1)),
                        (2003, 22, struct.pack("<III", 9_050, 9_200, 0))], [(0, 4, 0, 4), (1, 0, 0, 4)])]
FOUGHT = [(BAR, 11, 50, 800, 904_000_001, 0), (FALL, 66, 90_000_100, 800, 800, 0), (FALL, 69, 90_000_100, 800, 9_100, 1)]
FOUGHT_COUNTS = (0xCD, 2, 6, 0, OK, 0, 3, 3, 1, 0, 0, 0, 1, 1, 0)
FLAGGED = [(800, 90_000_100, 1, ALONE, 66, 800, 800), (9_100, 90_000_100, 1, ALONE, 69, 9_100, 9_100),
           (9_100, 90_000_100, 0, RANGE, 22, 9_050, 9_200)]
FLAGGED_COUNTS = (0xCD, 2, 6, 0, OK, 0, 3, 3, 1, 0, 0, 0, 2, 1, 0, 1)

# A map's script that keeps a body away until a flag is set, and a group of bodies once ten are.
SWITCH_MAP = 12080000
def body_step(number, on):
    return 2004, 5, struct.pack("<IB3x", number, on)
GROUPS = (70_001, 0, 0, 0, 0, 0, 0, 70_002)
SWITCHING = [(0, [(2000, 0, struct.pack("<2I", 0, 60)), (2000, 0, struct.pack("<2I", 0, 61))], []),
             (60, [body_step(12_080_700, 0), (1003, 0, struct.pack("<BB2xI", 1, 0, 3_443)),
                   (1003, 2, struct.pack("<BBBxI", 1, 1, 0, 3_463)), body_step(12_080_700, 1), body_step(1, 1),
                   (2003, 66, struct.pack("<III", 0, 3_500, 1))], []),
             (61, [*[(1003, 2, struct.pack("<BBBxI", 1, 0, 0, 5_000 + i)) for i in range(9)], body_step(70_002, 0),
                   (2003, 22, struct.pack("<III", 3_490, 3_510, 0))], [])]

# A map's script that has a body play a movement and turn to another with one, and has somebody else play it.
PLAY_MAP = 12_110_000
PLAYING = [(0, [(2003, 18, struct.pack("<Ii3Bx", 12_110_700, 90_100, 1, 0, 0)), (2003, 18, struct.pack("<Ii3Bx", 5, 5_010, 1, 0, 0)),
                (2004, 14, struct.pack("<IIi4x", 12_110_700, 10_000, 5_010)), (2004, 14, struct.pack("<IIi4x", 12_110_700, 9, -1)),
                (2009, 1, struct.pack("<II", 5_010, 12_110_700)), (2003, 18, struct.pack("<I", 12_110_700))], [])]
PLAYED = [(12_110_700, 0, 2003, 18, 90_100, 0), (12_110_700, 0, 2004, 14, 5_010, 10_000), (12_110_700, 0, 2004, 14, -1, 9),
          (12_110_700, 0, 2009, 1, 5_010, 0)]
PLAY_COUNTS = (0xCD, 1, 6, 0, OK, 0, 4, 1, 0, 0, 1, 0, 2, 2, 2)


def movement(pictures):
    """A movement's file: its length alone, thirty pictures a second."""
    block = 255 / 30
    return bytes(32) + struct.pack("<4I3f", pictures, 1, 256, 0, block, 1 / block, 1 / 30) + bytes(16)


def way(degrees, metres, seconds):
    """A movement's file with the way of the whole body alone: so far round and so far ahead in two even steps."""
    def box(name, inner):
        return struct.pack(">I", 8 + len(inner)) + name + inner

    data = struct.pack("<8f", 0, 1, 0, 0, 0, 0, 1, 0) + struct.pack("<f4xQ", seconds, 1)
    moments = b"".join(struct.pack("<4f", 0, 0, metres * i / 2, math.radians(degrees) * i / 2) for i in range(3))
    data += bytes(64 - len(data)) + moments + movement(round(seconds * 30) + 1)
    return box(b"TAG0", box(b"DATA", data) + box(b"INDX", box(b"ITEM", bytes(12) + struct.pack("<3I", 1, 64, 3))))


def movement_table(entries):
    """Entries of (number, kind, whether it takes another's, the other)."""
    at = 0x80 + 16 * len(entries)
    out = b"TAE \0\0\0\xff" + struct.pack("<II", 0x1000D, at + 80 * len(entries)) + bytes(16) + struct.pack("<Q", 0x50)
    out += bytes(0x50 - len(out)) + struct.pack("<IIQ", 1, len(entries), 0x80)
    out += bytes(0x80 - len(out)) + b"".join(struct.pack("<QQ", e[0], at + 80 * i) for i, e in enumerate(entries))
    for i, (_, kind, takes, other) in enumerate(entries):
        says = at + 80 * i + 48
        out += struct.pack("<4Q4I", 0, 0, 0, says, 0, 0, 0, 0) + struct.pack("<QQQ", kind, says + 16, 4)
        out += struct.pack("<BBBBI", 0, takes, 0, 0, other) if kind == 0 else struct.pack("<II", other, 0)
    return out


MOVEMENT_FILES = {
    "/chr/c0010.anibnd.dcx": [("x\\a00.tae", movement_table([(5_010, 0, 0, 0), (5_011, 0, 1, 5_020), (5_012, 1, 0, 5_010)])),
                              ("x\\a000_005010.hkx", movement(31)), ("x\\b.tae", b"TAE "), ("x\\a000_005013.hkx", bytes(99))],
    "/chr/c0010_div00.anibnd.dcx": [("x\\a000_005020.hkx", movement(61))],
    "/chr/c0011.anibnd.dcx": [("x\\a000_005010.hkx", way(90, 0.25, 1)), ("x\\a000_005011.hkx", way(-180, 0, 2)),
                              ("x\\a000_005012.hkx", way(180, 2, 1)), ("x\\a000_005013.hkx", movement(31)),
                              ("x\\a012_005010.hkx", way(45, 0, 1))]}
MOVED = [(5_010, 1, 1, 1_000, 0), (5_011, 0, 2, 2_000, 1), (5_012, 0, 3, 1_000, 1), (5_013, 1, 0, 0, 0), (5_014, 0, 0, 0, 0)]
MOVED_COUNTS = (2, 1, 0, 0, OK, 3, 0, 2, 1, 3, 4, 1)
TURNED = [(5_012, 1, 2, 1_800, 2_000, 1_000), (5_013, 1, 4, 0, 0, 0), (5_014, 1, 0, 0, 0, 0), (5_010, 0, 2, 900, 250, 1_000),
          (5_011, 0, 2, -1_800, 0, 2_000), (12_005_010, 0, 2, 450, 0, 1_000)]
TURNED_COUNTS = (1, 0, OK, 5, 1, 0, 0, 4, 0, 4, 4, 1, 1, 0, 0, 0, 0, 0, 1)

NONE8 = (0,) * 8
SWITCHED = [(12_080_700, 60, 0, 0, 0, 1, NONE8, NONE8, NONE8),
            (12_080_700, 60, 1, SOMETHING, 2, 1, (3_443, 3_463, *NONE8[2:]), (1, *NONE8[1:]), (0, 1, *NONE8[2:])),
            (70_002, 61, 0, 0, 9, 0, NONE8, NONE8, NONE8)]
SWITCH_COUNTS = (0xCD, 3, 19, 0, OK, 0, 3, 3, 0, 0, 0, 0, 4, 0, 10, 0, 0)

# What the same script asks before it sets a flag, or takes it back; and the map's before, which asks nothing.
SET_ASKS = [(1, 3_500, 60, 1, ALONE, SOMETHING, 1, 2, 3_443, 1, 0), (1, 3_500, 60, 1, ALONE, SOMETHING, 1, 2, 3_463, 0, 1),
            (2, 3_500, 61, 0, RANGE, 0, 0, 0x7FFFFFFF, 0, 0, 0)]
SET = [(1, 800, 90_000_100, 1, ALONE, 0, 1, 0, 0, 0, 0), (2, 9_100, 90_000_100, 1, ALONE, 0, 1, 0, 0, 0, 0),
       (3, 9_100, 90_000_100, 0, RANGE, 0, 1, 0, 0, 0, 0)]
SET_COUNTS = (*FLAGGED_COUNTS[:12], 3, 0, 0, 0, 0)


def plain(n):
    return bytes([n + 64]) if -64 <= n < 64 else b"\x82" + struct.pack("<i", n)


def is_set(n):
    return plain(15) + plain(n) + b"\x85"


def stated(file, at, number):
    return file[:at] + struct.pack("<I", number) + file[at + 4:]


def talk_script(states):
    """A talk script of one machine. A state is (branches, calls as it begins), a branch (words, the state it goes to), a
    call (bank, kind, its numbers' words)."""
    branches = [b for bs, _ in states for b in bs]
    calls = [c for _, cs in states for c in cs]
    numbers = [n + b"\xa1" for _, _, ns in calls for n in ns]
    sizes, counts = (0x48, 0x20, 0x48, 0x38, 0x18, 0x10), (1, 1, len(states), len(branches), len(calls), len(numbers))
    at = [0]
    for size, count in zip(sizes, counts):
        at.append(at[-1] + size * count)
    words_at = at[6] + 8 * len(branches)
    words, spoken = b"", []
    for w in numbers + [w + b"\xa1" for w, _ in branches]:
        spoken.append((words_at + len(words), len(w)))
        words += w
    end = words_at + len(words)

    def run(table, first, count):
        return struct.pack("<qq", at[table] + sizes[table] * first if count else -1, count)

    out = b"fsSL" + struct.pack("<6I", 1, 3, 3, 0x54, end, 6)
    out += b"".join(struct.pack("<II", s, n) for s, n in zip(sizes, counts)) + struct.pack("<III", at[6], len(branches), end)
    out += bytes(0x6C - len(out))
    out += struct.pack("<6I", 1, 7, 8, 9, 10, 0) + run(1, 0, 1) + struct.pack("<QQQQ", end, 0, 0, 0)
    out += struct.pack("<Q", 1) + run(2, 0, len(states)) + struct.pack("<Q", at[2])
    branch = call = number = 0
    for i, (bs, cs) in enumerate(states):
        out += struct.pack("<Qqq", i, at[6] + 8 * branch if bs else -1, len(bs)) + run(4, call, len(cs)) + run(4, 0, 0) * 2
        branch, call = branch + len(bs), call + len(cs)
    for i, (_, to) in enumerate(branches):
        out += struct.pack("<Q", at[2] + 0x48 * to) + run(4, 0, 0) * 2 + struct.pack("<QQ", *spoken[len(numbers) + i])
    for bank, kind, ns in calls:
        out += struct.pack("<ii", bank, kind) + run(5, number, len(ns))
        number += len(ns)
    out += b"".join(struct.pack("<QQ", *s) for s in spoken[:len(numbers)])
    return out + struct.pack("<%dQ" % len(branches), *(at[3] + 0x38 * i for i in range(len(branches)))) + words


# A talk that sets 3463 once 3443 is set and 3453 isn't, or once 3473 is, and clears 3483 with nothing asked; one that asks
# nine before it sets it, or eight and 3463 itself; and files that hold none.
def set_flag(n, on):
    return 1, 11, (plain(n), plain(on))
SEVERAL = [([(is_set(3_443), 1), (is_set(3_473), 2), (plain(1), 3)], []), ([(is_set(3_453), 3), (plain(1), 2)], []),
           ([], [set_flag(3_463, 1), set_flag(5, 1)]), ([], [])]
CLEARS = [([], [set_flag(3_483, 0), (1, 47, (plain(3_483),)), (9, 3, (b"\xff",))])]
ASKS_NINE = [([(is_set(n), i + 1)], []) for i, n in enumerate((3_463, *range(6_001, 6_009)))] + [([], [set_flag(3_463, 0)])]
TALKS = [(712_000_001, 0, 0, 0, 0, 0, 0, 0, 0), (712_000_001, 1, 3_463, 1, 2, 3, 3_443, 2, 1), (712_000_001, 1, 3_463, 1, 2, 3, 3_453, 0, 2),
         (712_000_001, 1, 3_463, 1, 2, 3, 3_473, 1, 0), (712_000_003, 0, 0, 0, 0, 0, 0, 0, 0),
         (712_000_003, 1, 3_483, 0, 1, 0, 0, 0, 0), (712_000_004, 0, 0, 0, 0, 0, 0, 0, 0),
         (712_000_004, 1, 3_463, 0, 0, 0x7FFFFFFF, 0, 0, 0)]

# Every flag of two of them.
TALK_FLAGS = [(712_000_001, 0, 0, 0), (712_000_001, 1, 3_443, ASKS), (712_000_001, 2, 3_473, ASKS), (712_000_001, 3, 3_453, ASKS),
              (712_000_001, 4, 3_463, SETS), (712_000_001, 5, 5, SETS), (712_000_003, 0, 0, 0), (712_000_003, 1, 3_483, CLEARS_IT),
              (712_000_004, 0, 0, 0)]


class Mask(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ("sheet", "level", "column", "row", "exists", "pieces")]


class MaskCount(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ("sheets", "refused", "why", "given")]


class Form(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ("format", "code", "width", "height", "levels", "images")]


class FormCount(ctypes.Structure):
    _fields_ = [("largest", ctypes.c_uint64), ("places", ctypes.c_uint32 * 3)] + [(n, ctypes.c_uint32) for n in (
        "packs", "numbers", "others", "opened", "unread", "why", "images", "odd", "odd_why", "forms", "unused")]

    def numbers_(self):
        return (list(self.places), *(getattr(self, n) for n, _ in self._fields_[2:-1]))


TAKE_FORM = ctypes.CFUNCTYPE(ctypes.c_int32, ctypes.c_void_p, ctypes.POINTER(Form))
ICONS, CHARACTERS = 0, 1
# Of the invented icons, and of the characters' images: (format, code, width, height, levels, images)
ICON_FORMS = [(1, 0, 8, 8, 1, 2), (1, 0, 16, 4, 1, 1)]
CHARACTER_FORMS = [(1, 0, 8, 8, 1, 2)]


class Picture(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ("width", "height", "bytes", "seen")]


TAKE_MASK = ctypes.CFUNCTYPE(ctypes.c_int32, ctypes.c_void_p, ctypes.POINTER(Mask))


class Pieces(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in (
        "maps", "maps_refused", "pieces", "pieces_refused", "meshes_refused", "placed", "left_out", "why")]

    def numbers(self):
        return tuple(int(getattr(self, n)) for n, _ in self._fields_)


class Land(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ("side", "bytes", "from_squares", "from_afar", "from_maps", "slabs",
                                                   "slab_samples", "specks", "marks", "filled", "sloped",
                                                   "cut_short", "area")] + [
        ("west", ctypes.c_int32), ("north", ctypes.c_int32), ("squares", Pieces), ("afar", Pieces)]


class Put(ctypes.Structure):
    _fields_ = [("x", ctypes.c_double), ("y", ctypes.c_double), ("z", ctypes.c_double), ("map", ctypes.c_uint32),
                ("unused", ctypes.c_uint32)]


class TileGround(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ("squares", "afar", "maps", "none")]


class Cell(ctypes.Structure):
    _fields_ = [("row", ctypes.c_int16), ("column", ctypes.c_int16), ("height", ctypes.c_float)]


class Cave(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in (
        "cells", "seeds", "standing", "on_top", "other_way", "against_the_clock", "layers", "reached", "backdrops",
        "coarse", "widest", "narrowest_backdrop", "cut_short", "turned", "tilted")] + [
        ("pieces", Pieces)]

    def numbers(self):
        return tuple(int(getattr(self, n)) for n, _ in self._fields_[:-1])


def shape(pieces, worn=None, bare=()):
    """A model's file, of pieces that are each its corners and its triangles' numbers of them. `worn`: the name of the one
    material that all of them have but those numbered in `bare`; each corner then lies in a picture where its own first two
    numbers say."""
    count, data, meshes, sets, buffers = len(pieces), b"", b"", b"", b""
    each, materials = 16 if worn else 12, 1 if worn else 0
    # behind the material, the meshes, their sets, their corners, and the one layout
    lists = 0x80 + 32 * materials + (48 + 32 + 32) * count + 16
    for i, (corners, numbers) in enumerate(pieces):
        at = len(data)
        data += b"".join(struct.pack("<3f", *c) + (struct.pack("<2h", int(c[0] * 2048), int(c[1] * 2048)) if worn else b"")
                         for c in corners)
        meshes += struct.pack("<II24x", 0, 9 if i in bare else 0) + struct.pack("<4I", 1, lists + 8 * i, 1, lists + 8 * i + 4)
        sets += struct.pack("<IBBHII4I", 0, 0, 1, 0, len(numbers), len(data), 12, 0, 16, 0)
        buffers += struct.pack("<8I", i, 0, each, len(corners), 0, 0, each * len(corners), at)
        data += struct.pack("<%dH" % len(numbers), *numbers)
        data += bytes(-len(data) % 16)
    name = (worn or "").encode("utf-16-le") + b"\0\0" if worn else b""
    names_at = lists + 8 * count + 20 * (1 + materials)
    start = names_at + len(name)
    start += -start % 16
    head = b"FLVER\0L\0" + struct.pack("<II", 0x2001A, start) + struct.pack("<6I", len(data), 0, materials, 0, count, count)
    head += struct.pack("<6f", *(0.0,) * 6) + bytes(8) + struct.pack("<BBHI", 16, 1, 0, 0)
    head = (head + struct.pack("<III", count, 1, 0)).ljust(0x80, b"\0")
    head += struct.pack("<8I", 0, names_at, 0, 0, 0, 0, 0, 0) * materials + meshes + sets + buffers
    head += struct.pack("<4I", 1 + materials, 0, 0, lists + 8 * count)
    head += b"".join(struct.pack("<II", i, i) for i in range(count)) + struct.pack("<5I", 0, 0, 2, 0, 0)
    head += struct.pack("<5I", 0, 12, 0x15, 5, 0) * materials + name
    return head.ljust(start, b"\0") + data


def material(pictures):
    """A material's file: its pictures, each a kind and a path."""
    at, names, records = 56 + 48 * len(pictures), b"", b""
    for pair in pictures:
        places = []
        for word in pair:
            places.append(at + len(names))
            names += word.encode("utf-16-le") + b"\0\0"
        records += struct.pack("<QQIff20x", *places, 5, 1.0, 1.0)
    return b"MAB\0" + struct.pack("<IQQIII20x", 2, 0, 0, 77, 0, len(pictures)) + records + names


def level(low, high, height, climb=0.0, worn=None):
    """A model's file: one rectangle from `low` to `high`, both east and north, its corners against the clock; level, or
    climbing eastwards by `climb` for each metre."""
    corners = [(low[0], low[1]), (high[0], low[1]), (high[0], high[1]), (low[0], high[1])]
    return shape([([(x, height + x * climb, z) for x, z in corners], [0, 1, 2, 0, 2, 3])], worn)


def masks_of(rows):
    """A sheet's list of masks: (level, column, row, exists, pieces) each."""
    return ("<MapTileMaskList id=\"0\">\r\n" + "".join(
        "<MapTileMask exists=\"%d\" id=\"%d\" mask=\"%d\" />\r\n" % (e, 10000 * l + 100 * c + r, p)
        for l, c, r, e, p in rows) + "</MapTileMaskList>").encode()


def split_binder(files):
    """A binder in two files, as binder() of cli_test.py writes one."""
    record, names, second = 0x24, b"", bytearray(b"BDF4".ljust(0x10, b"\0") + b"\x30".ljust(0x20, b"\0"))
    names_at, records = 0x40 + record * len(files), b""
    for i, (name, content) in enumerate(files):
        records += struct.pack("<B3xiQQIiI", 0x02, -1, len(content), len(content), len(second), i,
                               names_at + len(names))
        names += name.encode("utf-16-le") + b"\0\0"
        second += content + bytes(-len(content) % 16)
    head = b"BHF4" + struct.pack("<8BIQ", 0, 0, 0, 0, 0, 0, 1, 0, len(files), 0x40)
    head += b"INVENTED" + struct.pack("<QQ", record, 0) + bytes([1, 0x74, 0, 0]) + bytes(12)
    return head + records + names, bytes(second)


def tile(colours, wide=2):
    """A tile's file: a texture pack of one BC1 image, `wide` blocks across, each block of one 16-bit colour."""
    dds = b"DDS " + struct.pack("<7I", 124, 0x1007, 4 * (len(colours) // wide), 4 * wide, 0, 0, 1) + bytes(44)
    dds += struct.pack("<II4s5I", 32, 4, b"DXT1", 0, 0, 0, 0, 0) + struct.pack("<5I", 0x1000, 0, 0, 0, 0)
    dds += b"".join(struct.pack("<HHI", c, 0, 0) for c in colours)
    name = "tile".encode("utf-16-le") + b"\0\0"
    head = b"TPF\0" + struct.pack("<IIBBBB", len(dds), 1, 0, 3, 1, 0)
    return head + struct.pack("<IIBBBBII", 36 + len(name), len(dds), 0, 0, 1, 0, 36, 0) + name + dds


def pixels_of(colours, wide=2):
    """The pixels of tile(colours): red, green, blue and alpha."""
    def plain(c):
        return bytes([((c >> 11) * 255 * 2 + 31) // 62, ((c >> 5 & 63) * 255 * 2 + 63) // 126,
                      ((c & 31) * 255 * 2 + 31) // 62, 255])
    out = b""
    for down in range(0, len(colours), wide):
        out += b"".join(plain(c) * 4 for c in colours[down:down + wide]) * 4
    return out


class Count(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ("tables", "refused", "why", "numbers", "texts")]


class Room(ctypes.Structure):
    _fields_ = [("at", ctypes.c_void_p), ("bytes", ctypes.c_uint64), ("used", ctypes.c_uint64),
                ("record", ctypes.c_uint32), ("zero", ctypes.c_uint32)]


TAKE = ctypes.CFUNCTYPE(ctypes.c_int32, ctypes.c_void_p, ctypes.c_uint32, ctypes.c_int32, ctypes.c_void_p,
                        ctypes.c_uint32)


def load(path):
    lib = ctypes.CDLL(path)
    lib.en_dk_abi.restype = ctypes.c_uint32
    lib.en_dk_label.restype = ctypes.c_char_p
    lib.en_dk_open.argtypes = [ctypes.c_char_p, ctypes.POINTER(ctypes.c_void_p), ctypes.POINTER(About)]
    lib.en_dk_keep.argtypes = [ctypes.c_void_p, ctypes.c_void_p]
    lib.en_dk_there.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.POINTER(ctypes.c_uint32), ctypes.c_uint32,
                                ctypes.c_void_p]
    lib.en_dk_open_again.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_void_p)]
    lib.en_dk_close.argtypes, lib.en_dk_close.restype = [ctypes.c_void_p], None
    lib.en_dk_text.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_uint32, ctypes.c_uint32, TAKE,
                               ctypes.c_void_p, ctypes.POINTER(Count)]
    lib.en_dk_places.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_uint32, TAKE_PLACE, ctypes.c_void_p,
                                 ctypes.POINTER(PlaceCount)]
    lib.en_dk_masks.argtypes = [ctypes.c_void_p, TAKE_MASK, ctypes.c_void_p, ctypes.POINTER(MaskCount)]
    lib.en_dk_forms.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_uint32, TAKE_FORM, ctypes.c_void_p,
                                ctypes.POINTER(FormCount)]
    lib.en_dk_tile.argtypes = [ctypes.c_void_p, *[ctypes.c_uint32] * 7, ctypes.c_void_p, ctypes.c_uint32,
                               ctypes.POINTER(Picture)]
    lib.en_dk_heights.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_uint32, ctypes.POINTER(Put),
                                  ctypes.c_uint32, ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p,
                                  ctypes.POINTER(TileGround), ctypes.POINTER(Cave), ctypes.POINTER(Land)]
    lib.en_dk_cave_floor.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.POINTER(Cell), ctypes.c_uint32,
                                     ctypes.POINTER(Cave)]
    lib.en_dk_fights.argtypes = [ctypes.c_void_p, ctypes.c_uint32, TAKE_FIGHT, ctypes.c_void_p,
                                 ctypes.POINTER(FightCount)]
    lib.en_dk_flags.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p, ctypes.c_uint32, TAKE_FLAG,
                                ctypes.c_void_p, ctypes.POINTER(FlagCount)]
    lib.en_dk_bodies.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p, ctypes.c_uint32, TAKE_BODY,
                                 ctypes.c_void_p, ctypes.POINTER(BodyCount)]
    lib.en_dk_switches.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p, ctypes.c_uint32, TAKE_SWITCH,
                                   ctypes.c_void_p, ctypes.POINTER(SwitchCount)]
    lib.en_dk_movements.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p, ctypes.c_uint32, TAKE_MOVEMENT,
                                    ctypes.c_void_p, ctypes.POINTER(MovementCount)]
    lib.en_dk_turnings.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p, ctypes.c_uint32, TAKE_TURNING,
                                   ctypes.c_void_p, ctypes.POINTER(TurningCount)]
    lib.en_dk_plays.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p,
                                ctypes.c_uint32, TAKE_PLAY, ctypes.c_void_p, ctypes.POINTER(PlayCount)]
    lib.en_dk_talks.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p, ctypes.c_uint32, ctypes.c_uint32,
                                TAKE_TALK, ctypes.c_void_p, ctypes.POINTER(TalkCount)]
    lib.en_dk_sets.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p, ctypes.c_uint32, TAKE_SET,
                               ctypes.c_void_p, ctypes.POINTER(SwitchCount)]
    lib.en_dk_talk_flags.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_void_p, ctypes.c_uint32, TAKE_TALK_FLAG,
                                     ctypes.c_void_p, ctypes.POINTER(TalkCount)]
    for call in (lib.en_dk_count_talks, lib.en_dk_count_voices, lib.en_dk_count_speakers):
        call.argtypes = [ctypes.c_void_p, ctypes.POINTER(CountAsk), TAKE_TALLY, ctypes.c_void_p]
    lib.en_dk_count_models.argtypes = lib.en_dk_count_colours.argtypes = [ctypes.c_void_p, ctypes.c_uint32, TAKE_TALLY,
                                                                          ctypes.c_void_p]
    lib.en_dk_named_steps.restype = ctypes.c_int32
    lib.en_dk_named_steps.argtypes = [ctypes.c_void_p, ctypes.POINTER(CountAsk), ctypes.POINTER(StepKind), ctypes.c_uint32,
                                      TAKE_STEP, ctypes.c_void_p, ctypes.POINTER(NamedCount)]
    lib.en_dk_talk_ways.restype = ctypes.c_int32
    lib.en_dk_talk_ways.argtypes = [ctypes.c_void_p, ctypes.POINTER(CountAsk), ctypes.POINTER(WaysAsk), TAKE_WAY,
                                    ctypes.c_void_p, ctypes.POINTER(WayCount)]
    return lib


class Tally(ctypes.Structure):
    _fields_ = [("what", ctypes.c_uint32), ("of", ctypes.c_int32 * 4), ("n", ctypes.c_uint32 * 6)]


class Line(ctypes.Structure):
    _fields_ = [("row", ctypes.c_int32), ("voices", ctypes.c_int32 * 2)]


class PersonTalk(ctypes.Structure):
    _fields_ = [("person", ctypes.c_uint32), ("talk", ctypes.c_uint32)]


class CountAsk(ctypes.Structure):
    _fields_ = [("maps", ctypes.POINTER(ctypes.c_uint32)), ("lines", ctypes.POINTER(Line)),
                ("texts", ctypes.POINTER(ctypes.c_int32)), ("people", ctypes.POINTER(PersonTalk)),
                ("map_count", ctypes.c_uint32), ("line_count", ctypes.c_uint32), ("text_count", ctypes.c_uint32),
                ("people_count", ctypes.c_uint32)]


class StepKind(ctypes.Structure):
    _fields_ = [("bank", ctypes.c_int32), ("kind", ctypes.c_int32)]


class NamedStep(ctypes.Structure):
    _fields_ = [("bank", ctypes.c_int32), ("kind", ctypes.c_int32),
                *((n, ctypes.c_uint32) for n in ("mine", "person", "takes", "known", "held")), ("numbers", ctypes.c_int32 * 4),
                ("own", ctypes.c_uint32), ("ask_count", ctypes.c_uint32), ("asks", ctypes.c_int32 * 8),
                ("scripts", ctypes.c_uint32), ("times", ctypes.c_uint32)]


class NamedCount(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ("scripts", "with_", "unread", "cut_short")]


TAKE_STEP = ctypes.CFUNCTYPE(ctypes.c_int32, ctypes.c_void_p, ctypes.POINTER(NamedStep))


class WaysAsk(ctypes.Structure):
    _fields_ = [("kinds", ctypes.POINTER(StepKind)), ("behind", ctypes.POINTER(StepKind)),
                ("questions", ctypes.POINTER(ctypes.c_int32)),
                *((n, ctypes.c_uint32) for n in ("kind_count", "behind_count", "question_count"))]


class WayAsk(ctypes.Structure):
    _fields_ = [("part", ctypes.c_uint32), ("question", ctypes.c_int32), ("flag", ctypes.c_uint32), ("how", ctypes.c_uint32),
                ("number", ctypes.c_uint32), ("with_", ctypes.c_int32), ("either", ctypes.c_uint32)]


class TalkWay(ctypes.Structure):
    _fields_ = [("bank", ctypes.c_int32), ("kind", ctypes.c_int32),
                *((n, ctypes.c_uint32) for n in ("mine", "person", "takes", "known", "held")), ("numbers", ctypes.c_int32 * 4),
                *((n, ctypes.c_uint32) for n in ("said", "ask_count", "left_out", "scripts", "times")), ("asks", WayAsk * 24)]


class WayCount(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ("scripts", "with_", "unread", "cut_short", "others", "ways")]


TAKE_WAY = ctypes.CFUNCTYPE(ctypes.c_int32, ctypes.c_void_p, ctypes.POINTER(TalkWay))


TAKE_TALLY = ctypes.CFUNCTYPE(ctypes.c_int32, ctypes.c_void_p, ctypes.POINTER(Tally))


def asks(question, answer):
    return plain(question) + b"\x84" + plain(answer) + b"\x95"


def says(row):
    return 1, 1, (plain(row), plain(-1))


# Two talks. One waits for the talk's key, says a line, and offers two answers, of which the first leads to another line;
# the other says the first one's line too, and a row that isn't in the sheet.
SPEAK_MAP = 12_090_000
SPEAKS = [([(asks(56, 1), 1)], []), ([(asks(57, 1), 2)], [says(5_000)]),
          ([(asks(23, 1), 3), (asks(23, 2), 4)], [(1, 20, ()), (1, 19, (plain(1), plain(900), plain(-1))),
                                                   (1, 19, (plain(2), plain(777), plain(-1)))]),
          ([], [says(5_010)]), ([], [])]
SPEAKS_TOO = [([(is_set(6_001), 1)], []), ([], [says(5_001), says(5_002)])]
# On maps of their own: one that has a line behind the key only when a flag is set, and else comes back to the key; and one
# that has none at all, but where 9 is both 1 and 2.
SHY_MAP, SHY_FLAG = 12_170_000, 6_002
SHY = [([(asks(56, 1), 1)], []), ([(is_set(SHY_FLAG), 2), (plain(1), 0)], [(1, 28, (plain(1),))]),
       ([(asks(57, 1), 0)], [says(5_003)])]
MUTE_MAP = 12_180_000
MUTE = [([(asks(56, 1), 1)], []), ([(asks(9, 1), 2), (plain(1), 0)], []), ([(asks(9, 2), 3), (plain(1), 0)], []),
        ([(asks(57, 1), 0)], [says(5_003)])]
LINES, TEXTS = [(5_000, 5_000, 0), (5_001, 5_001, 5_001), (5_003, 0, 0), (5_010, 5_010, 5_011)], [900, 901]


def named_hash(name):
    h = 2166136261
    for c in name.lower().encode():
        h = h * 16777619 & 0xFFFFFFFF ^ c
    return h


def sound_bank(lines):
    """A bank of voices: for each (voice, recording) an event, what it does, and the sound that lies in a file of its own. A
    name in the voice's place is the event's own, and seconds in the recording's a sound made as silence."""
    entries = b""
    for i, (voice, recording) in enumerate(lines):
        n = 5_000 + 10 * i
        sound = (struct.pack("<IIBIIB", n, 0x40001, 2, recording, 1_234, 1) if isinstance(recording, int) else
                 struct.pack("<IIBIIBI3f", n, 0x650002, 0, n, 0, 0, 12, recording, 0, 0))
        for kind, content in (
                (2, sound + bytes(3) + bytes(17)),
                (3, struct.pack("<IHI", n + 1, 0x403, n) + bytes(5)),
                (4, struct.pack("<IBI", named_hash(voice if isinstance(voice, str) else "Play_v%09d" % voice), 1, n + 1))):
            entries += struct.pack("<BI", kind, len(content)) + content
    parts = ((b"BKHD", struct.pack("<II", 135, 77) + bytes(12)), (b"HIRC", struct.pack("<I", 3 * len(lines)) + entries))
    return b"".join(name + struct.pack("<I", len(content)) + content for name, content in parts)


def recording(seconds, channels=1):
    """The head of a recording, and nothing in it that could be read."""
    rate, data = 48_000, bytes(300)
    head = struct.pack("<HHIIHHHHI", 0xFFFF, channels, rate, 9_000, 0, 0, 0x30, 0, 0x3104)
    head += struct.pack("<6IHH", seconds * rate, 0, len(data), 0, 0, 100, 200, 0) + bytes(12) + b"\x08\x0b"
    inner = b"WAVEfmt " + struct.pack("<I", len(head)) + head + b"data" + struct.pack("<I", len(data)) + data
    return b"RIFF" + struct.pack("<I", len(inner)) + inner


VOICE_FILES = {"/enus/vc123.bnk": sound_bank([(5_000, 123_456), (5_001, 654_321), (5_010, 777_777), ("Rustle_7", 654_321),
                                                  (5_990, 8.5)]),
               "/enus/wem/12/123456.wem": recording(6), "/enus/wem/65/654321.wem": recording(2, 2)}


def digest_bytes(data):
    s = 14695981039346656037
    for b in data:
        s = (s ^ b) * 1099511628211 & MASK
    return "%016x" % s


def digest(rows):
    """library_check's sum over the same calls."""
    s = 14695981039346656037
    for table, number, text in rows:
        data = b"" if text is None else text.encode("utf-8")
        for b in (table.to_bytes(4, "little") + (number & 0xFFFFFFFF).to_bytes(4, "little") +
                  (0 if text is None else 1).to_bytes(4, "little") + len(data).to_bytes(4, "little") + data):
            s = (s ^ b) * 1099511628211 & MASK
    return "%016x" % s


def from_python(library, exe, wants, placed, masked, check):
    lib = load(library)
    check("the interface's number", lib.en_dk_abi() == 28 and lib.en_dk_label().startswith(b"0."))
    game, about = ctypes.c_void_p(), About()
    check("opens", lib.en_dk_open(os.fsencode(exe), ctypes.byref(game), ctypes.byref(about)) == OK and game.value)
    check("about it", (about.archives, about.usable, about.oodle, about.has_version) == (1, 1, NO_OODLE, 0))

    def read(language, binder, layer, stop_after=0):
        rows, count = [], Count()

        def take(_context, table, number, text, size):
            rows.append((table, number, ctypes.string_at(text, size).decode("utf-8") if text else None))
            return 1 if len(rows) == stop_after else 0

        return lib.en_dk_text(game, language, binder, layer, TAKE(take), None, ctypes.byref(count)), rows, count

    for (binder, layer), (answer, want, refused) in wants.items():
        got, rows, count = read(b"engus", binder, layer)
        check("answer %d/%d: %d" % (binder, layer, got), got == answer)
        check("texts %d/%d" % (binder, layer), rows == want)
        check("counts %d/%d" % (binder, layer), (count.numbers, count.texts, count.refused, count.why) ==
              (len(want), sum(t is not None for _, _, t in want), refused, MALFORMED if refused else OK))
    got, rows, count = read(b"engus", 0, 0, stop_after=2)
    check("stops when asked", got == STOPPED and len(rows) == 2 and count.numbers == 2)
    for language, binder, layer, want in ((b"deude", 0, 0, NOT_FOUND), (b"ENGUS", 0, 0, WRONG_CALL),
                                          (b"../en", 0, 0, WRONG_CALL), (b"engus/", 0, 0, WRONG_CALL),
                                          (b"", 0, 0, WRONG_CALL), (b"engus", 2, 0, WRONG_CALL),
                                          (b"engus", 0, 3, WRONG_CALL)):
        got, rows, count = read(language, binder, layer)
        check("refuses %r %d %d: %d" % (language, binder, layer, got), got == want and not rows and count.numbers == 0)
    def places(map_, types, stop_after=0):
        rows, count = [], PlaceCount()

        def take(_context, place):
            p = place.contents
            rows.append((p.type, p.model, p.entity, (p.row, p.talk) if p.character else None, tuple(p.position),
                         tuple(p.turn)))
            return 1 if len(rows) == stop_after else 0

        return lib.en_dk_places(game, map_, types, TAKE_PLACE(take), None, ctypes.byref(count)), rows, count

    for types in (1 << 2, 1 << 2 | 1 << 10, 0xFFFFFFFF, 1 << 5):
        want = [w for w in placed if types >> w[0] & 1]
        got, rows, count = places(MAP, types)
        check("places %#x: %d" % (types, got), got == OK and rows == want)
        check("counts of places",
              count.numbers() == (73, len(placed), len(want), 0, 1, 3, 2, 0, 0, 1))
    # The library's own callback, which keeps the records in a room of the caller's, and says how much it would have taken.
    size = ctypes.sizeof(Place)
    seen = []
    lib.en_dk_places(game, MAP, 0xFFFFFFFF, TAKE_PLACE(lambda _c, p: seen.append(ctypes.string_at(p, size)) or 0), None, None)
    for fits in (0, 1, len(placed), len(placed) + 2):
        held = ctypes.create_string_buffer(b"\xAA" * (fits * size + 7), fits * size + 7)
        room = Room(ctypes.addressof(held) if fits else None, fits * size + (7 if fits else 0), 0, size, 0)
        got = lib.en_dk_places(game, MAP, 0xFFFFFFFF, ctypes.cast(lib.en_dk_keep, TAKE_PLACE), ctypes.byref(room), None)
        many = min(fits, len(placed))
        check("a room for %d: %d" % (fits, got), got == OK and room.used == len(placed) * size and
              held.raw == b"".join(seen[:many]) + b"\xAA" * ((fits - many) * size + 7))
    def there(what, *maps):
        said = (ctypes.c_uint8 * len(maps))(*[7] * len(maps))
        return lib.en_dk_there(game, what, (ctypes.c_uint32 * len(maps))(*maps), len(maps), said), list(said)

    check("which maps there are", there(0, MAP, MAP + 1, BAD_MAP, OTHER_MAP) == (OK, [1, 0, 1, 1]))
    check("which scripts there are", there(1, MAP, MAP + 1, NO_MAP, BAD_MAP) == (OK, [1, 0, 1, 1]))
    check("which talks there are", there(2, MAP, SWITCH_MAP, BAD_MAP) == (OK, [0, 1, 1]))
    check("there: calls that can't be", all(there(*x)[0] == WRONG_CALL for x in (
        (3, MAP), (0, NO_MAP), (0, MAP, 100_000_000), (1, 100_000_000))) and there(0) == (OK, []) and
          lib.en_dk_there(game, 0, None, 1, None) == WRONG_CALL)
    room = Room(None, 0, 0, 0, 0)
    check("a room without a record's size", lib.en_dk_places(game, MAP, 4, ctypes.cast(lib.en_dk_keep, TAKE_PLACE),
                                                              ctypes.byref(room), None) == STOPPED)
    got, rows, count = places(MAP, 1 << 2, stop_after=1)
    check("stops at a place", got == STOPPED and len(rows) == 1 and count.given == 1)
    # A version nobody checked the reader against. One of its characters has no model, so the file doesn't bear the form
    # out: its number, and what it reads as, but never as a good answer. Without that one it is read like any other. A
    # file whose head is another's gives nothing.
    got, rows, count = places(LATER_MAP, 1 << 2 | 1 << 10)
    check("a later version: %d" % got, got == UNSUPPORTED and rows == [w for w in placed if w[0] in (2, 10)] and
          count.numbers() == (75, len(placed), 3, 0, 1, 3, 2, 0, 0, 1))
    got, rows, count = places(OLDER_MAP, 1 << 2 | 1 << 10)
    check("an older version: %d" % got, got == OK and rows == [w for w in placed[:3] if w[0] in (2, 10)] and
          count.numbers() == (51, 3, 2, 0, 1, 3, 2, 0, 0, 0))
    got, rows, count = places(OTHER_MAP, 1 << 2)
    check("another head: %d" % got, got == UNSUPPORTED and not rows and count.numbers() == (73,) + (0,) * 9)
    for map_, types, want in ((MAP + 1, 4, NOT_FOUND), (BAD_MAP, 4, MALFORMED), (100_000_000, 4, WRONG_CALL),
                              (MAP, 0, WRONG_CALL)):
        got, rows, count = places(map_, types)
        check("no places %d %d: %d" % (map_, types, got), got == want and not rows and count.given == 0)

    def fights(map_, stop_after=0):
        rows, count = [], FightCount()

        def take(_context, fight):
            rows.append(tuple(int(getattr(fight.contents, n)) for n, _ in Fight._fields_))
            return 1 if len(rows) == stop_after else 0

        return lib.en_dk_fights(game, map_, TAKE_FIGHT(take), None, ctypes.byref(count)), rows, count

    got, rows, count = fights(MAP)
    check("fights: %d %s" % (got, rows), got == OK and rows == FOUGHT)
    check("counts of fights: %s" % (count.numbers(),), count.numbers() == FOUGHT_COUNTS and not any(count.header))
    got, rows, count = fights(NO_MAP)
    check("the script of no map: %d %s" % (got, rows), got == OK and rows == [(FALL, 0, 0, 801, 0, 0)])
    got, rows, count = fights(MAP, stop_after=1)
    check("stops at a fight", got == STOPPED and rows == FOUGHT[:1] and count.given == 1)
    # A script laid out in a way this reader doesn't know: its header's numbers alone, to see how it differs.
    got, rows, count = fights(LATER_MAP)
    check("another script: %d" % got, got == UNSUPPORTED and not rows and count.numbers() == (0,) * 15 and
          list(count.header)[:3] == [2, 0x90, 6])
    for map_, want in ((MAP + 1, NOT_FOUND), (BAD_MAP, MALFORMED), (100_000_000, WRONG_CALL)):
        got, rows, count = fights(map_)
        check("no fights %d: %d" % (map_, got), got == want and not rows and count.given == 0)
    def flags(map_, wanted, stop_after=0):
        rows, count = [], FlagCount()

        def take(_context, flag):
            rows.append(tuple(int(getattr(flag.contents, n)) for n, _ in Flag._fields_))
            return 1 if len(rows) == stop_after else 0

        numbers = (ctypes.c_uint32 * len(wanted))(*wanted)
        return lib.en_dk_flags(game, map_, numbers, len(wanted), TAKE_FLAG(take), None, ctypes.byref(count)), rows, count

    got, rows, count = flags(MAP, [9_100, 800, 50, 7])
    check("flags: %d %s" % (got, rows), got == OK and rows == FLAGGED)
    check("counts of flags: %s" % (count.numbers(),), count.numbers() == FLAGGED_COUNTS and not any(count.header))
    got, rows, count = flags(MAP, [9_100, 800], stop_after=1)
    check("stops at a flag", got == STOPPED and rows == FLAGGED[:1] and count.given == 1)
    got, rows, count = flags(NO_MAP, list(range(9_201, 9_201 + 1024)))
    check("the script of no map sets a range: %d %s" % (got, rows[:3]), got == OK and rows == [
        (n, 0, 0, RANGE, 22, 9_200, 9_300) for n in range(9_201, 9_301)] and count.ranges == 1 and count.odd_ranges == 0)
    got, rows, count = flags(LATER_MAP, [800])
    check("flags of another script: %d" % got, got == UNSUPPORTED and not rows and count.numbers() == (0,) * 16 and
          list(count.header)[:3] == [2, 0x90, 6])
    for map_, wanted, want in ((MAP + 1, [1], NOT_FOUND), (BAD_MAP, [1], MALFORMED), (100_000_000, [1], WRONG_CALL),
                               (MAP, [], WRONG_CALL), (MAP, [1] * 1025, WRONG_CALL)):
        got, rows, count = flags(map_, wanted)
        check("no flags %d %d: %d" % (map_, len(wanted), got), got == want and not rows and count.given == 0)

    def bodies(map_, wanted, stop_after=0):
        rows, count = [], BodyCount()

        def take(_context, body):
            b = body.contents
            rows.append((b.entity, b.row, b.type, tuple(b.groups)))
            return 1 if len(rows) == stop_after else 0

        numbers = (ctypes.c_int32 * len(wanted))(*wanted)
        return lib.en_dk_bodies(game, map_, numbers, len(wanted), TAKE_BODY(take), None, ctypes.byref(count)), rows, count

    got, rows, count = bodies(SWITCH_MAP, [12_300_000, -1, 5])
    check("bodies: %d %s" % (got, rows), got == OK and rows == [
        (12_080_700, 12_300_000, 2, GROUPS), (0, -1, 10, NONE8), (12_080_702, 12_300_000, 2, NONE8)])
    check("counts of bodies: %s" % (count.numbers(),), count.numbers() == (73, 4, 3, 2, 1))
    got, rows, count = bodies(SWITCH_MAP, [12_300_000], stop_after=1)
    check("stops at a body", got == STOPPED and len(rows) == 1 and count.given == 1)
    got, rows, count = bodies(LATER_MAP, [12_300_000])
    check("bodies of another version: %d" % got, got == UNSUPPORTED and not rows and count.numbers() == (75, 0, 0, 0, 0))
    for map_, wanted, want in ((MAP + 1, [1], NOT_FOUND), (BAD_MAP, [1], MALFORMED), (100_000_000, [1], WRONG_CALL),
                               (NO_MAP, [1], WRONG_CALL), (MAP, [], WRONG_CALL), (MAP, [1] * 1025, WRONG_CALL)):
        got, rows, count = bodies(map_, wanted)
        check("no bodies %d %d: %d" % (map_, len(wanted), got), got == want and not rows and count.given == 0)

    def switches(map_, wanted, stop_after=0):
        rows, count = [], SwitchCount()

        def take(_context, change):
            c = change.contents
            rows.append((c.body, c.event, c.on, c.after, c.asks, c.ways, tuple(c.flags), tuple(c.set), tuple(c.clear)))
            return 1 if len(rows) == stop_after else 0

        numbers = (ctypes.c_uint32 * len(wanted))(*wanted)
        return (lib.en_dk_switches(game, map_, numbers, len(wanted), TAKE_SWITCH(take), None, ctypes.byref(count)), rows,
                count)

    got, rows, count = switches(SWITCH_MAP, [12_080_700, 70_002, 5])
    check("switches: %d %s" % (got, rows), got == OK and rows == SWITCHED)
    check("counts of switches: %s" % (count.numbers(),), count.numbers() == SWITCH_COUNTS and not any(count.header))
    got, rows, count = switches(SWITCH_MAP, [12_080_700], stop_after=1)
    check("stops at a switch", got == STOPPED and rows == SWITCHED[:1] and count.given == 1)
    got, rows, count = switches(NO_MAP, list(range(1, 8_193)))
    check("the script of no map switches nobody: %d" % got, got == OK and not rows and count.steps == 2)
    got, rows, count = switches(LATER_MAP, [1])
    check("switches of another script: %d" % got, got == UNSUPPORTED and not rows and count.numbers() == (0,) * 17 and
          list(count.header)[:3] == [2, 0x90, 6])
    for map_, wanted, want in ((MAP + 1, [1], NOT_FOUND), (BAD_MAP, [1], MALFORMED), (100_000_000, [1], WRONG_CALL),
                               (MAP, [], WRONG_CALL), (MAP, [1] * 8_193, WRONG_CALL)):
        got, rows, count = switches(map_, wanted)
        check("no switches %d %d: %d" % (map_, len(wanted), got), got == want and not rows and count.given == 0)

    def records(call, layout, count, take_type, map_, wanted, stop_after=0):
        rows = []

        def take(_context, record):
            rows.append(tuple(getattr(record.contents, n) for n, _ in layout._fields_))
            return 1 if len(rows) == stop_after else 0

        numbers = (ctypes.c_uint32 * len(wanted))(*wanted)
        return call(game, map_, numbers, len(wanted), take_type(take), None, ctypes.byref(count)), rows, count

    def movements(character, wanted, stop_after=0):
        return records(lib.en_dk_movements, Movement, MovementCount(), TAKE_MOVEMENT, character, wanted, stop_after)

    got, rows, count = movements(10, [m[0] for m in MOVED])
    check("movements: %d %s" % (got, rows), got == OK and rows == MOVED)
    check("counts of movements: %s" % (count.numbers(),), count.numbers() == MOVED_COUNTS)
    got, rows, count = movements(10, [5_010, 5_011], stop_after=1)
    check("stops at a movement", got == STOPPED and rows == MOVED[:1])
    for character, wanted, want in ((12, [1], NOT_FOUND), (10_000, [1], WRONG_CALL), (10, [], WRONG_CALL),
                                    (10, [1] * 65, WRONG_CALL)):
        got, rows, count = movements(character, wanted)
        check("no movements %d %d: %d" % (character, len(wanted), got), got == want and not rows and count.binders == 0)

    def turnings(character, wanted, stop_after=0):
        return records(lib.en_dk_turnings, Turning, TurningCount(), TAKE_TURNING, character, wanted, stop_after)

    got, rows, count = turnings(11, [5_012, 5_013, 5_014])
    check("turnings: %d %s" % (got, rows), got == OK and rows == TURNED)
    check("counts of turnings: %s" % (count.numbers(),), count.numbers() == TURNED_COUNTS)
    got, rows, count = turnings(11, [])
    check("turnings of no name: %d %s" % (got, rows), got == OK and [r[0] for r in rows] == [5_010, 5_011, 12_005_010])
    got, rows, count = turnings(11, [5_012], stop_after=1)
    check("stops at a turning", got == STOPPED and rows == TURNED[:1])
    for character, wanted, want in ((12, [1], NOT_FOUND), (10_000, [1], WRONG_CALL), (11, [1] * 65, WRONG_CALL)):
        got, rows, count = turnings(character, wanted)
        check("no turnings %d %d: %d" % (character, len(wanted), got), got == want and not rows and count.files == 0)

    def plays(map_, wanted, named=(5_010,), stop_after=0):
        rows, count = [], PlayCount()

        def take(_context, play):
            rows.append(tuple(getattr(play.contents, n) for n, _ in Play._fields_))
            return 1 if len(rows) == stop_after else 0

        numbers, others = (ctypes.c_uint32 * len(wanted))(*wanted), (ctypes.c_uint32 * len(named))(*named)
        return (lib.en_dk_plays(game, map_, numbers, len(wanted), others, len(named), TAKE_PLAY(take), None,
                                ctypes.byref(count)), rows, count)

    got, rows, count = plays(PLAY_MAP, [12_110_700, 6])
    check("plays: %d %s" % (got, rows), got == OK and rows == PLAYED)
    check("counts of plays: %s" % (count.numbers(),), count.numbers() == PLAY_COUNTS and not any(count.header))
    got, rows, count = plays(PLAY_MAP, [12_110_700], stop_after=2)
    check("stops at a play", got == STOPPED and rows == PLAYED[:2] and count.given == 2)
    got, rows, count = plays(LATER_MAP, [1])
    check("plays of another script: %d" % got, got == UNSUPPORTED and not rows and count.numbers() == (0,) * 15 and
          list(count.header)[:3] == [2, 0x90, 6])
    for map_, wanted, named, want in ((MAP + 1, [1], [1], NOT_FOUND), (BAD_MAP, [1], [1], MALFORMED),
                                      (100_000_000, [1], [1], WRONG_CALL), (MAP, [], [1], WRONG_CALL),
                                      (MAP, [1] * 8_193, [1], WRONG_CALL), (MAP, [1], [], WRONG_CALL),
                                      (MAP, [1], [1] * 65, WRONG_CALL)):
        got, rows, count = plays(map_, wanted, named)
        check("no plays %d %d %d: %d" % (map_, len(wanted), len(named), got), got == want and not rows and count.given == 0)

    def talks(map_, wanted, stop_after=0, besides=0):
        rows, count = [], TalkCount()

        def take(_context, step):
            rows.append(tuple(getattr(step.contents, n) for n, _ in TalkStep._fields_))
            return 1 if len(rows) == stop_after else 0

        numbers = (ctypes.c_uint32 * len(wanted))(*wanted)
        return (lib.en_dk_talks(game, map_, numbers, len(wanted), besides, TAKE_TALK(take), None, ctypes.byref(count)),
                rows, count)

    got, rows, count = talks(SWITCH_MAP, [3_463, 3_483])
    check("talks: %d %s" % (got, rows), got == OK and rows == TALKS)
    check("counts of talks: %s" % (count.numbers(),), count.numbers() == (
        5, 3, 1, UNSUPPORTED, 0, 8, 3, 15, 0, 0, 0, 24, 1, 4, 0, 1, 0) and
          count.takers[:6] == [1, 47, 1, 0, 0, 0] and count.odd_at[:4] == [0xFF, 1, 0, 0] and count.head[7:9] == [0x48, 1] and
          not any(count.differs) and not any(count.came_to))
    got, rows, count = talks(OTHER_MAP, [5])
    check("talks that state other counts: %d %s %s" % (got, count.differs[:], count.came_to[:]), got == OK and count.amiss == 2 and
          count.differs[:] == [0, 0, 1, 0, 0, 0, 1, 0, 0, 0] and count.came_to[:] == [1, 1, 0, 3, 4, 0] and
          count.head[16] == 9)
    got, rows, count = talks(SWITCH_MAP, [3_463], besides=1)
    check("a named flag besides the eight: %d %s" % (got, rows), got == OK and count.given == 15 and
          rows[-9] == (712_000_004, 1, 3_463, 0, 1, 9, 3_463, 1, 0))
    got, rows, count = talks(SWITCH_MAP, [3_463], stop_after=2)
    check("stops at a talk", got == STOPPED and rows == TALKS[:2] and count.given == 2)
    for map_, wanted, besides, want in ((MAP, [1], 0, NOT_FOUND), (BAD_MAP, [1], 0, MALFORMED), (NO_MAP, [1], 0, WRONG_CALL),
                                        (100_000_000, [1], 0, WRONG_CALL), (SWITCH_MAP, [], 0, WRONG_CALL),
                                        (SWITCH_MAP, [1] * 1025, 0, WRONG_CALL), (SWITCH_MAP, [1], 2, WRONG_CALL)):
        got, rows, count = talks(map_, wanted, besides=besides)
        check("no talks %d %d: %d" % (map_, len(wanted), got), got == want and not rows and count.given == 0)

    def sets(map_, wanted, stop_after=0):
        return records(lib.en_dk_sets, Set, SwitchCount(), TAKE_SET, map_, wanted, stop_after)

    got, rows, count = sets(MAP, [9_100, 800, 5])
    check("sets: %d %s" % (got, rows), got == OK and rows == SET)
    check("counts of sets: %s" % (count.numbers(),), count.numbers() == SET_COUNTS and not any(count.header))
    got, rows, count = sets(SWITCH_MAP, [3_500], stop_after=1)
    check("what a set asks: %d %s" % (got, rows), got == STOPPED and rows == SET_ASKS[:1])
    got, rows, count = sets(SWITCH_MAP, [3_500])
    check("what sets ask: %d %s" % (got, rows), got == OK and rows == SET_ASKS and count.given == len(SET_ASKS))
    got, rows, count = sets(LATER_MAP, [1])
    check("sets of another script: %d" % got, got == UNSUPPORTED and not rows and count.numbers() == (0,) * 17 and
          list(count.header)[:3] == [2, 0x90, 6])
    for map_, wanted, want in ((MAP + 1, [1], NOT_FOUND), (BAD_MAP, [1], MALFORMED), (100_000_000, [1], WRONG_CALL),
                               (MAP, [], WRONG_CALL), (MAP, [1] * 1025, WRONG_CALL)):
        got, rows, count = sets(map_, wanted)
        check("no sets %d %d: %d" % (map_, len(wanted), got), got == want and not rows and count.given == 0)

    def talk_flags(map_, wanted, stop_after=0):
        return records(lib.en_dk_talk_flags, TalkFlag, TalkCount(), TAKE_TALK_FLAG, map_, wanted, stop_after)

    got, rows, count = talk_flags(SWITCH_MAP, [712_000_003, 712_000_001, 712_000_002, 5])
    check("flags of talks: %d %s" % (got, rows), got == OK and rows == TALK_FLAGS)
    check("counts of them: %s" % (count.numbers(),), count.numbers() == (
        5, 3, 1, UNSUPPORTED, 0, 9, 2, 5, 0, 0, 0, 13, 1, 3, 0, 0, 0) and not any(count.takers))
    got, rows, count = talk_flags(SWITCH_MAP, [712_000_001], stop_after=3)
    check("stops at a talk's flag", got == STOPPED and rows == TALK_FLAGS[:3] and count.given == 3)
    for map_, wanted, want in ((MAP, [1], NOT_FOUND), (BAD_MAP, [1], MALFORMED), (NO_MAP, [1], WRONG_CALL),
                               (100_000_000, [1], WRONG_CALL), (SWITCH_MAP, [], WRONG_CALL),
                               (SWITCH_MAP, [1] * 11, WRONG_CALL)):
        got, rows, count = talk_flags(map_, wanted)
        check("no flags of talks %d %d: %d" % (map_, len(wanted), got), got == want and not rows and count.given == 0)
    check("no list of flags", lib.en_dk_flags(game, MAP, None, 1, TAKE_FLAG(lambda _c, _f: 0), None, None) == WRONG_CALL)
    check("fights for nobody", lib.en_dk_fights(None, MAP, TAKE_FIGHT(lambda _c, _f: 0), None, None) == WRONG_CALL)

    def masks(stop_after=0):
        rows, count = [], MaskCount()

        def take(_context, mask):
            m = mask.contents
            rows.append((m.sheet, m.level, m.column, m.row, m.exists, m.pieces))
            return 1 if len(rows) == stop_after else 0

        return lib.en_dk_masks(game, TAKE_MASK(take), None, ctypes.byref(count)), rows, count

    got, rows, count = masks()
    check("masks: %d %s" % (got, rows), got == OK and rows == masked)
    check("counts of masks", (count.sheets, count.refused, count.why, count.given) == (2, 1, MALFORMED, len(masked)))
    got, rows, count = masks(2)
    check("stops at a mask", got == STOPPED and rows == masked[:2] and count.given == 2)
    check("masks for nobody", lib.en_dk_masks(None, TAKE_MASK(lambda _c, _m: 0), None, None) == WRONG_CALL)

    def forms(kind, most=200, stop_after=0):
        rows, count = [], FormCount()

        def take(_context, form):
            rows.append(tuple(getattr(form.contents, n) for n, _ in Form._fields_))
            return 1 if len(rows) == stop_after else 0

        return lib.en_dk_forms(game, kind, most, TAKE_FORM(take), None, ctypes.byref(count)), rows, count

    got, rows, count = forms(ICONS)
    check("icons: %d %s %s" % (got, rows, count.numbers_()), got == OK and rows == ICON_FORMS and
          count.numbers_() == ([5, 0, 0], 5, 4, 1, 4, 1, MALFORMED, 3, 0, 0, 2) and count.largest == len(tile(FIRST)))
    got, rows, count = forms(CHARACTERS)
    check("characters: %d %s %s" % (got, rows, count.numbers_()), got == OK and rows == CHARACTER_FORMS and
          count.numbers_() == ([1, 1, 0], 2, 2, 0, 2, 0, 0, 2, 0, 0, 1))
    got, rows, count = forms(ICONS, 1)
    check("one icon", got == OK and rows == [(1, 0, 8, 8, 1, 1)] and count.opened == 1 and count.packs == 5)
    got, rows, count = forms(ICONS, stop_after=1)
    check("stops at a form", got == STOPPED and rows == ICON_FORMS[:1] and count.forms == 1)
    for kind, most in ((2, 1), (ICONS, 0), (CHARACTERS, 201)):
        got, rows, count = forms(kind, most)
        check("no forms", got == WRONG_CALL and not rows and count.packs == 0)
    check("forms for nobody", lib.en_dk_forms(None, ICONS, 1, TAKE_FORM(lambda _c, _f: 0), None, None) == WRONG_CALL and
          lib.en_dk_forms(game, ICONS, 1, TAKE_FORM(), None, None) == WRONG_CALL)

    def picture(place, pieces, shrink, room=None, what=WHOLE):
        p = Picture()
        size = lib.en_dk_tile(game, *place, pieces, what, shrink, None, 0, ctypes.byref(p))
        room = p.bytes if room is None else room
        out = ctypes.create_string_buffer(b"\xAA" * (room + 4), room + 4)
        got = lib.en_dk_tile(game, *place, pieces, what, shrink, out, room, ctypes.byref(p))
        check("keeps to its room", out.raw[room:] == b"\xAA" * 4)
        seen = sum(a != 0 for a in out.raw[3:room:4]) if got == OK else 0
        check("counts what can be seen: %d of %d" % (p.seen, seen), p.seen == seen)
        return size, got, (p.width, p.height, p.bytes), out.raw[:room]

    for place, pieces, colours in (((0, 0, 3, 7), 5, FIRST), ((0, 0, 3, 7), 0, SECOND), ((10, 1, 0, 2), 0, SECOND)):
        want = pixels_of(colours)
        check("a tile", picture(place, pieces, 1) == (TOO_LARGE, OK, (8, 8, 256), want))
        # Each block has one colour, so a picture four times smaller has one pixel of each.
        four = b"".join(want[(y * 8 + x) * 4:][:4] for y in (0, 4) for x in (0, 4))
        check("four times smaller", picture(place, pieces, 4) == (TOO_LARGE, OK, (2, 2, 16), four))
        size, got, shape, out = picture(place, pieces, 8)
        check("eight times smaller", (size, got, shape) == (TOO_LARGE, OK, (1, 1, 4)) and out == bytes(
            (2 * sum(four[i::4]) + 4) // 8 for i in range(4)))
    # The map alone: the base sheet's tile lies within it, the expansion's outside, and level 9 nobody measured.
    check("a tile of the map",
          picture((0, 0, 3, 7), 5, 1, what=ONLY_MAP) == (TOO_LARGE, OK, (8, 8, 256), pixels_of(FIRST)))
    check("a tile outside", picture((10, 1, 0, 2), 0, 1, what=ONLY_MAP) == (TOO_LARGE, OK, (8, 8, 256), bytes(256)))
    size, got, shape, out = picture((0, 9, 3, 7), 0, 1, what=ONLY_MAP)
    check("a level nobody measured", (got, shape) == (UNSUPPORTED, (8, 8, 256)) and out == b"\xAA" * 256)
    size, got, shape, out = picture((0, 0, 3, 7), 5, 1, 255)
    check("too little room", (got, shape) == (TOO_LARGE, (8, 8, 256)) and out == b"\xAA" * 255)
    for place, pieces, shrink, want in (((0, 0, 3, 7), 1, 1, NOT_FOUND), ((0, 0, 7, 3), 5, 1, NOT_FOUND),
                                        ((0, 0, 3, 8), 0, 1, MALFORMED), ((100, 0, 3, 7), 5, 1, WRONG_CALL),
                                        ((0, 10, 3, 7), 5, 1, WRONG_CALL), ((0, 0, 100, 7), 5, 1, WRONG_CALL),
                                        ((0, 0, 3, 100), 5, 1, WRONG_CALL), ((0, 0, 3, 7), 5, 0, WRONG_CALL),
                                        ((0, 0, 3, 7), 5, 3, WRONG_CALL)):
        got = picture(place, pieces, shrink)
        check("no tile: %s" % (got,), got == (want, want, (0, 0, 0), b""))
    check("no pixels to write to", lib.en_dk_tile(game, 0, 0, 3, 7, 5, WHOLE, 1, None, 256, None) == WRONG_CALL)
    check("neither the map nor the whole",
          picture((0, 0, 3, 7), 5, 1, what=2) == (WRONG_CALL, WRONG_CALL, (0, 0, 0), b""))
    ground(lib, game, check)
    counts(lib, game, check)
    steps(lib, game, check)
    ways(lib, game, check)
    lib.en_dk_close(game)
    lib.en_dk_close(None)

    none = ctypes.c_void_p(1)
    for path, want in ((exe + ".no", NOT_FOUND), (os.path.splitext(exe)[0] + ".bhd", MALFORMED),
                       (os.path.basename(exe), WRONG_CALL), (os.path.dirname(exe), None)):
        got = lib.en_dk_open(os.fsencode(path), ctypes.byref(none), None)
        check("doesn't open: %d, not %s" % (got, want), (got == want if want is not None else got != OK)
              and none.value is None)
    check("no place for the game", lib.en_dk_open(os.fsencode(exe), None, None) == WRONG_CALL)


# The invented land: a square of the base map with two tiles of ground, 10 m and 12.5 m high in the middle and climbing,
# one of them turned as well, a speck of 20 m, a mark of 40 m at a tile's middle, and the far view's piece round it all
# at 10.5 m, as level as the sea; and the square after next, with a tile of sea that touches nothing. The invented cave:
# a floor at 1 m, one at 3 m a step from it, rock over both at 20 m, and two apart, the second of them turned by a
# quarter and with someone on it.
LAND = {"/map/mapstudio/m60_10_09_02.msb.dcx": placement(
            [(0, "m04403600"), (0, "m14413600"), (0, "m24423600"), (0, "m04403601"), (0, "m04403602")],
            [(0, 0, 0, None, (-384, 10, -384), (0, 0, 0)), (0, 1, 0, None, (-128, 12.5, -384), (0, 0, 0)),
             (0, 1, 0, None, (128, 12.5, -384), (0, 30, 0)), (0, 2, 0, None, (128, 0, -384), (0, 0, 0)),
             (0, 3, 0, None, (-384, 10, -384), (0, 0, 0)), (0, 4, 0, None, (384, 30, 384), (0, 0, 0))]),
        "/map/m60/m60_10_09_02/m60_10_09_02_04403601.mapbnd.dcx": level((-10, -10), (10, 10), 5),
        "/map/m60/m60_10_09_02/m60_10_09_02_04403602.mapbnd.dcx": level((-20, -20), (20, 20), 0),
        "/map/m60/m60_10_09_02/m60_10_09_02_04403600.mapbnd.dcx": level((-128, -128), (128, 128), 0, 0.025),
        "/map/m60/m60_10_09_02/m60_10_09_02_14413600.mapbnd.dcx": level((-128, -128), (128, 128), 0, 0.025),
        "/map/mapstudio/m60_12_09_02.msb.dcx": placement([(0, "m14493700")],
                                                         [(0, 0, 0, None, (-128, -30, -128), (0, 0, 0))]),
        "/map/m60/m60_12_09_02/m60_12_09_02_14493700.mapbnd.dcx": level((-128, -128), (128, 128), 0),
        "/map/mapstudio/m60_00_00_99.msb.dcx": placement([(0, "m901009")], [(0, 0, 0, None, (0, 0, 0), (0, 0, 0))]),
        "/map/m60/m60_00_00_99/m60_00_00_99_901009.mapbnd.dcx": level((-512, -512), (512, 512), 10.5)}
CAVE = 12_010_000
CAVE_FILES = {"/map/mapstudio/m12_01_00_00.msb.dcx": placement(
                  [(0, "m000100"), (0, "m000200"), (0, "m000300"), (0, "m900000"), "c0000"],
                  [(0, 0, 0, None, (0, 0, 0), (0, 0, 0)), (0, 1, 0, None, (20, 0, 0), (0, 0, 0)),
                   (0, 2, 0, None, (0, 0, 0), (0, 0, 0)), (0, 1, 0, None, (100, 0, 0), (0, 0, 0)),
                   (0, 3, 0, None, (0, 0, 0), (0, 0, 0)), (0, 1, 0, None, (200, 0, 100), (0, 90, 0)),
                   (2, 4, 0, (1, 2), (205, 3, 95), (0, 0, 0)),
                   (2, 4, 0, (1, 2), (5, 1.25, 5), (0, 0, 0)), (10, 4, 0, (1, 2), (5, 9, 5), (0, 0, 0))]),
              "/map/m12/m12_01_00_00/m12_01_00_00_000100.mapbnd.dcx": level((0, 0), (20, 20), 1),
              "/map/m12/m12_01_00_00/m12_01_00_00_000200.mapbnd.dcx": level((0, 0), (20, 20), 3),
              "/map/m12/m12_01_00_00/m12_01_00_00_000300.mapbnd.dcx": level((0, 0), (40, 20), 20)}


def tallies(lib, game, which, maps=(SPEAK_MAP,), lines=LINES, texts=TEXTS, people=((7, 712_000_010),), stop_after=0, most=200):
    """What one of the five counts answers, and its tallies as (what, of, n), without the noughts at their ends."""
    rows, whole = [], []

    def short(numbers):
        numbers = [int(n) for n in numbers]
        while numbers and numbers[-1] == 0:
            numbers.pop()
        return tuple(numbers)

    def take(_context, tally):
        t = tally.contents
        if t.what in (55, 83):  # how long it took, never the same twice
            t.n[:] = [0] * len(t.n)
        rows.append((t.what, short(t.of), short(t.n)))
        whole.append(ctypes.string_at(ctypes.addressof(t), ctypes.sizeof(t)))
        return 1 if len(rows) == stop_after else 0

    if which in ("models", "colours"):
        count = lib.en_dk_count_models if which == "models" else lib.en_dk_count_colours
        return count(game, most, TAKE_TALLY(take), None), rows, whole
    ask = CountAsk((ctypes.c_uint32 * len(maps))(*maps), (Line * len(lines))(*(Line(r, (a, b)) for r, a, b in lines)),
                   (ctypes.c_int32 * len(texts))(*texts), (PersonTalk * len(people))(*people),
                   len(maps), len(lines), len(texts), len(people))
    call = {"talks": lib.en_dk_count_talks, "voices": lib.en_dk_count_voices, "speakers": lib.en_dk_count_speakers}[which]
    return call(game, ctypes.byref(ask), TAKE_TALLY(take), None), rows, whole


# How many tallies library_check has to be given for its own ask, which is tallies' own, and the sum over them: what
# counts() below finds, so that the other builds' library is held against the one that is looked at here.
COUNTED = {"talks": (122, "6d68f7a3293977ab"), "voices": (20, "8f74dd9dc7a1b89d"), "speakers": (124, "549ab16335499076"),
           "models": (6, "9b8f93e215c05691"), "colours": (17, "5b9ab7b855140ab9")}


def steps(lib, game, check):
    """The steps of a few kinds, over SPEAKS: the clearing of the list, which is no kind that speaks or offers."""
    maps, people = (SPEAK_MAP, SWITCH_MAP, BAD_MAP, MAP), ((7, 712_000_010), (8, 712_000_010))
    ask = CountAsk((ctypes.c_uint32 * len(maps))(*maps), (Line * len(LINES))(*(Line(r, (a, b)) for r, a, b in LINES)),
                   (ctypes.c_int32 * len(TEXTS))(*TEXTS), (PersonTalk * len(people))(*people),
                   len(maps), len(LINES), len(TEXTS), len(people))

    def named(*kinds, stop_after=0, count=None):
        rows, seen = [], NamedCount()

        def take(_context, step):
            t = step.contents
            rows.append((t.bank, t.kind, t.mine, t.person, t.takes, t.known, t.held, tuple(t.numbers), t.own, t.ask_count,
                         tuple(t.asks), t.scripts, t.times))
            return 1 if len(rows) == stop_after else 0

        answer = lib.en_dk_named_steps(game, ctypes.byref(ask), (StepKind * max(1, len(kinds)))(*kinds),
                                       len(kinds) if count is None else count, TAKE_STEP(take), None, ctypes.byref(seen))
        return answer, rows, (seen.scripts, seen.with_, seen.unread, seen.cut_short)

    alone = [(1, 20, 1, person, 0, 0, 0, (0,) * 4, 0, 1, (57,) + (0,) * 7, 1, 1) for person in (7, 8)]
    got = named((1, 103), (1, 20))
    check("named steps: %s" % (got,), got == (OK, alone, (5, 1, 2, 0)))
    got = named((1, 20), stop_after=1)
    check("stops at a step: %s" % (got,), got[:2] == (STOPPED, alone[:1]))
    for kinds, count in ((((1, 1),), None), (((1, 20), (5, 19)), None), (((1, 11),), None), (((6, 1),), None), ((), None),
                         (((1, 20),) * 11, None)):
        check("no steps of %s" % (kinds,), named(*kinds, count=count) == (WRONG_CALL, [], (0,) * 4))
    ask.people_count = 0
    got = named((1, 20))
    check("nobody's: %s" % (got,), got[1] == [(1, 20, 0, 0, *alone[0][4:])])


def ways(lib, game, check):
    """What is asked before the clearing of the list, and before what the list's answer leads to, over SPEAKS."""
    maps, people = (SPEAK_MAP, SWITCH_MAP, BAD_MAP, MAP), ((7, 712_000_010),)
    ask = CountAsk((ctypes.c_uint32 * len(maps))(*maps), (Line * len(LINES))(*(Line(r, (a, b)) for r, a, b in LINES)),
                   (ctypes.c_int32 * len(TEXTS))(*TEXTS), (PersonTalk * len(people))(*people),
                   len(maps), len(LINES), len(TEXTS), len(people))

    def told(kinds=(), questions=(), behind=(), stop_after=0, given=None):
        rows, seen = [], WayCount()

        def take(_context, way):
            w = way.contents
            rows.append(((w.bank, w.kind), w.mine, w.person, w.takes, w.said, w.left_out, w.scripts, w.times, tuple(
                (a.part, a.question, a.flag, a.how, a.number, a.with_, a.either) for a in w.asks[:w.ask_count])))
            check("nothing behind the last question", not any(a.part for a in w.asks[w.ask_count:]))
            return 1 if len(rows) == stop_after else 0

        wanted = WaysAsk((StepKind * len(kinds))(*kinds) if kinds else None, (StepKind * len(behind))(*behind) if behind else None,
                         (ctypes.c_int32 * len(questions))(*questions) if questions else None,
                         len(kinds), len(behind), len(questions) if given is None else given)
        answer = lib.en_dk_talk_ways(game, ctypes.byref(ask), ctypes.byref(wanted), TAKE_WAY(take), None, ctypes.byref(seen))
        return answer, rows, (seen.scripts, seen.with_, seen.unread, seen.cut_short, seen.others, seen.ways)

    taken, before, same, whole = 1, 2, 1, 1
    clears = ((1, 20), 1, 7, 0, 0, 0, 1, 1, ((taken, 57, 0, same, whole, 1, 0),))
    leads = [((0, 0), 1, 7, 0, 0, 0, 1, 1, ((taken, 23, 0, same, whole, 1, 0),)),
             ((0, 0), 1, 7, 0, 0, 0, 1, 1, ((before, 23, 0, same, whole, 1, 0), (taken, 23, 0, same, whole, 2, 0)))]
    got = told(kinds=[(1, 20)])
    check("the ways to a step: %s" % (got,), got == (OK, [clears], (5, 1, 2, 0, 0, 1)))
    got = told(questions=[23], behind=[(1, 20)])
    check("the ways from a question: %s" % (got,), got == (OK, leads, (5, 1, 2, 0, 0, 2)))
    got = told(questions=[57], behind=[(1, 20)])
    check("a step behind a question: %s" % (got,), got[:2] == (OK, [clears]))
    got = told(kinds=[(1, 20)], questions=[23], stop_after=1)
    check("stops at a way: %s" % (got,), got[0] == STOPPED and len(got[1]) == 1 and got[2][5] == 3)
    for wrong in ({}, {"behind": [(1, 20)]}, {"kinds": [(1, 1)]}, {"questions": [23], "behind": [(1, 19)]}, {"questions": [15]},
                  {"questions": [1, 2, 3, 4]}, {"kinds": [(1, 20)] * 11}, {"kinds": [(1, 20)], "given": 1}):
        check("no ways of %s" % (wrong,), told(**wrong) == (WRONG_CALL, [], (0,) * 6))
    ask.people_count = 0
    got = told(kinds=[(1, 20)])
    check("nobody's steps aren't told: %s" % (got,), got == (OK, [], (5, 0, 2, 0, 1, 0)))


def counts(lib, game, check):
    """The four counts, over SPEAKS, VOICE_FILES and one invented character."""
    # The second map has scripts of its own that say nothing, the third is damaged, and the fourth has none.
    maps = (SPEAK_MAP, SWITCH_MAP, BAD_MAP, MAP)
    people = ((7, 712_000_010), (8, 712_000_011), (7, 712_000_011), (9, 712_000_001), (10, 5))
    got, rows, _ = tallies(lib, game, "talks", maps, people=people)
    of = collections.defaultdict(list)
    for what, which, n in rows:
        of[what].append((which, n))
    check("counts talks: %d %s" % (got, of[1]), got == OK and of[1] == [((UNSUPPORTED,), (5, 1, 0, 13, 0, 1))])
    calls = dict(of[2])
    check("the calls: %s" % calls, calls[1, 1] == (2, 4, 2, 2) and calls[1, 19] == (1, 2, 3, 3) and
          calls[1, 20] == (1, 1) and calls[1, 11][:2] == (3, 4))
    numbers = dict(of[3])
    check("their numbers: %s" % numbers, numbers[1, 1, 1] == (4, 0, 3) and numbers[1, 1, 2] == (2,) and
          numbers[1, 19, 1] == (2, 0, 0, 0, 2) and numbers[1, 19, 2] == (2, 0, 0, 1))
    # A run stops at a choice, so the question that asks for it never lies before a line.
    check("the questions: %s" % of[4], of[4] == [((23,), (1,)), ((56,), (1, 0, 0, 1)), ((57,), (1, 0, 0, 1))])
    check("held against: %s" % of[5], ((23, 1), (1,)) in of[5] and ((23, 2), (1,)) in of[5] and ((56, 1), (1,)) in of[5])
    check("answers that fit: %s" % of[6], ((19, 23), (1, 2, 2)) in of[6])
    check("the rows: %s %s" % (of[7], of[8]), of[7] == [((1,), (4, 1, 1, 3, 1))] and of[8] == [((1,), (2,)), ((2,), (1,))])
    check("whose they are: %s" % of[9], of[9] == [((), (3,)), ((1,), (2,)), ((2,), (3,)), ((3,), (1,)), ((4,), ())])
    check("the key: %s" % of[11], any(w == (56, 1) and n[:2] == (1, 1) for w, n in of[11]))
    check("each script halts once in each way", all(
        sum(n[0] for w, n in of[12] if (w + (0,) * 4)[:2] == (0, way)) == 5 for way in range(7)))
    check("behind the choice, a line after each of its two answers: %s" % of[13], ((100,), (1, 1)) in of[13] and
          ((1, 0, 9, 23), (1, 1)) in of[12] and ((100,), (2, 1)) in of[12])
    check("said, and done: %s %s" % (of[13][:1], of[14]), len(of[13]) >= 7 and len(of[14]) == 1 and of[14][0][1][1:] == ())
    check("what scripts ask where nothing happens: %s" % of[15], ((56,), (1,)) in of[15] and len(of[15]) >= 9)
    check("and where they stay: %s" % of[16], all(w[0] != 0 or w[2:3] != (56,) for w, n in of[16]))
    check("no number of a line, a text or a script: %s" % rows, not [
        r for r in rows for n in r[1] if n in {*range(5_000, 5_020), 777, *TEXTS} or n >= 712_000_000])

    # A talk without a line behind the key: what it asks and does on the way round, and what brings the line.
    got, rows, _ = tallies(lib, game, "talks", (SHY_MAP,), people=())
    of = collections.defaultdict(list)
    for what, which, n in rows:
        of[what].append((which, n))
    turn = {w: (n + (0,) * 4)[3] for w, n in of[11]}.get((56, 1), 0)
    check("on the way back to the key: %s %s" % (of[16], of[17]), got == OK and turn != 0 and
          ((turn, 2, 56, 1), (1,)) in of[16] and of[17] == [((1, 28), (1,))])
    check("a flag brings the line: %s" % of[18], of[18][0][0] == () and of[18][0][1][0] == 1 and of[18][1:] == [
        ((1, 1), ()), ((1, 2), ()), ((2,), (1, 1)), ((3, 1), (1,)), ((5, 1, 56), (1,))])
    check("and it isn't told: %s" % rows, not [r for r in rows if {SHY_FLAG, 5_003} & {*r[1], *r[2]}])

    # And one that nothing brings to its line: where it stops, and before which question.
    got, rows, _ = tallies(lib, game, "talks", (MUTE_MAP,), people=())
    near = sorted((which, n) for what, which, n in rows if what == 19)
    check("nearest to a line: %s" % near, got == OK and near == [
        ((0, 2), (1,)), ((1, 9, 0, 1), (1, 0, 1)), ((2, -2, 4, -3), (1,)),
        ((10, 1), (1,)), ((11, 9, 0, 2), (1, 0, 1)), ((12, -2, 4, -3), (1,))])

    got, rows, _ = tallies(lib, game, "voices", maps, people=people)
    want = [(20, (), (1, 0, 0, 1)), (21, (), (1,)), (22, (135,), (1, 15, 5, 5)), (23, (), (1, 2)), (24, (), (3, 0, 0, 3, 1)),
            (25, (), (2,)), (26, (0xFFFF, 1, 48_000), (1,)), (26, (0xFFFF, 2, 48_000), (1,)), (27, (), (1,)), (27, (2,), (1,)),
            (28, (MALFORMED,), (2,)), (29, (), (3, 3, 3, 2, 2, 1)), (29, (1,), (2, 1, 1, 1, 1, 1)),
            (30, (7,), (2,)), (30, (8,), (1,)), (30, (9,), ()), (30, (10,), ()),
            # One made as silence, of 8.5 s, that no row leads to; of the four people two have a voice in its bank.
            (31, (101, 12, 0, 2), (1, 1)), (32, (0, 3), (1, 1, 1)), (32, (0, 3, 2), (1, 1, 1)),
            *((33, (k,) if k else (), (1, 1, 0, 2)) for k in range(3))]
    check("counts voices: %d %s" % (got, rows), got == OK and rows == want)
    got, rows, _ = tallies(lib, game, "voices", (MAP,), people=())
    check("voices without people: %d" % got, got == OK and rows == [
        (what, of, n[:2] if what == 33 else n) for what, of, n in want if what != 30])

    got, rows, _ = tallies(lib, game, "speakers", maps, people=people)
    # 5000 alone has a recording of one channel; CAVE_FILES has a body with the talk 1, which begins like it, and like 5.
    want = [(50, (1,), (4, 4, 2, 1)), (51, (), (4, 3, 1, 1)), (52, (), (1, 1, 1, 1, 0, 1)), (53, (), (1, 1, 6, 3)),
            (54, (7,), (1, 0, 0, 1)), (54, (8,), ()), (54, (9,), ()), (54, (10,), (0, 0, 0, 0, 1, 1)),
            # No voice here is ten times its row, so the scripts' numbers tell none; the sheet gives 5000 to one talk.
            (48, (), (1, 0, 0, 0, 0, 1)), *((49, (person,), ()) for person in (7, 8, 9, 10)), (55, (), ()),
            (56, (0, 4, 5), (3, 1)), (56, (1, 4, 5), (2, 2)), (57, (), (1, 4, 3)), (58, (), (3,))]
    check("counts speakers: %d %s" % (got, rows[:len(want)]), got == OK and rows[:len(want)] == want)
    # Of the bank's four events nobody asks for one, by whose hash the names of the two and the one voices without an event are
    # looked for: with one event no two of its beginnings agree.
    ways = {way: [(of[1:], n) for what, of, n in rows[len(want):] if what == 59 and of[0] == way] for way in (1, 2, 3, 4)}
    check("looks for names: %s" % {w: (len(r), r[:2]) for w, r in ways.items()},
          [len(ways[w]) for w in ways] == [54, 52, 3, 3] and sum(map(len, ways.values())) == len(rows) - len(want) and
          ways[1][:2] == [((1,), (2, 1, 1)), ((1, 1), (2, 1, 1))] and ways[3][0] == ((8,), (1,)) and ways[4][1] == ((9,), ()))
    got, rows, _ = tallies(lib, game, "models")
    check("counts models: %d %s" % (got, rows), got == OK and rows == [
        (40, (), (2, 2, 1)), (41, (), (4, 2, 4, 2)), (42, (), (1,)), (43, (0, MALFORMED), (1,)), (44, (), (1, 1, 0, 0, 1)),
        (45, (), (0, 0, 1))])
    got, rows, _ = tallies(lib, game, "colours")
    check("counts colours: %d %s" % (got, rows), got == OK and rows == [
        (70, (0, NOT_FOUND), ()), (70, (1,), (2,)), (70, (2, NOT_FOUND), ()), (71, (), (2, 1)), (72, (), (2, 2, 1)),
        (73, (), (2, 2, 1, 0, 1)), (74, (), (1,)), (75, (0, UNSUPPORTED), (1,)), (75, (1, MALFORMED), (1,)),
        (76, (0x15, 0, 1), (1, 2)), (77, (1,), (1, 1)), (78, (), (1, 2, 1)), (79, (1,), (1, 2)), (80, (0, 2), (1, 2)),
        (81, (1, 8, 8, 1), (1,)), (82, (1,), (1,)), (83, (), ())])
    for which, counted in COUNTED.items():
        _, rows, whole = tallies(lib, game, which)
        check("as library_check counts: %s" % ((len(rows), digest_bytes(b"".join(whole))),),
              (len(rows), digest_bytes(b"".join(whole))) == counted)
        got, rows, _ = tallies(lib, game, which, stop_after=2)
        check("stops at a count of %s" % which, got == STOPPED and len(rows) == 2)
        got = {"most": 201} if which in ("models", "colours") else {"maps": ()}
        check("no count of %s" % which, tallies(lib, game, which, **got)[:2] == (WRONG_CALL, []))
    check("no models", all(tallies(lib, game, which, most=0)[0] == WRONG_CALL for which in ("models", "colours")))
    for wrong in ({"lines": LINES[::-1]}, {"lines": LINES[:1] * 2}, {"lines": ()}, {"texts": [2, 1]}, {"maps": (100_000_000,)},
                  {"people": ((1, 1),) * 1_025}):
        check("a wrong list: %s" % (str(wrong)[:60],), tallies(lib, game, "talks", **wrong)[:2] == (WRONG_CALL, []))
    check("no script at all", tallies(lib, game, "talks", (MAP,))[:2] == (NOT_FOUND, []))
    check("no script that can be read", tallies(lib, game, "talks", (BAD_MAP,))[:2] == (MALFORMED, []))
    check("counts for nobody", lib.en_dk_count_models(None, 1, TAKE_TALLY(lambda c, t: 0), None) == WRONG_CALL and
          lib.en_dk_count_talks(game, None, TAKE_TALLY(lambda c, t: 0), None) == WRONG_CALL)


def ground(lib, game, check):
    """The two calls about heights, over LAND and CAVE_FILES."""
    def heights(sheet, level_, room=None, puts=()):
        land, tiles = Land(), (TileGround * (41 * 41))()
        put, floors = (Put * max(1, len(puts)))(*(Put(*p, 7) for p in puts)), (Cave * max(1, len(puts)))()
        size = lib.en_dk_heights(game, sheet, level_, put, len(puts), None, 0, None, None, None, ctypes.byref(land))
        room = land.bytes if room is None else room
        out = ctypes.create_string_buffer(b"\xAA" * (room + 4), room + 4)
        whose = ctypes.create_string_buffer(b"\xAA" * (room // 2 + 4), room // 2 + 4)
        got = lib.en_dk_heights(game, sheet, level_, put, len(puts), out, room, whose, tiles, floors, ctypes.byref(land))
        check("keeps to its room for heights", out.raw[room:] == b"\xAA" * 4 == whose.raw[room // 2:])
        return size, got, land, tiles, (out.raw[:room], whose.raw[:room // 2]), floors

    def at(level_, out, x, z):                       # the sample nearest to a world position, and whose ground it is
        step = 4 << level_
        place = round((16_512 - z) / step) * (2624 // (1 << level_) + 1) + round((x - 7_040) / step)
        return struct.unpack_from("<h", out[0], place * 2)[0], out[1][place]

    def near(found, want):                           # the squares' own to a decimetre, the others to some metres
        return [w for _, w in found] == [w for _, w in want] and all(
            abs(a - b) <= (1 if w == 1 else 45) for (a, w), (b, _) in zip(found, want))

    for level_, side in ((0, 2625), (1, 1313), (2, 657)):
        size, got, land, tiles, out, _ = heights(0, level_)
        check("heights %d: %d %d" % (level_, size, got), (size, got) == (TOO_LARGE, OK))
        check("their size and place", (land.side, land.bytes, land.area, land.west, land.north) ==
              (side, side * side * 2, 60, 7_040, 16_512))
        x, z = 40 * 256, 36 * 256                    # the middle of the tile 40 by 36
        found = [at(level_, out, *p) for p in ((x, z), (x + 256, z), (x + 256 - 60, z + 60), (x + 512, z), (x, z + 300),
                                               (x - 300, z), (49 * 256, 37 * 256), (x + 3 * 256, z + 3 * 256))]
        check("the land's heights at level %d: %s" % (level_, found), 
              near(found, [*[(h, 1) for h in (100, 125, 110)], (105, 2), (105, 2), (105, 0), (105, 0), (105, 2)]))
        check("every sample has a height: %d %d" % (land.filled, land.sloped), land.filled == 2625 ** 2 - 257 * 257 and
              0 <= land.sloped - land.from_afar < 1000 and 60 < min(struct.unpack("<%dh" % side ** 2, out[0])) < 105)
        check("what the land is made of: %s %s" % (land.squares.numbers(), land.afar.numbers()),
              land.squares.numbers() == (2, 0, 5, 1, 0, 5, 1, NOT_FOUND) and
              land.afar.numbers() == (1, 0, 1, 0, 0, 1, 0, OK) and land.cut_short == 0)
        check("its samples: %d %d" % (land.from_squares, land.from_afar),
              land.from_squares == 129 * 65 and land.from_afar == 257 * 257 - 129 * 65 and land.from_maps == 0)
        check("the sea nobody sees: %d %d" % (land.slabs, land.slab_samples),
              (land.slabs, land.slab_samples, land.specks, land.marks) == (1, 65 * 65, 1, 1))
        check("by tile", all(t.squares + t.afar + t.maps + t.none == 65 * 65 for t in tiles) and
              sum(t.squares for t in tiles) >= land.from_squares and sum(t.afar for t in tiles) >= land.from_afar)
    # The cave put on both sheets, 400 m east and 800 m south of their corner: 40 m by 20 m of it, and the turned room.
    put = (7_040 + 400, 10, 16_512 - 800, CAVE)
    for sheet, puts, maps in ((1, [put], 11 * 6 + 6 * 6), (0, [(*put[:3], CAVE + 1), put], 11 * 6 + 6 * 6)):
        size, got, land, tiles, out, floors = heights(sheet, 0, None, puts)
        found = [at(0, out, 7_440 + x, 15_712 + z) for x, z in ((8, 8), (32, 8), (0, 0), (40, 20), (44, 8), (8, 24),
                                                                   (208, 92), (192, 108))]
        check("a cave on sheet %d: %d %s" % (sheet, got, found), (size, got) == (TOO_LARGE, OK) and
              [h for h, w in found if w] == [110, 130, 110, 130, 130] and
              [w for _, w in found] == [3] * 4 + [0, 0, 3, 0])
        check("the ground beside it", all(100 <= h <= 135 for h, w in found if not w))
        check("its ground: %d %d" % (land.from_maps, sum(t.maps for t in tiles)),
              land.from_maps == maps and sum(t.maps for t in tiles) >= maps and land.area == 60)
        floor = floors[len(puts) - 1]
        check("what came of it: %s" % (floor.numbers(),),
              (floor.cells, floor.standing, floor.pieces.why) == (300, 2, OK) and floor.pieces.maps == 1)
        if sheet == 0:
            check("one that isn't there", floors[0].numbers() == (0,) * 15 and floors[0].pieces.why == NOT_FOUND)
            check("with the land as it was", land.from_squares == 129 * 65)
    size, got, land, tiles, out, _ = heights(0, 2, 100)
    check("too little room for heights",
          got == TOO_LARGE and out == (b"\xAA" * 100, b"\xAA" * 50) and land.side == 657)
    for sheet, level_, want in ((10, 2, NOT_FOUND), (1, 2, UNSUPPORTED), (100, 2, WRONG_CALL), (0, 3, WRONG_CALL)):
        size, got, land, tiles, out, _ = heights(sheet, level_)
        check("no heights %d %d: %d" % (sheet, level_, got), got == want)
    check("heights for nobody", lib.en_dk_heights(None, 0, 2, None, 0, None, 0, None, None, None, None) == WRONG_CALL)
    check("no samples to write to", lib.en_dk_heights(game, 0, 2, None, 0, None, 100, None, None, None, None) == WRONG_CALL)
    check("no maps to put", lib.en_dk_heights(game, 1, 2, None, 1, None, 0, None, None, None, None) == WRONG_CALL)
    for puts in ([put] * 65, [(float("nan"), 0, 0, CAVE)], [(0, 0, 1e6, CAVE)], [(0, 0, 0, 100_000_000)]):
        size, got, land, tiles, out, _ = heights(1, 2, None, puts)
        check("no such maps %s: %d" % (puts[0], got), (size, got) == (WRONG_CALL, WRONG_CALL))

    def floor(map_, room=1000):
        cells, cave = (Cell * (room + 1))(), Cave()
        cells[room].height = 77
        got = lib.en_dk_cave_floor(game, map_, cells, room, ctypes.byref(cave))
        check("keeps to its room for cells", cells[room].height == 77)
        return got, cave, [(c.row, c.column, c.height) for c in cells[:cave.cells if got == OK else 0]]

    got, cave, cells = floor(CAVE)
    check("a cave: %d %s %s" % (got, cave.numbers(), cave.pieces.numbers()),
          got == OK and cave.numbers() == (300, 3, 2, 2, 0, 1, 600, 300, 0, 1, 40, 0, 0, 1, 0) and
          cave.pieces.numbers() == (1, 0, 3, 0, 0, 5, 0, OK))
    check("its floor", cells == [(r, c, 1.0 if c < 10 else 3.0) for r in range(10) for c in range(20)] +
          [(r, c, 3.0) for r in range(40, 50) for c in range(100, 110)])
    got, cave, cells = floor(CAVE, 299)
    check("too little room for cells", got == TOO_LARGE and cave.cells == 300)
    for map_, want in ((CAVE + 1, NOT_FOUND), (BAD_MAP, MALFORMED), (100_000_000, WRONG_CALL)):
        got, cave, cells = floor(map_)
        check("no cave %d: %d" % (map_, got), got == want and cave.cells == 0)
    check("no cells to write to", lib.en_dk_cave_floor(game, CAVE, None, 5, None) == WRONG_CALL)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--library", required=True)
    p.add_argument("--checker", required=True)
    p.add_argument("--work", required=True)
    p.add_argument("--wine", default="", help="run a Windows build's checker under this")
    p.add_argument("--only-python", action="store_true", help=argparse.SUPPRESS)
    p.add_argument("--only-checker", action="store_true", help="for a library that Python can't load, a sanitizer's")
    p.add_argument("--oodle", default="", help="the tests' stand-in for the player's Oodle library")
    a = p.parse_args()
    h = helpers()
    rng = random.Random(11)
    problems = []

    def check(what, ok):
        if not ok:
            problems.append(what)

    first = ["Quillonberry Westfennel", "", "Härrow \u2014 fen \U0001F342", "two\nlines"]
    second = ["Marrow"] * 30
    rows = [(0, 100 + i, t) for i, t in enumerate(first)] + [(1, 100 + i, t) for i, t in enumerate(second)]
    # A number without a text, which is not an empty one.
    bare = bytearray(h.text_table(first))
    bare[0x28 + 16 + 8:0x28 + 16 + 16] = bytes(8)
    menus = [(0, n, None if n == 101 else t) for _, n, t in rows[:4]]
    odd = b"no table at all, and long enough to have a header" * 2
    odd = b"\1" + odd[1:]  # a table begins with 0
    wants = {(0, 0): (OK, rows, 0), (1, 0): (OK, menus, 1), (0, 1): (MALFORMED, [], 0), (1, 2): (NOT_FOUND, [], 0),
             (0, 2): (OK if a.oodle else NO_OODLE, rows[:4] if a.oodle else [], 0)}

    # What stands in the invented map, and how the library has to hand it over: its models are two characters and an asset.
    models = ["c1230", "AEG099_060", "c0000"]
    parts = [(2, 0, 60_433_900, (12_300_000, 0), (1.5, -2.25, 3), (0, 90, 0)),
             (13, 1, 0, None, (4, 5, 6), (0, 0, 0)),
             (10, 2, 0, (-1, 100_006_000), (0, 0, -7.5), (0, -45, 0)),
             (2, -1, 0xFFFFFFFF, None, (0, 0, 0), (0, 0, 0))]
    placed = [(t, {0: 1230, 2: 0}.get(m, -1), e, c, p, r) for t, m, e, c, p, r in parts]

    sheets = [(0, [(0, 3, 7, 1, 5), (0, 3, 8, 0, 0)]), (10, [(1, 0, 2, 1, 0x80000001)])]
    masked = [(sheet, *m) for sheet, rows_ in sheets for m in rows_]

    game = os.path.join(a.work, "a gäme folder")
    if not a.only_python:
        shutil.rmtree(a.work, ignore_errors=True)
        os.makedirs(game)
        key = h.pair(rng)
        both = [("A.fmg", h.text_table(first)), ("B.fmg", h.text_table(second))]
        files = {"/msg/engus/item.msgbnd.dcx": h.binder(both),
                 "/msg/engus/menu.msgbnd.dcx": h.binder([("A.fmg", bytes(bare)), ("Odd.fmg", odd)]),
                 # What the count of the speakers finds: the texts 5000 to 5003, beside a table that is no text's
                 "/msg/engus/menu_dlc01.msgbnd.dcx": h.binder([("Odd.fmg", odd), ("Said.fmg", h.text_table(second[:4], 5_000))]),
                 "/map/mapstudio/m60_43_39_00.msb.dcx": placement(models, parts),
                 "/map/mapstudio/m11_00_00_00.msb.dcx": placement(models, parts)[:-0x18],
                 "/map/mapstudio/m12_05_00_00.msb.dcx": placement(models, parts, 75),
                 "/map/mapstudio/m12_07_00_00.msb.dcx": placement(models, parts[:3], 51),
                 "/map/mapstudio/m12_06_00_00.msb.dcx": b"MSB \2" + placement(models, parts)[5:],
                 "/map/mapstudio/m12_08_00_00.msb.dcx": placement(models, [
                     (2, 0, 12_080_700, (12_300_000, 0), (0, 0, 0), (0, 0, 0), GROUPS),
                     (2, 0, 12_080_701, (12_300_001, 0), (0, 0, 0), (0, 0, 0), GROUPS),
                     (10, 2, 0, (-1, 0), (0, 0, 0), (0, 0, 0), NONE8),
                     (2, 0, 12_080_702, (12_300_000, 0), (0, 0, 0), (0, 0, 0))]),
                 "/event/m12_08_00_00.emevd.dcx": script(SWITCHING),
                 "/script/talk/m12_08_00_00.talkesdbnd.dcx": h.binder([
                     ("x\\y\\t712000001.esd", talk_script(SEVERAL)), ("t712000002.esd", b"fSSL" + talk_script(CLEARS)[4:]),
                     ("t712000003.esd", talk_script(CLEARS)), ("other.txt", b"none"),
                     ("t712000004.esd", talk_script(ASKS_NINE))]),
                 "/script/talk/m11_00_00_00.talkesdbnd.dcx": b"no binder at all" * 9,
                 # Two talks whose heads say another number of calls, and of inner heads, than there are
                 "/script/talk/m12_06_00_00.talkesdbnd.dcx": h.binder([
                     ("t712000001.esd", stated(talk_script(CLEARS), 0x40, 9)),
                     ("t712000002.esd", stated(talk_script(CLEARS), 0x20, 2))]),
                 "/event/m60_43_39_00.emevd.dcx": script(SCRIPT),
                 "/event/common_func.emevd.dcx": script(SHARED),
                 "/event/common.emevd.dcx": script([(0, [(2003, 15, struct.pack("<I", 801)), (2003, 22, struct.pack(
                     "<III", 9_200, 9_300, 0))], [])]),
                 "/event/m11_00_00_00.emevd.dcx": script(SCRIPT)[:-4],
                 "/event/m12_05_00_00.emevd.dcx": b"EVD\0\1" + script(SCRIPT)[5:],
                 "/msg/engus/item_dlc01.msgbnd.dcx": b"no binder at all" * 9,
                 "/msg/engus/item_dlc02.msgbnd.dcx": h.dcx(h.binder([("A.fmg", h.text_table(first))]))}
        for path, content in {**LAND, **CAVE_FILES}.items():
            files[path] = h.binder([("a.flver", content)]) if ".mapbnd" in path else content
        files["/menu/71_maptile.mtmskbnd.dcx"] = h.binder(
            [("x\\MENU_MapTile_M%02d.mtmsk" % sheet, masks_of(rows_)) for sheet, rows_ in sheets] +
            [("x\\MENU_MapTile_M11.mtmsk", b"no list"), ("x\\Other.txt", b"none")])
        files["/menu/71_maptile.tpfbhd"], files["/menu/71_maptile.tpfbdt"] = split_binder(
            [("x\\MENU_MapTile_%s.tpf.dcx" % name, content) for name, content in (
                ("M10_L1_00_02_00000000", tile(SECOND)), ("M00_L9_03_07_00000000", tile(SECOND)),
                ("M00_L0_03_07_00000005", tile(FIRST)),
                ("M00_L0_03_07_00000000", tile(SECOND)), ("M00_L0_03_08_00000000", b"none"))])
        files["/menu/hi/00_solo.tpfbhd"], files["/menu/hi/00_solo.tpfbdt"] = split_binder(
            [("x\\MENU_%s.tpf.dcx" % name, content) for name, content in (
                ("Knowledge_00001", tile(FIRST)), ("Knowledge_00002", tile(FIRST, 4)), ("Knowledge_00007", tile(SECOND)),
                ("Knowledge_00008", b"none"), ("Other_00009", tile(FIRST)))])
        files["/script/talk/m12_09_00_00.talkesdbnd.dcx"] = h.binder([
            ("t712000010.esd", talk_script(SPEAKS)), ("t712000011.esd", talk_script(SPEAKS_TOO))])
        files["/script/talk/m12_17_00_00.talkesdbnd.dcx"] = h.binder([("t712017010.esd", talk_script(SHY))])
        files["/script/talk/m12_18_00_00.talkesdbnd.dcx"] = h.binder([("t712018010.esd", talk_script(MUTE))])
        files.update(VOICE_FILES)
        files["/chr/c0010.chrbnd.dcx"] = h.binder([("x\\c0010.hkx", b"none"), ("x\\c0010.flver", level((0, 0), (1, 1), 1, worn="x:\\y\\Coat.matxml"))])
        files.update((path, h.binder(inner)) for path, inner in MOVEMENT_FILES.items())
        files["/event/m12_11_00_00.emevd.dcx"] = script(PLAYING)
        files["/material/allmaterial_dlc01.matbinbnd.dcx"] = h.binder([
            ("x\\coat.matbin", material([("Normal", "x\\chr\\c0010\\n.tif"), ("Albedo", "x\\chr\\c0010\\Tile.tif")])),
            ("x\\other.matbin", b"MAB\0" + bytes(60))])
        files["/chr/c4321.chrbnd.dcx"] = b"no binder at all" * 9
        files["/chr/c0010_h.texbnd.dcx"] = h.binder([("x\\c0010.tpf", tile(FIRST))])
        files["/chr/c9998_l.texbnd.dcx"] = h.binder([("x\\c9998.tpf", tile(SECOND)), ("x\\c9998.txt", b"no pack")])
        bhd, bdt = h.archive(rng, files, key)
        for end, data in ((".bhd", bhd), (".bdt", bdt), (".exe", h.executable(h.der(key[0])))):
            with open(os.path.join(game, "agame" + end), "wb") as f:
                f.write(data)
        if a.oodle:
            shutil.copy(a.oodle, os.path.join(game, "oo2core_6_win64.dll"))
    exe = os.path.abspath(os.path.join(game, "agame.exe"))
    if a.only_python:
        from_python(os.path.abspath(a.library), exe, wants, placed, masked, check)
        print("\n".join(problems), end="")
        return 1 if problems else 0

    if a.wine:
        exe = "Z:" + exe.replace("/", "\\")
    for (binder, layer), (answer, want, refused) in wants.items():
        for stop in ([], ["3"]):
            if stop and len(want) < 3:
                continue
            args = [a.checker, os.path.abspath(a.library), exe, "engus", str(binder), str(layer), *stop]
            if a.wine:
                args = [a.wine, args[0], "Z:" + args[1].replace("/", "\\"), *args[2:]]
            r = subprocess.run(args, capture_output=True, text=True)
            lines = r.stdout.split("\n")
            check("the checker: exit %d %s" % (r.returncode, r.stderr), r.returncode == 0 and not r.stderr)
            check("loads", lines[0].startswith("abi 28 label 0."))
            check("opens: " + lines[1],
                  lines[1] == "open 0 archives 1 usable 1 oodle %d" % (OK if a.oodle else NO_OODLE))
            seen = want[:3] if stop else want
            end = "calls %d sum %s" % (len(seen), digest(seen))
            check("reads the same twice: %s" % lines[2:4], lines[2] == lines[3] and lines[2].endswith(end))
            check("answers: " + lines[2], lines[2].startswith("text %d " % (STOPPED if stop else answer)))
            check("lets go, and says nothing more", lines[4:] == ["let go 1", ""])
    given = [w for w in placed if w[0] in (2, 10)]
    data = b"".join(struct.pack("<IiIIii6f", t, m, e, 1 if c else 0, *(c or (0, 0)), *p, *r)
                    for t, m, e, c, p, r in given)
    whole = pixels_of(FIRST)
    small = b"".join(whole[(y * 8 + x) * 4:][:4] for y in (0, 4) for x in (0, 4))
    for what, want in (
            (("places", MAP, 1 << 2 | 1 << 10), "places 0 version 73 parts 4 given 3 odd 0 through 1 models 3 "
             "characters 2 amiss 0 0 strange 1 calls 3 sum " +
             digest_bytes(data)),
            (("fights", MAP, 0), "fights 0 version 205 events 2 steps 6 amiss 0 0 shared 0 given 3 runs 3 lost 1 short 0 "
             "odd 0 nameless 0 hidden 1 falls 1 cut 0 header 0 calls 3 sum " +
             digest_bytes(b"".join(struct.pack("<6I", *f) for f in FOUGHT))),
            (("flags", MAP, 9_100), "flags 0 version 205 given 2 runs 3 lost 1 odd 0 alone 2 ranges 1 odd 0 own 0 calls 2 "
             "sum " + digest_bytes(b"".join(struct.pack("<7I", *r) for r in FLAGGED[1:]))),
            (("bodies", SWITCH_MAP, 12_300_001), "bodies 0 version 73 characters 4 given 1 grouped 2 cramped 1 calls 1 "
             "sum " + digest_bytes(struct.pack("<IiI8I", 12_080_701, 12_300_001, 2, *GROUPS))),
            (("switches", SWITCH_MAP, 12_080_700), "switches 0 version 205 given 2 runs 3 odd 0 switches 4 unreached 0 "
             "jumps 10 lost 0 passed 0 calls 2 sum " +
             digest_bytes(b"".join(struct.pack("<30I", *s[:6], *s[6], *s[7], *s[8]) for s in SWITCHED[:2]))),
            (("movements", 10, 5_011), "movements 0 binders 2 unread 0 why 0 files 3 tables 2 amiss 1 entries 3 looked 1 "
             "silent 0 calls 1 sum " + digest_bytes(struct.pack("<5I", *MOVED[1]))),
            (("turnings", 11, 5_012), "turnings 0 binders 1 unread 0 files 5 other 1 still 0 unclear 0 read 4 agree 4 turned 4 "
             "calls 4 sum " + digest_bytes(b"".join(struct.pack("<3Ii2I", *r) for r in (TURNED[0], *TURNED[3:])))),
            (("plays", PLAY_MAP, 12_110_700), "plays 0 version 205 given 4 runs 1 odd 1 played 2 turned 2 named 2 calls 4 sum " +
             digest_bytes(b"".join(struct.pack("<4IiI", *r) for r in PLAYED))),
            (("talks", SWITCH_MAP, 3_483), "talks 0 files 5 talks 3 unread 1 amiss 0 given 4 states 15 sets 4 calls 4 sum " +
             digest_bytes(b"".join(struct.pack("<9I", *t) for t in TALKS if t[2] in (0, 3_483)))),
            (("sets", SWITCH_MAP, 3_500), "sets 0 given %d switches 2 unreached 0 calls %d sum " % (
                len(SET_ASKS), len(SET_ASKS)) + digest_bytes(b"".join(struct.pack("<11I", *r) for r in SET_ASKS))),
            (("talk_flags", SWITCH_MAP, 712_000_001), "talk_flags 0 talks 3 given 8 states 4 sets 2 calls 8 sum " +
             digest_bytes(b"".join(struct.pack("<4I", *r) for r in TALK_FLAGS if r[0] == 712_000_001 or not r[1]))),
            (("threads", MAP, 6), "threads 0 of 6 the same 6 calls %d" % (50 * (len(placed) + len(FOUGHT)))),
            (("masks", 0, 0), "masks 0 sheets 2 refused 1 why 4 given 3 calls 3 sum " +
             digest_bytes(b"".join(struct.pack("<6I", *m) for m in masked))),
            (("forms", ICONS, 200), "forms 0 places 5 0 0 packs 5 numbers 4 others 1 opened 4 unread 1 why 4 images 3 odd 0 "
             "why 0 largest %d forms 2 calls 2 sum " % len(tile(FIRST)) +
             digest_bytes(b"".join(struct.pack("<6I", *f) for f in ICON_FORMS))),
            *((("count", which, 200 if which in ("models", "colours") else SPEAK_MAP), "count 0 calls %d sum %s" % counted)
              for which, counted in COUNTED.items()),
            (("tile", 307, 5), "tile 6 then 0 size 8x8 bytes 256 seen 64 sum " + digest_bytes(whole)),
            (("tile", 307, 5, 4), "tile 6 then 0 size 2x2 bytes 16 seen 4 sum " + digest_bytes(small)),
            (("tile", 10010002, 0), "tile 6 then 0 size 8x8 bytes 256 seen 0 sum " + digest_bytes(bytes(256))),
            (("tile", 10010002, 0, 1, WHOLE),
             "tile 6 then 0 size 8x8 bytes 256 seen 64 sum " + digest_bytes(pixels_of(SECOND))),
            (("heights", 0, 2, CAVE),
             "heights 6 then 0 side 657 bytes 863298 from 8385 57664 102 cut 0 squares 2 5 1 afar 1 1 0 floor 300"),
            (("cave", CAVE, 1000), "cave 0 cells 300 seeds 3 standing 2 on top 2 other way 0 layers 600 reached 300"),
            (("tile", 308, 5), "tile 1 then 1 size 0x0 bytes 0 seen 0 sum " + digest_bytes(b""))):
        args = [a.checker, os.path.abspath(a.library), exe, *map(str, what)]
        if a.wine:
            args = [a.wine, args[0], "Z:" + args[1].replace("/", "\\"), *args[2:]]
        lines = subprocess.run(args, capture_output=True, text=True).stdout.split("\n")
        check("%s twice: %s" % (what, lines[2:4]), lines[2:4] == [want] * 2)
    if not a.wine and not a.only_checker:
        r = subprocess.run([sys.executable, "-I", os.path.abspath(__file__), "--only-python", "--library", a.library,
                            "--checker", a.checker, "--work", a.work], capture_output=True, text=True)
        check("from Python: exit %d\n%s%s" % (r.returncode, r.stdout, r.stderr),
              r.returncode == 0 and not r.stdout and not r.stderr)
    for x in dict.fromkeys(problems):
        print("library_test: FAILED: " + x)
    print("library_test: %s" % ("FAILED" if problems else "clean"))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
