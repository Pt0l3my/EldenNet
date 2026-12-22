"""The devkit's library through its C interface (devkit/library/eldennet_devkit.h), on an invented game folder this test
writes with cli_test.py's own helpers: from C++ by library_check, which loads and lets go of it, and from Python by
ctypes, as DataPiler's helper process does. Every text has to come back as it was written, and nothing may be printed.

With --wine the Windows build's library_check runs under it, and the ctypes half is left out."""
import argparse
import ctypes
import importlib.util
import os
import random
import shutil
import struct
import subprocess
import sys

OK, NOT_FOUND, MALFORMED, UNSUPPORTED, NO_OODLE, STOPPED, WRONG_CALL = 0, 1, 4, 7, 9, 10, 100
MASK = 2 ** 64 - 1
MAP, BAD_MAP, LATER_MAP, OTHER_MAP = 60433900, 11000000, 12050000, 12060000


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
    _fields_ = [(n, ctypes.c_uint32) for n in ("version", "parts", "given", "odd")]


TAKE_PLACE = ctypes.CFUNCTYPE(ctypes.c_int32, ctypes.c_void_p, ctypes.POINTER(Place))


def placement(models, parts, version=73):
    """A placement file with two lists. A part is (type, model, entity, None or (row, talk), position, turn)."""
    def wide(text):
        return text.encode("utf-16-le") + b"\0\0"

    def record(model):
        return struct.pack("<QIIQIIQ", 0x28, 2, 0, 0, 1, 0, 0) + wide(model)

    def part(p):
        type_, model, entity, character, position, turn = p
        out = struct.pack("<QIIIiQ", 0xB8, 7, type_, 0, model, 0) + struct.pack("<9f", *position, *turn, 1, 1, 1)
        out += bytes(0x60 - len(out)) + struct.pack("<QQ", 0xC8, 0xD0 if character else 0)
        out += bytes(0xB8 - len(out)) + wide("part")
        out += bytes(0xC8 - len(out)) + struct.pack("<II", entity, 0)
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


class Count(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ("tables", "refused", "why", "numbers", "texts")]


TAKE = ctypes.CFUNCTYPE(ctypes.c_int32, ctypes.c_void_p, ctypes.c_uint32, ctypes.c_int32, ctypes.c_void_p,
                        ctypes.c_uint32)


def load(path):
    lib = ctypes.CDLL(path)
    lib.en_dk_abi.restype = ctypes.c_uint32
    lib.en_dk_label.restype = ctypes.c_char_p
    lib.en_dk_open.argtypes = [ctypes.c_char_p, ctypes.POINTER(ctypes.c_void_p), ctypes.POINTER(About)]
    lib.en_dk_close.argtypes, lib.en_dk_close.restype = [ctypes.c_void_p], None
    lib.en_dk_text.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_uint32, ctypes.c_uint32, TAKE,
                               ctypes.c_void_p, ctypes.POINTER(Count)]
    lib.en_dk_places.argtypes = [ctypes.c_void_p, ctypes.c_uint32, ctypes.c_uint32, TAKE_PLACE, ctypes.c_void_p,
                                 ctypes.POINTER(PlaceCount)]
    return lib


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


def from_python(library, exe, wants, placed, check):
    lib = load(library)
    check("the interface's number", lib.en_dk_abi() == 2 and lib.en_dk_label().startswith(b"0."))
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
              (count.version, count.parts, count.given, count.odd) == (73, len(placed), len(want), 0))
    got, rows, count = places(MAP, 1 << 2, stop_after=1)
    check("stops at a place", got == STOPPED and len(rows) == 1 and count.given == 1)
    # A version nobody checked the reader against: its number, and what it reads as, but never as a good answer. A file
    # whose head is another's gives nothing.
    got, rows, count = places(LATER_MAP, 1 << 2 | 1 << 10)
    check("a later version: %d" % got, got == UNSUPPORTED and rows == [w for w in placed if w[0] in (2, 10)] and
          (count.version, count.parts, count.given) == (75, len(placed), 3))
    got, rows, count = places(OTHER_MAP, 1 << 2)
    check("another head: %d" % got, got == UNSUPPORTED and not rows and (count.version, count.given) == (73, 0))
    for map_, types, want in ((MAP + 1, 4, NOT_FOUND), (BAD_MAP, 4, MALFORMED), (100_000_000, 4, WRONG_CALL),
                              (MAP, 0, WRONG_CALL)):
        got, rows, count = places(map_, types)
        check("no places %d %d: %d" % (map_, types, got), got == want and not rows and count.given == 0)
    lib.en_dk_close(game)
    lib.en_dk_close(None)

    none = ctypes.c_void_p(1)
    for path, want in ((exe + ".no", NOT_FOUND), (os.path.splitext(exe)[0] + ".bhd", MALFORMED),
                       (os.path.basename(exe), WRONG_CALL), (os.path.dirname(exe), None)):
        got = lib.en_dk_open(os.fsencode(path), ctypes.byref(none), None)
        check("doesn't open: %d, not %s" % (got, want), (got == want if want is not None else got != OK)
              and none.value is None)
    check("no place for the game", lib.en_dk_open(os.fsencode(exe), None, None) == WRONG_CALL)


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

    game = os.path.join(a.work, "a gäme folder")
    if not a.only_python:
        shutil.rmtree(a.work, ignore_errors=True)
        os.makedirs(game)
        key = h.pair(rng)
        both = [("A.fmg", h.text_table(first)), ("B.fmg", h.text_table(second))]
        files = {"/msg/engus/item.msgbnd.dcx": h.binder(both),
                 "/msg/engus/menu.msgbnd.dcx": h.binder([("A.fmg", bytes(bare)), ("Odd.fmg", odd)]),
                 "/map/mapstudio/m60_43_39_00.msb.dcx": placement(models, parts),
                 "/map/mapstudio/m11_00_00_00.msb.dcx": placement(models, parts)[:-0x18],
                 "/map/mapstudio/m12_05_00_00.msb.dcx": placement(models, parts, 75),
                 "/map/mapstudio/m12_06_00_00.msb.dcx": b"MSB \2" + placement(models, parts)[5:],
                 "/msg/engus/item_dlc01.msgbnd.dcx": b"no binder at all" * 9,
                 "/msg/engus/item_dlc02.msgbnd.dcx": h.dcx(h.binder([("A.fmg", h.text_table(first))]))}
        bhd, bdt = h.archive(rng, files, key)
        for end, data in ((".bhd", bhd), (".bdt", bdt), (".exe", h.executable(h.der(key[0])))):
            with open(os.path.join(game, "agame" + end), "wb") as f:
                f.write(data)
        if a.oodle:
            shutil.copy(a.oodle, os.path.join(game, "oo2core_6_win64.dll"))
    exe = os.path.abspath(os.path.join(game, "agame.exe"))
    if a.only_python:
        from_python(os.path.abspath(a.library), exe, wants, placed, check)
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
            check("loads", lines[0].startswith("abi 2 label 0."))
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
    args = [a.checker, os.path.abspath(a.library), exe, "places", str(MAP), str(1 << 2 | 1 << 10)]
    if a.wine:
        args = [a.wine, args[0], "Z:" + args[1].replace("/", "\\"), *args[2:]]
    lines = subprocess.run(args, capture_output=True, text=True).stdout.split("\n")
    check("the places twice: %s" % lines[2:4], lines[2:4] == ["places 0 version 73 parts 4 given 3 odd 0 calls 3 sum " +
                                                             digest_bytes(data)] * 2)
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
