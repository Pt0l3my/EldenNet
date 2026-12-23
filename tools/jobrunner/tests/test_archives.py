"""1.6: jobpacks from archives. A zip, a 7z, a tar (plain, or gzip, bzip2 or xz compressed) or one job file compressed
alone is posted whole and opened in memory by its first bytes: each job file in it is taken as if dropped alone, under
its own base name, and the rest counted; a release or a results zip is refused whole; each refusal says why. Every
archive is untrusted: its caps hold, no count or size it states is trusted, and damage (bytes flipped, the file cut
short) gives a Bad or the right jobs, in time, never another exception. The 7z fixtures were made by
tests/fixtures/make.sh from invented jobpacks. Standard library only."""
import bz2
import gzip
import io
import json
import lzma
import os
import socket
import struct
import tarfile
import time
import unittest
import zipfile
import zlib

from _harness import Home, LiveApp, jr, wait

FIX = os.path.join(os.path.dirname(os.path.abspath(__file__)), "fixtures")
MB = 1 << 20
CAP = 2 * MB


def fix(*name):
    with open(os.path.join(FIX, *name), "rb") as fh:
        return fh.read()


LANTERNS = fix("src", "lanterns.jobpack.json")
FERRIES = fix("src", "sub", "ferries.jsonl")
NOTES = fix("src", "notes.txt")
MILLS = {"mill-%02d.json" % i: ('{"format": "jobpack/1", "name": "mill-%02d", "server": "*", "items": [{"id": "mill-%02d", '
                                '"prompt": "Name windmill number %02d."}]}\n' % (i, i, i)).encode() for i in range(1, 31)}
GOOD = {LANTERNS, FERRIES, b""} | set(MILLS.values())      # every job file the fixtures hold, as it should read
REFUSE_7Z = "which LLM Jobrunner does not read: repack it as a zip, or as 7z with LZMA2"


def run(data, name="jobs.zip", cap=CAP, room=jr.ARC_JOBS):
    """arc_jobs with a take that keeps what it is given: (its answer, [(name, raw)])."""
    got = []

    def take(n, raw):
        got.append((n, raw))
        return {"name": n}
    return jr.arc_jobs(data, name, cap, take, room), got


def make_zip(entries, method=zipfile.ZIP_DEFLATED):
    """A zip of (name, bytes) entries; a name ending in / is a folder, and a (name, bytes, "link") entry a link."""
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w") as z:
        for e in entries:
            zi = zipfile.ZipInfo(e[0], (2026, 1, 1, 0, 0, 0))
            zi.compress_type = method
            if e[0].endswith("/"):
                zi.external_attr = (0o40755 << 16) | 0x10
            elif len(e) > 2:
                zi.external_attr = 0o120777 << 16
            z.writestr(zi, e[1])
    return buf.getvalue()


def patch_zip(data, name, **kw):
    """The zip with one member's flags, method or size changed in both its headers, as an odd or hostile zip has them."""
    b, p = bytearray(data), 0
    at = {"flags": (8, 6, "<H"), "method": (10, 8, "<H"), "size": (24, 22, "<I")}
    while True:
        p = b.find(b"PK\x01\x02", p)
        if p < 0:
            return bytes(b)
        n, x, c = struct.unpack_from("<HHH", b, p + 28)
        if bytes(b[p + 46:p + 46 + n]) == name.encode():
            loc = struct.unpack_from("<I", b, p + 42)[0]
            for k, v in kw.items():
                cen, lh, f = at[k]
                struct.pack_into(f, b, p + cen, v)
                struct.pack_into(f, b, loc + lh, v)
        p += 46 + n + x + c


JOB_ZIP = [("jobs/", b""), ("jobs/lanterns.jobpack.json", LANTERNS), ("jobs/sub/ferries.jsonl", FERRIES),
           ("jobs/notes.txt", NOTES), ("jobs/empty/", b"")]
LONG = "jobs/" + "a-long-name-" * 10 + "mill.json"


def make_tar(comp="", fmt=tarfile.GNU_FORMAT):
    """A tar of the jobs, a long name, a folder, a link, a hard link and a fifo."""
    buf = io.BytesIO()
    with tarfile.open(fileobj=buf, mode="w:" + comp, format=fmt) as t:
        def add(name, data=b"", typ=tarfile.REGTYPE, link=""):
            ti = tarfile.TarInfo(name)
            ti.type, ti.linkname, ti.mtime = typ, link, 1767225600
            ti.size = len(data) if typ == tarfile.REGTYPE else 0
            t.addfile(ti, io.BytesIO(data) if typ == tarfile.REGTYPE else None)
        add("jobs", typ=tarfile.DIRTYPE)
        add("jobs/lanterns.jobpack.json", LANTERNS)
        add("jobs/sub/ferries.jsonl", FERRIES)
        add("jobs/notes.txt", NOTES)
        add(LONG, MILLS["mill-01.json"])
        add("jobs/link.json", typ=tarfile.SYMTYPE, link="lanterns.jobpack.json")
        add("jobs/hard.json", typ=tarfile.LNKTYPE, link="jobs/lanterns.jobpack.json")
        add("jobs/pipe.json", typ=tarfile.FIFOTYPE)
    return buf.getvalue()


def num(v):
    """A 7z NUMBER in its nine-byte form."""
    return b"\xff" + struct.pack("<Q", v)


def wrap7z(data, h):
    """A 7z archive: its signature, its start header, its packed streams, then its header h."""
    start = struct.pack("<QQI", len(data), len(h), zlib.crc32(h))
    return jr.SEVENZIP_SIG + b"\x00\x04" + struct.pack("<I", zlib.crc32(start)) + start + data + h


def seven(files, numfiles=None, sizes=None, packsize=None, coders=None, outs=None):
    """A 7z of our own making, from the format: one folder, the Copy coder (or the coders given, with the sizes of
    their out streams), a plain header with UTF-16LE names; the counts and sizes a test gives stated in place of the
    true ones."""
    data = b"".join(d for _, d in files)
    sizes = sizes or [len(d) for _, d in files]
    names = b"".join(n.encode("utf-16-le") + b"\0\0" for n, _ in files)
    h = b"\x01\x04"
    h += b"\x06" + num(0) + num(1) + b"\x09" + num(len(data) if packsize is None else packsize) + b"\x00"
    h += (b"\x07\x0b" + num(1) + b"\x00" + (coders or num(1) + b"\x01\x00") + b"\x0c"
          + b"".join(num(x) for x in (outs or [sum(sizes)])) + b"\x00")
    h += (b"\x08\x0d" + num(len(files)) + b"\x09" + b"".join(num(s) for s in sizes[:-1]) + b"\x0a\x01"
          + b"".join(struct.pack("<I", zlib.crc32(d)) for _, d in files) + b"\x00")
    h += b"\x00"
    h += b"\x05" + num(len(files) if numfiles is None else numfiles) + b"\x11" + num(len(names) + 1) + b"\x00" + names
    h += b"\x00\x00"
    return wrap7z(data, h)


# 7-Zip's encryption, as 7-Zip 23.01 writes it (-p, and -mhe=on for the list of files): a folder of two coders, 7zAES
# (its properties: the key's rounds and an IV, here invented) taking the packed stream, its output bound into the
# compressor's input. These two are of our own making: an encrypted archive is not committed, as nothing could check
# what it holds; and nothing here decrypts, so their encrypted bytes need not be real.
AES = b"\x24\x06\xf1\x07\x01" + num(18) + b"\x53\x0f" + bytes(range(16))
LZMA2 = b"\x21\x21" + num(1) + b"\x18"
LZMA = b"\x23\x03\x01\x01" + num(5) + b"\x5d\x00\x10\x00\x00"


def aes_data(files):
    """A 7z whose files are encrypted: its list in the clear, its one folder 7zAES over LZMA2."""
    packed = len(b"".join(d for _, d in files))
    return seven(files, coders=num(2) + AES + LZMA2 + num(1) + num(0), outs=[packed, packed])


def aes_header(files):
    """A 7z whose list of files is encrypted too: an encoded header, packed with LZMA under 7zAES."""
    data = b"".join(d for _, d in files) + bytes(range(64))            # the files, then the list of them
    h = (b"\x17\x06" + num(len(data) - 64) + num(1) + b"\x09" + num(64) + b"\x00"
         + b"\x07\x0b" + num(1) + b"\x00" + num(2) + AES + LZMA + num(1) + num(0) + b"\x0c" + num(64) + num(150)
         + b"\x0a\x01" + struct.pack("<I", 0x12345678) + b"\x00\x00")
    return wrap7z(data, h)


class Zip(unittest.TestCase):
    def test_each_method_folders_inside_and_other_files_skipped(self):
        for method in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED, zipfile.ZIP_BZIP2, zipfile.ZIP_LZMA):
            with self.subTest(method=method):
                out, got = run(make_zip(JOB_ZIP, method))
                self.assertEqual(got, [("lanterns.jobpack.json", LANTERNS), ("ferries.jsonl", FERRIES)])
                self.assertEqual((out["format"], out["skipped"], out["refused"], out["over"]), ("zip", 1, [], 0))
                self.assertEqual(len(out["jobs"]), 2)

    def test_windows_separators_case_and_hidden_or_system_names(self):
        out, got = run(make_zip([("jobs\\deep\\lanterns.jobpack.json", LANTERNS), ("LOUD.JSONL", FERRIES),
                                 ("__MACOSX/jobs/._lanterns.jobpack.json", b"\0\5junk"), ("jobs/.hidden.json", LANTERNS),
                                 (".git/config.json", LANTERNS), ("Thumbs.db", b"x"), ("jobs/desktop.ini", b"x"),
                                 ("./jobs/../mill.json", MILLS["mill-02.json"]), ("jobs/link.json", b"lanterns", "link")]))
        self.assertEqual(got, [("lanterns.jobpack.json", LANTERNS), ("LOUD.JSONL", FERRIES),
                               ("mill.json", MILLS["mill-02.json"])])
        self.assertEqual(out["skipped"], 6)

    def test_an_encrypted_member_is_refused_saying_so_and_the_others_taken(self):
        z = make_zip(JOB_ZIP)
        for bad in (patch_zip(z, "jobs/lanterns.jobpack.json", flags=1), patch_zip(z, "jobs/lanterns.jobpack.json", method=99)):
            out, got = run(bad)
            self.assertEqual(got, [("ferries.jsonl", FERRIES)])
            self.assertEqual(out["refused"][0]["name"], "lanterns.jobpack.json")
            self.assertIn("it is encrypted", out["refused"][0]["error"])

    def test_a_method_not_read_is_named(self):
        out, got = run(patch_zip(make_zip(JOB_ZIP), "jobs/sub/ferries.jsonl", method=98))
        self.assertEqual(out["refused"], [{"name": "ferries.jsonl", "error": "it is packed with PPMd, which LLM Jobrunner "
                                           "does not read: repack it as a zip, or as 7z with LZMA2"}])
        self.assertEqual(got, [("lanterns.jobpack.json", LANTERNS)])

    def test_a_member_over_the_cap_by_its_size_and_a_deflate_bomb(self):
        big = b'{"format": "jobpack/1", "name": "big", "items": [{"id": "a", "prompt": "' + b" " * (3 * MB) + b'"}]}'
        out, got = run(make_zip([("big.json", big), ("lanterns.json", LANTERNS)]))
        self.assertEqual(out["refused"], [{"name": "big.json", "error": "the file is over 2 MB"}])
        self.assertEqual(got, [("lanterns.json", LANTERNS)])
        bomb = make_zip([("bomb.json", bytes(200 * MB))])                 # 200 MB of zeros, packed to about 200 KB
        self.assertLess(len(bomb), MB)
        t = time.monotonic()
        out, got = run(bomb)
        self.assertEqual(out["refused"], [{"name": "bomb.json", "error": "the file is over 2 MB"}])
        lying = patch_zip(bomb, "bomb.json", size=1000)                  # its size understated: read no further
        budget = jr._Budget()
        z = jr._Zip(lying, budget)
        with self.assertRaises(jr.Bad) as e:
            z.read(z.members[0], CAP)
        self.assertEqual(str(e.exception), "it is damaged: its CRC does not match")
        self.assertGreater(budget.left, jr.ARC_UNPACKED - 2 * jr.ARC_PIECE)   # at most a piece or two unpacked
        out, got = run(lying)
        self.assertEqual((got, out["refused"][0]["error"]), ([], "it is damaged: its CRC does not match"))
        self.assertLess(time.monotonic() - t, 5)

    def test_too_many_members(self):
        z = make_zip([("f%05d.txt" % i, b"") for i in range(jr.ARC_MEMBERS + 1)], zipfile.ZIP_STORED)
        with self.assertRaises(jr.Bad) as e:
            run(z)
        self.assertEqual(str(e.exception), "it holds more than 10000 files")
        out, _ = run(z[:0] + make_zip([("f%05d.txt" % i, b"") for i in range(jr.ARC_MEMBERS)], zipfile.ZIP_STORED))
        self.assertEqual(out["skipped"], jr.ARC_MEMBERS)

    def test_at_most_200_job_files_from_one_drop_and_the_room_left(self):
        z = make_zip([("m%03d.json" % i, LANTERNS) for i in range(205)])
        out, got = run(z)
        self.assertEqual((len(got), out["over"]), (200, 5))
        out, got = run(z, room=3)
        self.assertEqual((len(got), out["over"]), (3, 202))
        out, got = run(z, room=5000)
        self.assertEqual(len(got), 200)

    def test_archives_inside_are_named_and_not_opened(self):
        inner = make_zip(JOB_ZIP)
        out, got = run(make_zip([("inner.zip", inner), ("more/jobs.7z", fix("copy.7z")), ("lanterns.json.gz",
                                 gzip.compress(LANTERNS)), ("lanterns.json", LANTERNS)]))
        self.assertEqual(got, [("lanterns.json", LANTERNS)])
        self.assertEqual((out["archives"], out["nested"], out["skipped"]), (["inner.zip", "jobs.7z", "lanterns.json.gz"], 3, 0))

    def test_a_release_zip_and_a_results_zip_are_refused_whole(self):
        rel = make_zip([("LLMJobrunner/", b""), ("LLMJobrunner/llm_jobrunner.py", b"# a stand-in\n"),
                        ("LLMJobrunner/manifest.sha256.txt", b""), ("LLMJobrunner/samples/sample.jobpack.json", LANTERNS)])
        with self.assertRaises(jr.Bad) as e:
            run(rel)
        self.assertEqual(str(e.exception), "it is an LLM Jobrunner update: use Update")
        with self.assertRaises(jr.Bad) as e:
            run(fix("..", "..", "samples", "sample-two-items-results.zip"))
        self.assertEqual(str(e.exception), "it holds the results of a job, not jobs")
        res = [("out/results.jsonl", b'{"item": 1}\n'), ("out/summary.json", json.dumps({"tool": jr.TOOL}).encode())]
        with self.assertRaises(jr.Bad):
            run(make_zip(res))
        out, got = run(make_zip([res[0], ("out/summary.json", b'{"tool": "another"}')]))    # not ours: just files
        self.assertEqual([n for n, _ in got], ["results.jsonl", "summary.json"])
        out, got = run(make_zip([("llm_jobrunner.py", b""), ("lanterns.json", LANTERNS)]))  # no manifest: not a release
        self.assertEqual(got, [("lanterns.json", LANTERNS)])


class Tar(unittest.TestCase):
    def test_plain_gzip_bzip2_and_xz_regular_files_only(self):
        for comp, fmt in (("", "tar"), ("gz", "tar.gz"), ("bz2", "tar.bz2"), ("xz", "tar.xz")):
            for tfmt in (tarfile.GNU_FORMAT, tarfile.PAX_FORMAT, tarfile.USTAR_FORMAT):
                if tfmt == tarfile.USTAR_FORMAT:
                    continue                                        # its names are 100 bytes at most: the long one
                with self.subTest(comp=comp, tfmt=tfmt):
                    out, got = run(make_tar(comp, tfmt), "jobs.whatever")
                    self.assertEqual(got, [("lanterns.jobpack.json", LANTERNS), ("ferries.jsonl", FERRIES),
                                           (LONG.split("/")[-1], MILLS["mill-01.json"])])
                    self.assertEqual((out["format"], out["skipped"], out["refused"]), (fmt, 4, []))

    def test_a_member_over_the_cap_too_many_and_cut_short(self):
        out, got = run(make_tar("gz"), cap=250)
        self.assertEqual({r["name"] for r in out["refused"]}, {"lanterns.jobpack.json"})
        self.assertEqual(len(got), 2)
        buf = io.BytesIO()
        with tarfile.open(fileobj=buf, mode="w:gz") as t:
            for i in range(jr.ARC_MEMBERS + 1):
                t.addfile(tarfile.TarInfo("f%05d" % i), io.BytesIO(b""))
        with self.assertRaises(jr.Bad) as e:
            run(buf.getvalue())
        self.assertEqual(str(e.exception), "it holds more than 10000 files")
        tgz = make_tar("gz")
        with self.assertRaises(jr.Bad) as e:
            run(tgz[:-9])
        self.assertIn("cut short", str(e.exception))

    def test_a_tar_bomb_stops_at_the_cap(self):
        ti = tarfile.TarInfo("zeros.bin")
        ti.size = 600 * MB
        head = ti.tobuf(tarfile.GNU_FORMAT)
        c = zlib.compressobj(1, wbits=31)
        parts = [c.compress(head)]
        z = bytes(16 * MB)
        for _ in range(40):
            parts.append(c.compress(z))
        parts.append(c.flush())
        t = time.monotonic()
        with self.assertRaises(jr.Bad) as e:
            run(b"".join(parts), "bomb.tgz")
        self.assertEqual(str(e.exception), "it unpacks to more than 512 MB")
        self.assertLess(time.monotonic() - t, 30)


class Single(unittest.TestCase):
    def test_one_job_file_compressed_alone(self):
        for name, data, want in (("lanterns.jobpack.json.gz", gzip.compress(LANTERNS), "lanterns.jobpack.json"),
                                 ("ferries.jsonl.bz2", bz2.compress(FERRIES), "ferries.jsonl"),
                                 ("Lanterns.JSON.XZ", lzma.compress(LANTERNS), "Lanterns.JSON")):
            with self.subTest(name=name):
                out, got = run(data, name)
                self.assertEqual(got, [(want, LANTERNS if "anterns" in name else FERRIES)])
        with self.assertRaises(jr.Bad) as e:
            run(gzip.compress(NOTES), "notes.txt.gz")
        self.assertEqual(str(e.exception), "a gzip file is taken when it holds a tar archive, or when its name ends in "
                                           ".json.gz or .jsonl.gz")
        out, got = run(gzip.compress(b" " * (64 * MB)), "spaces.json.gz")     # unpacked only as far as the cap
        self.assertEqual(out["refused"], [{"name": "spaces.json", "error": "the file is over 2 MB"}])
        out, got = run(gzip.compress(LANTERNS)[:-4], "lanterns.json.gz")
        self.assertEqual((got, out["refused"][0]["error"]), ([], "it is cut short or damaged"))

    def test_anything_else_is_refused_naming_the_formats_taken(self):
        for data, start in ((b"Rar!\x1a\x07\x01\x00" + bytes(64), "it is a RAR archive"),
                            (b"just some text, not an archive", "it is not an archive LLM Jobrunner reads"),
                            (b"MZ" + bytes(600), "it is not an archive LLM Jobrunner reads")):
            with self.assertRaises(jr.Bad) as e:
                run(data, "jobs.zip")
            self.assertTrue(str(e.exception).startswith(start), str(e.exception))
            self.assertIn("It takes a zip, 7z or tar archive", str(e.exception))


class SevenZip(unittest.TestCase):
    def test_each_coder_solid_or_not_and_its_header_packed_or_not(self):
        three = [("empty.json", b""), ("lanterns.jobpack.json", LANTERNS), ("ferries.jsonl", FERRIES)]
        for name, want, skipped in (("lzma2-solid.7z", three, 1), ("lzma2-plain-header.7z", three, 1),
                                    ("lzma.7z", three[1:], 1), ("copy.7z", three[1:], 1), ("deflate.7z", three[1:], 1),
                                    ("bzip2.7z", three[1:], 1)):
            with self.subTest(name=name):
                out, got = run(fix(name), name)
                self.assertEqual(got, want)
                self.assertEqual((out["format"], out["skipped"], out["refused"]), ("7z", skipped, []))

    def test_many_files_across_one_solid_block(self):
        out, got = run(fix("many-solid.7z"))
        self.assertEqual(got, sorted(MILLS.items()))

    def test_ppmd_aes_and_a_bcj_filter_are_refused_named(self):
        two = [("lanterns.jobpack.json", LANTERNS), ("sub/ferries.jsonl", FERRIES)]
        for name, data, word in (("ppmd.7z", fix("ppmd.7z"), "packed with PPMd"),
                                 ("aes-data", aes_data(two), "encrypted (7zAES)"),
                                 ("bcj.7z", fix("bcj.7z"), "packed with the BCJ filter")):
            with self.subTest(name=name):
                out, got = run(data)
                self.assertEqual(got, [])
                self.assertEqual(out["refused"], [{"name": n, "error": "it is %s, %s" % (word, REFUSE_7Z)}
                                                  for n in ("lanterns.jobpack.json", "ferries.jsonl")])
        with self.assertRaises(jr.Bad) as e:
            run(aes_header(two))
        self.assertEqual(str(e.exception), "its list of files is encrypted (7zAES), " + REFUSE_7Z)

    def test_one_of_our_own_making_and_its_counts_and_sizes_never_trusted(self):
        files = [("jobs/lanterns.json", LANTERNS), ("jobs\\ferries.jsonl", FERRIES)]
        out, got = run(seven(files))
        self.assertEqual(got, [("lanterns.json", LANTERNS), ("ferries.jsonl", FERRIES)])
        with self.assertRaises(jr.Bad) as e:
            run(seven(files, numfiles=10 ** 12))
        self.assertEqual(str(e.exception), "it holds more than 10000 files")
        out, got = run(seven(files, sizes=[len(LANTERNS), 2 ** 60]))       # a size stated: the cap, then the bytes
        self.assertEqual((got, out["refused"]), ([("lanterns.json", LANTERNS)],
                                                 [{"name": "ferries.jsonl", "error": "the file is over 2 MB"}]))
        out, got = run(seven(files, sizes=[600 * MB, len(FERRIES)]))
        self.assertEqual(out["refused"], [{"name": "lanterns.json", "error": "the file is over 2 MB"},
                                          {"name": "ferries.jsonl", "error": "it unpacks to more than 512 MB"}])
        out, got = run(seven(files, sizes=[len(LANTERNS), CAP]))
        self.assertEqual(out["refused"], [{"name": "ferries.jsonl", "error": "it is cut short or damaged"}])
        for kw in ({"packsize": 2 ** 50}, {"coders": b"\xff" + struct.pack("<Q", 2 ** 40)},
                   {"coders": b"\x01\x03\x04\x01\x09"}):                       # Deflate64, by its id
            with self.subTest(kw=kw):
                try:
                    out, got = run(seven(files, **kw))
                    self.assertEqual(got, [])
                    self.assertIn("Deflate64, " + REFUSE_7Z, out["refused"][0]["error"])
                except jr.Bad as e:
                    self.assertIn(str(e), ("it is cut short or damaged", "it is damaged: its list of files does not read"))

    def test_a_huge_dictionary_asked_allocates_no_more_than_its_bytes(self):
        self.assertEqual(jr._lzma2(bytes([40]), 1000)[0]["dict_size"], 4096)
        self.assertEqual(jr._lzma1(b"\x5d" + struct.pack("<I", 0xFFFFFFFF), 70000)[0]["dict_size"], 70000)
        d = bytearray(fix("lzma2-plain-header.7z"))
        off, size, _ = struct.unpack_from("<QQI", d, 12)
        h = 32 + off
        p = d.index(b"\x21\x21\x01", h)                                   # the LZMA2 coder: its one property byte
        d[p + 3] = 40                                                    # a 4 GB dictionary
        struct.pack_into("<I", d, 28, zlib.crc32(d[h:h + size]))
        struct.pack_into("<I", d, 8, zlib.crc32(d[12:32]))
        out, got = run(bytes(d))
        self.assertEqual([n for n, _ in got], ["empty.json", "lanterns.jobpack.json", "ferries.jsonl"])


class Damage(unittest.TestCase):
    """Bytes flipped and the file cut short, at many places of each fixture: a Bad, or the right jobs (where the damage
    misses everything checked), within a time bound, and never another exception. A plain tar has no CRC of its data,
    so its jobs may change; every other format checks each job file's bytes."""

    @classmethod
    def setUpClass(cls):
        cls.cases = [(n, fix(n), True) for n in sorted(os.listdir(FIX)) if n.endswith(".7z")]
        two = [("lanterns.jobpack.json", LANTERNS), ("sub/ferries.jsonl", FERRIES)]
        cls.cases += [("aes-data.7z", aes_data(two), True), ("aes-header.7z", aes_header(two), True)]
        cls.cases += [("jobs.zip", make_zip(JOB_ZIP), True), ("jobs.tar.gz", make_tar("gz"), True),
                      ("jobs.tar.bz2", make_tar("bz2"), True), ("jobs.tar.xz", make_tar("xz"), True),
                      ("jobs.tar", make_tar(""), False), ("lanterns.json.gz", gzip.compress(LANTERNS), True),
                      ("lanterns.json.bz2", bz2.compress(LANTERNS), True), ("lanterns.json.xz", lzma.compress(LANTERNS), True),
                      ("zip-lzma.zip", make_zip(JOB_ZIP, zipfile.ZIP_LZMA), True),
                      ("zip-bzip2.zip", make_zip(JOB_ZIP, zipfile.ZIP_BZIP2), True)]
        cls.worst = 0.0

    def check(self, name, data, crc, where):
        t = time.monotonic()
        try:
            out, got = run(data, name)
        except jr.Bad:
            got = []
        except Exception as e:                            # noqa - the one thing this test is for
            self.fail("%s, %s: %s %s" % (name, where, type(e).__name__, e))
        dt = time.monotonic() - t
        Damage.worst = max(Damage.worst, dt)
        self.assertLess(dt, 2.0, "%s, %s" % (name, where))
        if crc:
            for n, raw in got:
                self.assertIn(raw, GOOD, "%s, %s: %s" % (name, where, n))

    def test_bytes_flipped(self):
        for name, data, crc in self.cases:
            step = max(1, len(data) // 300)
            for i in range(0, len(data), step):
                for x in (0xFF, 0x01, 0x80):
                    b = bytearray(data)
                    b[i] ^= x
                    self.check(name, bytes(b), crc, "byte %d ^ %#x" % (i, x))

    def test_cut_short(self):
        for name, data, crc in self.cases:
            step = max(1, len(data) // 300)
            for n in range(0, len(data), step):
                self.check(name, data[:n], crc, "cut at %d" % n)


class Endpoint(unittest.TestCase):
    """The page's way in: an archive posted whole queues its jobs as dropped files are; one over the cap gets 413
    before its body is read."""

    @classmethod
    def setUpClass(cls):
        cls.h = Home()
        cls.h.write_settings({"servers": [], "output_dir": os.path.join(jr.HERE, "out")})
        cls.app = LiveApp(cls.h)

    @classmethod
    def tearDownClass(cls):
        cls.app.close()
        cls.h.cleanup()

    def post(self, data, name, q=""):
        st, h, b = self.app.request("POST", "/api/drop/archive" + q, data, raw=True,
                                    headers={"X-Jobrunner-Name": name})
        return st, json.loads(b)

    def test_an_archive_posted_queues_its_jobs_as_dropped_files(self):
        st, r = self.post(fix("lzma2-solid.7z"), "jobs.7z")
        self.assertEqual(st, 200)
        self.assertEqual([(j["name"], j["again"]) for j in r["jobs"]], [("lanterns.jobpack.json", False),
                                                                        ("ferries.jsonl", False)])
        self.assertEqual([x["name"] for x in r["refused"]], ["empty.json"])
        self.assertIn("not JSON", r["refused"][0]["error"])
        self.assertEqual((r["skipped"], r["format"]), (1, "7z"))
        R = self.app.R
        for j in r["jobs"]:
            job = R.jobs[j["id"]]
            self.assertEqual(job["file"], j["name"])
            self.assertEqual(job["state"], "ready")
            with open(os.path.join(job["dir"], "jobpack.json"), "rb") as fh:
                self.assertIn(fh.read(), (LANTERNS, FERRIES))
        st, r2 = self.post(make_zip(JOB_ZIP), "again.zip")                 # the same files again: seen before
        self.assertEqual([(j["name"], j["again"]) for j in r2["jobs"]], [("lanterns.jobpack.json", True),
                                                                         ("ferries.jsonl", True)])
        st, r3 = self.post(make_zip([(n, d) for n, d in sorted(MILLS.items())[:3]]), "mills.zip", "?room=1")
        self.assertEqual((len(r3["jobs"]), r3["over"]), (1, 2))

    def test_a_whole_archive_refused_says_why(self):
        st, r = self.post(b"Rar!\x1a\x07\x00" + bytes(100), "jobs.rar")
        self.assertEqual(st, 400)
        self.assertTrue(r["error"].startswith("it is a RAR archive"))
        st, r = self.post(make_zip([("LLMJobrunner/llm_jobrunner.py", b""), ("LLMJobrunner/manifest.sha256.txt", b"")]),
                          "LLMJobrunner-9.9.zip")
        self.assertEqual((st, r["error"]), (400, "it is an LLM Jobrunner update: use Update"))

    def test_over_the_cap_413_before_its_body_is_read(self):
        a = self.app
        self.assertEqual(jr.RAW_PATHS["/api/drop/archive"], 128 * MB)
        s = socket.create_connection(("127.0.0.1", a.port), timeout=5)
        s.sendall(("POST /api/drop/archive HTTP/1.1\r\nHost: 127.0.0.1:%d\r\nOrigin: http://127.0.0.1:%d\r\nCookie: %s\r\n"
                   "X-Jobrunner-Token: %s\r\nContent-Type: application/octet-stream\r\nContent-Length: %d\r\n\r\n"
                   % (a.port, a.port, a.cookie, a.token, 128 * MB + 1)).encode())
        first = s.recv(4096)                              # no byte of the body sent: answered all the same
        s.close()
        self.assertTrue(first.startswith(b"HTTP/1.1 413"), first[:40])
        self.assertTrue(wait(lambda: a.get("/api/state")[0] == 200, 3))


class Page(unittest.TestCase):
    def test_the_drop_zone_takes_folders_and_archives(self):
        p = jr.PAGE
        self.assertIn("Drop jobpack files, a folder or an archive here", p)
        self.assertIn("a folder, or a zip, 7z or tar archive holding them", p)
        self.assertIn('<input type="file" id="dir" webkitdirectory multiple hidden>', p)
        self.assertIn('<button class="sm" id="pickDir">Choose folder</button>', p)
        walk = p[p.index("function walkDirs("):p.index("function pickedFiles(")]
        self.assertIn("rd.readEntries(ok", walk)                         # read until a batch comes back empty
        self.assertIn("if (!batch.length) return undefined;", walk)
        self.assertIn("const DROP_JOBS = 200, DROP_LOOK = 500, DROP_DEPTH = 8, ARC_MB = 128;", p)
        self.assertIn('api("/api/drop/archive?room=" + room, f, { raw: true, name: f.name })', p)
        self.assertIn('api("/api/drop", { name: f.name, data: btoa(bin) })', p)  # a job file goes as 1.5.1 sent it
        self.assertIn("SYS_RX = /^(__macosx|thumbs\\.db|desktop\\.ini)$/i", p)


if __name__ == "__main__":
    unittest.main()
