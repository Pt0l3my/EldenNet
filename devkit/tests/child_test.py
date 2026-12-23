"""The dashboard's reader, eldennet-devkit.exe, through its two pipes (proposal 0013 §13), on invented game folders this
test writes. The messages are written and read here by a second hand, not by the devkit's own library: a head has to be
the one text the rules allow for it.

With --wine the Windows build's program runs under it."""
import argparse
import importlib.util
import json
import os
import random
import shutil
import signal
import struct
import subprocess
import sys
import time

COLOURS = [(i * 2654435761 >> 16) & 0xFFFF for i in range(4096)]  # a tile's 64 by 64 blocks
WORDS = ["Quillonberry", "Westfennel", "Härrow", "Marrow", "agame", "folder", "MapTile", "AEG"]
PARTS = ("masks", "tiles", "tile", "items", "menus", "placement", "model")
WIDE = 64


def helpers(name):
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), name + ".py")
    spec = importlib.util.spec_from_file_location("en_devkit_" + name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def head_of(fields):
    return json.dumps(fields, sort_keys=True, separators=(",", ":")).encode()


def message(fields, body=b""):
    head = head_of(fields)
    return struct.pack("<II", len(head), len(body)) + head + body


def model():
    """A model without a mesh."""
    head = b"FLVER\0L\0" + struct.pack("<9I", 0x2001A, 0, 0, 0, 0, 0, 0, 0, 0)[:36]
    return (head + bytes(24) + bytes(8) + struct.pack("<BBHI", 16, 1, 0, 0)).ljust(0x80, b"\0")


class Talk:
    def __init__(self, command, cwd):
        self.p = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                                  cwd=cwd, bufsize=0)
        self.heads = []

    def say(self, data):
        try:
            self.p.stdin.write(data)
        except (BrokenPipeError, OSError):
            pass  # it has ended, and its code says why

    def exactly(self, n):
        out = b""
        while len(out) < n:
            piece = self.p.stdout.read(n - len(out))
            if not piece:
                return None
            out += piece
        return out

    def hear(self):
        """The next answer's fields and body, or None when there is none."""
        lengths = self.exactly(8)
        if lengths is None:
            return None
        head, body = struct.unpack("<II", lengths)
        head, body = self.exactly(head), self.exactly(body)
        fields = json.loads(head)
        if head_of(fields) != head:
            raise ValueError("a head that isn't written as the rules have it")
        self.heads.append(head.decode())
        return fields, body

    def close(self):
        """Closes its input: its exit code, the seconds it took to end, and what it said besides."""
        begin = time.monotonic()
        try:
            self.p.stdin.close()
        except OSError:
            pass
        try:
            code = self.p.wait(30)
        except subprocess.TimeoutExpired:
            self.p.kill()
            code = "none, it had to be killed"
        took = time.monotonic() - begin
        rest, printed = self.p.stdout.read(), self.p.stderr.read()
        self.p.stdout.close(), self.p.stderr.close()
        return code, took, rest, printed


def games(work, oodle):
    """Two invented games: one with all that the tools need, and one with a fault nearly everywhere."""
    h, lib = helpers("cli_test"), helpers("library_test")
    rng = random.Random(13)
    key = h.pair(rng)
    first = ["Quillonberry Westfennel", "", "gone", "Härrow \u2014 fen \U0001F342"]
    bare = bytearray(h.text_table(first))
    bare[0x28 + 16 + 16:0x28 + 16 + 24] = bytes(8)  # the number 102 has no text, and 101 has an empty one
    models = ["m42360000", "AEG099_060"]
    masks = [(0, [(0, 3, 7, 1, 5), (0, 3, 8, 1, 0), (0, 3, 9, 0, 0), (0, 37, 40, 1, 1), (0, 5, 5, 1, 9),
                  (2, 8, 0, 1, 0), (4, 1, 1, 1, 0)]),
             (1, [(0, 3, 7, 1, 0)]), (11, [(0, 0, 0, 1, 0)])]
    plain, dark = lib.tile(COLOURS, WIDE), lib.tile([0] * 4096, WIDE)
    tiles = [("M00_L0_03_07_00000005", plain), ("M00_L0_03_07_00000001", dark), ("M00_L0_03_08_00000000", dark),
             ("M00_L0_03_09_00000000", plain), ("M00_L0_37_40_00000001", plain), ("M00_L2_08_00_00000000", plain),
             ("M01_L0_03_07_00000000", plain)]
    whole = {"/msg/engus/item.msgbnd.dcx": b"never read, as a newer layer stands beside it",
             "/msg/engus/item_dlc01.msgbnd.dcx": h.binder(
                 [("A.fmg", bytes(bare)), ("B.fmg", h.text_table(["Marrow"] * 30))]),
             "/msg/engus/menu.msgbnd.dcx": h.binder([("A.fmg", h.text_table(first))]),
             # The writer calls every model a character's: its type 2 becomes 0, a piece of the map.
             "/map/mapstudio/m60_42_36_00.msb.dcx": lib.placement(
                 models, [(2, 1, 0, (1, 2), (0, 0, 0), (0, 0, 0))]).replace(
                     struct.pack("<QIIQIIQ", 0x28, 2, 0, 0, 1, 0, 0), struct.pack("<QIIQIIQ", 0x28, 0, 0, 0, 1, 0, 0)),
             "/map/m60/m60_42_36_00/m60_42_36_00_42360000.mapbnd.dcx": h.binder([("x\\piece.flver", model())])}
    whole["/menu/71_maptile.mtmskbnd.dcx"] = h.binder(
        [("x\\MENU_MapTile_M%02d.mtmsk" % sheet, lib.masks_of(rows)) for sheet, rows in masks])
    whole["/menu/71_maptile.tpfbhd"], whole["/menu/71_maptile.tpfbdt"] = lib.split_binder(
        [("x\\MENU_MapTile_%s.tpf.dcx" % name, content) for name, content in tiles])
    faulty = {"/msg/engus/item.msgbnd.dcx": h.dcx(h.binder([("A.fmg", h.text_table(first))])),
              "/msg/engus/menu.msgbnd.dcx": h.binder([("A.fmg", h.text_table(first)), ("Odd.fmg", b"\1no table" * 12)]),
              "/map/mapstudio/m60_42_36_00.msb.dcx": lib.placement(models[1:], []),
              "/menu/71_maptile.mtmskbnd.dcx": h.binder(
                  [("x\\MENU_MapTile_M00.mtmsk", lib.masks_of([(0, 1, 1, 1, 0)]))])}
    faulty["/menu/71_maptile.tpfbhd"], faulty["/menu/71_maptile.tpfbdt"] = lib.split_binder(
        [("x\\MENU_MapTile_M00_L0_01_01_00000000.tpf.dcx", lib.tile([7] * 4))])
    out = []
    for name, files in (("a gäme folder", whole), ("another folder", faulty)):
        folder = os.path.join(work, name)
        os.makedirs(folder)
        bhd, bdt = h.archive(rng, files, key)
        for end, data in ((".bhd", bhd), (".bdt", bdt), (".exe", h.executable(h.der(key[0])))):
            with open(os.path.join(folder, "agame" + end), "wb") as f:
                f.write(data)
        if oodle:
            shutil.copy(oodle, os.path.join(folder, "oo2core_6_win64.dll"))
        out.append(os.path.join(folder, "agame.exe"))
    return *out, first, lib.pixels_of(COLOURS, WIDE), lib.pixels_of([0] * 4096, WIDE)


def cut(pixels, columns):
    """The tile with only its first `columns` columns left of the map."""
    out = bytearray(pixels)
    for y in range(256):
        out[(y * 256 + columns) * 4:(y + 1) * 1024] = bytes((256 - columns) * 4)
    return bytes(out)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--child", required=True)
    p.add_argument("--work", required=True)
    p.add_argument("--wine", default="", help="run a Windows build's program under this")
    p.add_argument("--oodle", default="", help="the tests' stand-in for the player's Oodle library")
    p.add_argument("--soon", type=float, default=0, help="seconds that it may take to end; 1, or 5 under Wine")
    a = p.parse_args()
    problems = []

    def check(what, ok):
        if not ok:
            problems.append(what)

    shutil.rmtree(a.work, ignore_errors=True)
    here = os.path.join(a.work, "here")
    os.makedirs(here)
    whole, faulty, first, plain, dark = games(os.path.abspath(a.work), a.oodle)
    before = {(d, f): os.path.getsize(os.path.join(d, f)) for d, _, fs in os.walk(a.work) for f in fs}
    command = ([a.wine] if a.wine else []) + [os.path.abspath(a.child)]
    soon = a.soon or (5 if a.wine else 1)  # seconds to end in
    heads = []

    def path_of(exe):
        return ("Z:" + exe.replace("/", "\\") if a.wine else exe).encode()

    def opening(exe):
        return message({"t": "open", "v": 1}, path_of(exe))

    def talk(what, data, wants, code, close=True):
        """Sends all of `data` at once, and expects these answers, then its end with `code` once the input closes."""
        t = Talk(command, here)
        for piece in data if isinstance(data, list) else [data]:
            t.say(piece)
        for want in wants:
            got = t.hear()
            if got is None:
                check("%s: no answer where %s was expected" % (what, want), False)
                break
            if callable(want):
                check("%s: %s" % (what, got[0]), want(*got))
            else:
                fields, body = want if isinstance(want, tuple) else (want, b"")
                check("%s: %s, not %s" % (what, got[0], fields), got[0] == fields)
                check("%s: the body of %s" % (what, fields), got[1] == body)
        if not close:  # it ends by itself
            try:
                t.p.wait(30)
            except subprocess.TimeoutExpired:
                check(what + ": still there", False)
        seen, took, rest, printed = t.close()
        # Under Wine an end that is none of the child's codes can be Wine's own: what it printed tells.
        check("%s: exit %s, not %d; %d bytes said, printed %r" % (what, seen, code, len(rest), printed[-300:]),
              seen == code)
        check("%s: gone after %.1f s" % (what, took), took < soon)
        check("%s: said more (%d bytes)" % (what, len(rest)), not rest)
        check("%s: printed %r" % (what, printed[:200]), not printed or bool(a.wine))
        heads.extend(t.heads)

    oodle = "ok" if a.oodle else "no_oodle"

    def ready(fields, body):
        rest = dict(fields)
        label, lowered = rest.pop("label"), rest.pop("lowered")
        return (label.startswith("0.") and isinstance(lowered, bool) and (a.wine or not lowered) and not body and
                rest == {"t": "ready", "v": 1, "game": None, "archives": 1, "usable": 1, "oodle": oodle})

    def checked(id_, **parts):
        def look(fields, body):
            millis = fields.pop("millis")
            want = {"t": "check", "id": id_, "parts": {**dict.fromkeys(PARTS, "ok"), **parts}}
            return fields == want and isinstance(millis, int) and millis < 60000 and not body
        return look

    asked = [
        ({"t": "check", "id": 1}, checked(1)),
        ({"t": "maps", "id": 2}, {"t": "maps", "id": 2, "base": 3, "under": 1, "expansion": 0}),
        # The row 7 from below is the row 33 from the top; the piece's whole mask is 5.
        ({"t": "tile", "id": 3, "map": "base", "level": 0, "column": 3, "row": 33},
         ({"t": "tile", "id": 3, "seen": 65536}, plain)),
        ({"t": "tile", "id": 4, "map": "base", "level": 0, "column": 3, "row": 32},
         ({"t": "tile", "id": 4, "seen": 65536}, dark)),
        # Marked as not there, though it has a picture; with a mask but without a picture; without either; another map's.
        ({"t": "tile", "id": 5, "map": "base", "level": 0, "column": 3, "row": 31}, {"t": "tile", "id": 5, "seen": 0}),
        ({"t": "tile", "id": 6, "map": "base", "level": 0, "column": 5, "row": 35}, {"t": "tile", "id": 6, "seen": 0}),
        ({"t": "tile", "id": 7, "map": "base", "level": 1, "column": 30, "row": 30}, {"t": "tile", "id": 7, "seen": 0}),
        ({"t": "tile", "id": 8, "map": "expansion", "level": 0, "column": 3, "row": 33},
         {"t": "tile", "id": 8, "seen": 0}),
        # The map ends 9,641 units from the left: 169 pixels into the tile 37. The level 2's last column is past it.
        ({"t": "tile", "id": 9, "map": "base", "level": 0, "column": 37, "row": 0},
         ({"t": "tile", "id": 9, "seen": 169 * 256}, cut(plain, 169))),
        ({"t": "tile", "id": 10, "map": "base", "level": 2, "column": 8, "row": 8}, {"t": "tile", "id": 10, "seen": 0}),
        ({"t": "tile", "id": 11, "map": "under", "level": 0, "column": 3, "row": 33},
         ({"t": "tile", "id": 11, "seen": 65536}, plain)),
        ({"t": "tables", "id": 12, "binder": "items"},
         {"t": "tables", "id": 12, "refused": 0, "tables": [[0, 4, 3], [1, 30, 30]]}),
        ({"t": "tables", "id": 13, "binder": "menus"}, {"t": "tables", "id": 13, "refused": 0, "tables": [[0, 4, 4]]}),
    ]
    texts = [(0, 100, "text", None, 101, first[0]), (0, 101, "text", 100, 103, ""), (0, 102, "no_text", 101, 103, ""),
             (0, 103, "text", 101, None, first[3]), (0, 104, "no_number", 103, None, ""),
             (0, -2147483648, "no_number", None, 100, ""), (1, 110, "text", 109, 111, "Marrow")]
    for i, (table, number, has, prev, after, text) in enumerate(texts):
        asked.append(({"t": "text", "id": 20 + i, "binder": "items", "table": table, "number": number},
                      ({"t": "text", "id": 20 + i, "has": has, "before": prev, "after": after}, text.encode())))
    asked.append(({"t": "text", "id": 40, "binder": "items", "table": 2, "number": 100},
                  {"t": "fault", "id": 40, "why": "not_found"}))

    start = opening(whole)
    questions = [message(q) for q, _ in asked]
    answers = [w for _, w in asked]
    # Never more than 16 without their answer: a dozen in one write, then the rest one by one, each in two pieces.
    talk("a dozen at once", start + b"".join(questions[:12]), [ready, *answers[:12]], 0)
    pieces = [start[:3], start[3:11], start[11:]]
    for q in questions[12:]:
        pieces += [q[:9], q[9:]]
    talk("in pieces", pieces, [ready, *answers[12:]], 0)
    talk("byte by byte", [bytes([b]) for b in start + questions[1]], [ready, answers[1]], 0)

    not_oodle = "ok" if a.oodle else "no_oodle"
    items = {"t": "tables", "id": 2, "refused": 0, "tables": [[0, 4, 4]]} if a.oodle else {
        "t": "fault", "id": 2, "why": "no_oodle"}
    talk("the faulty game", opening(faulty) + message({"t": "check", "id": 1}) +
         message({"t": "tables", "id": 2, "binder": "items"}) + message({"t": "tables", "id": 3, "binder": "menus"}) +
         message({"t": "tile", "id": 4, "map": "base", "level": 0, "column": 1, "row": 39}) +
         message({"t": "maps", "id": 5}),
         [ready, checked(1, tile="unsupported", items=not_oodle, menus="unsupported", model="not_found"), items,
          {"t": "tables", "id": 3, "refused": 1, "tables": [[0, 4, 4]]}, {"t": "fault", "id": 4, "why": "unsupported"},
          {"t": "maps", "id": 5, "base": 1, "under": 0, "expansion": 0}], 0)

    gone = os.path.join(os.path.dirname(whole), "no such.exe")
    talk("no such program", opening(gone), [{"t": "fault", "id": 0, "why": "not_found"}], 1, close=False)
    lone = os.path.join(a.work, "here", "agame.exe")
    shutil.copy(whole, lone)
    talk("no archive", opening(os.path.abspath(lone)), [{"t": "fault", "id": 0, "why": "not_found"}], 1, close=False)
    os.remove(lone)
    text = os.path.splitext(whole)[0] + ".bhd"
    talk("no program", opening(text), [{"t": "fault", "id": 0, "why": "malformed"}], 1, close=False)

    for what, data in (
            ("a head too long", struct.pack("<II", 16385, 0)), ("no head", struct.pack("<II", 0, 0)),
            ("a body too long", struct.pack("<II", 18, 131073)), ("nonsense", b"open the game please"),
            ("no JSON", struct.pack("<II", 4, 0) + b"open"), ("another version", message({"t": "open", "v": 2}, b"/a")),
            ("no path", message({"t": "open", "v": 1})),
            ("not a full path", message({"t": "open", "v": 1}, b"agame.exe")),
            ("not opened first", message({"t": "check", "id": 1})),
            ("an answer", message({"t": "fault", "id": 1, "why": "io"}))):
        talk(what, data, [], 3, close=False)
    for what, data in (("opened twice", start), ("an unknown word", message({"t": "keys", "id": 1})),
                       ("a path where none belongs", message({"t": "maps", "id": 1}, b"/map")),
                       ("a field too many", message({"t": "maps", "id": 1, "path": "/map"})),
                       ("two hundred at once", b"".join(message({"t": "check", "id": i + 1}) for i in range(200)))):
        t = Talk(command, here)
        t.say(start + data)
        while t.hear() is not None:  # what it had answered before it came to that
            pass
        seen, took, rest, printed = t.close()
        check("%s: exit %s, not 3" % (what, seen), seen == 3)
        heads.extend(t.heads)

    # Its input closes while it works, with fifteen self-tests to go: nobody waits for them.
    t = Talk(command, here)
    t.say(start + b"".join(message({"t": "check", "id": i + 1}) for i in range(15)))
    check("answers at first", t.hear() is not None)
    seen, took, rest, printed = t.close()
    check("closed at work: exit %s after %.1f s" % (seen, took), seen == 0 and took < soon)
    # Nobody reads its answers any more: 15 tiles are more than a pipe holds.
    t = Talk(command, here)
    t.say(start)
    check("answers before", t.hear() is not None)
    t.p.stdout.close()
    t.say(b"".join(message({"t": "tile", "id": i + 1, "map": "base", "level": 0, "column": 3, "row": 33})
                   for i in range(15)))
    check("nobody reads", t.p.wait(30) == 0)
    t.p.stdin.close(), t.p.stderr.close()
    # Not started with two pipes.
    for how in ({"stdin": subprocess.DEVNULL, "stdout": subprocess.PIPE},
                {"stdin": subprocess.PIPE, "stdout": subprocess.DEVNULL}):
        r = subprocess.Popen(command, stderr=subprocess.DEVNULL, cwd=here, **how)
        code = r.wait(30)
        check("without two pipes: exit %d" % code, code == 2)
        for pipe in (r.stdin, r.stdout):
            if pipe:
                pipe.close()

    if not a.wine:  # whoever started it is killed: it ends by itself
        starter = ("import subprocess, sys, time\n"
                   "p = subprocess.Popen(sys.argv[1:], stdin=subprocess.PIPE, stdout=subprocess.PIPE)\n"
                   "p.stdin.write(sys.stdin.buffer.read()); p.stdin.flush(); p.stdout.read(8)\n"
                   "print(p.pid, flush=True); time.sleep(60)\n")
        r = subprocess.Popen([sys.executable, "-I", "-c", starter, *command], stdin=subprocess.PIPE,
                             stdout=subprocess.PIPE, cwd=here)
        r.stdin.write(start), r.stdin.close()
        pid = int(r.stdout.readline())

        def there():
            try:
                with open("/proc/%d/stat" % pid) as f:
                    return f.read().rsplit(")", 1)[1].split()[0] != "Z"
            except OSError:
                return False
        check("it runs", there())
        r.send_signal(signal.SIGKILL)
        r.wait()
        r.stdout.close()
        end = time.monotonic() + soon
        while there() and time.monotonic() < end:
            time.sleep(0.01)
        check("gone with whoever started it", not there())

    said = "\n".join(heads)
    for w in WORDS:
        check("a head holds " + w, w not in said and json.dumps(w)[1:-1] not in said)
    after = {(d, f): os.path.getsize(os.path.join(d, f)) for d, _, fs in os.walk(a.work) for f in fs}
    check("it wrote a file", before == after)
    print("\n".join(problems) or "child_test: clean")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
