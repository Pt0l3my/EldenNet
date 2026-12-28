"""`eldennet-engine devkit keys` and `devkit check` end to end, on an invented game folder this test writes: a small
executable with keys planted in it, archives closed with keys made here, and a folder with their files unpacked. The RSA,
the DER, the index and the path's hash are written in Python, apart from the C++ that reads them. The files stay in the
build tree, and the private halves of the keys only in memory.

With --wine, --game and --oodle it also plays the part while the game runs: --game is a program that keeps running for a
while, copied into the folder as the game."""
import argparse
import base64
import hashlib
import json
import os
import random
import shutil
import struct
import subprocess
import sys

E = 65537


def prime(rng):
    while True:
        p = rng.getrandbits(1024) | 3 << 1022 | 1
        if p % E == 1 or any(p % q == 0 for q in range(3, 1000, 2)):
            continue
        if all(pow(b, p - 1, p) == 1 for b in (2, 3, 5, 7, 11)):  # enough for a test's own random numbers
            return p


def pair(rng):
    p, q = prime(rng), prime(rng)
    return p * q, pow(E, -1, (p - 1) * (q - 1))


def tlv(tag, content):
    n = len(content)
    head = bytes([n]) if n < 128 else bytes([0x81, n]) if n < 256 else b"\x82" + n.to_bytes(2, "big")
    return bytes([tag]) + head + content


def der(n):
    return tlv(0x30, tlv(2, n.to_bytes(257, "big")) + tlv(2, E.to_bytes(3, "big")))


def path_hash(path):
    h = 0
    for c in path.lower():
        h = (h * 0x85 + ord(c)) % 2**64
    return h


def index(rng, count):
    """An index by the lead, in the clear, and its .bdt's size."""
    files = []
    at = 0
    for _ in range(count):
        h, own = rng.getrandbits(64), rng.randrange(1, 3000)
        stored = (own + 15) // 16 * 16
        files.append((h, stored, own, at, None))
        at += stored
    return index_of(rng, files), at


def archive(rng, files, key):
    """The closed index and the .bdt of {path: bytes}, the digest over what is stored."""
    data, entries = bytearray(), []
    for path, content in files.items():
        stored = content.ljust((len(content) + 15) // 16 * 16, b"\0")
        entries.append((path_hash(path), len(stored), len(content), len(data), hashlib.sha256(stored).digest()))
        data += stored
    return close(index_of(rng, entries), *key), bytes(data)


def index_of(rng, files):
    count = len(files)
    buckets = [[] for _ in range(5)]
    for f in files:
        buckets[f[0] % 5].append(f)
    salt = b"invented"
    first = 0x1C + len(salt)
    entries_at = first + 8 * 5
    digests_at = entries_at + 40 * count
    table = entries = digests = b""
    for b in buckets:
        table += struct.pack("<II", len(b), entries_at + len(entries))
        for h, stored, own, where, digest in b:
            entries += struct.pack("<QIIQQQ", h, stored, own, where, digests_at + len(digests), 0)
            digests += (digest or rng.randbytes(32)) + struct.pack("<Iqq", 1, 0, stored)
    size = digests_at + len(digests)
    return struct.pack("<4sB3xIIIII", b"BHD5", 0xFF, 1, size, 5, first, len(salt)) + salt + table + entries + digests


def dcx(content):
    """A packed file, its packing the tests' stand-in for Kraken: a count, then the byte that stands there so often."""
    head = content.rstrip(b"\0") if len(content) > 1 << 20 else content  # a large file is nearly all nothing
    times, rest = divmod(len(content) - len(head), 255)
    packed = b"".join(bytes([1, b]) for b in head) + b"\xff\0" * times + bytes([rest, 0]) * bool(rest)
    return (b"DCX\0" + struct.pack(">IIIII", 0x11000, 0x18, 0x24, 0x44, 0x4C) + b"DCS\0" +
            struct.pack(">II", len(content), len(packed)) + b"DCP\0KRAK" + struct.pack(">I", 0x20) + bytes(0x14) +
            b"DCA\0" + struct.pack(">I", 8) + packed)


def close(plain, n, d):
    out = b""
    for i in range(0, len(plain), 255):
        block = plain[i:i + 255].ljust(255, b"\0")
        out += pow(int.from_bytes(block, "big"), d, n).to_bytes(256, "big")
    return out


def executable(data):
    """The least PE32+ image: headers and one read-only section that holds `data`."""
    data = data.ljust((len(data) + 511) // 512 * 512, b"\0")
    opt = struct.pack("<HBBIIIIIQIIHHHHHHIIIIHHQQQQII", 0x20B, 14, 0, 0, len(data), 0, 0, 0x1000, 0x140000000, 0x1000, 512,
                      6, 0, 0, 0, 6, 0, 0, 0x1000 + (len(data) + 4095) // 4096 * 4096, 512, 0, 3, 0, 1 << 20, 4096, 1 << 20,
                      4096, 0, 16) + bytes(128)
    head = b"MZ".ljust(60, b"\0") + struct.pack("<I", 64) + b"PE\0\0"
    head += struct.pack("<HHIIIHH", 0x8664, 1, 0, 0, 0, len(opt), 0x22) + opt
    head += struct.pack("<8sIIIIIIHHI", b".rdata", len(data), 0x1000, len(data), 512, 0, 0, 0, 0, 0x40000040)
    return head.ljust(512, b"\0") + data


def log_of(report):
    """What the command said, from the log beside its report."""
    at = report[:-len(".json")] + "-log.txt"
    return open(at, encoding="utf-8").read() if os.path.exists(at) else ""


def text_table(texts, first=100):
    """A text table: one run of numbers from the first on, each with its text, or None for a number that has none."""
    head = 0x28 + 16
    out, at = b"", head + 8 * len(texts)
    places = b""
    for t in texts:
        places += struct.pack("<Q", 0 if t is None else at + len(out))
        if t is None:
            continue
        out += t.encode("utf-16-le") + b"\0\0"
    size = head + len(places) + len(out)
    return (struct.pack("<BBBBIBBHIII", 0, 0, 2, 0, size, 1, 0xFF, 0, 1, len(texts), 0xFF) + struct.pack("<QQ", head, 0)
            + struct.pack("<IiiI", 0, first, first - 1 + len(texts), 0) + places + out)


def binder(files):
    """A binder of numbered and named files: flags, -1, the stored size, the own size, the place, the number, the name. A
    file's number is its turn, unless it stands behind its name and content."""
    record, names, data = 0x24, b"", b""
    names_at = 0x40 + record * len(files)
    start = names_at + sum(2 * len(name) + 2 for name, *_ in files)
    records = b""
    for i, (name, content, *number) in enumerate(files):
        records += struct.pack("<B3xiQQIiI", 0x02, -1, len(content), len(content), start + len(data), *(number or [i]),
                               names_at + len(names))
        names += name.encode("utf-16-le") + b"\0\0"
        data += content
    head = b"BND4" + struct.pack("<8BIQ", 0, 0, 0, 0, 0, 0, 1, 0, len(files), 0x40)
    head += b"INVENTED" + struct.pack("<QQ", record, start) + bytes([1, 0x74, 0, 0]) + bytes(12)
    return head + records + names + data


def check_looks(a, engine, rng, key, check):
    """`devkit map` and `devkit text`: what a text says is nowhere in what they print, write or log, also when a file
    that should be a table is something else, and so is no name or path."""
    game = os.path.join(a.work, "look game")
    exe = os.path.join(game, "lookgame.exe")
    os.makedirs(game)
    words = ["Quillonberry Westfennel", "Marrowfen", ""]
    tables = [("Marrowlist.fmg", text_table(words)), ("Second.fmg", text_table(["Quillonberry"] * 40))]
    files = {"/msg/engus/item.msgbnd.dcx": binder(tables),
             "/msg/engus/menu.msgbnd.dcx": binder(tables + [("Odd.fmg", ("Marrowfen" * 9).encode("utf-16-le"))]),
             "/msg/engus/item_dlc01.msgbnd.dcx": ("Quillonberry" * 30).encode("utf-16-le"),
             "/menu/71_maptile.mtmskbnd.dcx": ("Quillonberry" * 30).encode()}
    script = b"EVD\0" + struct.pack("<4I", 523350010, 1, 2, 523350010)
    files.update({"/event/common.emevd.dcx": script, "/event/common_func.emevd.dcx": b"EVD\0",
                  "/event/m60_43_36_10.emevd.dcx": script})
    bhd, bdt = archive(rng, files, key)
    for end, data in ((".bhd", bhd), (".bdt", bdt), (".exe", executable(der(key[0])))):
        with open(os.path.join(game, "lookgame" + end), "wb") as f:
            f.write(data)
    # What was met in play, as a report of Lodestar's: number 100 is a text, and the other is in no table.
    played = os.path.join(a.work, "played", "lodestar one")
    os.makedirs(played)
    with open(os.path.join(played, "lodestar-found.json"), "w", encoding="utf-8") as f:
        json.dump({"world": {"talk_lines": [{"line_number": 100}, {"line_number": 918273645}]}}, f)
    map_out, text_out = os.path.join(a.work, "map.json"), os.path.join(a.work, "text.json")
    r = subprocess.run(engine + ["devkit", "map", exe, "--out", map_out, "--text", text_out, "--seconds", "5",
                                 "--number", "523350010", "--number", "523350068", "--talk", os.path.dirname(played)],
                       capture_output=True, text=True)
    check("map: exit 1, as nearly nothing is there (%d) %s" % (r.returncode, r.stderr), r.returncode == 1)
    alone = os.path.join(a.work, "alone.json")
    one = subprocess.run(engine + ["devkit", "text", exe, "--out", alone], capture_output=True, text=True)
    check("text: exit 1, for the odd file (%d) %s" % (one.returncode, one.stderr), one.returncode == 1)
    texts = [open(p, encoding="utf-8").read() if os.path.exists(p) else "" for p in (map_out, text_out, alone)]
    check("map, text: every report is written", all(texts))
    j = json.loads(texts[1])
    binders = {(b["binder"], b["layer"]): b for b in j["binders"]}
    check("text: the tables", [t["numbers"] for t in binders["items", "base"]["tables"]] == [3, 40])
    check("text: the empty one", [t["empty"] for t in binders["items", "base"]["tables"]] == [1, 0])
    check("text: their numbers", [t["table"] for t in binders["items", "base"]["tables"]] == [0, 1])
    check("text: the odd one is refused", sum(binders["menus", "base"]["refused"].values()) == 1)
    check("text: what is no binder", binders["items", "first"]["fault"] == "malformed")
    check("text: the same alone", json.loads(texts[2])["binders"] == j["binders"])
    s = json.loads(texts[0])["scripts"]
    check("map: the scripts %s" % s, (s["in_archives"], s["read"], s["common"]) == (3, 3, 2))
    check("map: the numbers in them", [(n["number"], n["in_scripts"], n["common"], n["places"], n["where"])
                                       for n in s["numbers"]] ==
          [(523350010, 2, 1, 4, [{"map": [60, 43, 36, 10]}]), (523350068, 0, 0, 0, [])])
    lines = j["lines"]
    check("text: the spoken lines %s" % lines, (lines["reports"], lines["reports_with_lines"], lines["spoken"],
                                                lines["with_text"], lines["nowhere"]) == (1, 1, 2, 1, 1))
    check("text: the place was there", lines["place"] is True)
    check("text: none asked for", "lines" not in json.loads(texts[2]))
    r = subprocess.run(engine + ["devkit", "text", exe, "--out", alone, "--talk", played + " no"], capture_output=True,
                       text=True)
    gone = json.loads(open(alone, encoding="utf-8").read())["lines"]
    check("text: a place that is not there", (gone["place"], gone["reports"]) == (False, 0) and "is not there" in r.stdout)
    for args in (["map", exe, "--out", alone, "--talk", played], ["map", exe, "--out", alone, "--number", "0"],
                 ["text", exe, "--out", alone, "--number", "5"]):
        bad = subprocess.run(engine + ["devkit"] + args, capture_output=True, text=True)
        check("map, text: exit 2, not %d, for %s" % (bad.returncode, args[4:]), bad.returncode == 2)
    logs = [log_of(map_out), log_of(alone)]
    check("map, text: the logs", all("devkit, build " in x and "is written" in x for x in logs))
    check("map: the map's log has the text's lines too", "text tables" in logs[0])
    said = "".join(texts + logs + [r.stdout, r.stderr, one.stdout, one.stderr]).lower()
    for text in words[:2] + ["Quillonberry"]:
        data = text.lower().encode("utf-16-le")
        numbers = [int.from_bytes(data[i:i + n], "little") for n in (4, 8) for i in range(0, len(data) - n + 1, 2)]
        for i in range(len(text) - 4):
            check("map, text: a word of a text", text.lower()[i:i + 5] not in said)
        for n in numbers:
            check("map, text: a word of a text as a number", str(n) not in said)
    for word in ("marrowlist", "second.fmg", "look game", "lookgame", "msgbnd", "maptile", "engus", "played",
                 "lodestar one", "918273645", "emevd", a.work.lower()):
        check("map, text says %r" % word, word not in said)
    for out in (map_out, text_out, alone):
        lint = subprocess.run(engine + ["lint", "--report", out], capture_output=True, text=True)
        check("map, text: lint --report: " + lint.stdout.strip(), lint.returncode == 0)
    for args in ([exe], [exe, "--out", "x.json", "--text", "x.json"], [exe, "--out", "x.json", "--seconds", "0"],
                 [exe, "--ask", "--out", "x.json"], [exe, "--installed", "--out", "x.json"],
                 ["--ask", "--installed", "--out", "x.json"]):
        r = subprocess.run(engine + ["devkit", "map", *args], capture_output=True, text=True)
        check("map: exit 2 (%d)" % r.returncode, r.returncode == 2)
    r = subprocess.run(engine + ["devkit", "text", exe, "--out", "x.json", "--text", "y.json"], capture_output=True,
                       text=True)
    check("text: exit 2 (%d)" % r.returncode, r.returncode == 2)


def check_words(a, engine, rng, key, check):
    """`devkit words`: it says where our words stand and how many, and neither a word nor a text's number."""
    game = os.path.join(a.work, "words game")
    os.makedirs(game)
    exe = os.path.join(game, "wordsgame.exe")
    texts = ["The Quillonberry bridge was never built by hands", "Lord of the Long Marrow Fen", "",
             "I have sold marrow lanterns all night."]
    tables = binder([("Bridges.fmg", text_table(texts))])
    bhd, bdt = archive(rng, {"/msg/engus/item.msgbnd.dcx": tables, "/msg/engus/menu.msgbnd.dcx": tables}, key)
    for end, data in ((".bhd", bhd), (".bdt", bdt), (".exe", executable(der(key[0])))):
        with open(os.path.join(game, "wordsgame" + end), "wb") as f:
            f.write(data)
    ours = os.path.join(a.work, "words ours")
    os.makedirs(os.path.join(ours, "people"))
    for name, text in (("one.toml", "text = \"nothing of theirs\"\n"), ("two.toml", "# first\n\nx = \"Lord of the Long "
                                                                          "Marrow Fen\"\n")):
        with open(os.path.join(ours, "people", name), "w", encoding="utf-8") as f:
            f.write(text)
    out = os.path.join(a.work, "words.json")
    said = ""

    def run(want, *places):
        nonlocal said
        args = [x for p in places for x in ("--ours", p)]
        r = subprocess.run(engine + ["devkit", "words", exe, "--out", out] + args, capture_output=True, text=True)
        check("words: exit %d, not %d %s" % (want, r.returncode, r.stderr), r.returncode == want)
        report = open(out, encoding="utf-8").read()
        said += r.stdout + r.stderr + report + log_of(out)
        lint = subprocess.run(engine + ["lint", "--report", out], capture_output=True, text=True)
        check("words: lint --report: " + lint.stdout.strip(), lint.returncode == 0)
        return json.loads(report)

    j = run(0, ours)
    check("words: a name alone %s" % j["found"], j["complete"] and j["found"] == [
        {"file": ["people", "two_toml"], "line": 3, "word": 2, "words": 6, "texts": 2, "whole": True, "name": True}])
    with open(os.path.join(ours, "people", "one.toml"), "a", encoding="utf-8") as f:
        f.write("more = \"that quillonberry bridge was never built by us\"\n")
    j = run(1, ours)
    check("words: a line too near %s" % j["found"], [(x["file"], x["line"], x["word"], x["words"], x["whole"])
                                                     for x in j["found"]] ==
          [(["people", "one_toml"], 2, 3, 6, False), (["people", "two_toml"], 3, 2, 6, True)])
    check("words: one file alone", len(run(0, os.path.join(ours, "people", "two.toml"))["found"]) == 1)
    line = os.path.join(a.work, "words line.toml")
    with open(line, "w", encoding="utf-8") as f:
        f.write("text = \"I have sold marrow lanterns all night.\"\n")
    check("words: a whole line of somebody's is no name",
          [(x["words"], x["whole"], x["name"]) for x in run(1, line)["found"]] == [(7, True, False)])
    for word in ("uillonb", "marrow", "bridge", "fmg", "wordsgame", "engus", a.work.lower()):
        check("words says %r" % word, word not in said.lower())
    for args in ([exe, "--out", out], [exe, "--ours", ours], [exe, "--out", out, "--ours", ours + " no"],
                 [exe, "--out", out, "--ours"], [exe, "--out", out, "--ours", ours, "--talk", "x"]):
        r = subprocess.run(engine + ["devkit", "words"] + args, capture_output=True, text=True)
        check("words: exit 2, not %d, for %s" % (r.returncode, args[1:]), r.returncode == 2)


def check_installed(a, engine, check):
    """`--installed`: with no game to find, one line and an exit code of its own. Under Wine also the game in Steam's
    libraries, then the one that the launcher remembers, both the look game's files, with the prefix put back after."""
    def look(name):
        out = os.path.join(a.work, name + ".json")
        r = subprocess.run(engine + ["devkit", "text", "--installed", "--out", out], capture_output=True, text=True)
        said = r.stdout + r.stderr + log_of(out)
        check("installed, %s: it says a path or a name" % name,
              all(w not in said.lower() for w in (a.work.lower(), "eldenring.exe", "drive_c", "z:", "invented", ".toml")))
        return r, said, os.path.exists(out)

    if not a.wine:
        r, said, written = look("none")
        check("installed: exit 8 with none (%d)" % r.returncode, r.returncode == 8 and not written)
        check("installed: one line, %r" % r.stderr, r.stderr.count("\n") == 1 and "no installed game was found" in r.stderr)
        return

    def reg(*args):
        return subprocess.run([a.wine, "reg", *args], capture_output=True, text=True)

    key, value = "HKCU\\Software\\Valve\\Steam", "SteamPath"
    old = [line.split("REG_SZ", 1)[1].strip() for line in reg("query", key, "/v", value).stdout.splitlines()
           if "REG_SZ" in line]
    roaming = subprocess.run([a.wine, "cmd", "/c", "echo", "%APPDATA%"], capture_output=True, text=True).stdout.strip()
    prefix = os.environ.get("WINEPREFIX", os.path.expanduser("~/.wine"))
    settings = os.path.join(prefix, "drive_c", *roaming[3:].split("\\"), "EldenNet", "config", "launcher.toml")
    kept = open(settings, "rb").read() if os.path.exists(settings) else None

    def folder(*parts):
        at = os.path.join(a.work, "installed", *parts, "Game")
        os.makedirs(at)
        for end in (".bhd", ".bdt", ".exe"):
            shutil.copy(os.path.join(a.work, "look game", "lookgame" + end), os.path.join(at, "eldenring" + end))
        return at

    def windows(path):
        return "Z:" + os.path.abspath(path).replace("/", "\\")

    steam = os.path.join(a.work, "installed", "a stéam")
    try:
        if kept is not None:
            os.remove(settings)
        in_steam = folder("a stéam", "steamapps", "common", "Invented")
        with open(os.path.join(steam, "steamapps", "appmanifest_1245620.acf"), "w", encoding="utf-8") as f:
            f.write('"AppState" { "installdir" "Invented" }')
        reg("add", key, "/v", value, "/t", "REG_SZ", "/d", windows(steam), "/f")
        r, said, written = look("steam")
        check("installed: Steam's, exit 1 for the odd file (%d) %s" % (r.returncode, r.stderr), r.returncode == 1 and written)
        check("installed: Steam's, said", "the one in Steam's libraries" in said)
        check("installed: no settings were made", not os.path.exists(settings))
        remembered = folder("remembered")
        shutil.rmtree(in_steam)
        r, said, written = look("none")
        check("installed: exit 8 with none (%d)" % r.returncode, r.returncode == 8 and not written)
        check("installed: one line, %r" % r.stderr, r.stderr.count("\n") == 1 and "no installed game was found" in r.stderr)
        os.makedirs(os.path.dirname(settings), exist_ok=True)
        text = "game = '%s'\n" % windows(remembered)
        with open(settings, "w", encoding="utf-8", newline="") as f:
            f.write(text)
        r, said, written = look("remembered")
        check("installed: the launcher's, exit 1 for the odd file (%d) %s" % (r.returncode, r.stderr),
              r.returncode == 1 and written)
        check("installed: the launcher's, said", "that EldenNet's launcher remembers" in said)
        check("installed: the settings are as they were", open(settings, encoding="utf-8").read() == text)
    finally:
        reg(*(["add", key, "/v", value, "/t", "REG_SZ", "/d", old[0], "/f"] if old else ["delete", key, "/v", value, "/f"]))
        if kept is not None:
            open(settings, "wb").write(kept)
        elif os.path.exists(settings):
            os.remove(settings)


def check_match(a, engine, rng, key, check):
    """`devkit check` on two archives and a folder with their files, one of them changed at the end."""
    game = os.path.join(a.work, "match game")
    copy = os.path.join(a.work, "taken out here")
    exe = os.path.join(game, "matchgame.exe")
    os.makedirs(game)
    everything = {}
    for name in ("one", "two"):
        files = {"/%s/part%d/file%d.bin" % (name, i % 3, i): rng.randbytes(rng.randrange(1, 4000)) for i in range(40)}
        files["/%s/Packed.dcx" % name] = dcx(bytes(rng.randrange(256) for _ in range(500)))
        everything.update(files)
        bhd, bdt = archive(rng, files, key)
        for end, data in ((".bhd", bhd), (".bdt", bdt)):
            with open(os.path.join(game, name + end), "wb") as f:
                f.write(data)
    if a.game:
        shutil.copy(a.game, exe)
        with open(exe, "ab") as f:  # the key after the program's own bytes, where a program may hold anything
            f.write(b"-----BEGIN RSA PUBLIC KEY-----\n" + base64.encodebytes(der(key[0])) + b"-----END RSA PUBLIC KEY-----\n")
    else:
        with open(exe, "wb") as f:
            f.write(executable(der(key[0])))
    if a.oodle:
        shutil.copy(a.oodle, os.path.join(game, "oo2core_6_win64.dll"))
    for path, content in everything.items():
        at = os.path.join(copy, *path.split("/"))
        os.makedirs(os.path.dirname(at), exist_ok=True)
        with open(at, "wb") as f:
            f.write(content)
    out = os.path.join(a.work, "check.json")

    def run(*args):
        if os.path.exists(out):
            os.remove(out)
        r = subprocess.run(engine + ["devkit", "check", *args, "--out", out], capture_output=True, text=True)
        return r, open(out, encoding="utf-8").read() if os.path.exists(out) else ""

    r, text = run(exe, "--unpacked", copy, "--wait-seconds", "0", "--seconds", "20")
    check("check: exit 1 without its second part (%d) %s" % (r.returncode, r.stderr), r.returncode == 1)
    j = json.loads(text)
    n = len(everything)
    check("check: all found", [x["found"] for x in j["archives"]] == [41, 41] and j["look_ups"]["found"] == n)
    check("check: sizes", j["look_ups"]["as_own"] == n and j["sizes"]["from_index"] == n)
    check("check: packings", j["sizes"]["packings"] == {"kraken": 2, "deflate": 0, "zstd": 0, "other": 0})
    part = j["closed"]
    check("check: the same", part["compared"]["same"] == n and part["compared"]["files"] == n and not part["game_running"])
    check("check: the digest", [x["held"] for x in part["digests"]][:3] == [n, 0, 0])
    check("check: oodle", j["oodle"]["loaded"] == bool(a.oodle) and part["unpacked"] == (2 if a.oodle else 0))
    check("check: no second part", j["running"] == {"ran": False} and not j["complete"])
    said = (text + log_of(out) + r.stdout + r.stderr).lower()
    lines = [x[len("devkit: "):] for x in (r.stdout + r.stderr).splitlines() if x.startswith("devkit: ")]
    check("check: the log has every line that was said", lines and all(x in log_of(out) for x in lines))
    for word in ("file1", "part1", "packed.dcx", "taken out here", "match game", "matchgame", a.work.lower()):
        check("check says %r" % word, word not in said)
    check("check: the disclosure is shown", "what we condemn" in said)
    lint = subprocess.run(engine + ["lint", "--report", out], capture_output=True, text=True)
    check("check: lint --report: " + lint.stdout.strip(), lint.returncode == 0)

    if a.game:
        one = subprocess.Popen(engine + ["devkit", "check", exe, "--unpacked", copy, "--wait-seconds", "60",
                                         "--settle-seconds", "2", "--seconds", "20",
                                         "--out", out], stdout=subprocess.PIPE, text=True)
        for line in one.stdout:  # the game starts when it is asked for
            if "NOW START THE GAME" in line:
                break
        running = subprocess.Popen(engine[:-1] + [exe] + a.game_args.split(), stdout=subprocess.DEVNULL)
        rest = one.communicate(timeout=120)[0]
        running.kill()
        j = json.loads(open(out, encoding="utf-8").read())
        check("check: exit 0 with both parts (%d) %s" % (one.returncode, rest), one.returncode == 0 and j["complete"])
        check("check: while it runs", j["running"]["game_running"] and j["running"]["compared"]["same"] == n)

    changed = os.path.join(copy, "one", "part1", "file1.bin")
    with open(changed, "ab") as f:
        f.write(b"more" * 25)
    r, text = run(exe, "--unpacked", copy, "--wait-seconds", "0")
    j = json.loads(text)
    check("check: a changed file", j["look_ups"]["other_size"] == 1 and sum(
        j["closed"]["compared"][k] for k in ("other_size", "other_bytes", "other_both")) == 1)

    empty = os.path.join(a.work, "empty")
    os.makedirs(empty)
    for want, args in ((2, []), (2, [exe]), (2, ["--unpacked", copy]), (2, [exe, "--unpacked", copy, "--seconds", "0"]),
                       (7, [exe, "--unpacked", empty]), (4, [os.path.join(game, "none.exe"), "--unpacked", copy]),
                       (3, [os.path.join(game, "one.bhd"), "--unpacked", copy]), (0, ["--help"])):
        r, text = run(*args)
        check("check: exit %d, not %d, for %s" % (want, r.returncode, args[1:]), r.returncode == want and not text)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--engine", required=True)
    p.add_argument("--work", required=True)
    p.add_argument("--wine", default="", help="run a Windows build's engine under this")
    p.add_argument("--game", default="", help="a Windows program that keeps running, to play the game")
    p.add_argument("--game-args", default="")
    p.add_argument("--oodle", default="", help="the tests' stand-in for the player's Oodle library")
    a = p.parse_args()
    engine = ([a.wine] if a.wine else []) + [a.engine]
    rng = random.Random(7)
    shutil.rmtree(a.work, ignore_errors=True)
    game = os.path.join(a.work, "a folder")
    os.makedirs(os.path.join(game, "sub"))
    problems = []

    def check(what, ok):
        if not ok:
            problems.append(what)

    def write(name, data):
        with open(os.path.join(game, name), "wb") as f:
            f.write(data)

    def run(*args, report="report.json"):
        out = os.path.join(a.work, report)
        r = subprocess.run(engine + ["devkit", "keys", *args, "--out", out], capture_output=True, text=True)
        text = open(out, encoding="utf-8").read() if os.path.exists(out) else ""
        return r, text

    keys = [pair(rng) for _ in range(3)]
    exe = os.path.join(game, "game.exe")
    pem = b"-----BEGIN RSA PUBLIC KEY-----\r\n" + base64.encodebytes(der(keys[0][0])).replace(b"\n", b"\r\n")
    data = bytearray(rng.randbytes(30000))
    for at, what in ((3001, pem + b"-----END RSA PUBLIC KEY-----"), (9000, der(keys[1][0]))):
        data[at:at + len(what)] = what
    entries = {}
    for name, (n, d), count in (("Alpha", keys[0], 30), ("beta", keys[1], 40), (os.path.join("sub", "gamma"), keys[2], 20)):
        plain, size = index(rng, count)
        write(name + ".BHD" if name == "Alpha" else name + ".bhd", close(plain, n, d))
        write(name + ".bdt", bytes(size))
        entries[name] = count
    write("lonely.bhd", b"x")
    write("game.exe", executable(bytes(data)))

    # Two keys in the usual forms; the third is nowhere, and the trial is left out.
    r, text = run(exe, "--trial-seconds", "0")
    check("exit 1 while an archive is closed (%d)" % r.returncode, r.returncode == 1)
    report = json.loads(text)
    check("two opened", report["archives_opened"] == 2 and not report["complete"] and not report["trial"]["ran"])
    check("numbered by folder, then by name whatever its case", [x["opened_by"] for x in report["archives"]] == ["text", "binary", "none"])
    check("entries", [x["index"]["entries"] for x in report["archives"][:2]] == [30, 40])
    check("holds", all(x["index"]["holds"] and x["index"]["entry_bytes"] == 40 for x in report["archives"][:2]))
    check("digests", report["archives"][0]["index"]["digests"] == {"present": 30, "shape_holds": 30, "ranges": 30, "empty": 0})
    check("depth", [x["depth"] for x in report["archives"]] == [0, 0, 1])

    # The third, written plainly: the trial finds it.
    n = keys[2][0].to_bytes(256, "little")
    data[20000:20256] = n
    write("game.exe", executable(bytes(data)))
    r, text = run(exe, "--trial-seconds", "300")
    report = json.loads(text)
    check("exit 0 when all are open (%d)" % r.returncode, r.returncode == 0)
    third = report["archives"][2]
    check("the trial's key", report["complete"] and third["opened_by"] == "trial" and third["index"]["entries"] == 20)
    check("how it lies", third["key"] == {"bits": 2048, "exponent": "e65537", "order": "little", "align": 20000 % 16,
                                          "section": "read_only"})

    # Nothing of the keys, the names, the folder or the places in what is written or printed.
    said = (text + log_of(os.path.join(a.work, "report.json")) + r.stdout + r.stderr).lower()
    check("keys: the log", "archives opened" in log_of(os.path.join(a.work, "report.json")))
    for i, (n, _) in enumerate(keys):
        for form in ("%x" % n, str(n), base64.b64encode(der(n)).decode().lower()):
            check("no part of key %d" % i, all(form[j:j + 12] not in said for j in range(0, len(form) - 12, 5)))
    for word in ("alpha", "beta", "gamma", "lonely", "a folder", "game.exe", a.work.lower(), "20512", "9512", "3513"):
        check("says %r" % word, word not in said)
    check("the disclosure is shown", "what we condemn" in said)
    lint = subprocess.run(engine + ["lint", "--report", os.path.join(a.work, "report.json")], capture_output=True, text=True)
    check("lint --report: " + lint.stdout.strip(), lint.returncode == 0)

    # What it refuses.
    for want, args in ((2, []), (2, [exe, exe]), (2, [exe, "--ask"]), (2, [exe, "--installed"]), (2, [exe, "--threads", "0"]), (2, [exe, "--threads", "x"]),
                       (2, [exe, "--trial-seconds", "3601"]), (2, [exe, "--what"]), (3, [os.path.join(game, "none.exe")]),
                       (3, [os.path.join(game, "beta.bhd")]), (0, ["--help"])):
        r, _ = run(*args, report="refused.json")
        check("exit %d, not %d, for case %d %s" % (want, r.returncode, want, args[1:]), r.returncode == want)
    alone = os.path.join(a.work, "alone")
    os.makedirs(alone)
    shutil.copy(exe, alone)
    r, _ = run(os.path.join(alone, "game.exe"), report="refused.json")
    check("exit 4 without archives (%d)" % r.returncode, r.returncode == 4)
    check("nothing written when refused", not os.path.exists(os.path.join(a.work, "refused.json")))

    check_match(a, engine, rng, keys[0], check)
    check_looks(a, engine, rng, keys[0], check)
    check_words(a, engine, rng, keys[0], check)
    check_installed(a, engine, check)

    for x in problems:
        print("devkit cli: FAILED:", x)
    print("devkit cli: %s" % ("%d problems" % len(problems) if problems else "clean"))
    sys.exit(1 if problems else 0)


if __name__ == "__main__":
    main()
