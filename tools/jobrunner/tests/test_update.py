"""Install an update from a dropped zip (1.3, D.1, from DataPiler's DP32): the zip is checked whole before anything is
written - its manifest and every file's SHA-256, the tool's name, a newer version, no path outside the folder, no
link, sizes capped; Install backs up, swaps and restarts on the same address; a version that does not come up is
put back. The end-to-end runs start real copies of the tool in folders of their own."""
import hashlib
import http.client
import io
import json
import os
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import time
import unittest
import zipfile

from _harness import TESTS, Home, jr, read, wait

ROOT = os.path.dirname(TESTS)
SRC = read(os.path.join(ROOT, "llm_jobrunner.py"))


def script(version="1.3.1", tool="llm_jobrunner", exit_at_start=False):
    s = SRC.replace('\nVERSION = "%s"\n' % jr.VERSION, '\nVERSION = "%s"\n' % version, 1)
    s = s.replace('\nTOOL = "llm_jobrunner"\n', '\nTOOL = "%s"\n' % tool, 1)
    if exit_at_start:                                     # a release that stops as it starts
        s = s.replace('\nif __name__ == "__main__":', '\nsys.exit(3)\nif __name__ == "__main__":', 1)
    return s.encode("utf-8")


def mkzip(files, manifest=True, top="LLMJobrunner", extra=()):
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as z:
        ents = {}
        for rel, data in files.items():
            ents[rel] = hashlib.sha256(data).hexdigest()
            z.writestr(top + "/" + rel, data)
        if manifest is True:
            z.writestr(top + "/" + jr.MANIFEST, jr.manifest_text(ents))
        elif manifest:
            z.writestr(top + "/" + jr.MANIFEST, manifest)
        for zi, data in extra:
            z.writestr(zi, data)
    return buf.getvalue()


def encrypted(data, name):
    """The zip with one entry marked encrypted in its central directory (zipfile clears the flag as it writes)."""
    b = bytearray(data)
    i = b.find(b"PK\x01\x02")
    while i >= 0:
        n = int.from_bytes(b[i + 28:i + 30], "little")
        if bytes(b[i + 46:i + 46 + n]) == name.encode():
            b[i + 8] |= 0x1
        i = b.find(b"PK\x01\x02", i + 4)
    return bytes(b)


BASE = {"llm_jobrunner.py": script(), "README.md": b"# LLM Jobrunner\n", "launcher-src/launcher.cpp": b"// c++\n"}


class Refusals(unittest.TestCase):
    def setUp(self):
        self.h = Home()
        jr.App.cfg = jr.settings_check({"output_dir": os.path.join(jr.HERE, "results")})

    def tearDown(self):
        jr.App.cfg = None
        self.h.cleanup()

    def refused(self, data, why, this="1.3"):
        with self.assertRaises(jr.Bad) as c:
            jr.check_update_zip(data, this)
        self.assertIn(why, str(c.exception))

    def test_a_good_zip(self):
        info = jr.check_update_zip(mkzip(BASE), "1.3")
        self.assertEqual((info["version"], len(info["files"]), info["exe"]), ("1.3.1", 3, False))
        self.assertEqual(len(info["sha256"]), 64)

    def test_each_kind_of_bad_zip(self):
        def link(name):
            zi = zipfile.ZipInfo("LLMJobrunner/" + name)
            zi.external_attr = (stat.S_IFLNK | 0o777) << 16
            return zi

        good = mkzip(BASE)
        cases = [
            (b"PK\x03\x04 not really", "not a zip"),
            (b"hello", "not a zip"),
            (mkzip(BASE, manifest=False), "holds no LLMJobrunner/manifest.sha256.txt"),
            (mkzip(dict(BASE, **{"extra.txt": b"x"}), manifest=jr.manifest_text(
                {k: hashlib.sha256(v).hexdigest() for k, v in BASE.items()})), "does not list extra.txt"),
            (mkzip(BASE, manifest=jr.manifest_text(dict({k: hashlib.sha256(v).hexdigest() for k, v in BASE.items()},
                                                        **{"gone.txt": "0" * 64}))), "gone.txt, which it does not hold"),
            (mkzip(BASE, manifest=jr.manifest_text(dict({k: hashlib.sha256(v).hexdigest() for k, v in BASE.items()},
                                                        **{"README.md": "0" * 64}))), "README.md does not match its SHA-256"),
            (mkzip(BASE, manifest=b"not a manifest\n"), "line 1 of its manifest"),
            (mkzip(BASE, manifest=jr.manifest_text({k: hashlib.sha256(v).hexdigest() for k, v in BASE.items()}).replace(b"\n", b"\r\n")),
             "each ending in LF"),
            (mkzip(BASE, extra=[(zipfile.ZipInfo("LLMJobrunner/../evil.py"), b"x")]), "outside the folder"),
            (mkzip(BASE, extra=[(zipfile.ZipInfo("evil.py"), b"x")]), "not all inside one LLMJobrunner folder"),
            (mkzip(BASE, extra=[(zipfile.ZipInfo("Other/x.py"), b"x")]), "not all inside one LLMJobrunner folder"),
            (mkzip(BASE, extra=[(zipfile.ZipInfo("/etc/evil"), b"x")]), "not all inside one LLMJobrunner folder"),
            (mkzip(BASE, extra=[(zipfile.ZipInfo("LLMJobrunner/a\\b.py"), b"x")]), "outside the folder"),
            (mkzip(BASE, extra=[(zipfile.ZipInfo("LLMJobrunner/con.txt"), b"x")]), "outside the folder"),
            (mkzip(BASE, extra=[(zipfile.ZipInfo("LLMJobrunner/C:/x.py"), b"x")]), "outside the folder"),
            (mkzip(BASE, extra=[(link("README2.md"), b"/etc/passwd")]), "holds a link"),
            (encrypted(mkzip(dict(BASE, **{"secret.bin": b"x"})), "LLMJobrunner/secret.bin"), "encrypted"),
            (mkzip(BASE, extra=[(zipfile.ZipInfo("LLMJobrunner/notes.txt"), b"x")]), "does not list notes.txt"),
            (mkzip(dict(BASE, **{"readme.MD": b"x"})), "names one path twice"),
            (mkzip(dict(BASE, **{"llm_jobrunner.py": script("1.3")})), "not newer than this one"),
            (mkzip(dict(BASE, **{"llm_jobrunner.py": script("1.2.9")})), "not newer than this one"),
            (mkzip(dict(BASE, **{"llm_jobrunner.py": script(tool="other_tool")})), "is not LLM Jobrunner"),
            (mkzip({"README.md": b"x"}), "holds no llm_jobrunner.py"),
            (mkzip(dict(BASE, **{"llm_jobrunner.config.json": b"{}"})), "an update never touches"),
            (mkzip(dict(BASE, **{"update/pending.json": b"{}"})), "an update never touches"),
            (mkzip(dict(BASE, **{"results/x.jsonl": b"{}"})), "an update never touches"),     # Settings' output folder
        ]
        for data, why in cases:
            with self.subTest(why=why):
                self.refused(data, why)
        self.assertTrue(jr.check_update_zip(good, "1.3"))

    def test_sizes_are_capped(self):
        old = (jr.UPDATE_MAX, jr.UNPACKED_MAX)
        try:
            jr.UPDATE_MAX = 1000
            self.refused(mkzip(dict(BASE, **{"big.bin": os.urandom(4000)})), "over 0 MB")
            jr.UPDATE_MAX, jr.UNPACKED_MAX = old[0], 200000
            self.refused(mkzip(dict(BASE, **{"big.bin": b"\x00" * 300000})), "unpacks to more than 0 MB")
        finally:
            jr.UPDATE_MAX, jr.UNPACKED_MAX = old

    def test_only_a_zip_is_taken_on_the_page(self):
        with self.assertRaises(jr.Bad):
            jr.update_take("update.txt", mkzip(BASE))
        self.assertIsNone(jr.App.upd)

    def test_the_install_check_at_start(self):
        for rel, data in BASE.items():
            p = os.path.join(jr.HERE, *rel.split("/"))
            os.makedirs(os.path.dirname(p), exist_ok=True)
            with open(p, "wb") as fh:
                fh.write(data)
        with open(os.path.join(jr.HERE, jr.MANIFEST), "wb") as fh:
            fh.write(jr.manifest_text({k: hashlib.sha256(v).hexdigest() for k, v in BASE.items()}))
        self.assertEqual(jr.install_check(), {"manifest": True, "files": 3, "differ": [], "missing": []})
        with open(os.path.join(jr.HERE, "README.md"), "ab") as fh:
            fh.write(b"edited here\n")
        os.remove(os.path.join(jr.HERE, "launcher-src", "launcher.cpp"))
        self.assertEqual(jr.install_check(), {"manifest": True, "files": 3, "differ": ["README.md"],
                                              "missing": ["launcher-src/launcher.cpp"]})
        p = jr.update_plan(dict(jr.read_manifest_here(), **{"new.txt": "0" * 64}))
        self.assertEqual((p["write"], p["add"], p["edited"]), (["README.md"], ["launcher-src/launcher.cpp", "new.txt"], ["README.md"]))

    def test_a_swap_cut_off_part_way_is_put_back_at_the_next_start(self):
        up = jr.UPDATES
        os.makedirs(os.path.join(up, "backup"))
        with open(os.path.join(up, "backup", "README.md"), "wb") as fh:
            fh.write(b"the old one\n")
        with open(os.path.join(jr.HERE, "README.md"), "wb") as fh:
            fh.write(b"half of the new one")
        with open(os.path.join(jr.HERE, "added.txt"), "wb") as fh:
            fh.write(b"new")
        with open(os.path.join(up, "backup", "backup.json"), "w") as fh:
            json.dump({"from": "1.3", "to": "1.3.1", "saved": ["README.md"], "added": ["added.txt"], "done": False}, fh)
        with open(os.path.join(up, "pending.json"), "w") as fh:
            json.dump({"format": "llm_jobrunner-update/1"}, fh)
        old = time.time() - 3600
        os.utime(os.path.join(up, "pending.json"), (old, old))
        r = jr.update_at_start("", None)
        self.assertEqual((r["state"], r["restored"]), ("rolled_back", True))
        self.assertEqual(read(os.path.join(jr.HERE, "README.md")), "the old one\n")
        self.assertFalse(os.path.exists(os.path.join(jr.HERE, "added.txt")))
        self.assertFalse(os.path.exists(os.path.join(up, "pending.json")))


def make_tool(folder, version, exit_at_start=False, pack=False):
    """A copy of the tool in folder, at version, with its manifest; -> its release zip's bytes, made by the tool's
    own --pack-release when pack is set (a release that stops as it starts cannot pack itself)."""
    os.makedirs(os.path.join(folder, "launcher-src"))
    files = {"llm_jobrunner.py": script(version, exit_at_start=exit_at_start), "README.md": ("# %s\n" % version).encode(),
             "CHANGELOG.md": b"# Changelog\n", "BUILD.md": b"# Building\n",
             "LLMJobrunner.exe": b"MZ - a stand-in for the launcher, never run",
             "launcher-src/launcher.cpp": read(os.path.join(ROOT, "launcher-src", "launcher.cpp"), "rb")}
    for rel, data in files.items():
        with open(os.path.join(folder, *rel.split("/")), "wb") as fh:
            fh.write(data)
    if pack:
        out = folder + ".zip"
        subprocess.run([sys.executable, "-I", os.path.join(folder, "llm_jobrunner.py"), "--pack-release", out],
                       check=True, stdout=subprocess.DEVNULL)
        return read(out, "rb")
    with open(os.path.join(folder, jr.MANIFEST), "wb") as fh:
        fh.write(jr.manifest_text({k: hashlib.sha256(v).hexdigest() for k, v in files.items()}))
    return mkzip(files)


class Tool:
    """A copy of the tool running in its own folder and process, reached as its page reaches it."""

    def __init__(self, folder):
        self.folder = folder
        self.proc = subprocess.Popen([sys.executable, "-I", os.path.join(folder, "llm_jobrunner.py"), "--port", "0",
                                      "--no-browser"], cwd=folder, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        pf = os.path.join(folder, "llm_jobrunner.port")
        got = wait(lambda: os.path.isfile(pf) and len(read(pf).split()) == 2 and read(pf).split(), 15)
        self.port, ticket = int(got[0]), got[1]
        st, h, _ = self.req("GET", "/?ticket=" + ticket)
        self.cookie = h["set-cookie"].split(";")[0]
        self.page()

    def page(self):
        st, h, body = self.req("GET", "/")
        self.token = re.search(rb'const TOKEN = "([^"]+)"', body).group(1).decode()

    def req(self, method, path, body=None, raw=False, headers=None, timeout=15):
        c = http.client.HTTPConnection("127.0.0.1", self.port, timeout=timeout)
        hd = {"Host": "127.0.0.1:%d" % self.port, "Origin": "http://127.0.0.1:%d" % self.port}
        if getattr(self, "cookie", None):
            hd["Cookie"] = self.cookie
        if getattr(self, "token", None):
            hd["X-Jobrunner-Token"] = self.token
        hd.update(headers or {})
        data = body if raw else (json.dumps(body).encode() if body is not None else None)
        c.request(method, path, body=data, headers=hd)
        r = c.getresponse()
        out = r.read()
        h = {k.lower(): v for k, v in r.getheaders()}
        c.close()
        return r.status, h, out

    def alive(self):
        try:
            st, h, body = self.req("GET", "/alive", timeout=2)
            return json.loads(body) if st == 200 else None
        except (OSError, http.client.HTTPException):          # a tool stopping as it answers: not alive
            return None

    def quit(self):
        try:
            self.req("POST", "/api/quit", {})
        except OSError:
            pass
        wait(lambda: self.alive() is None, 10)
        if self.proc.poll() is None:
            self.proc.wait(10)


class Install(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.mkdtemp(prefix="jr-update-")

    def tearDown(self):
        shutil.rmtree(self.dir, ignore_errors=True)

    def install(self, zip_bytes):
        old = os.path.join(self.dir, "old")
        make_tool(old, "1.3")
        before = read(os.path.join(old, "llm_jobrunner.py"), "rb")
        t = Tool(old)
        boot = t.alive()["boot"]
        st, h, body = t.req("POST", "/api/update/check", zip_bytes, raw=True, headers={"X-Jobrunner-Name": "LLMJobrunner-new.zip"})
        v = json.loads(body)
        self.assertEqual(st, 200, v)
        self.assertEqual(os.listdir(os.path.join(old)).count("update"), 0)     # nothing written before Install
        st, h, body = t.req("POST", "/api/update/install", {})
        self.assertEqual((st, json.loads(body)["state"]), (200, "restarting"))
        back = wait(lambda: (lambda a: a if a and a["boot"] != boot else None)(t.alive()), 60, 0.3)
        self.assertTrue(back, "it did not come back on its address")
        t.page()
        st, h, body = t.req("GET", "/api/update/result")
        return t, old, before, v, back, json.loads(body)

    def test_a_good_update_is_installed_and_comes_up_on_the_same_address(self):
        new = make_tool(os.path.join(self.dir, "new"), "1.3.1", pack=True)
        t, old, before, v, back, res = self.install(new)
        try:
            self.assertEqual((v["file"]["version"], v["this"], v["plan"]["write"] >= 1), ("1.3.1", "1.3", True))
            self.assertEqual(back["version"], "1.3.1")                  # the old cookie still opens the page
            self.assertEqual((res["state"], res["from"], res["to"]), ("updated", "1.3", "1.3.1"))
            self.assertIn('VERSION = "1.3.1"', read(os.path.join(old, "llm_jobrunner.py")))
            self.assertEqual(read(os.path.join(old, "update", "backup", "llm_jobrunner.py"), "rb"), before)
            self.assertEqual(read(os.path.join(old, jr.MANIFEST)), read(os.path.join(self.dir, "new", jr.MANIFEST)))
            self.assertTrue(wait(lambda: not os.path.exists(os.path.join(old, "update", "pending.json")), 10))
            self.assertTrue(wait(lambda: not os.path.exists(os.path.join(old, "update", "new")), 10))
            st, h, body = t.req("GET", "/api/update")
            self.assertEqual(json.loads(body)["install"]["differ"], [])
        finally:
            t.quit()

    def test_a_version_that_does_not_come_up_is_put_back(self):
        new = make_tool(os.path.join(self.dir, "new"), "1.3.2", exit_at_start=True)
        t, old, before, v, back, res = self.install(new)
        try:
            self.assertEqual(back["version"], "1.3")
            self.assertEqual((res["state"], res["from"], res["to"], res["restored"]), ("rolled_back", "1.3.2", "1.3", True))
            self.assertIn("stopped as it started", res["text"])
            self.assertEqual(read(os.path.join(old, "llm_jobrunner.py"), "rb"), before)
            st, h, body = t.req("GET", "/api/update")
            self.assertEqual(json.loads(body)["install"]["differ"], [])  # every file as 1.3's manifest says
        finally:
            t.quit()

    def test_the_command_line_check(self):
        new = make_tool(os.path.join(self.dir, "new"), "1.3.1")
        p = os.path.join(self.dir, "u.zip")
        with open(p, "wb") as fh:
            fh.write(new)
        r = subprocess.run([sys.executable, "-I", os.path.join(ROOT, "llm_jobrunner.py"), "--check-zip", p],
                           capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        self.assertIn("LLM Jobrunner 1.3.1: 6 files", r.stdout)
        with open(p, "wb") as fh:
            fh.write(new[:-40])
        r = subprocess.run([sys.executable, "-I", os.path.join(ROOT, "llm_jobrunner.py"), "--check-zip", p],
                           capture_output=True, text=True)
        self.assertEqual(r.returncode, 1)
        self.assertIn("refused", r.stdout)


if __name__ == "__main__":
    unittest.main()
