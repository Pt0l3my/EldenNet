"""Jobs run on fake llama-servers: the review's items on the run path - 1 (no address or port in results, the zip or
run.log), 2 (a stream cut short is never a success), 3 (no thread dies), 5 (a server no longer set), 6 (a lone
surrogate in a file's name), 9 (the parameters sent, after a restart), 10 (the time limit before the first byte),
11 (Pause while I play frees the server), 12 (usage), 14 (device names), 16 (two drops at once), 17 (folders that
do not load), 18 (one name for card, folder and zip) and 23 (time and size caps on a reply)."""
import io
import json
import os
import threading
import time
import unittest
import zipfile

from _harness import Fake, Home, cfg_with, finish, jr, runner, wait


def pack(server="writer", n=1, name="t", **item):
    return json.dumps({"format": "jobpack/1", "name": name, "server": server,
                       "items": [dict({"id": "p%d" % i, "prompt": "hello %d" % i}, **item) for i in range(1, n + 1)]}).encode()


class Base(unittest.TestCase):
    def setUp(self):
        self.h = Home()
        self.fakes = []
        self.R = None

    def tearDown(self):
        if self.R:
            self.R.quit()
        for f in self.fakes:
            f.stop()
        self.h.cleanup()

    def fake(self, **kw):
        f = Fake(**kw)
        self.fakes.append(f)
        return f

    def start(self, servers, **kw):
        self.R = runner(cfg_with([(f.url, n) for f, n in servers], **kw))
        return self.R

    def run_pack(self, raw, fname="t.jobpack.json", t=20):
        j, _ = self.R.add(fname, raw)
        self.R.act(j["id"], "start")
        self.assertTrue(finish(self.R, j, t), [(r["state"], r["error"]) for r in j["runs"]])
        return j

    def files(self, j):
        out = {}
        for n in ("results.jsonl", "run.log", "payloads.jsonl"):
            with open(os.path.join(j["dir"], n), encoding="utf-8") as fh:
                out[n] = fh.read()
        data, _ = self.R.zip_bytes(j["id"])
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            for n in z.namelist():
                out["zip:" + n] = z.read(n).decode("utf-8")
        return out


class Faults(Base):
    def test_item1_no_address_or_port_after_six_faults(self):
        early = self.fake(cut="clean")
        closes = self.fake(close_on_post=True, alias="judge")
        slow = self.fake(header_delay=2.5, alias="seer")
        oom = self.fake(error_event=True, alias="sage")
        R = self.start([(early, "writer"), (closes, "judge"), (slow, "seer"), (oom, "sage")])
        R.cfg["caps"]["timeout_s"] = 1
        raw = json.dumps({"format": "jobpack/1", "name": "f", "items": [
            {"id": "a", "server": "writer", "prompt": "x"}, {"id": "b", "server": "judge", "prompt": "x"},
            {"id": "c", "server": "seer", "prompt": "x"}, {"id": "d", "server": "sage", "prompt": "x"}]}).encode()
        j = self.run_pack(raw, t=40)
        err = {r["id"]: r["error"] for r in j["runs"]}
        self.assertEqual(err["a"], "it met 6 faults: the stream ended early")
        self.assertEqual(err["b"], "it met 6 faults: the connection broke")
        self.assertEqual(err["c"], "stopped at 1 s")
        self.assertTrue(err["d"].startswith("the server said: out of memory at"), err["d"])
        self.assertEqual(len(early.requests), 6)
        self.assertEqual(len(slow.requests), 1)                 # sent once: a slow prompt is never sent again
        text = "\n".join(self.files(j).values())
        for f in (early, closes, slow, oom):
            self.assertNotIn(":%d" % f.port, text)
            self.assertNotIn(str(f.port), text)
        self.assertNotIn("127.0.0.1", text)
        self.assertNotIn("models", text)                         # the error's path was cut, as any path is
        self.assertIn("127.0.0.1:%d" % closes.port, R.srv["127.0.0.1:%d" % closes.port]["error"] or
                      "127.0.0.1:%d" % closes.port)              # the card alone may say where

    def test_item2_a_stream_cut_short_is_never_a_success(self):
        for mode in ("between", "inside", "clean"):          # each reads as an early end or a broken connection
            with self.subTest(mode=mode):
                f = self.fake(cut=mode)
                self.R = runner(cfg_with([(f.url, "writer")]))
                j = self.run_pack(pack(name=mode), "%s.json" % mode)
                r = j["runs"][0]
                self.assertEqual(r["state"], "failed")
                self.assertIn("it met 6 faults", r["error"])
                with open(os.path.join(j["dir"], "results.jsonl"), encoding="utf-8") as fh:
                    self.assertFalse(json.loads(fh.readline())["ok"])
                self.R.quit()

    def test_item2_a_cut_stream_is_sent_again_and_then_succeeds(self):
        f = self.fake(fail_first=2)
        self.start([(f, "writer")])
        j = self.run_pack(pack())
        r = j["runs"][0]
        self.assertEqual((r["state"], r["attempts"], r["res"]["reply"]), ("done", 3, "Hello there, traveller."))
        with open(os.path.join(j["dir"], "run.log"), encoding="utf-8") as fh:
            log = fh.read()
        self.assertIn("p1#1 writer tried again: the stream ended early", log)   # a cut between chunks reads as an end
        self.assertNotIn(str(f.port), log)

    def test_item10_and_23_time_limits(self):
        drip = self.fake(drip=True)
        self.start([(drip, "writer")])
        self.R.cfg["caps"]["timeout_s"] = 1
        t0 = time.time()
        j = self.run_pack(pack())
        self.assertEqual(j["runs"][0]["error"], "stopped at 1 s")
        self.assertLess(time.time() - t0, 8)
        self.assertEqual(len(drip.requests), 1)

    def test_item23_the_size_cap(self):
        f = self.fake(tokens=["x" * 2000 + " " for _ in range(100)])
        self.start([(f, "writer")])
        old = jr.REPLY_MAX
        jr.REPLY_MAX = 64 << 10
        try:
            j = self.run_pack(pack())
        finally:
            jr.REPLY_MAX = old
        self.assertEqual(j["runs"][0]["error"], "the reply passed 0 MB")
        self.assertEqual(len(f.requests), 1)

    def test_stop_cuts_the_stream_upstream(self):
        f = self.fake(delay=0.1, tokens=["w%d " % i for i in range(100)])
        self.start([(f, "writer")])
        j, _ = self.R.add("t.json", pack())
        self.R.act(j["id"], "start")
        wait(lambda: self.R.srv["127.0.0.1:%d" % f.port].get("live") and
             self.R.srv["127.0.0.1:%d" % f.port]["live"]["tokens"] > 2, 5)
        self.R.act(j["id"], "cancel")
        self.assertTrue(wait(lambda: f.stopped == 1, 5))
        self.assertTrue(finish(self.R, j))
        self.assertEqual((j["state"], j["runs"][0]["state"]), ("cancelled", "skipped"))


class Survival(Base):
    def test_item3_odd_answers_and_a_lone_surrogate(self):
        f = self.fake(odd=True, tokens=["ok ", "\ud83d", " end"])
        self.start([(f, "writer")])
        s = self.R.srv["127.0.0.1:%d" % f.port]
        self.assertTrue(s["up"])
        self.assertIsNone(s["slots"])                              # total_slots: true is not a number (item 20)
        j = self.run_pack(pack("*"))                               # 1.8: no model read, so no tag: "*" reaches it
        r = j["runs"][0]
        self.assertEqual((r["state"], r["res"]["reply"]), ("done", "ok \ufffd end"))
        for o in (self.R.state(), self.R.detail(j["id"], 0), self.R.feed_rows(-1), self.R.payload(j["id"], 0)):
            jr.jbytes(o).decode("utf-8")
        self.R.zip_bytes(j["id"])

    def test_item3_the_monitor_and_the_workers_carry_on(self):
        f = self.fake()
        self.start([(f, "writer")])
        key = "127.0.0.1:%d" % f.port
        real = jr.read_info

        def boom(*a):
            raise RuntimeError("an answer of a shape never seen")
        jr.read_info = boom
        try:
            self.R.srv[key]["info_at"] = 0
            self.R.srv[key]["model"] = ""
            self.R.probe(key)
        finally:
            jr.read_info = real
        self.assertIn("did not read", self.R.srv[key]["error"])
        self.assertTrue(wait(lambda: self.R.srv[key]["model"], 5))   # the monitor's next round reads it again
        calls = []
        real_exec = self.R.execute

        def once(*a):
            if not calls:
                calls.append(1)
                raise KeyError("a fault no one foresaw")
            return real_exec(*a)
        self.R.execute = once
        j = self.run_pack(pack())
        self.assertEqual(j["runs"][0]["state"], "done")
        self.assertTrue(self.R.workers[key].is_alive())

    def test_item12_usage_from_the_servers_own_counts(self):
        f = self.fake(usage=False)
        self.start([(f, "writer")])
        j = self.run_pack(pack())
        self.assertEqual(j["runs"][0]["res"]["usage"], {"prompt_tokens": 12, "completion_tokens": 3, "total_tokens": 15})
        self.assertTrue(f.requests[0]["stream_options"]["include_usage"])
        f2 = self.fake()
        self.R.quit()
        self.start([(f2, "writer")])
        j = self.run_pack(pack(name="u"), "u.json")
        self.assertNotIn("cache_n", json.dumps(j["runs"][0]["res"]))

    def test_item11_pause_while_i_play_frees_the_server(self):
        f = self.fake(delay=0.05, tokens=["w%d " % i for i in range(60)])
        self.start([(f, "writer")])
        key = "127.0.0.1:%d" % f.port
        j, _ = self.R.add("t.json", pack())
        self.R.act(j["id"], "start")
        wait(lambda: (self.R.srv[key].get("live") or {}).get("tokens", 0) > 3, 5)
        self.R.set_play(True)
        self.assertTrue(wait(lambda: f.stopped == 1, 5))
        r = j["runs"][0]
        self.assertTrue(wait(lambda: r["state"] == "queued", 5))
        self.assertEqual(r["attempts"], 0)                         # not counted against it
        time.sleep(0.5)
        self.assertEqual(len(f.requests), 1)                       # nothing new while paused
        self.R.set_play(False)
        self.assertTrue(finish(self.R, j))
        self.assertEqual((r["state"], r["attempts"]), ("done", 1))


class Turns(Base):
    """1.9.2: a job started while another runs waits in the queue, and starts by itself. 1.13: each server goes through
    the queue on its own, so the next job starts as soon as one server has nothing left to do in those before it."""

    def three(self, n=2, delay=0.03, to=("writer",) * 3, **kw):
        f = self.fake(delay=delay, tokens=["w%d " % i for i in range(10)])
        g = self.fake(alias="other")
        self.start([(f, "writer"), (g, "other")], **kw)
        return f, g, [self.R.add("%s.json" % k, pack(n=n, name=k, server=s))[0] for k, s in zip("abc", to)]

    def view(self, j):
        return next(x for x in self.R.state()["jobs"] if x["id"] == j["id"])

    def test_a_job_started_while_another_runs_waits_and_starts_when_it_has_finished(self):
        f, g, (a, b, c) = self.three()
        self.R.act(a["id"], "start")
        self.R.act(c["id"], "start")                            # the order pressed, not the order added
        self.R.act(b["id"], "start")
        self.assertEqual([j["state"] for j in (a, b, c)], ["running", "ready", "ready"])
        self.assertEqual(self.view(c)["queue"], {"n": 1, "of": a["title"], "paused": False, "now": False})
        self.assertEqual(self.view(b)["queue"]["n"], 2)
        self.assertIsNone(self.view(a)["queue"])
        self.R.act(b["id"], "start")                            # pressed twice: its place is kept
        self.assertEqual(self.view(b)["queue"]["n"], 2)
        self.assertTrue(finish(self.R, b))
        self.assertEqual(g.requests, [])
        self.assertEqual([j["state"] for j in (a, b, c)], ["done"] * 3)
        self.assertLessEqual(a["ended"], c["started"])
        self.assertLess(c["started"] - a["ended"], 0.5)         # right away
        self.assertLessEqual(c["ended"], b["started"])
        self.assertIsNone(self.view(b)["queue"])
        with open(os.path.join(c["dir"], "run.log"), encoding="utf-8") as fh:
            log = fh.read()
        self.assertIn("queued: a server starts on it once it has finished its part of the jobs before it", log)
        self.assertIn("its turn: started", log)

    def test_stopping_the_job_that_runs_starts_the_next_and_leaving_the_queue_skips_one(self):
        f, g, (a, b, c) = self.three(n=30)
        for j in (a, b, c):
            self.R.act(j["id"], "start")
        with self.assertRaises(jr.Bad):
            self.R.act(a["id"], "unqueue")
        self.R.act(b["id"], "unqueue")
        self.assertEqual((b["state"], self.view(b)["queue"], self.view(c)["queue"]["n"]), ("ready", None, 1))
        self.R.act(a["id"], "cancel")
        self.assertEqual([j["state"] for j in (a, b, c)], ["cancelled", "ready", "running"])
        self.R.act(b["id"], "start")
        self.R.act(b["id"], "cancel")                           # stopped while it waits: it never runs
        self.assertEqual((b["state"], b["queue"]), ("cancelled", 0))
        self.assertTrue(finish(self.R, c))
        self.assertEqual({r["state"] for r in b["runs"]}, {"skipped"})

    def test_the_queue_waits_with_a_paused_job_and_start_now_goes_before_it(self):
        f, g, (a, b, c) = self.three(n=3)
        for j in (a, b, c):
            self.R.act(j["id"], "start")
        self.R.act(a["id"], "pause")
        time.sleep(0.6)
        self.assertEqual([j["state"] for j in (a, b, c)], ["paused", "ready", "ready"])
        self.assertEqual(self.view(b)["queue"], {"n": 1, "of": a["title"], "paused": True, "now": True})
        self.R.act(c["id"], "start")                            # Start now: ahead of b, with a paused
        self.assertEqual(c["state"], "running")
        self.R.act(a["id"], "resume")                           # c runs: a takes its turn behind b
        self.assertEqual((a["state"], self.view(a)["queue"]["n"]), ("paused", 2))
        self.assertTrue(finish(self.R, a))
        self.assertEqual([j["state"] for j in (a, b, c)], ["done"] * 3)
        self.assertLessEqual(c["ended"], b["started"])
        self.assertLessEqual(b["ended"], a["ended"])

    def test_a_paused_job_whose_last_run_ends_or_that_is_removed_lets_the_next_one_start(self):
        f, g, (a, b, c) = self.three(n=1)
        self.R.act(a["id"], "start")
        self.R.act(b["id"], "start")
        self.assertTrue(wait(lambda: a["runs"][0]["state"] == "running", 5))
        self.R.act(a["id"], "pause")
        self.assertTrue(finish(self.R, b))
        self.assertEqual((a["state"], b["state"]), ("done", "done"))
        d, _ = self.R.add("d.json", pack(n=40, name="d"))
        self.R.act(d["id"], "start")
        self.R.act(c["id"], "start")
        self.R.act(d["id"], "pause")
        self.assertTrue(wait(lambda: not any(r["state"] == "running" for r in d["runs"]), 5))
        self.assertEqual(c["state"], "ready")
        self.R.act(d["id"], "remove")
        self.assertTrue(finish(self.R, c))

    def test_retry_run_again_and_a_file_dropped_again_wait_their_turn_and_a_restart_empties_the_queue(self):
        f, g, (a, b, c) = self.three(n=2, to=("writer", "other", "writer"))
        self.R.act(b["id"], "start")
        self.assertTrue(finish(self.R, b))
        self.R.act(c["id"], "start")
        self.R.act(c["id"], "cancel")
        long, _ = self.R.add("long.json", pack(n=200, name="long"))
        self.R.act(long["id"], "start")
        self.assertTrue(wait(lambda: f.requests, 5))
        self.R.act(c["id"], "retry")
        with self.R.lock:                                                # its server is free: seen before it starts
            again = self.R.jobs[self.R.act(b["id"], "again")["id"]]
            self.R.add("a.json", pack(n=2, name="a", server="writer"))   # the same file again: it goes on
            self.assertEqual([self.view(j)["queue"]["n"] for j in (c, again, a)], [1, 2, 3])
        self.assertTrue(finish(self.R, again))
        self.assertEqual((long["state"], c["queue"] > 0, a["queue"] > 0), ("running", True, True))
        self.R.quit()
        R2 = self.R = runner(self.R.cfg)
        R2.load_folder()
        self.assertEqual({R2.jobs[j["id"]]["state"] for j in (long, c, a)}, {"paused"})
        self.assertEqual([x["queue"] for x in R2.state()["jobs"]], [None] * 5)

    def test_check_servers_goes_beside_the_job_that_runs(self):
        f, g, (a, b, c) = self.three(n=30)
        self.R.act(a["id"], "start")
        self.R.act(b["id"], "start")
        chk = self.R.check_servers()
        self.assertEqual(chk["state"], "running")
        self.assertTrue(wait(lambda: any(r["state"] == "done" for r in chk["runs"]), 10))
        self.assertEqual((a["state"], b["state"]), ("running", "ready"))

    def sent(self, fake):
        """The jobs a stand-in server's requests came from, in the order they came: a b b c as "abbc"."""
        return "".join(x["messages"][-1]["content"].split()[1][0] for x in fake.requests)

    def packs(self, *what, **kw):
        """A slow server and a quick one, and a job for each (name, server, items): its prompts begin with its name."""
        f = self.fake(delay=0.03, tokens=["w%d " % i for i in range(10)])
        g = self.fake(alias="other", tokens=["w"], delay=0.01)
        self.start([(f, "writer"), (g, "other")], **kw)
        return f, g, [self.R.add(k + ".json", json.dumps({"format": "jobpack/1", "name": k, "server": s, "items": [
            {"id": "%s%d" % (k, i), "prompt": "Tell %s %d" % (k, i)} for i in range(n)]}).encode())[0] for k, s, n in what]

    def test_a_server_done_with_its_part_starts_on_the_next_job(self):
        """1.13 (owner, 2027-01-02): "the server that is done, should be able to start the payloads on the next queued
        job instead of waiting for the other server to finish current job"."""
        f, g, (a, b, c) = self.packs(("a", "*", 6), ("b", "*", 4), ("c", "*", 2))
        for j in (a, b, c):
            self.R.act(j["id"], "start")
        self.assertTrue(wait(lambda: b["state"] == "running", 10))
        self.assertEqual((a["state"], self.view(b)["queue"]), ("running", None))
        mine = [r for r in a["runs"] if r["server"] == "other"]
        self.assertEqual({r["state"] for r in mine}, {"done"})                # its own part first, to the last of it
        self.assertTrue(finish(self.R, c, 30))
        self.assertEqual([j["state"] for j in (a, b, c)], ["done"] * 3)
        self.assertEqual((self.sent(f), self.sent(g)), ("a" * 6 + "b" * 4 + "c" * 2,) * 2)     # both in the queue's order
        self.assertLess(b["started"], a["ended"])
        self.assertLess(c["started"], a["ended"])
        with open(os.path.join(b["dir"], "run.log"), encoding="utf-8") as fh:
            self.assertIn("its turn: started on other, which has nothing left to do in the jobs before it", fh.read())

    def test_a_queued_job_with_nothing_for_the_free_server_is_passed_over(self):
        f, g, (a, b, c) = self.packs(("a", "writer", 6), ("b", "writer", 2), ("c", "other", 2))
        for j in (a, b, c):
            self.R.act(j["id"], "start")
        self.assertTrue(finish(self.R, c))
        self.assertEqual((a["state"], b["state"], self.view(b)["queue"]["n"]), ("running", "ready", 1))
        self.assertTrue(finish(self.R, b, 30))
        self.assertEqual((self.sent(f), self.sent(g)), ("a" * 6 + "b" * 2, "cc"))

    def test_one_of_two_running_jobs_paused_holds_the_queue_and_goes_on_in_its_own_turn(self):
        f, g, (a, b, c) = self.packs(("a", "*", 8), ("b", "*", 6), ("c", "*", 1))
        for j in (a, b, c):
            self.R.act(j["id"], "start")
        self.assertTrue(wait(lambda: b["state"] == "running", 10))
        self.R.act(a["id"], "pause")
        self.assertTrue(self.view(a)["held"])
        self.assertTrue(wait(lambda: "b" in self.sent(f), 10))                # the slow one goes on with what runs
        self.assertTrue(wait(lambda: self.sent(g).endswith("b" * 6), 10))
        time.sleep(0.5)
        self.assertEqual((c["state"], "c" in self.sent(g)), ("ready", False))  # but nothing new starts
        self.assertEqual(self.view(c)["queue"], {"n": 1, "of": a["title"], "paused": True, "now": False})
        self.R.act(a["id"], "resume")
        self.assertEqual((a["state"], self.view(a)["queue"]), ("running", None))
        self.assertTrue(finish(self.R, c, 30))
        self.assertTrue(finish(self.R, a, 30))
        s = self.sent(f)
        self.assertEqual((s.count("a"), s.count("b"), s[-1]), (8, 6, "c"))
        again = s.index("a", s.index("b"))                                    # resumed, a goes before the rest of b
        self.assertEqual(s[again:again + 8 - s.index("b")], "a" * (8 - s.index("b")))

    def test_a_server_that_waits_starts_no_job(self):
        """The queue's next job starts with its first request: a free server the game uses, or one that is down, starts
        none."""
        f, g, (a, b, c) = self.packs(("a", "writer", 8), ("b", "other", 1), ("c", "writer", 1), autopause_min=5)
        g.cfg["busy"] = True
        self.R.act(a["id"], "start")
        self.assertTrue(wait(lambda: any(s.get("busy") for s in self.R.srv.values()), 10))
        self.R.act(b["id"], "start")
        time.sleep(0.6)
        self.assertEqual((b["state"], self.view(b)["queue"]["n"]), ("ready", 1))
        self.assertEqual(g.requests, [])


class Folders(Base):
    def test_the_newest_job_is_at_the_top_and_stays_there_after_a_restart(self):
        """1.9.1: the page's list runs from the newest job to the oldest, whatever the files are called; the queue keeps
        the order they were added in, and so does a restart, which reads the folders by name."""
        f = self.fake()
        R = self.start([(f, "writer")])
        titles = lambda r: [j["file"] for j in r.state()["jobs"]]
        added = ["mike.json", "zulu.json", "alpha.json"]
        jobs = []
        for n in added:
            jobs.append(R.add(n, pack(name=n))[0])
            time.sleep(0.02)
        self.assertEqual(titles(R), added[::-1])
        self.assertEqual(R.order, [j["id"] for j in jobs])
        R.act(jobs[0]["id"], "remove")
        self.assertEqual(titles(R), ["alpha.json", "zulu.json"])
        R.add("mike.json", pack(name="mike.json"))         # dropped again: the newest once more
        self.assertEqual(titles(R), ["mike.json", "alpha.json", "zulu.json"])
        cfg = R.cfg
        R.quit()
        R2 = self.R = runner(cfg)
        R2.load_folder()
        self.assertEqual(titles(R2), added[::-1])
        self.assertEqual(R2.order, [j["id"] for j in jobs])

    def test_a_read_begun_before_a_save_never_puts_a_removed_server_back(self):
        """1.12.1: monitor's read of the servers, held up where it has read the settings, and a save meanwhile."""
        f = self.fake()
        self.start([(f, "writer")])
        R, held, go = self.R, threading.Event(), threading.Event()
        merge = R.fleet_merge

        def slow(want, fleet, fhost):
            if threading.current_thread().name == "early":
                held.set()
                go.wait(10)
            return merge(want, fleet, fhost)
        R.fleet_merge = slow
        early = threading.Thread(target=R.sync_servers, name="early", daemon=True)
        early.start()
        self.assertTrue(held.wait(10))
        with R.lock:
            R.cfg = jr.settings_check(dict(R.cfg, servers=[]))
        late = threading.Thread(target=R.sync_servers, daemon=True)
        late.start()
        time.sleep(0.2)
        go.set()
        for t in (early, late):
            t.join(10)
            self.assertFalse(t.is_alive())
        self.assertEqual(list(R.srv), [])

    def test_item5_a_server_no_longer_set_waits_and_says_so(self):
        f = self.fake()
        self.start([(f, "writer")])
        j, _ = self.R.add("t.json", pack(n=2))
        s = jr.settings_check(dict(self.R.cfg, servers=[]))
        with self.R.lock:
            self.R.cfg = s
        self.R.sync_servers()
        self.assertEqual([r["hold"] for r in j["runs"]], [jr._wait_words("writer")] * 2)   # 1.8: named by its model
        self.assertEqual(self.R.state()["jobs"][0]["holds"], 2)
        self.R.act(j["id"], "start")
        time.sleep(0.5)
        self.assertEqual(f.requests, [])
        with self.R.lock:
            self.R.cfg = jr.settings_check(dict(s, servers=[{"url": f.url, "name": "writer"}]))
        self.R.sync_servers()
        for k in self.R.srv:
            self.R.probe(k)
        self.assertTrue(finish(self.R, j))
        self.assertEqual([r["state"] for r in j["runs"]], ["done", "done"])

    def test_item9_the_parameters_sent_survive_a_restart(self):
        f = self.fake()
        self.start([(f, "writer")], defaults={"max_tokens": 100, "temperature": 0.8, "thinking": False})
        j = self.run_pack(pack(n=2))
        self.R.quit()
        cfg = cfg_with([(f.url, "writer")], defaults={"max_tokens": 50, "temperature": 0.3, "thinking": True})
        R2 = self.R = runner(cfg)
        R2.load_folder()
        j2 = R2.jobs[j["id"]]
        done = [r for r in j2["runs"] if r["state"] == "done"]
        self.assertTrue(done)
        self.assertEqual((done[0]["params"]["temperature"], done[0]["params"]["max_tokens"]), (0.8, 100))
        data, _ = R2.zip_bytes(j2["id"])
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            line = json.loads(z.read("results.jsonl").decode().splitlines()[0])
        self.assertEqual(line["params"]["temperature"], 0.8)

    def test_item8_resume_keys_on_the_item(self):
        f = self.fake()
        self.start([(f, "writer")])
        raw = json.dumps({"format": "jobpack/1", "name": "d", "server": "writer", "items": [
            {"id": "a", "prompt": "first"}, {"id": "a", "prompt": "second"}, {"id": "b", "prompt": "third"}]}).encode()
        j, _ = self.R.add("d.json", raw)                             # the refused duplicate is written at once
        self.R.quit()
        R2 = self.R = runner(cfg_with([(f.url, "writer")]))
        R2.load_folder()
        j2 = R2.jobs[j["id"]]
        self.assertEqual([(r["item"], r["state"]) for r in j2["runs"]], [(1, "queued"), (2, "failed"), (3, "queued")])
        R2.act(j2["id"], "resume")
        self.assertTrue(finish(R2, j2))
        self.assertEqual([r["state"] for r in j2["runs"]], ["done", "failed", "done"])
        self.assertEqual(j2["runs"][0]["res"]["reply"], "You said: first")

    def test_item14_device_names(self):
        for t, want in (("nul.jobpack 2026-11-16", "_nul.jobpack 2026-11-16"), ("CON", "_CON"),
                        ("com1.v2 2026", "_com1.v2 2026"), ("LPT\u00b9.log", "_LPT\u00b9.log"), ("aux .x", "_aux .x"),
                        ("console 2026", "console 2026"), ("a:b*c?", "a-b-c")):
            with self.subTest(t=t):
                self.assertEqual(jr.safe_name(t), want)
        f = self.fake()
        self.start([(f, "writer")])
        j, _ = self.R.add("nul.v2.json", pack())
        self.assertTrue(os.path.basename(j["dir"]).startswith("_nul.v2 "))

    def test_item16_two_drops_at_once(self):
        f = self.fake()
        self.start([(f, "writer")])
        raw, got = pack(), []
        ts = [threading.Thread(target=lambda: got.append(self.R.add("same.json", raw))) for _ in range(4)]
        for t in ts:
            t.start()
        for t in ts:
            t.join()
        self.assertEqual(len({id(j) for j, _ in got}), 1)
        self.assertEqual(sum(1 for _, again in got if not again), 1)
        self.assertEqual(self.R.order.count(got[0][0]["id"]), 1)
        got2 = []
        raws = [pack(name="x%d" % i) for i in range(3)]
        ts = [threading.Thread(target=lambda b=b: got2.append(self.R.add("stem.json", b))) for b in raws]
        for t in ts:
            t.start()
        for t in ts:
            t.join()
        titles = sorted(j["title"] for j, _ in got2)
        day = time.strftime("%Y-%m-%d")
        self.assertEqual(titles, ["stem %s" % day, "stem %s (2)" % day, "stem %s (3)" % day])

    def test_item17_folders_that_do_not_load_are_said_and_jobs_are_kept(self):
        f = self.fake()
        self.start([(f, "writer")])
        j, _ = self.R.add("big.json", pack(n=3))
        out = self.R.cfg["output_dir"]
        os.makedirs(os.path.join(out, "stray"))
        self.R.quit()
        cfg = cfg_with([(f.url, "writer")], caps={"file_mb": 1, "items": 1, "runs": 1, "max_tokens": 64, "timeout_s": 10},
                       defaults={"max_tokens": 50, "temperature": 0.8, "thinking": False})
        R2 = self.R = runner(cfg)
        R2.load_folder()
        self.assertEqual(len(R2.jobs[j["id"]]["runs"]), 3)          # read with the caps that let it in
        with open(jr.STARTLOG, encoding="utf-8") as fh:
            self.assertIn("stray", fh.read())
        p = os.path.join(out, "x.json")
        real = os.replace

        def fail(*a):
            raise OSError("the disk is full")
        jr.os.replace = fail
        try:
            with self.assertRaises(OSError):
                jr.write_atomic(p, b"data")
        finally:
            jr.os.replace = real
        self.assertEqual([n for n in os.listdir(out) if n.endswith(".tmp")], [])

    def test_item6_and_18_names(self):
        f = self.fake()
        self.start([(f, "writer")])
        j, _ = self.R.add("probe\ud83d\u202e\u200b\x7f.json", pack())
        self.assertIn("\ufffd", j["title"])
        for c in ("\u202e", "\u200b", "\x7f", "\ud83d"):
            self.assertNotIn(c, j["title"])
        jr.jbytes(self.R.state()).decode("utf-8")
        j2, _ = self.R.add("Ranni\u2019s probes.json", pack(name="r"))
        data, name = self.R.zip_bytes(j2["id"])
        self.assertEqual(name, j2["title"])
        self.assertEqual(os.path.basename(j2["dir"]), j2["title"])
        self.assertIn("\u2019", name)


if __name__ == "__main__":
    unittest.main()
