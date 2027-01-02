"""Cloud models as servers (1.4), against fake providers on loopback behind the tests' switch: a job's runs and chat
streamed with their usage and the costs a provider reports (never a guessed one); results naming the provider by the
owner's name and its model, never its address or key; no redirect followed; 429 and 5xx answers sent again after
Retry-After or a short wait, twice at most; each provider's concurrency; Stop closing the request; the spending
guard and its caps; Pause while I play holding cloud work, with no busy or auto-pause check; 1.3.1's job folders;
and the key, put back by the provider in its replies and errors, never reaching a file, an answer or an export."""
import base64
import io
import json
import os
import time
import unittest
import zipfile

from _harness import KEY, Fake, Home, LiveApp, cfg_with, cloud, finish, jr, provider, read, runner, wait

TEXT = ("example/text-12b", "mini", False, {"in": 0.1, "out": 0.4}, False)
SEER = ("example/vision-27b", "seer", True, {"in": 0.2, "out": 0.8}, True)


def pack(server="mini", n=1, name="t", **item):
    return json.dumps({"format": "jobpack/1", "name": name, "server": server,
                       "items": [dict({"id": "p%d" % i, "prompt": "hello %d" % i}, **item) for i in range(1, n + 1)]}).encode()


def every_file():
    out = {}
    for dp, _, fn in os.walk(jr.HERE):
        for n in fn:
            out[os.path.relpath(os.path.join(dp, n), jr.HERE)] = read(os.path.join(dp, n), "rb")
    return out


class Base(unittest.TestCase):
    def setUp(self):
        self.h = Home()
        self.fps, self.R = [], None

    def tearDown(self):
        if self.R:
            self.R.quit()
        for f in self.fps:
            jr.TEST_PROVIDERS.pop(getattr(f, "netloc", ""), None)
            f.stop()
        self.h.cleanup()

    def fake(self, style="openrouter", **kw):
        f = provider(style, **kw)
        self.fps.append(f)
        return f

    def start(self, fp, models=(TEXT,), conc=2, servers=(), pid="a0b1c2d3", **kw):
        self.R = runner(cfg_with(servers, **dict(cloud(fp, models=models, conc=conc, pid=pid), **kw)))
        return self.R

    def run_pack(self, raw, allow=None, t=20):
        j, _ = self.R.add("t.jobpack.json", raw)
        n = len(self.R.cloud_queued(j))
        self.R.act(j["id"], "start", allow=n if allow is None else allow)
        self.assertTrue(finish(self.R, j, t), [(r["state"], r["error"]) for r in j["runs"]])
        return j

    def outputs(self, j):
        out = {n: read(os.path.join(j["dir"], n)) for n in ("results.jsonl", "run.log", "payloads.jsonl", "state.json")}
        data, _ = self.R.zip_bytes(j["id"])
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            for n in z.namelist():
                out["zip:" + n] = z.read(n).decode("utf-8")
        return out


class Runs(Base):
    def test_a_job_on_openrouter_records_usage_and_the_reported_cost(self):
        fp = self.fake()
        R = self.start(fp)
        j = self.run_pack(pack(n=2))
        lines = [json.loads(x) for x in read(os.path.join(j["dir"], "results.jsonl")).splitlines()]
        self.assertEqual([x["ok"] for x in lines], [True, True])
        x = lines[0]
        self.assertEqual((x["server"], x["provider"], x["model"]), ("mini", "Cloudy", "example/text-12b"))
        self.assertEqual(x["reply"], "Hello there, traveller.")
        self.assertEqual((x["usage"]["prompt_tokens"], x["usage"]["completion_tokens"]), (12, 3))
        self.assertEqual(x["cost_usd"], 0.000125)
        self.assertIsInstance(x["first_token_s"], float)
        self.assertIsInstance(x["tokens_per_s"], float)
        b = fp.requests[0]
        self.assertEqual((b["model"], b["usage"], b["stream_options"]), ("example/text-12b", {"include": True},
                                                                       {"include_usage": True}))
        self.assertNotIn("cache_prompt", b)
        self.assertEqual(set(fp.auth), {"Bearer " + KEY})
        self.assertEqual({p for _m, p, _h in fp.seen}, {"/api/v1/chat/completions"})   # no /slots, no look at it
        self.assertEqual((R.spend["requests"], round(R.spend["usd"], 9), R.spend["costed"]), (2, 0.00025, 2))
        self.assertEqual((j["cloud"]["requests"], j["cloud"]["costed"]), (2, 2))
        out = self.outputs(j)
        summary = json.loads(out["zip:summary.json"])
        self.assertEqual(summary["servers"]["mini"]["provider"], "Cloudy")
        self.assertEqual((summary["servers"]["mini"]["cost_usd"], summary["servers"]["mini"]["runs_with_cost"]),
                         (0.00025, 2))
        self.assertEqual(summary["cloud"]["requests"], 2)
        text = "\n".join(out.values())
        for never in (fp.netloc, str(fp.port), "127.0.0.1", "/api/v1", KEY, "http"):
            self.assertNotIn(never, text)                             # the provider by its name alone
        self.assertEqual(json.loads(out["state.json"])["cloud"], {"requests": 2, "usd": 0.00025, "costed": 2})

    def test_nanogpts_ways_and_a_cost_only_when_reported(self):
        fp = self.fake("nanogpt")
        self.start(fp, models=(("example-text-12b", "mini", False, {"in": 0.1, "out": 0.4}, False),))
        j = self.run_pack(pack(thinking=True))
        res = j["runs"][0]["res"]
        self.assertEqual((res["cost_usd"], res["provider"]), (0.000125, "Cloudy"))
        self.assertEqual(fp.requests[0]["reasoning"], {"enabled": True})
        self.assertNotIn("usage", fp.requests[0])                    # OpenRouter's own field: not NanoGPT's
        self.R.quit()
        quiet = self.fake("nanogpt", cost=False)
        self.start(quiet, models=(("example-text-12b", "mini", False, None, False),), pid="b0b1c2d3")
        j = self.run_pack(pack(name="q"))
        line = json.loads(read(os.path.join(j["dir"], "results.jsonl")).splitlines()[0])
        self.assertTrue(line["ok"])
        self.assertNotIn("cost_usd", line)                           # none reported: none recorded, none guessed
        self.assertEqual((self.R.spend["usd"], self.R.spend["costed"]), (0.0, 0))

    def test_no_redirect_is_followed(self):
        decoy = self.fake()
        fp = self.fake(redirect=decoy.url + "/chat/completions")
        self.start(fp)
        j = self.run_pack(pack())
        r = j["runs"][0]
        self.assertEqual(r["state"], "failed")
        self.assertIn("Cloudy answered 302, a redirect, and LLM Jobrunner follows none", r["error"])
        self.assertEqual((decoy.seen, decoy.auth), ([], []))           # the key went nowhere else
        self.assertEqual(len(fp.requests), 1)
        with self.assertRaises(jr.Bad) as c:                          # nor for its list of models
            jr.provider_get(dict(jr.provider_url(fp.url), id="a0b1c2d3"), "/models", KEY, 5)
        self.assertIn("follows none", str(c.exception))
        self.assertEqual((decoy.seen, decoy.auth), ([], []))

    def test_429_and_5xx_are_sent_again_twice_at_most(self):
        fp = self.fake(statuses=[429, 503], retry_after=1)
        self.start(fp)
        t0 = time.time()
        j = self.run_pack(pack())
        r = j["runs"][0]
        self.assertEqual((r["state"], r["attempts"], len(fp.requests)), ("done", 3, 3))
        self.assertGreaterEqual(time.time() - t0, 1.9)               # after Retry-After, each time
        self.assertIn("goes again in 1 s: Cloudy said 429", read(os.path.join(j["dir"], "run.log")))
        self.R.quit()
        for statuses, after, sent, why in (([500, 500, 500, 500], None, 3, "it was sent 3 times: Cloudy said 500"),
                                           ([400], None, 1, "Cloudy said 400"),
                                           ([429], 3600, 1, "and asks to wait more than 120 s")):
            with self.subTest(statuses=statuses):
                f = self.fake(statuses=statuses, retry_after=after)
                self.start(f, pid="b%07x" % len(self.fps))
                j = self.run_pack(pack(name="s%d" % len(self.fps)))
                self.assertEqual((j["runs"][0]["state"], len(f.requests)), ("failed", sent))
                self.assertIn(why, j["runs"][0]["error"])
                self.R.quit()
        self.R = None

    def test_each_provider_takes_its_concurrency(self):
        for conc in (2, 1):
            with self.subTest(conc=conc):
                fp = self.fake(delay=0.05, tokens=["w%d " % i for i in range(6)])
                self.start(fp, conc=conc, pid="c%07x" % conc)
                self.run_pack(pack(n=6, name="c%d" % conc), t=30)
                self.assertEqual(fp.max_flying, conc)
                self.R.quit()
        self.R = None

    def test_stop_closes_the_request(self):
        fp = self.fake(delay=0.1, tokens=["w%d " % i for i in range(100)])
        R = self.start(fp)
        j, _ = R.add("t.json", pack())
        R.act(j["id"], "start", allow=1)
        self.assertTrue(wait(lambda: any(L.get("tokens", 0) > 2 for L in R.lives.values()), 5))
        R.act(j["id"], "cancel")
        self.assertTrue(wait(lambda: fp.stopped == 1, 5))
        self.assertTrue(finish(R, j))
        self.assertEqual(j["runs"][0]["state"], "skipped")

    def test_pause_while_i_play_holds_cloud_work_and_lets_a_request_under_way_finish(self):
        fp = self.fake(delay=0.05, tokens=["w%d " % i for i in range(20)])
        local = Fake(busy=True)                                       # the game's server, busy with the game
        try:
            R = self.start(fp, conc=1, servers=[(local.url, "writer")])
            j, _ = R.add("t.json", pack(n=3))
            R.act(j["id"], "start", allow=3)
            self.assertTrue(wait(lambda: len(fp.requests) == 1, 5))
            R.set_play(True)
            self.assertTrue(wait(lambda: j["runs"][0]["state"] == "done", 10))   # finished, never cut
            time.sleep(0.5)
            self.assertEqual((len(fp.requests), fp.stopped), (1, 0))   # nothing new while paused
            R.set_play(False)
            self.assertTrue(finish(R, j))
            self.assertEqual(len(fp.requests), 3)                     # the busy local server held nothing up
            self.assertTrue(all(p.endswith("/chat/completions") for _m, p, _h in fp.seen))
            self.assertEqual(R.gate(j["runs"][0]["key"]), "")
        finally:
            local.stop()

    def test_a_131_job_folder_loads_and_its_cloud_counts_start_at_nought(self):
        fp = self.fake()
        R = self.start(fp)
        d = os.path.join(R.cfg["output_dir"], "old 2026-11-16")
        os.makedirs(d)
        raw = pack(n=2, name="old")
        with open(os.path.join(d, "jobpack.json"), "wb") as fh:
            fh.write(raw)
        with open(os.path.join(d, "state.json"), "w") as fh:       # as 1.3.1 wrote it: no "cloud"
            json.dump({"name": "old", "title": "old 2026-11-16", "file": "old.json", "state": "paused",
                       "removed": False, "created": 1, "started": 1, "ended": 0, "description": "", "kind": "",
                       "targets": None, "checked": None}, fh)
        with open(os.path.join(d, "results.jsonl"), "w") as fh:
            fh.write(json.dumps({"item": 1, "id": "p1", "run": 1, "ok": True, "server": "mini", "model": "m",
                                 "reply": "done before"}) + "\n")
        R.load_folder()
        j = next(x for x in R.jobs.values() if x["title"] == "old 2026-11-16")
        self.assertEqual(j["cloud"], {"requests": 0, "usd": 0.0, "costed": 0, "allowed": False})
        self.assertEqual([r["state"] for r in j["runs"]], ["done", "queued"])
        with self.assertRaises(jr.Guard):                             # its cloud run asks again after a restart
            R.act(j["id"], "resume")
        R.act(j["id"], "resume", allow=1)
        self.assertTrue(finish(R, j))
        self.assertEqual([r["state"] for r in j["runs"]], ["done", "done"])


class Guard(Base):
    def test_start_asks_first_and_never_sends_more_than_agreed(self):
        fp = self.fake()
        R = self.start(fp, models=(TEXT, SEER))
        raw = json.dumps({"format": "jobpack/1", "name": "g", "items": [
            {"id": "a", "server": "mini", "prompt": "x" * 400, "max_tokens": 100},
            {"id": "b", "server": "seer", "prompt": "hello", "repeat": 2}]}).encode()
        j, _ = R.add("g.json", raw)
        with self.assertRaises(jr.Guard) as c:
            R.act(j["id"], "start")
        g = c.exception.info
        self.assertEqual((g["requests"], g["retries"], g["providers"][0]["provider"]), (3, 2, "Cloudy"))
        self.assertEqual(g["providers"][0]["requests"], 3)
        self.assertEqual(sorted(g["providers"][0]["models"]), ["mini", "seer"])
        est = jr.estimate_usd(j["runs"][0], TEXT[3]) + 2 * jr.estimate_usd(j["runs"][1], SEER[3])
        self.assertAlmostEqual(g["providers"][0]["usd"], est, places=9)
        self.assertEqual(j["state"], "ready")
        with self.assertRaises(jr.Guard):
            R.act(j["id"], "start", allow=2)                         # fewer than it would send: asked again
        time.sleep(0.3)
        self.assertEqual(fp.requests, [])
        R.act(j["id"], "start", allow=3)
        self.assertTrue(finish(R, j))
        self.assertEqual(len(fp.requests), 3)

    def test_a_queued_job_sends_no_more_than_was_agreed_when_its_turn_comes(self):
        """1.9.2: Start asks before a job takes its place in the queue. If its servers change there and more would go to
        the cloud than was agreed, it leaves the queue at its turn, sends nothing, and the one behind it starts."""
        fp, f = self.fake(), Fake(delay=0.03, tokens=["w "] * 10)
        self.fps.append(f)
        R = self.start(fp, models=(TEXT, SEER), servers=[(f.url, "writer")])
        a, b, c = (R.add(n + ".json", pack(server=s, n=k, name=n))[0] for n, s, k in (("a", "writer", 3), ("b", "mini", 1),
                                                                                    ("c", "mini", 2)))
        R.set_play(True)                                        # so that the provider, free all along, starts none yet
        R.act(a["id"], "start")
        with self.assertRaises(jr.Guard):
            R.act(b["id"], "start")
        self.assertFalse(b.get("queue"))
        R.act(b["id"], "start", allow=1)
        R.act(c["id"], "start", allow=2)
        view = lambda j: next(x for x in R.state()["jobs"] if x["id"] == j["id"])
        self.assertEqual([view(j)["queue"]["n"] for j in (b, c)], [1, 2])
        self.assertFalse(b["cloud"]["allowed"])
        R.route(b["id"], "chat", [k for k, s in R.srv.items() if s.get("cloud")])      # one run on each: two now
        self.assertEqual(len(R.cloud_queued(b)), 2)
        self.assertEqual(fp.requests, [])
        R.set_play(False)
        self.assertTrue(finish(R, c))
        self.assertEqual((b["state"], view(b)["queue"], len(fp.requests)), ("ready", None, 2))     # c's two alone
        self.assertIn("left the queue", read(os.path.join(b["dir"], "run.log")))
        R.act(b["id"], "start", allow=2)
        self.assertTrue(finish(R, b))
        self.assertEqual(len(fp.requests), 4)

    def test_a_provider_done_with_its_part_starts_on_the_next_job_and_one_at_a_cap_does_not(self):
        """1.13: a provider goes through the queue on its own as a server does, each job's requests let go as it was
        started. A job whose requests wait at its cap keeps the provider's turn; the other servers go on."""
        fp, f = self.fake(), Fake(delay=0.03, tokens=["w "] * 10)
        self.fps.append(f)
        R = self.start(fp, conc=1, servers=[(f.url, "writer")],
                       spend={"job_requests": 2, "job_usd": 0, "session_requests": 0, "session_usd": 0})
        items = lambda s, n, m=0: [{"id": "%s%d" % (s, i), "prompt": "x", "server": s} for i in range(m, n)]
        make = lambda name, its: R.add(name + ".json", json.dumps({"format": "jobpack/1", "name": name, "items": its}).encode())[0]
        a = make("a", items("writer", 12) + items("mini", 1))
        b = make("b", items("mini", 4))
        c = make("c", items("writer", 1) + items("mini", 1))
        for j, n in ((a, 1), (b, 4), (c, 1)):
            R.act(j["id"], "start", allow=n)
        self.assertTrue(wait(lambda: len(fp.requests) == 3, 10))               # a's one, then two of b's: its cap
        self.assertEqual((a["state"], b["state"], c["state"]), ("running", "running", "ready"))
        self.assertTrue(wait(lambda: c["state"] == "running", 20))             # the other server goes on past b
        self.assertTrue(wait(lambda: R.counts(c)["done"] == 1, 10))
        time.sleep(0.4)
        self.assertEqual((R.counts(b)["queued"], b["state"]), (2, "running"))

    def test_a_list_without_prices_gives_no_estimate(self):
        fp = self.fake()
        R = self.start(fp, models=(("example/free-8b", "free", False, None, False),))
        j, _ = R.add("f.json", pack(server="free"))
        with self.assertRaises(jr.Guard) as c:
            R.act(j["id"], "start")
        p = c.exception.info["providers"][0]
        self.assertEqual((p["priced"], p["usd"]), (0, None))

    def test_the_caps_hold_cloud_items_and_say_why(self):
        fp = self.fake()
        R = self.start(fp, conc=1, spend={"job_requests": 2, "job_usd": 0, "session_requests": 0, "session_usd": 0})
        j, _ = R.add("c.json", pack(n=5))
        R.act(j["id"], "start", allow=5)
        self.assertTrue(wait(lambda: sum(r["state"] == "done" for r in j["runs"]) == 2, 10))
        time.sleep(0.4)
        self.assertEqual(len(fp.requests), 2)
        st = next(x for x in R.state()["jobs"] if x["id"] == j["id"])
        self.assertEqual(st["cloud"]["wait"], "its cap of 2 cloud requests is reached")
        R.cfg = dict(R.cfg, spend=dict(R.cfg["spend"], job_requests=0, job_usd=0.0003))   # money now: costs reported
        with R.lock:
            R.wake.notify_all()
        self.assertTrue(wait(lambda: len(fp.requests) == 3, 5))
        time.sleep(0.4)
        self.assertEqual(len(fp.requests), 3)                        # 3 x 0.000125 passed 0.0003: it waits
        self.assertIn("in reported costs is reached", next(x for x in R.state()["jobs"] if x["id"] == j["id"])["cloud"]["wait"])
        R.cfg = dict(R.cfg, spend=dict(R.cfg["spend"], job_usd=0.0, session_requests=4))
        self.assertTrue(wait(lambda: len(fp.requests) == 4, 5))
        time.sleep(0.4)
        self.assertEqual(len(fp.requests), 4)
        self.assertEqual(R.cap_wait(), "this session's cap of 4 cloud requests is reached")
        self.assertEqual(R.gate(j["runs"][0]["key"]), "this session's cap of 4 cloud requests is reached")
        R.cfg = dict(R.cfg, spend=dict(R.cfg["spend"], session_requests=0))
        self.assertTrue(finish(R, j))
        self.assertEqual(len(fp.requests), 5)


class Page(unittest.TestCase):
    """The whole tool, as its page reaches it: a provider added with its key, a model from its list, Chat, Check
    servers through the guard, a jobpack naming the card - and the key, echoed back by the provider, nowhere."""

    def setUp(self):
        self.h = Home()
        self.local = Fake(alias="writer")
        self.fp = provider(echo_key=True)
        self.h.write_settings({"servers": [{"url": self.local.url, "name": "writer"}],
                               "output_dir": os.path.join(jr.HERE, "out")})
        self.app = LiveApp(self.h)
        self.answers = []

    def tearDown(self):
        self.app.close()
        jr.TEST_PROVIDERS.pop(self.fp.netloc, None)
        self.fp.stop()
        self.local.stop()
        self.h.cleanup()

    def get(self, path):
        st, h, b = self.app.request("GET", path)
        self.answers.append(b)
        return st, (json.loads(b) if h.get("content-type", "").startswith("application/json") else b)

    def post(self, path, body=None):
        st, h, b = self.app.request("POST", path, {} if body is None else body)
        self.answers.append(b)
        return st, (json.loads(b) if h.get("content-type", "").startswith("application/json") else b)

    def add_cards(self):
        st, r = self.post("/api/providers/add", {"name": "Cloudy", "url": self.fp.url, "key": KEY})
        self.assertEqual(st, 200, r)
        pid = r["id"]
        st, m = self.post("/api/providers/models", {"id": pid})
        self.assertEqual(st, 200, m)
        got = {x["id"]: x for x in m["models"]}
        self.assertEqual(got["example/vision-27b"]["prices"], {"in": 0.2, "out": 0.8})
        self.assertTrue(got["example/vision-27b"]["vision"])
        st, r = self.post("/api/cloud/add", {"provider": pid, "model": "example/vision-27b", "name": "seer"})
        self.assertEqual(st, 200, r)
        seer = r["key"]
        st, r = self.post("/api/cloud/add", {"provider": pid, "model": "example/text-12b", "name": "mini"})
        mini = r["key"]
        st, r = self.post("/api/cloud/add", {"provider": pid, "model": "example/nowhere", "name": "x"})
        self.assertEqual(st, 400)
        self.assertTrue(wait(lambda: sum(1 for s in self.get("/api/state")[1]["servers"] if s.get("cloud") and s["up"]) == 2, 5))
        return pid, seer, mini

    def test_cards_chat_check_servers_and_a_jobpack_and_the_key_nowhere(self):
        pid, seer, mini = self.add_cards()
        st, s = self.get("/api/state")
        card = next(x for x in s["servers"] if x["key"] == seer)
        self.assertEqual((card["label"], card["provider"], card["mid"], card["vision"], card["port"], card["host"]),
                         ("seer", "Cloudy", "example/vision-27b", True, 0, ""))
        # Chat: a reply with the key the provider echoes, split across pieces; an image only where the list says
        png = jr.check_image()
        st, r = self.app.attach(mini, "dot.png", png)
        self.assertEqual(st, 400)
        self.assertIn("takes none", r["error"])
        st, r = self.app.attach(seer, "dot.png", png)
        self.assertEqual(st, 200, r)
        self.assertEqual(self.post("/api/chat/send", {"key": seer, "text": "What is this?"})[0], 200)
        self.assertTrue(wait(lambda: (self.get("/api/chat?key=%s&ver=0" % seer)[1]["msgs"] or [{}])[-1].get("state") == "done", 10))
        m = self.get("/api/chat?key=%s&ver=0" % seer)[1]["msgs"][-1]
        self.assertIn("The key you sent is [key], as it came.", m["text"])
        self.assertEqual(m["stats"]["cost_usd"], 0.000125)
        content = self.fp.requests[-1]["messages"][-1]["content"]
        self.assertEqual([p["type"] for p in content], ["text", "image_url"])
        st, h, md = self.app.request("GET", "/api/chat/export?key=" + seer)
        self.answers.append(md)
        md = md.decode()
        self.assertIn("- Provider: Cloudy (cloud)", md)
        self.assertIn("- Model: example/vision-27b", md)
        self.assertIn("as reported", md)
        # Check servers: the cloud card ticked goes through the guard; unticked, none of it
        self.fp.cfg["echo_key"] = False                               # its JSON check reads the whole reply
        st, r = self.post("/api/check")
        self.assertEqual(st, 200, r)                                  # nothing ticked: local alone, no guard
        st, r = self.post("/api/cloud/set", {"id": seer, "check": True})
        st, r = self.post("/api/check")
        self.assertEqual((st, r["guard"]["requests"]), (409, 5))      # four checks and the picture
        self.assertEqual(r["guard"]["providers"][0]["provider"], "Cloudy")
        st, r = self.post("/api/check", {"allow_cloud": 5})
        self.assertEqual(st, 200, r)
        j = self.app.R.jobs[r["id"]]
        self.assertTrue(finish(self.app.R, j, 30))
        rows = {x["server"]: x for x in next(x for x in self.get("/api/state")[1]["jobs"] if x["id"] == j["id"])["check"]}
        self.assertEqual(set(rows), {"writer", "seer"})
        self.assertEqual(rows["seer"]["provider"], "Cloudy")
        self.assertEqual({k: v[0] for k, v in rows["seer"]["checks"].items()},
                         {"greeting": "pass", "json": "pass", "reasoning": "pass", "long": "pass", "vision": "pass"})
        # a jobpack naming a card, with thinking on: its reasoning echoes the key too
        self.fp.cfg["echo_key"] = True
        raw = json.dumps({"format": "jobpack/1", "name": "c", "server": "mini",
                          "items": [{"id": "a", "prompt": "hello", "thinking": True}]}).encode()
        st, r = self.post("/api/drop", {"name": "c.json", "data": base64.b64encode(raw).decode()})
        jid = r["id"]
        st, r = self.post("/api/act", {"id": jid, "what": "start"})
        self.assertEqual((st, r["guard"]["requests"]), (409, 1))
        st, r = self.post("/api/act", {"id": jid, "what": "start", "allow_cloud": 1})
        self.assertEqual(st, 200)
        jc = self.app.R.jobs[jid]
        self.assertTrue(finish(self.app.R, jc))
        self.assertIn("[key]", jc["runs"][0]["res"]["reasoning"])
        for path in ("/api/job?id=%s&ver=0" % jid, "/api/payload?id=%s&n=0" % jid, "/api/feed?ver=-1", "/api/live",
                     "/api/settings", "/api/state", "/api/chat?key=%s&ver=0" % seer):
            self.assertEqual(self.get(path)[0], 200, path)
        st, h, z = self.app.request("POST", "/api/zip", {"id": jid})
        self.answers.append(z)
        self.assertTrue(next(x for x in self.get("/api/state")[1]["jobs"] if x["id"] == jid)["zipped"])      # 1.11
        with zipfile.ZipFile(io.BytesIO(z)) as zf:
            for n in zf.namelist():
                self.answers.append(zf.read(n))
        self.assertIn("Bearer " + KEY, self.fp.auth)                  # the provider got its key, and only it did
        for b in self.answers:
            self.assertNotIn(KEY.encode(), b)
        for name, data in every_file().items():
            self.assertNotIn(KEY.encode(), data, name)
            self.assertNotIn(base64.b64encode(KEY.encode()), data, name)

    def test_errors_that_echo_the_key_never_carry_it(self):
        self.fp.statuses = [503, 503, 503]
        pid, seer, mini = self.add_cards()
        self.post("/api/chat/send", {"key": mini, "text": "hello"})
        self.assertTrue(wait(lambda: (self.get("/api/chat?key=%s&ver=0" % mini)[1]["msgs"] or [{}])[-1].get("state") == "failed", 20))
        m = self.get("/api/chat?key=%s&ver=0" % mini)[1]["msgs"][-1]
        self.assertIn("it was sent 3 times: Cloudy said 503", m["error"])
        self.assertIn("[key]", m["error"])
        self.fp.key = "sk-test-other"                                 # now the provider refuses ours, echoing it
        self.post("/api/chat/send", {"key": mini, "text": "again"})
        self.assertTrue(wait(lambda: (self.get("/api/chat?key=%s&ver=0" % mini)[1]["msgs"] or [{}])[-1].get("state") == "failed", 20))
        card = next(x for x in self.get("/api/state")[1]["servers"] if x["key"] == mini)
        self.assertIn("Cloudy refused its key (401)", card["error"])
        for b in self.answers + list(every_file().values()):
            self.assertNotIn(KEY.encode(), b)

    def test_a_card_removed_leaves_its_runs_waiting_and_ticks_choose_star(self):
        pid, seer, mini = self.add_cards()
        self.post("/api/cloud/set", {"id": seer, "check": True})
        raw = json.dumps({"format": "jobpack/1", "name": "s", "server": "*", "items": [{"id": "x", "prompt": "hi"}]}).encode()
        st, r = self.post("/api/drop", {"name": "s.json", "data": base64.b64encode(raw).decode()})
        j = self.app.R.jobs[r["id"]]
        self.assertEqual(sorted(x["server"] for x in j["runs"]), ["seer", "writer"])   # mini is not ticked
        raw = json.dumps({"format": "jobpack/1", "name": "n", "server": "mini", "items": [{"id": "y", "prompt": "hi"}]}).encode()
        st, r = self.post("/api/drop", {"name": "n.json", "data": base64.b64encode(raw).decode()})
        jn = self.app.R.jobs[r["id"]]
        st, r = self.post("/api/cloud/remove", {"id": mini})
        self.assertEqual(st, 200)
        self.assertTrue(wait(lambda: jn["runs"][0]["hold"] == jr._wait_words("mini"), 5))
        st, r = self.post("/api/providers/set", {"id": pid, "name": "Cloudy 2", "concurrency": 4})
        p = next(x for x in r["providers"] if x["id"] == pid)
        self.assertEqual((p["name"], p["concurrency"]), ("Cloudy 2", 4))
        self.assertEqual(next(x for x in self.get("/api/state")[1]["servers"] if x["key"] == seer)["provider"], "Cloudy 2")


if __name__ == "__main__":
    unittest.main()
