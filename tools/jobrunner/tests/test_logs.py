"""The running log and Download logs (1.10): what each says, that nothing typed, answered, keyed or local is in them,
that the log's files turn over, and that the .7z is one 7-Zip and the tool itself open."""
import json
import os
import re
import shutil
import subprocess
import unittest

from _harness import Home, LiveApp, cfg_with, finish, jr, read, runner, wait
from fakes import Fake

LINE = re.compile(r"\d{4}-\d\d-\d\d \d\d:\d\d:\d\d\.\d{3} [+-]\d\d:\d\d (INFO|WARN|ERROR) +(tool|page|server|job|run|chat|update) +\S")


def unpack(data):
    """{name: bytes} of a 7z as the tool's own reader gives it, every kind of file taken."""
    arc = jr._arc_open(data, "logs.7z", jr._Budget())
    return {"/".join(m.parts): arc.read(m, 64 << 20) for m in arc.members}


class Seven(unittest.TestCase):
    FILES = [("README.txt", b"a word\n"), ("logs/jobrunner.log", b"x" * 70000 + bytes(range(256)) * 9),
             ("empty.log", b""), ("jobs/J\u00f6rn (2)/run.log", "caf\u00e9\n".encode("utf-8"))]

    def test_the_tool_opens_it(self):
        for lz in (jr.lzma, None):                                          # a Python with no lzma packs it plain
            was, jr.lzma = jr.lzma, lz
            try:
                data = jr.make_7z(self.FILES)
            finally:
                jr.lzma = was
            self.assertEqual(unpack(data), {n: b for n, b in self.FILES if b})

    def test_7zip_opens_it(self):
        exe = shutil.which("7z") or shutil.which("7za") or shutil.which("7zz")
        if not exe:
            self.skipTest("no 7-Zip here")
        h = Home()
        try:
            for files in (self.FILES, self.FILES[:1]):
                p, d = os.path.join(h.dir, "a.7z"), os.path.join(h.dir, "out%d" % len(files))
                with open(p, "wb") as fh:
                    fh.write(jr.make_7z(files, at=1766600000))
                self.assertEqual(subprocess.run([exe, "t", p], capture_output=True).returncode, 0)
                self.assertEqual(subprocess.run([exe, "x", "-y", "-o" + d, p], capture_output=True).returncode, 0)
                for n, b in files:
                    if b:
                        self.assertEqual(read(os.path.join(d, *n.split("/")), "rb"), b)
                        self.assertEqual(int(os.path.getmtime(os.path.join(d, *n.split("/")))), 1766600000)
                self.assertFalse(os.path.exists(os.path.join(d, "empty.log")))
        finally:
            h.cleanup()

    def test_numbers(self):
        for n, b in ((0, "00"), (127, "7f"), (128, "8080"), (0x3FFF, "bfff"), (0x4000, "c00040"), (1 << 21, "e0000020"),
                     (1 << 56, "ff0000000000000001")):
            self.assertEqual(jr._7n(n).hex(), b)

    def test_nothing_to_pack(self):
        self.assertRaises(jr.Bad, jr.make_7z, [("a", b"")])


class Running(unittest.TestCase):
    def setUp(self):
        self.h, self.fakes, self.R = Home(), [], None

    def tearDown(self):
        if self.R:
            self.R.quit()
        for f in self.fakes:
            f.stop()
        self.h.cleanup()

    def log(self):
        return "".join(b.decode("utf-8") for _, b in jr.LOG.files())

    def test_a_job_from_the_drop_to_its_end(self):
        f = Fake(alias="", model="example-26b.Q4_K_M.gguf")
        self.fakes.append(f)
        R = self.R = runner(cfg_with([(f.url, "")]))
        raw = json.dumps({"format": "jobpack/1", "name": "lanterns", "server": "*", "items": [
            {"id": "c1", "prompt": "Name a marmalade nobody has heard of.", "repeat": 2}]}).encode()
        j, _ = R.add("lanterns.jobpack.json", raw)
        R.act(j["id"], "start")
        self.assertTrue(finish(R, j))
        self.assertTrue(wait(lambda: "example-26b.Q4_K_M.gguf loaded" in self.log(), 5))
        t = self.log()
        for line in t.splitlines():
            self.assertRegex(line, LINE)
        self.assertIn("server 1 is on the page", t)
        self.assertRegex(t, r"job +lanterns [\d-]+: added: 2 runs, 0 refused")
        self.assertRegex(t, r"run +lanterns [\d-]+: c1#1 sent to server 1, example-26b\.Q4_K_M, try 1")
        self.assertRegex(t, r"run +lanterns [\d-]+: c1#2 done on example-26b\.Q4_K_M, first token [\d.]+ s, whole [\d.]+ s")
        self.assertRegex(t, r"job +lanterns [\d-]+: finished: 2 done, 0 failed, 0 skipped")
        self.assertNotIn("marmalade", t)                                    # no prompt
        self.assertNotIn(f.url[7:], t)                                      # no address
        self.assertNotIn(self.h.dir, t)                                     # no folder

    def test_no_key_and_a_fault_with_its_place(self):
        jr._SECRETS.add("sk-invented-0123456789")
        try:
            jr.LOG("tool", "sent with sk-invented-0123456789 to http://192.168.x.y")
            try:
                raise ValueError("in C:\\Someone\\file.txt")
            except ValueError as e:
                jr.LOG.fault("run", "a worker", e)
        finally:
            jr._SECRETS.discard("sk-invented-0123456789")
        t = self.log()
        self.assertIn("sent with [key] to \u2026", t)
        self.assertNotIn("Someone", t)
        self.assertRegex(t, r"ERROR run +at test_logs\.py line \d+ in test_no_key_and_a_fault_with_its_place")

    def test_its_files_turn_over(self):
        was, jr.LOG_FILE = jr.LOG_FILE, 2000
        try:
            for n in range(400):
                jr.LOG("tool", "line %d of four hundred" % n)
        finally:
            jr.LOG_FILE = was
        names = [n for n, _ in jr.LOG.files()]
        self.assertEqual(names, ["jobrunner.%d.log" % n for n in range(jr.LOG_KEEP - 1, 0, -1)] + ["jobrunner.log"])
        got = [int(x) for x in re.findall(r"line (\d+) of", self.log())]
        self.assertEqual(got, list(range(got[0], 400)))                     # none lost, none twice, the oldest let go
        self.assertGreater(got[0], 0)

    def test_a_log_that_does_not_write_stops_nothing(self):
        with open(jr.LOGDIR, "w", encoding="utf-8") as fh:                  # a file where its folder should be
            fh.write("x")
        jr.LOG("tool", "said to nobody")
        self.assertEqual(jr.LOG.files(), [])

    def test_a_knock_is_written_once(self):
        for _ in range(50):
            jr.LOG.once("page", "refused GET /x: not this page's host")
        self.assertEqual(self.log().count("refused GET /x"), 1)


class Pack(unittest.TestCase):
    def test_download_logs(self):
        h, f = Home(), Fake(alias="", model="example-26b.Q4_K_M.gguf")
        h.write_settings(cfg_with([(f.url, "")]))
        app = LiveApp(h)
        try:
            wait(lambda: app.get("/api/state")[1]["servers"][0]["up"], 5)
            raw = json.dumps({"format": "jobpack/1", "name": "ferries", "server": "*",
                              "items": [{"id": "c1", "prompt": "A marmalade."}]}).encode()
            j, _ = app.R.add("ferries.jobpack.json", raw)
            self.assertEqual(app.post("/api/act", {"id": j["id"], "what": "start"})[0], 200)
            self.assertTrue(finish(app.R, j))
            self.assertEqual(app.post("/api/act", {"id": j["id"], "what": "pause"})[0], 400)
            st, data = app.post("/api/logs", {})
            self.assertEqual(st, 200)
            self.assertEqual(data[:6], b"7z\xbc\xaf\x27\x1c")
            got = unpack(data)
            job = [n for n in got if n.startswith("jobs/ferries")]
            self.assertEqual(sorted(n.rsplit("/", 1)[1] for n in job), ["job.json", "run.log"])
            self.assertIn("logs/jobrunner.log", got)
            now = json.loads(got["now.json"])
            self.assertEqual((now["version"], now["servers"][0]["server"], now["servers"][0]["model"]),
                             (jr.VERSION, "server 1", "example-26b.Q4_K_M.gguf"))
            log = got["logs/jobrunner.log"].decode("utf-8")
            self.assertRegex(log, r"page +act: start, ferries")
            self.assertRegex(log, r"WARN +page +/api/act was refused: it is not running")
            blob = b"\n".join(got.values()).decode("utf-8")
            for bad in ("marmalade", f.url[7:], h.dir, app.token):
                self.assertNotIn(bad, blob)
        finally:
            app.close()
            f.stop()
            h.cleanup()


if __name__ == "__main__":
    unittest.main()
