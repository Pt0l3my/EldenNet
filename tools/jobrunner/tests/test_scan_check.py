"""Find servers (1.3, A.2): a host's ports looked at 4 at a time, 200 at most, home networks only, cancellable, and
what answers listed with its model and context, added with one click. Check servers and the jobpack server "*"
(1.3, C): every server up, one row each with every check, and the sample file that is the same check."""
import io
import json
import os
import socket
import time
import unittest

from _harness import TESTS, Fake, Home, LiveApp, cfg_with, finish, ip, jr, read, refused_port, runner, wait


def free_pair():
    """Two ports with one free between them, for a scan over a short range."""
    for _ in range(50):
        s = socket.socket()
        s.bind(("127.0.0.1", 0))
        p = s.getsockname()[1]
        s.close()
        try:
            a = Fake(port=p)
        except OSError:
            continue
        try:
            b = Fake(port=p + 2, no_props=True, alias="other")
            return a, b
        except OSError:
            a.stop()
    raise unittest.SkipTest("no two free ports close together")


class FindServers(unittest.TestCase):
    def setUp(self):
        self.h = Home()

    def tearDown(self):
        self.h.cleanup()

    def test_finds_what_answers_and_adds_one(self):
        a, b = free_pair()
        self.h.write_settings({"output_dir": os.path.join(jr.HERE, "out")})
        app = LiveApp(self.h)
        try:
            st, v = app.post("/api/scan/start", {"host": "127.0.0.1", "from": a.port - 1, "to": b.port + 1})
            self.assertEqual((st, v["state"], v["total"]), (200, "running", 5))
            v = wait(lambda: (lambda x: x if x["state"] == "done" else None)(app.get("/api/scan")[1]), 10)
            self.assertEqual(v["done"], 5)
            self.assertEqual([(f["port"], f["kind"]) for f in v["found"]], [(a.port, "llama-server"), (b.port, "openai")])
            f = v["found"][0]
            self.assertEqual((f["model"], f["n_ctx"], f["vision"], f["listed"]), ("writer.gguf", 8192, False, False))
            self.assertEqual(json.loads(read(jr.CONFIG))["scan"], {"host": "127.0.0.1", "from": a.port - 1, "to": b.port + 1})
            st, r = app.post("/api/servers/add", {"url": f["url"]})
            self.assertEqual((st, r["servers"]), (200, [{"url": f["url"]}]))
            self.assertTrue(app.get("/api/scan")[1]["found"][0]["listed"])
            self.assertTrue(wait(lambda: app.get("/api/state")[1]["servers"][0]["up"], 5))
            self.assertEqual(app.get("/api/state")[1]["scanHost"], "127.0.0.1")
        finally:
            app.close()
            a.stop()
            b.stop()

    def test_refusals(self):
        R = runner(cfg_with([]), monitor=False)
        sc = R.scan
        for host, lo, hi, why in (("8.8.8.8", 1, 2, "home network"), ("example.com", 1, 2, "not an IP"),
                                  ("127.0.0.1", 1200, 1400, "200 ports a scan at most"), ("127.0.0.1", 9, 3, "first not above"),
                                  ("127.0.0.1", 0, 3, "1 to 65535"), (ip(192, 168, 0, 20), True, 5, "1 to 65535")):
            with self.subTest(host=host, lo=lo, hi=hi):
                with self.assertRaises(jr.Bad) as c:
                    sc.start(host, lo, hi)
                self.assertIn(why, str(c.exception))
        R.quit()

    def test_cancel(self):
        R = runner(cfg_with([]), monitor=False)
        real = jr.read_info

        def slow(host, port, t):
            time.sleep(0.2)
            raise OSError("nothing")
        jr.read_info = slow
        try:
            R.scan.start("127.0.0.1", 1200, 1399)
            with self.assertRaises(jr.Bad):
                R.scan.start("127.0.0.1", 1200, 1210)                    # one scan at a time
            time.sleep(0.3)
            R.scan.cancel()
            v = wait(lambda: (lambda x: x if x["state"] == "cancelled" else None)(R.scan.view()), 3)
            self.assertTrue(v)
            self.assertLess(v["done"], 40)
        finally:
            jr.read_info = real
            R.quit()


class CheckServers(unittest.TestCase):
    def setUp(self):
        self.h = Home()

    def tearDown(self):
        self.h.cleanup()

    def test_one_row_per_server_with_every_check(self):
        w, s = Fake(alias="writer"), Fake(vision=True, alias="seer", model="seer.gguf")
        dead = refused_port()
        self.h.write_settings({"servers": [{"url": w.url, "name": "writer"}, {"url": s.url, "name": "seer"},
                                           {"url": "http://127.0.0.1:%d" % dead, "name": "judge"}],
                               "output_dir": os.path.join(jr.HERE, "out")})
        app = LiveApp(self.h)
        try:
            wait(lambda: sum(1 for x in app.get("/api/state")[1]["servers"] if x["up"] is not None) == 3, 5)
            st, r = app.post("/api/check")
            self.assertEqual(st, 200)
            self.assertEqual(app.post("/api/check")[1]["id"], r["id"])    # a double click: the same check
            time.sleep(1.1)
            st, r2 = app.post("/api/check")                              # a press a moment later: its own job
            self.assertNotEqual(r["id"], r2["id"])
            j = app.R.jobs[r["id"]]
            self.assertTrue(finish(app.R, j, 20))
            job = next(x for x in app.get("/api/state")[1]["jobs"] if x["id"] == r["id"])
            self.assertEqual((job["kind"], job["state"]), ("check", "done"))
            self.assertIn("about 300 tokens", job["description"])
            rows = {x["server"]: x for x in job["check"]}
            self.assertEqual(set(rows), {"writer", "seer", "server 3"})  # one down, no model: its place
            self.assertEqual({k: v[0] for k, v in rows["seer"]["checks"].items()},
                             {"greeting": "pass", "json": "pass", "reasoning": "pass", "long": "pass", "vision": "pass"})
            self.assertEqual(rows["writer"]["checks"]["vision"], ["na", "no vision"])
            self.assertIn("first token in", rows["writer"]["checks"]["greeting"][1])
            self.assertIn("tokens/s", rows["writer"]["checks"]["long"][1])
            self.assertIn("thinking seen", rows["writer"]["checks"]["reasoning"][1])
            self.assertEqual((rows["server 3"]["up"], rows["server 3"]["checks"]["greeting"]), (False, ["na", "down when checked"]))
            self.assertEqual(rows["seer"]["model"], "seer.gguf")
            st, h, data = app.request("POST", "/api/zip", {"id": r["id"]})
            import zipfile
            with zipfile.ZipFile(io.BytesIO(data)) as z:
                summary = json.loads(z.read("summary.json"))
            self.assertEqual(len(summary["checks"]), 3)
            self.assertNotIn(str(w.port), json.dumps(summary))
        finally:
            app.close()
            w.stop()
            s.stop()

    def test_a_check_fails_with_its_reason(self):
        f = Fake(vision=True, tokens=["Sure thing"])
        R = runner(cfg_with([(f.url, "writer")]))
        try:
            j = R.check_servers()
            self.assertTrue(finish(R, j))
            c = R.check_rows(j)[0]["checks"]
            self.assertEqual(c["greeting"][0], "pass")
            self.assertEqual(c["json"], ["fail", "not a JSON object: Sure thing"])
            self.assertEqual(c["reasoning"][0], "fail")
            self.assertIn("no number", c["reasoning"][1])
            self.assertEqual(c["long"], ["fail", "1 token at 42.5 tokens/s, fewer than 150"])
            self.assertEqual(c["vision"][0], "fail")
        finally:
            R.quit()
            f.stop()

    def test_the_sample_file_is_the_same_check(self):
        sample = os.path.join(os.path.dirname(TESTS), "samples", "server-check.jobpack.json")
        self.assertEqual(json.loads(read(sample)), jr.check_jobpack())
        self.assertEqual(json.loads(read(sample))["server"], "*")

    def test_star_keeps_its_servers_after_a_restart(self):
        a, b = Fake(alias="writer"), Fake(alias="seer")
        R = runner(cfg_with([(a.url, "writer"), (b.url, "seer")]))
        raw = json.dumps({"format": "jobpack/1", "name": "all", "server": "*", "items": [{"id": "x", "prompt": "hi"}]}).encode()
        j, _ = R.add("all.json", raw)
        self.assertEqual(sorted(r["server"] for r in j["runs"]), ["seer", "writer"])
        R.quit()
        b.stop()                                                          # down now; "*" meant the servers up then
        R2 = runner(cfg_with([(a.url, "writer"), (b.url, "seer")]))
        R2.load_folder()
        j2 = R2.jobs[j["id"]]
        self.assertEqual(sorted((r["server"], r["key"]) for r in j2["runs"]),
                         sorted((r["server"], r["key"]) for r in j["runs"]))
        R2.quit()
        a.stop()

    def test_the_sample_dropped_is_a_check(self):
        f = Fake()
        R = runner(cfg_with([(f.url, "writer")]))
        try:
            sample = os.path.join(os.path.dirname(TESTS), "samples", "server-check.jobpack.json")
            j, _ = R.add("server-check.jobpack.json", read(sample, "rb"))
            self.assertEqual(j["kind"], "check")
            self.assertEqual(j["title"], "server-check " + time.strftime("%Y-%m-%d"))
        finally:
            R.quit()
            f.stop()


if __name__ == "__main__":
    unittest.main()
