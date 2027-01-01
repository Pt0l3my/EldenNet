"""The dashboard's reader, eldennet-devkit.exe, through its two pipes (proposal 0013 §13), on invented game folders this
test writes. The messages are written and read here by a second hand, not by the devkit's own library: a head has to be
the one text the rules allow for it.

With --wine the Windows build's program runs under it."""
import argparse
import importlib.util
import json
import math
import os
import random
import re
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
CONTENT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "content", "eldenring")


def helpers(name):
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), name + ".py")
    spec = importlib.util.spec_from_file_location("en_devkit_" + name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def shipped():
    """EldenNet's shipped content: each file's name below its folder, and its text."""
    out = {}
    for folder, _, names in os.walk(CONTENT):
        for name in names:
            if name.endswith((".toml", ".md", ".j2")) and name != "README.md":
                with open(os.path.join(folder, name), encoding="utf-8") as f:
                    out[os.path.relpath(os.path.join(folder, name), CONTENT).replace(os.sep, "/")] = f.read()
    return out


def own_place(texts):
    """Six words on end that stand in one place of all the content: the file, the line, the word, and the six."""
    name = "prompts/dialogue/01_world_frame.md"
    for number, line in enumerate(texts[name].splitlines(), 1):
        words = line.split()
        for i in range(1, len(words) - 6):
            six = [w.strip(".,:;").lower() for w in words[i:i + 6]]
            if not all(re.fullmatch("[a-z]+", w) for w in [words[j].strip(".,:;").lower() for j in range(i + 7)]):
                continue
            ours = re.compile(r"\b" + r"[^a-z0-9]+".join(six) + r"\b", re.I)
            if sum(len(ours.findall(t)) for t in texts.values()) == 1:
                return name, number, i + 1, six
    raise ValueError("no six words of " + name + " stand there alone")


def head_of(fields):
    return json.dumps(fields, sort_keys=True, separators=(",", ":")).encode()


def message(fields, body=b""):
    head = head_of(fields)
    return struct.pack("<II", len(head), len(body)) + head + body


def textures(images):
    """A pack of textures as library_test.py's tile() writes one, of (name, width, height, four letters, blocks)."""
    at, heads, rest = 16 + 20 * len(images), b"", b""
    for name, wide, high, letters, blocks in images:
        dds = b"DDS " + struct.pack("<7I", 124, 0x1007, high, wide, 0, 0, 1) + bytes(44)
        dds += struct.pack("<II4s5I", 32, 4, letters, 0, 0, 0, 0, 0) + struct.pack("<5I", 0x1000, 0, 0, 0, 0) + blocks
        text = name.encode("utf-16-le") + b"\0\0"
        heads += struct.pack("<IIBBBBII", at + len(rest) + len(text), len(dds), 0, 0, 1, 0, at + len(rest), 0)
        rest += text + dds
    return b"TPF\0" + struct.pack("<IIBBBB", len(rest), len(images), 0, 3, 1, 0) + heads + rest


def plain(c):
    """A colour of a block as four bytes of a pixel."""
    return bytes([((c >> 11) * 255 * 2 + 31) // 62, ((c >> 5 & 63) * 255 * 2 + 63) // 126,
                  ((c & 31) * 255 * 2 + 31) // 62, 255])


def picture(wide, high, colour):
    """The blocks of a picture of `wide` by `high` blocks, each of the colour that colour(column, row) gives, and what
    its tiles are: tile(level, column, row) of the levels at which a block is a whole number of pixels."""
    def tile(level, column, row):
        side, out, seen = 4 >> level, bytearray(), 0
        for y in range(row * 256, row * 256 + 256):
            for x in range(column * 256, column * 256 + 256):
                there = x < wide * side and y < high * side
                out += plain(colour(x // side, y // side)) if there else bytes(4)
                seen += there
        return seen, bytes(out)
    return b"".join(struct.pack("<HHI", colour(x, y), 0, 0) for y in range(high) for x in range(wide)), tile


def icon_pictures():
    """The two pictures in the invented icons: one of 1200 by 300 pixels, and one of 12 by 8."""
    return (picture(300, 75, lambda x, y: (x * 219 + y * 877) & 0xFFFF),
            picture(3, 2, lambda x, y: 0x1234 * (x + y) & 0xFFFF))


def low_colour(x, y):
    return (x * 1021 + y * 4093) & 0xFFFF


def low_picture():
    """The low quality of the wide icon, of 512 by 200 pixels: squares of 8 pixels, each of one colour."""
    return picture(128, 50, lambda x, y: low_colour(x // 2, y // 2))[0]


def low_small(side):
    """The same made small: how wide, how high and its pixels."""
    by = 512 // side
    return side, 200 // by, b"".join(plain(low_colour(x * by // 8, y * by // 8))
                                     for y in range(200 // by) for x in range(side))


def upright(half, low, high):
    """A piece as wide and as high as twice `half`, whose foot is at the depth `low` and whose top is at `high`."""
    return [(-half, -half, low), (half, -half, low), (half, half, high), (-half, half, high)], [0, 1, 2, 0, 2, 3]


# Somebody made up: a wall, a piece that names a corner it doesn't have, and before the wall one that leans by 45 degrees.
COAT = 0xA2B7  # the colour of the first piece, as a picture has it
PIECES = [upright(1, 0, 0), ([(0, 0, 0)] * 3, [0, 1, 3]), upright(0.5, 0.25, 1.25)]
SIDE = 256


def walls():
    """The two pieces that are drawn, as view() takes them. The wall faces the eye: its colours as they are. The other is
    clay and leans by 45 degrees: 45 + 185 / sqrt(2)."""
    return [(1, helpers("library_test").pixels_of([COAT])[:3]), (0.5, (176,) * 3)]


def view(across, column, row, walls, reach):
    """The tile of a model's picture that the reader has to draw: how many pixels are seen, and all of them. `walls` are
    seen from the front, each by half its side and its colour, the nearest last; `reach` is half the way through the whole
    model, which is what half the picture stands for."""
    size, seen, out = across * SIDE, 0, bytearray()

    def far(at, turned):  # from the picture's middle, in metres
        return ((-2 if turned else 2) * at / size + (1 if turned else -1)) * reach

    points = [[(at + part) for part in (0.25, 0.75)] for at in range(size)]
    for y in range(row * SIDE, (row + 1) * SIDE):
        for x in range(column * SIDE, (column + 1) * SIDE):
            on = []
            for down in points[y]:
                for right in points[x]:
                    on += [c for half, c in walls if max(abs(far(right, False)), abs(far(down, True))) <= half][-1:]
            seen += bool(on)
            out += bytes((2 * sum(c[i] for c in on) + len(on)) // (2 * len(on)) if on else 0 for i in range(3))
            out.append((2 * 255 * len(on) + 4) // 8)
    return seen, bytes(out)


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



SPOKEN = ["Marrow, fen?", "", "Nobody hears this.", "Härrow \u2014 westfennel.", "Quillonberry!"]


def silence(seconds):
    """A recording of the game's kind that can be read to its end, and has no sound in it: every block says so."""
    rate, block, bits = 48_000, 13, []
    samples = int(seconds * rate)
    packets = samples // (1 << block - 1) + 2

    def put(*fields):
        for n, count in fields:
            bits.extend(n >> i & 1 for i in range(count))
    put((0, 8), (0, 10))  # one book, the first of libvorbis's
    put((0, 6), (0, 5), (0, 2), (5, 4))  # one floor, without a part
    put((0, 6), (1, 2), (0, 24), (0, 24), (0, 24), (0, 6), (0, 8), (0, 3), (0, 1))  # one residue, of nothing
    put((0, 6), (0, 1), (0, 1), (0, 2), (0, 8), (0, 8), (0, 8))  # one mapping
    put((0, 6), (0, 1), (0, 8))  # one mode, of small blocks
    books = bytes(sum(bit << i for i, bit in enumerate(bits[at:at + 8])) for at in range(0, len(bits), 8))
    first = 2 + len(books)
    data = struct.pack("<H", len(books)) + books + struct.pack("<HB", 1, 0) * packets
    head = struct.pack("<HHIIHHHHI", 0xFFFF, 1, rate, 9_000, 0, 0, 0x30, 0, 0x4104)
    head += struct.pack("<IIIIIIH", samples, 0, len(data), 0, 0, first, 1) + bytes(14) + bytes((block, block))
    inner = b"WAVEfmt " + struct.pack("<I", len(head)) + head + b"data" + struct.pack("<I", len(data)) + data
    return b"RIFF" + struct.pack("<I", len(inner)) + inner


def games(work, oodle, bodies=(12, 13), heard=None, rest=0):
    """Two invented games: one with all that the tools need, and one with a fault nearly everywhere. The harness of
    tests/fakegame takes them from here too, with rows of EldenNet's own for the two who have a talk (`bodies`) and a
    recording that isn't silent for the 7 seconds of one line (`heard`). The list of materials has `rest` bytes of nothing
    beside its one material."""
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
                 [("A.fmg", bytes(bare)), ("B.fmg", h.text_table(["Marrow"] * 29 + [" ".join(own_place(shipped())[3]).capitalize() + "."]))]),
             # The second is the table of what people say: 712000001 to 712000005, and the third of these has no voice.
             "/msg/engus/menu.msgbnd.dcx": h.binder([("A.fmg", h.text_table(first)),
                                                     ("B.fmg", h.text_table(SPOKEN, 712_000_001))]),
             # The writer calls every model a character's: its type 2 becomes 0, a piece of the map.
             "/map/mapstudio/m60_42_36_00.msb.dcx": lib.placement(
                 models, [(2, 1, 0, (1, 2), (0, 0, 0), (0, 0, 0))]).replace(
                     struct.pack("<QIIQIIQ", 0x28, 2, 0, 0, 1, 0, 0), struct.pack("<QIIQIIQ", 0x28, 0, 0, 0, 1, 0, 0)),
             "/map/m60/m60_42_36_00/m60_42_36_00_42360000.mapbnd.dcx": h.binder([("x\\piece.flver", model())])}
    whole["/menu/71_maptile.mtmskbnd.dcx"] = h.binder(
        [("x\\MENU_MapTile_M%02d.mtmsk" % sheet, lib.masks_of(rows)) for sheet, rows in masks])
    whole["/menu/71_maptile.tpfbhd"], whole["/menu/71_maptile.tpfbdt"] = lib.split_binder(
        [("x\\MENU_MapTile_%s.tpf.dcx" % name, content) for name, content in tiles])
    # An icon of 1200 by 300 pixels and what else its pack holds, and another picture in its low quality; one in the low
    # quality alone; one that is no pack; one that says it is larger than the reader takes; and one without a number.
    wide, small = icon_pictures()
    icon = textures([("Quillonberry", 1200, 300, b"DXT1", wide[0]), ("Marrow", 8, 8, b"DXT5", bytes(64)),
                     ("Westfennel\n\u2014", 12, 8, b"DXT1", small[0])])
    low = textures([("Fen", 12, 8, b"DXT1", small[0])])
    huge = bytearray(h.dcx(low))
    huge[0x1C:0x20] = struct.pack(">I", (256 << 20) + 1)
    for place, icons in (("hi", [("Knowledge_00030", icon), ("Knowledge_00012", b"no pack at all, of any kind"),
                                 ("Other", icon), ("Knowledge_00040", bytes(huge))]),
                         ("low", [("Knowledge_00030", textures([("Brack", 512, 200, b"DXT1", low_picture())])),
                                  ("Knowledge_00007", low)])):
        whole["/menu/%s/00_solo.tpfbhd" % place], whole["/menu/%s/00_solo.tpfbdt" % place] = lib.split_binder(
            [("x\\MENU_%s.tpf.dcx" % name, content) for name, content in icons])
    # Four characters: one with a shape and colours for the first of its pieces, one whose binder has no model, one that is
    # no binder, and one without a shape.
    coat = ("x\\coat.matbin", lib.material([("albedo", "x\\chr\\c2010\\Tile.tif")]))
    materials = h.binder([coat, ("x\\rest.txt", bytes(rest))] if rest else [coat])
    whole["/material/allmaterial.matbinbnd.dcx"] = h.dcx(materials) if oodle else materials
    whole["/chr/c2010_h.texbnd.dcx"] = h.binder([("x\\c2010.tpf", lib.tile([COAT] * 4))])
    for number, content in ((2010, h.binder([("x\\skeleton.hkx", b"no model"), ("x\\c2010.flver", lib.shape(PIECES, "x\\Coat.matxml", (2,)))])),
                            (3000, h.binder([("x\\c3000.hkx", b"no model")])), (3251, b"no binder at all, of any kind"),
                            (9999, h.binder([("x\\c9999.flver", model())]))):
        whole["/chr/c%04d.chrbnd.dcx" % number] = content
    # Somebody with a talk, one whose talk has no script, and one without a talk; the script lies with another map.
    whole["/map/mapstudio/m12_01_00_00.msb.dcx"] = lib.placement(
        ["c0000"], [(2, 0, entity, (row, talk), (0, 0, 0), (0, 0, 0)) for entity, row, talk in
                    ((77, bodies[0], 712_000_010), (78, bodies[1], 712_000_099), (0, 14, 0))])
    whole["/script/talk/m12_09_00_00.talkesdbnd.dcx"] = h.binder(
        [("x\\t712000010.esd", lib.talk_script(lib.SPEAKS)), ("x\\t712000011.esd", lib.talk_script(lib.SPEAKS_TOO))])
    whole["/enus/vc123.bnk"] = lib.sound_bank([(712_000_001, 123_456), (712_000_002, 234_567), (712_000_004, 345_678),
                                                   (712_000_005, 567_890)])  # the last isn't there
    for number, seconds in ((123_456, 7), (234_567, 9.5), (345_678, 2)):
        whole["/enus/wem/%s/%d.wem" % (str(number)[:2], number)] = heard if heard and seconds == 7 else silence(seconds)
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


def voices_alone(work, name, words, bodies, talks, plays, common=()):
    """A game with voices alone. `words` are a first number and the texts from there on, `bodies` have an entity, a row and a
    talk, `talks` a number and the rows that they say, and `plays` are the names of voices of 4 seconds, or their numbers. The
    talks below a million lie in the file that is no map's, as in the game. `common` is of voices likewise, in the bank that goes
    by no number, each with its recording or with the seconds that it is silent for; `plays` may have such pairs too."""
    h, lib = helpers("cli_test"), helpers("library_test")
    files = {"/msg/engus/menu.msgbnd.dcx": h.binder([("A.fmg", h.text_table(["x"])), ("B.fmg", h.text_table(words[1], words[0]))]),
             "/map/mapstudio/m12_01_00_00.msb.dcx": lib.placement(
                 ["c0000"], [(2, 0, entity, (row, talk), (0, 0, 0), (0, 0, 0)) for entity, row, talk in bodies]),
             **{"/script/talk/%s.talkesdbnd.dcx" % at: h.binder(
                 [("x\\t%09d.esd" % talk, lib.talk_script([([], [lib.says(row) for row in rows_])])) for talk, rows_ in some])
                for at, some in (("m12_09_00_00", [t for t in talks if t[0] >= 1_000_000]),
                                 ("m00_00_00_00", [t for t in talks if t[0] < 1_000_000])) if some},
             "/enus/vc123.bnk": lib.sound_bank([v if isinstance(v, tuple) else (v, 123_456) for v in plays]),
             "/enus/wem/12/123456.wem": silence(4)}
    if common:
        files["/enus/vcmain.bnk"] = lib.sound_bank(common)
    return small_game(work, name, files)


def small_game(work, name, files):
    h = helpers("cli_test")
    rng = random.Random(17)
    key = h.pair(rng)
    folder = os.path.join(work, name)
    os.makedirs(folder)
    bhd, bdt = h.archive(rng, files, key)
    for end, data in ((".bhd", bhd), (".bdt", bdt), (".exe", h.executable(h.der(key[0])))):
        with open(os.path.join(folder, "agame" + end), "wb") as f:
            f.write(data)
    return os.path.join(folder, "agame.exe")


def with_a_list(work, name, menus):
    """A game with one person alone, whose list has five rows: one with a line behind it, one behind a flag, one that opens
    something with two numbers, one that hangs on something that is no flag, and one that only leaves. Behind the second is
    a question. `menus` are the tables of the menus' texts, by number: a first number, and the texts from there on."""
    h, lib = helpers("cli_test"), helpers("library_test")
    p, asks = lib.plain, lib.asks
    texts = {} if menus is None else {"/msg/engus/menu.msgbnd.dcx": h.binder(
        [("T%d.fmg" % n, h.text_table(some, first), n) for n, (first, some) in menus.items()])}
    states = [([(asks(56, 1), 1)], []),
              ([(asks(23, 1), 2), (asks(23, 2), 4), (asks(23, 3), 3), (asks(203, 1), 5)],
               [(1, 20, ()), (1, 19, (p(1), p(900), p(-1))), (5, 19, (lib.is_set(3_443), p(2), p(901), p(-1))),
                (1, 19, (p(3), p(902), p(-1))), (5, 19, (asks(16, 1), p(4), p(903), p(-1))), (1, 19, (p(99), p(904), p(-1)))]),
              ([(p(1), 0)], [lib.says(5_000)]), ([(p(1), 0)], [(1, 22, (p(100_500), p(100_549)))]),
              ([(asks(22, 1), 2), (asks(22, 2), 0)], [(1, 17, (p(8), p(31), p(3), p(4), p(2)))]), ([], [])]
    return small_game(work, name, {
        **texts, "/map/mapstudio/m12_01_00_00.msb.dcx": lib.placement(
            ["c0000"], [(2, 0, 77, (12, 712_000_010), (0, 0, 0), (0, 0, 0))]),
        "/script/talk/m12_01_00_00.talkesdbnd.dcx": h.binder([("x\\t712000010.esd", lib.talk_script(states))])})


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
    whole, faulty, first, plain, dark = games(
        os.path.abspath(a.work), a.oodle, rest=74 << 20)  # as much as the game's own list takes, unpacked
    # Its voices' numbers are ten times their rows': two people whose talks begin alike and who say two lines each, one of
    # them with two bodies, and a talk that no body has, which says the fifth line. Then somebody whose voices' numbers no
    # text has, so only their script leads to them: two lines, and behind a gap one that no script is known to say.
    voiced = voices_alone(os.path.abspath(a.work), "shared voices", (712_000_000, ["fen", *[""] * 39, "marrow"]),
                          [(77, 41, 712_000_010), (78, 40, 712_000_010), (79, 50, 712_100_010), (80, 61, 2_000)],
                          [(1_000, [71_200_004]), (2_000, [2_100_000]), (712_000_010, [71_200_000]),
                           (712_100_010, [71_200_002])],
                          [*(712_000_000 + n for n in range(0, 50, 10)), 21_000_000, 21_000_010, 21_000_030])
    # Longer numbers, whose names begin as nobody told the reader. Most of the texts have no words, and the last of those
    # that do has no voice.
    blocks = [1_712_000_000 + n for n in (0, 130, 340, 770, 1_290, 2_050, 3_110, 4_870)]
    tens = [n + more for n in blocks for more in (0, 10, 20)]
    later = voices_alone(os.path.abspath(a.work), "later voices",
                         (tens[0], ["fen" if n in tens else None for n in range(tens[0], tens[-1] + 1)]),
                         [(77, 41, 401_000_010)], [(401_000_010, [n // 10 for n in blocks])],
                         ["Play_Odd01_%d" % n for n in tens[:-1]] + ["Rustle_%d" % n for n in range(7)])
    # Sounds that nobody hears: in the bank of voice 712000000, and in the one that goes by no number.
    hushed = voices_alone(os.path.abspath(a.work), "silent voices", (712_000_000, ["fen"]), [(77, 41, 712_000_010)],
                          [(712_000_010, [71_200_000])], [712_000_000, (8_000, 3.5), (8_001, 0.25)],
                          [(9_000, 12.0), (9_001, 3.5), (9_002, 123_456), (9_003, 61.0)])
    # The game's own table first, then the expansion's; and one of the same numbers that is no list's.
    listed = with_a_list(os.path.abspath(a.work), "a list", {
        1: (900, ["never"] * 5), 33: (900, ["Quillonberry", "", None, "Marrow \u2014 fen"]),
        366: (900, ["never", "Westfennel", "Härrow", "never"]), 466: (31, ["Fen?"])})
    unread = with_a_list(os.path.abspath(a.work), "a list without texts", None)
    before = {(d, f): os.path.getsize(os.path.join(d, f)) for d, _, fs in os.walk(a.work) for f in fs}
    command = ([a.wine] if a.wine else []) + [os.path.abspath(a.child)]
    soon = a.soon or (5 if a.wine else 1)  # seconds to end in
    heads = []

    def path_of(exe):
        return ("Z:" + exe.replace("/", "\\") if a.wine else exe).encode()

    def opening(exe):
        return message({"t": "open", "v": 17}, path_of(exe))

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
                rest == {"t": "ready", "v": 17, "game": None, "archives": 1, "usable": 1, "oodle": oodle})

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
        ({"t": "tables", "id": 13, "binder": "menus"}, {"t": "tables", "id": 13, "refused": 0, "tables": [[0, 4, 4], [1, 5, 5]]}),
    ]
    content = shipped()
    place = own_place(content)
    odd = [name for name in content if not re.fullmatch("[A-Za-z0-9_./-]{1,64}", name)]
    check("names the messages don't take: %s" % odd, not odd)

    def alike(id_):
        def look(fields, body):
            millis, words = fields.pop("millis"), fields.pop("words")
            # Of the game's: the items' two and thirty, and the menus' three and four, for an empty text is none.
            return (0 <= millis < 60000 and words > 100_000 and not body and
                    fields == {"t": "words", "id": id_, "files": len(content), "texts": 2 + 30 + 3 + 4, "lines": 1,
                               "names": 0, "places": [[*place[:3], 6, 1, "whole"]]})
        return look

    texts = [(0, 100, "text", None, 101, first[0]), (0, 101, "text", 100, 103, ""), (0, 102, "no_text", 101, 103, ""),
             (0, 103, "text", 101, None, first[3]), (0, 104, "no_number", 103, None, ""),
             (0, -2147483648, "no_number", None, 100, ""), (1, 110, "text", 109, 111, "Marrow")]
    for i, (table, number, has, prev, after, text) in enumerate(texts):
        asked.append(({"t": "text", "id": 20 + i, "binder": "items", "table": table, "number": number},
                      ({"t": "text", "id": 20 + i, "has": has, "before": prev, "after": after}, text.encode())))
    asked.append(({"t": "text", "id": 40, "binder": "items", "table": 2, "number": 100},
                  {"t": "fault", "id": 40, "why": "not_found"}))
    asked.append(({"t": "words", "id": 41}, alike(41)))

    wide, small = (tile for _, tile in icon_pictures())

    def pack(id_, number, quality, before_, after, images=(), why="ok", more=0):
        return ({"t": "pack", "id": id_, "kind": "icons", "number": number},
                ({"t": "pack", "id": id_, "quality": quality, "why": why, "before": before_, "after": after,
                  "images": [list(i[1:]) for i in images], "more": more},
                 "".join(i[0] + "\n" for i in images).encode()))

    def image(id_, number, turn, level, column, row, want):
        """`want` is a fault's word, or how many pixels are seen and all of them."""
        answer = ({"t": "fault", "id": id_, "why": want} if isinstance(want, str) else
                  ({"t": "image", "id": id_, "seen": want[0]}, want[1] if want[0] else b""))
        return {"t": "image", "id": id_, "kind": "icons", "number": number, "image": turn, "level": level,
                "column": column, "row": row}, answer

    def little(id_, number, side, want):
        """`want` is a fault's word, or how wide and how high the picture is and its pixels, each of them seen."""
        answer = ({"t": "fault", "id": id_, "why": want} if isinstance(want, str) else
                  ({"t": "small", "id": id_, "width": want[0], "height": want[1], "seen": want[0] * want[1]}, want[2]))
        return {"t": "small", "id": id_, "kind": "icons", "number": number, "side": side}, answer

    def pictured(id_, numbers, want):
        return ({"t": "pictured", "id": id_, "kind": "icons", "numbers": numbers},
                {"t": "pictured", "id": id_, "numbers": want})

    whole_small = small(0, 0, 0)[1]
    whole_small = 12, 8, b"".join(whole_small[y * 1024:y * 1024 + 48] for y in range(8))

    pictures = [
        ({"t": "packs", "id": 50, "kind": "icons"}, {"t": "packs", "id": 50, "packs": 4, "first": 7}),
        pack(51, 30, "high", 12, 40, [("Quillonberry", "bc1", 1200, 300, 4, 1), ("Marrow", "bc3", 8, 8, 0, 1),
                                      ("Westfennel \u2014", "bc1", 12, 8, 1, 1)]),
        pack(52, 7, "low", None, 12, [("Fen", "bc1", 12, 8, 1, 1)]),
        pack(53, 12, "high", 7, 30, why="malformed"),
        pack(54, 40, "high", 30, None, why="too_large" if a.oodle else "no_oodle"),
        pack(55, 31, None, 30, 40),
        pack(56, 0, None, None, 7),
        pack(57, 4294967295, None, 40, None),
        # The wide picture's tiles: at the left, at the bottom right, and past its edge.
        image(60, 30, 0, 0, 0, 0, wide(0, 0, 0)), image(61, 30, 0, 0, 4, 1, wide(0, 4, 1)),
        image(62, 30, 0, 1, 2, 0, wide(1, 2, 0)), image(63, 30, 0, 2, 1, 0, wide(2, 1, 0)),
        image(64, 30, 0, 0, 5, 0, (0, b"")), image(65, 30, 0, 0, 0, 2, (0, b"")),
        image(66, 30, 0, 4, 0, 0, "not_found"), image(67, 30, 1, 0, 0, 0, "unsupported"),
        image(68, 30, 2, 0, 0, 0, small(0, 0, 0)), image(69, 30, 3, 0, 0, 0, "not_found"),
        image(70, 7, 0, 0, 0, 0, small(0, 0, 0)), image(71, 31, 0, 0, 0, 0, "not_found"),
        image(72, 12, 0, 0, 0, 0, "malformed"),
        # Small ones, whole: from the low quality where there is one, and the pack that is looked at stays the high one.
        little(73, 30, 256, low_small(256)), little(74, 30, 128, low_small(128)),
        image(75, 30, 0, 0, 0, 0, wide(0, 0, 0)), little(76, 30, 64, low_small(64)),
        little(77, 7, 64, whole_small), little(78, 7, 256, whole_small), little(79, 31, 128, "not_found"),
        little(80, 12, 128, "malformed"), little(81, 40, 128, "too_large" if a.oodle else "no_oodle"),
        # Which have one at all, in either quality and whether or not it can be read.
        pictured(82, [0, 6, 7, 8, 12, 30, 31, 40, 4294967295], [7, 12, 30, 40]), pictured(83, [31], []),
        pictured(84, [], []),
    ]

    def person(id_, number, before_, after, has=True, why="ok", size=(0, 0, 0), pieces=()):
        return ({"t": "model", "id": id_, "number": number},
                {"t": "model", "id": id_, "has": has, "why": why, "before": before_, "after": after, "size": list(size),
                 "triangles": sum(p[2] for p in pieces), "pieces": [list(p) for p in pieces], "more": 0})

    def seen(id_, number, level, column, row, want, piece=None, turn=0, tilt=0):
        answer = ({"t": "fault", "id": id_, "why": want} if isinstance(want, str) else
                  ({"t": "view", "id": id_, "seen": want[0]}, want[1] if want[0] else b""))
        return {"t": "view", "id": id_, "number": number, "piece": piece, "turn": turn, "tilt": tilt, "level": level,
                "column": column, "row": row}, answer

    # From behind the wall hides the other piece.
    reach, both, lone = math.sqrt(1 + 1 + 0.625 ** 2), walls(), math.sqrt(0.75)
    people = [
        ({"t": "models", "id": 80}, {"t": "models", "id": 80, "models": 4, "first": 2010}),
        person(81, 2010, None, 3000, size=(2000, 2000, 1250), pieces=[("ok", 4, 2, True), ("malformed", 0, 0, False), ("ok", 4, 2, False)]),
        person(82, 3000, 2010, 3251, why="not_found"), person(83, 3251, 3000, 9999, why="malformed"),
        person(84, 9999, 3251, None), person(85, 3001, 3000, 3251, has=False),
        person(86, 4294967295, 9999, None, has=False), person(87, 0, None, 2010, has=False),
        seen(88, 2010, 4, 0, 0, view(1, 0, 0, both, reach)), seen(89, 2010, 3, 1, 0, view(2, 1, 0, both, reach)),
        seen(90, 2010, 2, 1, 2, view(4, 1, 2, both, reach)), seen(91, 2010, 0, 0, 0, (0, b"")),
        seen(92, 2010, 4, 0, 0, view(1, 0, 0, both[:1], reach), turn=12),
        seen(93, 2010, 4, 0, 0, view(1, 0, 0, both[1:], lone), piece=2),
        seen(94, 2010, 4, 0, 0, (0, b""), piece=1), seen(95, 2010, 4, 0, 0, "not_found", piece=3),
        seen(96, 9999, 4, 0, 0, (0, b"")), seen(97, 3000, 4, 0, 0, "not_found"), seen(98, 3251, 4, 0, 0, "malformed"),
        seen(99, 3001, 4, 0, 0, "not_found"),
        seen(100, 2010, 4, 0, 0, view(1, 0, 0, both[:1], math.sqrt(2)), piece=0),
        seen(101, 2010, 4, 0, 0, (0, b""), piece=0, tilt=-6),
    ]

    start = opening(whole)
    questions = [message(q) for q, _ in asked]
    answers = [w for _, w in asked]
    # Never more than 18 without their answer: a dozen in one write, then the rest one by one, each in two pieces.
    talk("a dozen at once", start + b"".join(questions[:12]), [ready, *answers[:12]], 0)
    pieces = [start[:3], start[3:11], start[11:]]
    for q in questions[12:]:
        pieces += [q[:9], q[9:]]
    talk("in pieces", pieces, [ready, *answers[12:]], 0)
    for i in range(0, len(pictures), 12):
        talk("pictures from %d" % i, start + b"".join(message(q) for q, _ in pictures[i:i + 12]),
             [ready, *(w for _, w in pictures[i:i + 12])], 0)
    for i in range(0, len(people), 12):
        talk("models from %d" % i, start + b"".join(message(q) for q, _ in people[i:i + 12]),
             [ready, *(w for _, w in people[i:i + 12])], 0)
    # A talk's next lines (0013 section 20): of a body, or of a talk by its number.
    def lines(id_, of, talk_=0, said=(), why="over", asks=None, behind=(), needs=(), chosen=(), **who):
        body = {"map": 0, "entity": 0, "row": 0, "talk": 0, **who}
        return (message({"t": "lines", "id": id_, **body, "on": [6001], "off": [], "known": [[57, 1]],
                         "chosen": list(chosen)}),
                {"t": "lines", "id": id_, "of": of, "talk": talk_, "lines": list(said), "why": why, "asks": asks,
                 "behind": list(behind), "stays": [], "needs": list(needs), "more": False})

    behind = [[1, 900, "over", None, [5010]], [2, 777, "over", None, []]]
    here_ = {"map": 0x0C010000}
    said = [lines(9, "talk", 712_000_010, [5000], "choice", behind=behind, entity=77, row=12, **here_),
            lines(10, "talk", 712_000_010, [5010], chosen=[1], talk=712_000_010),
            lines(11, "talk", 712_000_011, [5001, 5002], talk=712_000_011), lines(12, "silent", row=14, **here_),
            lines(13, "unknown", entity=78, row=13, **here_), lines(14, "unknown", entity=78, row=12, **here_),
            lines(15, "unknown", entity=77, map=0x3C2A2400), lines(16, "unknown", talk=5)]
    talk("the next lines", start + b"".join(q for q, _ in said) + questions[1], [ready, *(w for _, w in said), answers[1]], 0)
    # A person's lists (0013 section 25): with the words of what is sure.
    def lists(id_, of, talk_=0, on=(), off=(), known=(), found=(), under=(), rows=(), asks=(), opens=(), needs=(), words="", **who):
        body = {"map": 0, "entity": 0, "row": 0, "talk": 0, **who}
        return (message({"t": "choices", "id": id_, **body, "on": list(on), "off": list(off), "known": [list(k) for k in known]}),
                ({"t": "choices", "id": id_, "of": of, "talk": talk_, "lists": list(found), "under": list(under),
                  "rows": list(rows), "asks": list(asks), "opens": list(opens), "needs": list(needs), "more": False},
                 words.encode()))

    def answer_rows(second, fourth):
        """The five rows: of the second and the fourth how many bytes of words, none when they aren't sure."""
        return [[0, 1, 900, True, 12, "lines"], [0, 2, 901, second is not None, second or 0, "list"], [0, 3, 902, True, 7, "calls"],
                [0, 4, 903, fourth is not None, fourth or 0, "leaves"], [0, 99, 904, True, 0, "leaves"]]

    def mark(machine, state):
        """Where a list is put up: FNV-1a over its machine's number and the state there, which none hands anything."""
        h = 2_166_136_261
        for byte in struct.pack("<qq", machine, state):
            h = (h ^ byte) * 16_777_619 & 0xFFFFFFFF
        return h

    mine, shop, box = "talk", [[2, 22, 100_500, 100_549, True]], ["list", True, None, 0, mark(1, 1)]
    choices = [lists(20, mine, 712_000_010, found=[box, ["box", False, 31, 0, mark(1, 4)]], under=[[1, 0, 2]], opens=shop, needs=[3_443],
                     rows=[*answer_rows(None, None), [1, 1, None, False, 0, "lines"], [1, 2, None, False, 0, "nothing"]],
                     asks=[[3, 16]], words="QuillonberryHärrow", entity=77, row=12, **here_),
               lists(21, mine, 712_000_010, on=[3_443], known=[(16, 1)], opens=shop, under=[[1, 0, 2]],
                     found=[box, ["box", False, 31, 4, mark(1, 4)]],
                     rows=[*answer_rows(10, 14), [1, 1, None, True, 0, "lines"], [1, 2, None, True, 0, "nothing"]],
                     words="Fen?QuillonberryWestfennelHärrowMarrow \u2014 fen", talk=712_000_010),
               lists(22, "unknown", entity=78, row=12, **here_)]
    talk("a person's lists", opening(listed) + b"".join(q for q, _ in choices),
         [lambda fields, body: fields["t"] == "ready", *(w for _, w in choices)], 0)
    # Of the other game: a talk whose texts no table has, and somebody without a talk. And one without the menus' texts.
    choices = [lists(20, mine, 712_000_010, found=[["list", True, None, 0, mark(1, 2)]],
                     rows=[[0, 1, 900, True, 0, "lines"], [0, 2, 777, True, 0, "nothing"]],
                     talk=712_000_010),
               lists(21, "silent", row=14, **here_)]
    talk("lists without words", start + b"".join(q for q, _ in choices), [ready, *(w for _, w in choices)], 0)
    talk("lists without texts", opening(unread) + lists(23, mine, talk=712_000_010)[0],
         [lambda fields, body: fields["t"] == "ready", {"t": "fault", "id": 23, "why": "not_found"}], 0)
    # Everybody with a voice, by the texts and the banks alone: one speaker, whose bodies stand on one map.
    def says(id_, key, from_, count, total, *said):
        return (message({"t": "says", "id": id_, "key": key, "from": from_, "count": count}),
                ({"t": "says", "id": id_, "total": total, "language": "engus",
                  "sayings": [[712_000_000 + n, 0, millis, SPOKEN[n - 1] != "", len(SPOKEN[n - 1].encode()), 0]
                              for n, millis in said]},
                 b"".join(SPOKEN[n - 1].encode() for n, _ in said)))

    def sound(id_, voice_, from_, seconds, whole_):
        return (message({"t": "sound", "id": id_, "voice": voice_, "which": 0, "from": from_}),
                ({"t": "sound", "id": id_, "rate": 48_000 if whole_ else 0, "total": int(48_000 * whole_)},
                 bytes(2 * int(48_000 * seconds))))

    theirs = struct.pack("<IIII", 712, 3, 2, 2 | 2 << 16) + struct.pack("<iiII", 12, 13, 712_000_010, 712_000_099)
    heard = [says(40, 712, 0, 100, 3, (1, 7_000), (2, 9_500), (4, 2_000)),
             (message({"t": "speakers", "id": 41}), ({"t": "speakers", "id": 41, "unread": 0, "more": False}, theirs)),
             says(42, 712, 1, 1, 3, (2, 9_500)), says(43, 712, 3, 100, 3), says(44, 5, 0, 100, 0),
             sound(45, 712_000_004, 0, 2, 2), sound(46, 712_000_002, 456_000 - 48_000, 1, 9.5),
             sound(47, 712_000_002, 456_000, 0, 9.5), sound(48, 712_000_003, 0, 0, 0), sound(49, 712_000_005, 0, 0, 0)]
    talk("everybody's voices", start + b"".join(q for q, _ in heard) + questions[1],
         [ready, *(w for _, w in heard), answers[1]], 0)
    # Whose line it is, where two people's voices begin alike: by the scripts, also for whoever asks for the lines first.
    whose, spoken = [[40, 41], [40, 41], [50], [50], []], ["fen", "", "", "", "marrow"]
    said = ({"t": "says", "id": 50, "total": 5, "language": "engus",
             "sayings": [[712_000_000 + 10 * i, 0, 4_000, spoken[i] != "", len(spoken[i]), len(rows_)]
                         for i, rows_ in enumerate(whose)]},
            b"".join(struct.pack("<%di" % len(rows_), *rows_) + spoken[i].encode() for i, rows_ in enumerate(whose)))
    all_ = (struct.pack("<IIIIiI", 21, 2, 2, 1 | 1 << 16, 61, 2_000) + struct.pack("<IIII", 712, 5, 5, 3 | 3 << 16) +
            struct.pack("<iiiIII", 40, 41, 50, 1_000, 712_000_010, 712_100_010))
    wordless = ({"t": "says", "id": 52, "total": 2, "language": "engus",
                 "sayings": [[21_000_000, 0, 4_000, False, 0, 1], [21_000_010, 0, 4_000, False, 0, 1]]}, struct.pack("<ii", 61, 61))
    talk("shared voices", opening(voiced) + message({"t": "says", "id": 50, "key": 712, "from": 0, "count": 100}) +
         message({"t": "speakers", "id": 51}) + message({"t": "says", "id": 52, "key": 21, "from": 0, "count": 100}),
         [lambda fields, body: fields["t"] == "ready", said, ({"t": "speakers", "id": 51, "unread": 0, "more": False}, all_),
          wordless], 0)
    # Voices with longer numbers: their sound asked for first of all, then whose they are and what they say.
    whole_ = 4 * 48_000
    said = ({"t": "says", "id": 62, "total": 23, "language": "engus",
             "sayings": [[n, 0, 4_000, True, 3, 1] for n in tens[:-1]]}, (struct.pack("<i", 41) + b"fen") * 23)
    talk("later voices", opening(later) + message({"t": "sound", "id": 60, "voice": tens[3], "which": 0, "from": whole_ - 5}) +
         message({"t": "speakers", "id": 61}) + message({"t": "says", "id": 62, "key": 1_712, "from": 0, "count": 100}),
         [lambda fields, body: fields["t"] == "ready", ({"t": "sound", "id": 60, "rate": 48_000, "total": whole_}, bytes(10)),
          ({"t": "speakers", "id": 61, "unread": 0, "more": False},
           struct.pack("<IIIIiI", 1_712, 23, 23, 1 | 1 << 16, 41, 401_000_010)), said], 0)
    # Silent voices for the line of one person, by any voice of theirs; for one that no bank has, those of the common bank.
    def silences(id_, voice_, *want):
        return message({"t": "silence", "id": id_, "voice": voice_}), {
            "t": "silence", "id": id_, "voices": [[v, ms, where] for v, ms, where in want]}

    hush = [silences(70, 712_000_000, (9_000, 12_000, "common"), (8_000, 3_500, "own"), (9_001, 3_500, "common"),
                     (8_001, 250, "own")),
            silences(71, 5, (9_000, 12_000, "common"), (9_001, 3_500, "common"))]
    talk("silent voices", opening(hushed) + b"".join(q for q, _ in hush),
         [lambda fields, body: fields["t"] == "ready", *(w for _, w in hush)], 0)
    talk("no silent voices", opening(voiced) + message({"t": "silence", "id": 72, "voice": 712_000_000}),
         [lambda fields, body: fields["t"] == "ready", {"t": "silence", "id": 72, "voices": []}], 0)
    talk("byte by byte", [bytes([b]) for b in start + questions[1]], [ready, answers[1]], 0)

    # The player's own sound files (proposal 0022), in pieces: nothing of the game is needed for them.
    def piece(id_, file, from_=0, to=None, total=None):
        return message({"t": "file", "id": id_, "total": len(file) if total is None else total, "from": from_}, file[from_:to])

    def came(id_, kind="other", why="ok", rate=0, channels=0, total=0, whole_=True):
        return {"t": "file", "id": id_, "whole": whole_, "kind": kind, "why": why, "rate": rate, "channels": channels,
                "total": total, "longer": False}

    def wave(kind, tag, channels, rate, each, data):
        parts = kind + b"fmt " + struct.pack("<IHHIIHH", 16, tag, channels, rate, rate * each, each, 16) + b"data"
        return b"RIFF" + struct.pack("<I", len(parts) + 4 + len(data)) + parts + struct.pack("<I", len(data)) + data

    def their_sound(id_, from_=0):
        return message({"t": "file_sound", "id": id_, "from": from_})

    # A sound that is already at the wished rate comes back as it was, but for its ends.
    level = 12_000
    wav = wave(b"WAVE", 1, 1, 24_000, 2, struct.pack("<h", level) * 600_000)
    pieces = [(k, k + (128 << 10)) for k in range(0, len(wav), 128 << 10)]

    def steady(fields, body, id_, many, total=600_000):
        got = struct.unpack("<%dh" % (len(body) // 2), body)
        middle = got[100:-100]
        return (fields == {"t": "sound", "id": id_, "rate": 24_000, "total": total} and len(got) == many and
                min(middle) >= level - 1 and max(middle) <= level + 1)

    no_sound = {"t": "sound", "id": 80, "rate": 0, "total": 0}
    talk("a player's sound", start + their_sound(80) + b"".join(piece(81, wav, *p) for p in pieces) + their_sound(82) +
         their_sound(83, 480_000) + their_sound(84, 600_000) + piece(85, b"OggS and more") + their_sound(80),
         [ready, no_sound, *[came(81, whole_=False)] * (len(pieces) - 1), came(81, "wav", "ok", 24_000, 1, 600_000),
          lambda fields, body: steady(fields, body, 82, 480_000), lambda fields, body: steady(fields, body, 83, 120_000),
          ({"t": "sound", "id": 84, "rate": 24_000, "total": 600_000}, b""), came(85, why="unsupported"), no_sound], 0)
    # A piece out of its turn puts the file away; one from the start begins anew.
    talk("a player's sound in the wrong order", start + piece(1, wav, 0, 100) + piece(2, wav, 200, 300) +
         piece(3, wav, 100, 200) + piece(4, wav, 0, 100) + piece(5, wav, 100, 200, total=len(wav) - 1) +
         piece(6, b"fLaC"), [ready, came(1, whole_=False), {"t": "fault", "id": 2, "why": "malformed"},
                             {"t": "fault", "id": 3, "why": "malformed"}, came(4, whole_=False),
                             {"t": "fault", "id": 5, "why": "malformed"}, came(6, why="unsupported")], 0)
    # The same with no game, and nothing of a game to be had.
    alone = message({"t": "no_game", "v": 17})

    def no_game(fields, body):
        rest = dict(fields)
        return (rest.pop("label").startswith("0.") and isinstance(rest.pop("lowered"), bool) and not body and
                rest == {"t": "ready", "v": 17, "game": None, "archives": 0, "usable": 0, "oodle": "not_found"})

    talk("a player's sound and no game", alone + their_sound(80) + piece(81, wav, 0, 100) + piece(82, wav[:4_044]) +
         their_sound(83) + message({"t": "check", "id": 84}) + message({"t": "speakers", "id": 85}) + their_sound(86, 1_000),
         [no_game, no_sound, came(81, whole_=False), came(82, "wav", "ok", 24_000, 1, 2_000),
          lambda fields, body: steady(fields, body, 83, 2_000, 2_000), {"t": "fault", "id": 84, "why": "not_found"},
          {"t": "fault", "id": 85, "why": "not_found"}, lambda fields, body: steady(fields, body, 86, 1_000, 2_000)], 0)
    # An OGG by a common encoder: the fuzz target's.
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../fuzz/dk_voice_file/corpus/ogg"), "rb") as f:
        ogg = f.read()
    talk("a player's OGG", alone + piece(1, ogg, 0, 2_000) + piece(2, ogg, 2_000) + their_sound(3),
         [no_game, came(1, whole_=False), came(2, "ogg", "ok", 8_000, 1, 2_700),
          lambda fields, body: fields == {"t": "sound", "id": 3, "rate": 24_000, "total": 2_700} and len(body) == 5_400 and
          max(struct.unpack("<2700h", body)) in range(8_000, 10_000)], 0)
    # An XWM of nonsense: whatever Windows' decoder says of it, or that there is none, no sound comes of it here.
    xwm = wave(b"XWMA", 0x161, 1, 44_100, 100, b"\x5a" * 1_000)

    def refused(fields, body):
        return fields in [came(1, "xwm", why, 44_100, 1) for why in ("unsupported", "malformed")]

    talk("a player's XWM", start + piece(1, xwm) + message({"t": "check", "id": 2}),
         [ready, refused, lambda fields, body: fields["t"] == "check"], 0)

    not_oodle = "ok" if a.oodle else "no_oodle"
    items = {"t": "tables", "id": 2, "refused": 0, "tables": [[0, 4, 4]]} if a.oodle else {
        "t": "fault", "id": 2, "why": "no_oodle"}
    talk("the faulty game", opening(faulty) + message({"t": "check", "id": 1}) +
         message({"t": "tables", "id": 2, "binder": "items"}) + message({"t": "tables", "id": 3, "binder": "menus"}) +
         message({"t": "tile", "id": 4, "map": "base", "level": 0, "column": 1, "row": 39}) +
         message({"t": "maps", "id": 5}) + message({"t": "packs", "id": 6, "kind": "icons"}) +
         message({"t": "pack", "id": 7, "kind": "icons", "number": 3}) + message({"t": "models", "id": 8}) +
         message({"t": "model", "id": 9, "number": 7}) + message({"t": "words", "id": 10}),
         [ready, checked(1, tile="unsupported", items=not_oodle, menus="unsupported", model="not_found"), items,
          {"t": "tables", "id": 3, "refused": 1, "tables": [[0, 4, 4]]}, {"t": "fault", "id": 4, "why": "unsupported"},
          {"t": "maps", "id": 5, "base": 1, "under": 0, "expansion": 0}, {"t": "fault", "id": 6, "why": "not_found"},
          {"t": "fault", "id": 7, "why": "not_found"}, {"t": "models", "id": 8, "models": 0, "first": None},
          person(9, 7, None, None, has=False)[1], {"t": "fault", "id": 10, "why": "unsupported"}], 0)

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
            ("a body too long", struct.pack("<II", 18, (128 << 10) + 1)), ("nonsense", b"open the game please"),
            ("no JSON", struct.pack("<II", 4, 0) + b"open"), ("another version", message({"t": "open", "v": 1}, b"/a")),
            ("no path", message({"t": "open", "v": 17})),
            ("not a full path", message({"t": "open", "v": 17}, b"agame.exe")),
            ("not opened first", message({"t": "check", "id": 1})), ("a path of no game", message({"t": "no_game", "v": 17}, b"/a")),
            ("an answer", message({"t": "fault", "id": 1, "why": "io"}))):
        talk(what, data, [], 3, close=False)
    for what, data in (("opened twice", start), ("then no game", alone), ("an unknown word", message({"t": "keys", "id": 1})),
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
