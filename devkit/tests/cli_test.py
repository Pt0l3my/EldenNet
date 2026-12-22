"""`eldennet-engine devkit keys` end to end, on an invented game folder this test writes: a small executable with keys
planted in it, and archives' indexes closed with keys made here. The RSA, the DER and the index are written in Python, apart
from the C++ that reads them. The files stay in the build tree, and the private halves of the keys only in memory."""
import argparse
import base64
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


def index(rng, count):
    """An index by the lead, in the clear, and its .bdt's size."""
    buckets = [[] for _ in range(5)]
    at = 0
    for _ in range(count):
        h, own = rng.getrandbits(64), rng.randrange(1, 3000)
        stored = (own + 15) // 16 * 16
        buckets[h % 5].append((h, stored, own, at))
        at += stored
    salt = b"invented"
    first = 0x1C + len(salt)
    entries_at = first + 8 * 5
    digests_at = entries_at + 40 * count
    table = entries = digests = b""
    for b in buckets:
        table += struct.pack("<II", len(b), entries_at + len(entries))
        for h, stored, own, where in b:
            entries += struct.pack("<QIIQQQ", h, stored, own, where, digests_at + len(digests), 0)
            digests += rng.randbytes(32) + struct.pack("<Iqq", 1, 0, stored)
    size = digests_at + len(digests)
    return struct.pack("<4sB3xIIIII", b"BHD5", 0xFF, 1, size, 5, first, len(salt)) + salt + table + entries + digests, at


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


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--engine", required=True)
    p.add_argument("--work", required=True)
    p.add_argument("--wine", default="", help="run a Windows build's engine under this")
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

    for x in problems:
        print("devkit cli: FAILED:", x)
    print("devkit cli: %s" % ("%d problems" % len(problems) if problems else "clean"))
    sys.exit(1 if problems else 0)


if __name__ == "__main__":
    main()
