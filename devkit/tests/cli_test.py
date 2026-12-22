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
    data, entries = b"", []
    for path, content in files.items():
        stored = content.ljust((len(content) + 15) // 16 * 16, b"\0")
        entries.append((path_hash(path), len(stored), len(content), len(data), hashlib.sha256(stored).digest()))
        data += stored
    return close(index_of(rng, entries), *key), data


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
    packed = b"".join(bytes([1, b]) for b in content)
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
    said = (text + r.stdout + r.stderr).lower()
    for word in ("file1", "part1", "packed.dcx", "taken out here", "match game", "matchgame", a.work.lower()):
        check("check says %r" % word, word not in said)
    check("check: the disclosure is shown", "what we condemn" in said)
    lint = subprocess.run(engine + ["lint", "--report", out], capture_output=True, text=True)
    if a.lint_check:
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
    p.add_argument("--lint-check", action="store_true", help="the engine's lint knows devkit_check")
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
    said = (text + r.stdout + r.stderr).lower()
    for i, (n, _) in enumerate(keys):
        for form in ("%x" % n, str(n), base64.b64encode(der(n)).decode().lower()):
            check("no part of key %d" % i, all(form[j:j + 12] not in said for j in range(0, len(form) - 12, 5)))
    for word in ("alpha", "beta", "gamma", "lonely", "a folder", "game.exe", a.work.lower(), "20512", "9512", "3513"):
        check("says %r" % word, word not in said)
    check("the disclosure is shown", "what we condemn" in said)
    lint = subprocess.run(engine + ["lint", "--report", os.path.join(a.work, "report.json")], capture_output=True, text=True)
    check("lint --report: " + lint.stdout.strip(), lint.returncode == 0)

    # What it refuses.
    for want, args in ((2, []), (2, [exe, exe]), (2, [exe, "--ask"]), (2, [exe, "--threads", "0"]), (2, [exe, "--threads", "x"]),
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

    for x in problems:
        print("devkit cli: FAILED:", x)
    print("devkit cli: %s" % ("%d problems" % len(problems) if problems else "clean"))
    sys.exit(1 if problems else 0)


if __name__ == "__main__":
    main()
