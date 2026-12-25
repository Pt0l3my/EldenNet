"""1.5.1: redo a stopped or failed job, and follow its tasks. Retry failed and skipped (the same job, by its plan now: its
picks, changed after a stop or a finish; a done run never sent again; a retried run's new result in place of its old
one, in results.jsonl and the zip); Run again (a new job from the same file, its picks carried over); the Tasks
picker at any time but a job's last moments; a "*" route leaving out a server of the wrong kind once its kind is
known; Retry after a restart and on a job made by 1.4; Stop and Remove after a Retry; and Running now's log. Against
the tests' own stand-in text and decision llama-servers."""
import base64
import importlib.util
import io
import json
import os
import shutil
import tempfile
import time
import unittest
import zipfile

from _harness import Home, LiveApp, cfg_with, finish, jr, read, runner, wait
from test_kinds import Base, DECIDE


def pack(items, **head):
    return json.dumps(dict({"format": "jobpack/1", "name": "redo", "items": items}, **head)).encode()


def chat(i, server=None, **kw):
    return dict({"id": "c%d" % i, "prompt": "hello %d" % i}, **(dict(kw, server=server) if server else kw))


class Retry(Base):
    def lines_of(self, j):
        return [json.loads(x) for x in read(os.path.join(j["dir"], "results.jsonl")).splitlines() if x.strip()]

    def one_each(self, j):
        """results.jsonl and the zip hold one result a run, done or failed, and none of a run that left the job."""
        lines = self.lines_of(j)
        keys = [(x["item"], x["id"], x["server"], x["run"]) for x in lines]
        self.assertEqual(len(keys), len(set(keys)), keys)
        want = sorted((r["item"], r["id"], r["server"], r["run"]) for r in j["runs"] if r["state"] in ("done", "failed"))
        self.assertEqual(sorted(keys), want)
        z = self.zipped(j)
        zk = [(x["item"], x["id"], x["server"], x["run"]) for x in map(json.loads, z["results.jsonl"].splitlines())]
        self.assertEqual(sorted(zk), want)
        return lines, json.loads(z["summary.json"])

    def test_a_card_knows_that_its_zip_was_downloaded(self):
        """1.11: the page's Download zip marks a done job as downloaded, over a restart too; a Retry's new results take
        the mark off; one downloaded part way is not marked once it is done; a mark that is no time is none."""
        self.three()
        self.w.cfg["status"] = 400
        R = self.start([(self.w, "writer")])
        view = lambda r, i: next(x for x in r.state()["jobs"] if x["id"] == i)["zipped"]
        j = self.go(pack([chat(1, "writer")]))
        self.assertEqual((j["state"], view(R, j["id"])), ("done", False))
        R.zip_bytes(j["id"])                                  # built for a test or a check: no download
        self.assertFalse(view(R, j["id"]))
        ver = j["ver"]
        R.zipped(j["id"])
        self.assertTrue(view(R, j["id"]))
        self.assertGreater(j["ver"], ver)
        R2 = runner(cfg_with([(self.w.url, "writer")]))
        R2.load_folder()
        self.assertTrue(view(R2, j["id"]))
        R2.quit()
        self.w.cfg["status"] = 200
        R.act(j["id"], "retry")
        self.assertFalse(view(R, j["id"]))
        self.assertTrue(finish(R, j))
        self.assertEqual((j["state"], view(R, j["id"])), ("done", False))
        j["ended"] = time.time() + 5                          # downloaded before its last run ended
        R.zipped(j["id"])
        self.assertFalse(view(R, j["id"]))
        R.zipped("nothing")
        path = os.path.join(j["dir"], "state.json")
        st = json.loads(read(path))
        with open(path, "w", encoding="utf-8") as fh:
            json.dump(dict(st, zipped="soon"), fh)
        R3 = runner(cfg_with([(self.w.url, "writer")]))
        R3.load_folder()
        self.assertFalse(view(R3, j["id"]))
        R3.quit()

    def test_one_done_before_the_downloads_were_noted_counts_as_downloaded(self):
        """1.12 (owner, 2026-12-25: "if not just make them all blue"): 1.11 was the first to note a download, so a
        jobpack done before it stands as downloaded; one done since, and one that is not done, do not."""
        self.three()
        self.w.cfg["status"] = 400
        R = self.start([(self.w, "writer")])
        view = lambda r, i: next(x for x in r.state()["jobs"] if x["id"] == i)["zipped"]
        j = self.go(pack([chat(1, "writer")]))
        path = os.path.join(j["dir"], "state.json")
        st = json.loads(read(path))
        for ended, state, want in ((jr.ZIPS_NOTED - 60, "done", True), (jr.ZIPS_NOTED + 60, "done", False),
                                   (None, "done", True), (jr.ZIPS_NOTED - 60, "cancelled", False)):
            with open(path, "w", encoding="utf-8") as fh:
                json.dump(dict(st, ended=ended, state=state, zipped=None), fh)
            R2 = runner(cfg_with([(self.w.url, "writer")]))
            R2.load_folder()
            self.assertEqual(view(R2, j["id"]), want, (ended, state))
            if ended == jr.ZIPS_NOTED - 60 and state == "done":      # a Retry's results are new: it starts over
                self.w.cfg["status"] = 200
                R2.act(j["id"], "retry")
                self.assertTrue(finish(R2, R2.jobs[j["id"]]))
                self.assertFalse(view(R2, j["id"]))
            R2.quit()

    def test_failed_and_skipped_go_again_and_their_new_results_replace_the_old(self):
        self.three()
        self.w.cfg["status"] = 400                          # the writer refuses at first: its tasks fail
        R = self.start([(self.w, "writer"), (self.s, "scribe"), (self.d, "judge")])
        raw = pack([chat(1, "writer"), chat(2, "writer"), chat(3, "scribe"), chat(4, "judge")])
        j = self.go(raw)
        c = R.counts(j)
        self.assertEqual((c["done"], c["failed"], c["skipped"]), (1, 2, 1))    # c4: its server is a decision model
        self.assertEqual(R.retry_count(j), 3)
        job = next(x for x in R.state()["jobs"] if x["id"] == j["id"])
        self.assertEqual((job["retry"], job["again"], job["editable"]), (3, True, True))   # the picker, for a Retry
        n_scribe, n_writer = len(self.s.requests), len(self.w.requests)
        self.w.cfg["status"] = 200
        r = R.act(j["id"], "retry")
        self.assertEqual((r["sent"], r["again"], r["moved"], r["left"]), (3, 3, 0, 0))
        self.assertEqual(j["state"], "running")
        self.assertTrue(finish(R, j))
        c = R.counts(j)
        self.assertEqual((len(j["runs"]), c["done"], c["failed"], c["skipped"]), (4, 3, 0, 1))
        self.assertEqual(len(self.s.requests), n_scribe)                       # a done run is never sent again
        self.assertEqual(len(self.w.requests), n_writer + 2)
        lines, summ = self.one_each(j)
        self.assertTrue(all(x["ok"] for x in lines))
        self.assertEqual((summ["counts"]["done"], summ["retries"]), (3, 1))
        self.assertNotIn("retried", json.dumps(summ))                          # how many times, never when
        job = next(x for x in R.state()["jobs"] if x["id"] == j["id"])
        self.assertEqual((job["retries"], job["retry"], job["state"]), (1, 1, "done"))
        self.assertIn("3 sent again", job["retryWords"])
        self.assertIsInstance(job["retried"], float)
        self.assertIn("retried: 3 sent again", read(os.path.join(j["dir"], "run.log")))
        pays = [json.loads(x) for x in read(os.path.join(j["dir"], "payloads.jsonl")).splitlines()]
        self.assertEqual(len([p for p in pays if p["id"] in ("c1", "c2")]), 4)    # the payload log keeps both sends
        with self.assertRaises(jr.Bad):                   # Retry only once it has stopped or finished
            j["state"] = "running"
            R.act(j["id"], "retry")
        j["state"] = "done"

    def test_a_changed_pick_routes_the_retry_elsewhere(self):
        self.three()
        self.s.cfg["status"] = 400                          # the scribe fails its tasks
        R = self.start([(self.w, "writer"), (self.s, "scribe"), (self.d, "judge")])
        j = self.go(pack([chat(1, "scribe"), chat(2, "scribe"), chat(3, "writer")]))
        self.assertEqual(R.counts(j)["failed"], 2)
        n_writer = len(self.w.requests)
        R.route(j["id"], "chat", [self.key(self.w)])        # after the finish: kept for the Retry, nothing sent
        self.assertEqual((j["state"], len(self.w.requests)), ("done", n_writer))
        line = {x["task"]: x for x in R.routes_view(j)}["chat"]
        self.assertEqual(([v["name"] for v in line["servers"]], line["picked"]), (["writer"], True))
        r = R.act(j["id"], "retry")
        self.assertEqual((r["again"], r["moved"], r["left"]), (0, 2, 0))
        self.assertTrue(finish(R, j))
        self.assertEqual(sorted((r["id"], r["server"], r["state"]) for r in j["runs"]),
                         [("c1", "writer", "done"), ("c2", "writer", "done"), ("c3", "writer", "done")])
        self.assertEqual(len(self.w.requests), n_writer + 2)  # c3 was done there: not sent again
        lines, _ = self.one_each(j)
        self.assertEqual({x["server"] for x in lines}, {"writer"})              # scribe's failed lines are gone

    def test_a_run_whose_only_server_is_unticked_waits(self):
        self.three()
        self.s.cfg["status"] = 400
        R = self.start([(self.w, "writer"), (self.s, "scribe"), (self.d, "judge")])
        j = self.go(pack([chat(1, "scribe"), chat(2, "writer")]))
        R.route(j["id"], "chat", [])                        # no server ticked for chat tasks
        R.act(j["id"], "retry")
        r1 = next(r for r in j["runs"] if r["id"] == "c1")
        self.assertEqual((r1["state"], r1["key"], r1["hold"]), ("queued", None, "no text server is picked"))
        line = {x["task"]: x for x in R.routes_view(j)}["chat"]
        self.assertEqual((line["servers"], line["wait"]), ([], "no text server is picked"))
        time.sleep(0.5)
        self.assertEqual((j["state"], r1["state"]), ("running", "queued"))      # it waits, as 1.5's routing does
        self.assertTrue(R.pickable(j))
        R.route(j["id"], "chat", [self.key(self.w)])        # while it runs: its waiting run goes to the writer
        self.assertTrue(finish(R, j))
        self.assertEqual(sorted((r["id"], r["server"], r["state"]) for r in j["runs"]),
                         [("c1", "writer", "done"), ("c2", "writer", "done")])
        self.one_each(j)

    def test_stop_during_a_retry_and_remove_after_it(self):
        self.three()
        self.w.cfg["status"] = 400
        R = self.start([(self.w, "writer"), (self.s, "scribe"), (self.d, "judge")])
        j = self.go(pack([chat(i, "writer") for i in range(1, 7)] + [chat(7, "scribe")]))
        self.assertEqual(R.counts(j)["failed"], 6)
        self.w.cfg.update(status=200, delay=0.15)
        R.act(j["id"], "retry")
        self.assertTrue(wait(lambda: R.counts(j)["done"] >= 2, 15))
        R.act(j["id"], "cancel")                            # Stop, as the page's button
        self.assertTrue(finish(R, j))
        c = R.counts(j)
        self.assertEqual(j["state"], "cancelled")
        self.assertEqual(c["done"] + c["skipped"] + c["failed"], 7)
        self.assertGreater(c["skipped"], 0)
        self.assertEqual(R.retry_count(j), c["skipped"] + c["failed"])        # and it can be retried again
        self.one_each(j)
        R.act(j["id"], "remove")                            # Remove after a retry: off the page, its folder kept
        self.assertTrue(j["removed"])
        self.assertNotIn(j["id"], R.order)
        before = read(os.path.join(j["dir"], "results.jsonl"))
        R.quit()
        R2 = self.R = runner(cfg_with([(self.w.url, "writer"), (self.s.url, "scribe"), (self.d.url, "judge")]))
        R2.load_folder()
        j2 = R2.jobs[j["id"]]
        self.assertTrue(j2["removed"])
        self.assertNotIn(j["id"], R2.order)
        self.assertEqual(sorted((r["id"], r["state"]) for r in j2["runs"]), sorted((r["id"], r["state"]) for r in j["runs"]))
        self.assertEqual(read(os.path.join(j["dir"], "results.jsonl")), before)
        j3, again = R2.add("t.jobpack.json", pack([chat(i, "writer") for i in range(1, 7)] + [chat(7, "scribe")]))
        self.assertEqual((j3["id"], again, j3["removed"]), (j["id"], True, False))    # the file again: it is back

    def test_retry_after_a_restart_reads_the_jobpack_kept_in_its_folder(self):
        self.three()
        self.w.cfg["status"] = 400
        servers = [(self.w.url, "writer"), (self.s.url, "scribe"), (self.d.url, "judge")]
        R = self.start([(self.w, "writer"), (self.s, "scribe"), (self.d, "judge")])
        j = self.go(pack([chat(1, "writer"), chat(2, "scribe")]))
        R.quit()
        R2 = self.R = runner(cfg_with(servers))             # nothing of the job in memory: only its folder
        R2.load_folder()
        j2 = R2.jobs[j["id"]]
        self.assertEqual((j2["state"], R2.retry_count(j2)), ("done", 1))
        kept = os.path.join(j2["dir"], "jobpack.json")
        raw = read(kept, "rb")
        os.remove(kept)                                     # its file gone from its folder too: Retry says so
        with self.assertRaises(jr.Bad) as e:
            R2.act(j2["id"], "retry")
        self.assertIn("its jobpack.json is not in its folder any more", str(e.exception))
        self.assertEqual((j2["state"], R2.retry_count(j2)), ("done", 1))     # and nothing changed
        with open(kept, "wb") as fh:
            fh.write(raw)
        self.w.cfg["status"] = 200
        R2.act(j2["id"], "retry")
        self.assertTrue(finish(R2, j2))
        self.assertEqual(R2.counts(j2)["done"], 2)
        self.one_each(j2)
        st = json.loads(read(os.path.join(j2["dir"], "state.json")))
        self.assertEqual((st["id"], len(st["retried"])), (j["id"], 1))

    def test_a_job_made_by_14_is_retried(self):
        """A folder as 1.4 left it (its state.json without kinds, picks or an id; its result lines without a kind): a
        "*" job across two text servers and a decision server, stopped - the decision server's runs failed or skipped,
        and two of the scribe's failed. Loaded by 1.5.1, the decision server is out of its plan at once; Retry sends
        the scribe's two again and the decision server's runs leave the job."""
        self.three()
        out = os.path.join(jr.HERE, "out")
        d = os.path.join(out, "old-star 2026-11-28 1400")
        os.makedirs(d)
        raw = pack([chat(i) for i in range(1, 5)], server="*", name="old-star")
        sha = jr.hashlib.sha256(raw).hexdigest()
        with open(os.path.join(d, "jobpack.json"), "wb") as fh:
            fh.write(raw)
        targets = [{"server": n, "key": self.key(f), "vision": False} for f, n in
                   ((self.w, "writer"), (self.s, "scribe"), (self.d, "judge"))]
        with open(os.path.join(d, "state.json"), "w") as fh:
            json.dump({"name": "old-star", "title": "old-star 2026-11-28 1400", "file": "old-star.jobpack.json",
                       "sha": sha, "state": "cancelled", "removed": False, "created": 1.0, "started": 2.0,
                       "ended": 3.0, "description": "", "kind": "", "targets": targets, "checked": None,
                       "cloud": {"requests": 0, "usd": 0.0, "costed": 0}}, fh)

        def line(i, server, ok, err=""):
            o = {"item": i, "id": "c%d" % i, "run": 1, "ok": ok, "server": server, "model": "example-12b.Q4_K_M.gguf",
                 "reply": "Hello there." if ok else "", "finish_reason": "stop" if ok else None, "usage": {},
                 "timings": {}, "first_token_s": 0.1, "total_s": 0.2, "params": {"max_tokens": 512}}
            if err:
                o["error"] = err
            return json.dumps(o)
        rows = [line(i, "writer", True) for i in range(1, 5)] + [line(1, "scribe", True), line(2, "scribe", True)]
        rows += [line(3, "scribe", False, "the server said 500: the model is loading"),
                 line(4, "scribe", False, "the server said 500: the model is loading"),
                 line(1, "judge", False, "the server said 500: " + "This model is a decision model without text "
                      "generation, use /v1/systemone")]
        with open(os.path.join(d, "results.jsonl"), "w") as fh:
            fh.write("\n".join(rows) + "\n")
        R2 = self.R = runner(cfg_with([(self.w.url, "writer"), (self.s.url, "scribe"), (self.d.url, "judge")]))
        R2.load_folder()
        j = R2.jobs[sha[:12]]
        c = R2.counts(j)
        self.assertEqual((len(j["runs"]), c["done"], c["failed"], c["skipped"]), (12, 6, 3, 3))
        R2.refresh_jobs()                                   # the judge's kind, known: out of the "*" plan
        self.assertTrue(all(r.get("off") for r in j["runs"] if r["server"] == "judge"))
        line_ = {x["task"]: x for x in R2.routes_view(j)}["chat"]
        self.assertEqual(([v["name"] for v in line_["servers"]], line_["off"]), (["writer", "scribe"], ["judge"]))
        st = json.loads(read(os.path.join(d, "state.json")))
        self.assertEqual({t["server"]: t["kind"] for t in st["targets"]}["judge"], "decision")
        n_writer = len(self.w.requests)
        r = R2.act(j["id"], "retry")
        self.assertEqual((r["again"], r["moved"], r["left"]), (2, 0, 4))
        self.assertTrue(finish(R2, j))
        c = R2.counts(j)
        self.assertEqual((len(j["runs"]), c["done"], c["failed"], c["skipped"]), (8, 8, 0, 0))
        self.assertEqual((len(self.w.requests), len(self.s.requests), self.d.requests), (n_writer, 2, []))
        lines, summ = self.one_each(j)
        self.assertEqual((len(lines), summ["runs"], summ["retries"]), (8, 8, 1))
        self.assertIn("4 left the job", j["retry_words"])

    @unittest.skipUnless(os.environ.get("JR_OLD_TOOL"), "JR_OLD_TOOL (1.4's llm_jobrunner.py)")
    def test_a_job_made_by_14_itself_is_retried(self):
        """1.4 itself runs a "*" job across a text server and a decision server (its chat requests there fail), and
        is stopped; 1.5.1 loads its folder and retries it: the decision server's runs leave the job."""
        spec = importlib.util.spec_from_file_location("jr14", os.environ["JR_OLD_TOOL"])
        old = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(old)
        self.assertEqual(old.VERSION, "1.4")
        self.three()
        old.set_home(jr.HERE)
        old.CONNECT_S, old.PROBE_S, old.TICK_S, old.RETRY_S, old.BUSY_S = 2, 1, 0.2, (0.05, 0.05, 0.05), 0.1
        servers = [(self.w.url, "writer"), (self.d.url, "judge")]
        o = old.Runner(old.settings_check({"servers": [{"url": u, "name": n} for u, n in servers],
                                           "output_dir": os.path.join(jr.HERE, "out")}))
        for k in list(o.srv):
            o.probe(k)
        import threading
        threading.Thread(target=o.monitor, daemon=True).start()
        raw = pack([chat(i) for i in range(1, 4)], server="*", name="from-14")
        oj, _ = o.add("from-14.jobpack.json", raw)
        o.act(oj["id"], "start")
        self.assertTrue(finish(o, oj, 60))
        self.assertEqual({(r["server"], r["state"]) for r in oj["runs"]}, {("writer", "done"), ("judge", "failed")})
        o.quit()
        R = self.R = runner(cfg_with(servers))
        R.load_folder()
        j = R.jobs[oj["id"]]
        R.refresh_jobs()
        self.assertTrue(all(r.get("off") for r in j["runs"] if r["server"] == "judge"))
        n = R.retry_count(j)
        self.assertGreater(n, 0)
        r = R.act(j["id"], "retry")
        self.assertEqual(r["left"], n)
        self.assertTrue(finish(R, j))
        self.assertEqual({(r["server"], r["state"]) for r in j["runs"]}, {("writer", "done")})
        self.one_each(j)


class RunAgain(Base):
    def test_a_new_job_from_the_same_file_with_its_picks(self):
        self.three()
        R = self.start([(self.w, "writer"), (self.s, "scribe"), (self.d, "judge")])
        raw = pack([chat(1), chat(2), dict(DECIDE, id="d1")], server="*")
        j, _ = R.add("m.jobpack.json", raw)
        R.route(j["id"], "chat", [self.key(self.s)])        # picked before Start: scribe alone
        self.go_on(j)
        before = read(os.path.join(j["dir"], "results.jsonl"))
        with self.assertRaises(jr.Bad):
            R.act(j["id"], "retry")                         # nothing failed or skipped
        r = R.act(j["id"], "again")
        n = R.jobs[r["id"]]
        self.assertEqual(r["id"], j["id"] + "-2")
        self.assertNotEqual(n["dir"], j["dir"])
        self.assertEqual(n["state"], "running")
        self.assertEqual([p["server"] for p in n["picks"]["chat"]], ["scribe"])
        self.assertTrue(finish(R, n))
        self.assertEqual(sorted((r["kind"], r["server"], r["state"]) for r in n["runs"]),
                         [("chat", "scribe", "done")] * 2 + [("systemone", "judge", "done")])
        self.assertEqual(read(os.path.join(j["dir"], "results.jsonl")), before)  # the old job as it was
        self.assertEqual((j["state"], R.counts(j)["done"]), ("done", 3))
        self.assertIn("a new run of the file of", read(os.path.join(n["dir"], "run.log")))
        again, _ = R.add("m.jobpack.json", raw)             # the file dropped again: the newest job of it
        self.assertEqual(again["id"], n["id"])
        R.quit()
        R2 = self.R = runner(cfg_with([(self.w.url, "writer"), (self.s.url, "scribe"), (self.d.url, "judge")]))
        R2.load_folder()                                    # both come back, each with its own id
        self.assertEqual(sorted(x for x in R2.jobs), sorted([j["id"], n["id"]]))
        self.assertEqual(R2.counts(R2.jobs[n["id"]])["done"], 3)


class Picker(Base):
    def test_a_change_while_it_runs_moves_its_runs_not_yet_sent(self):
        self.three()
        self.w.cfg["delay"] = 0.05
        R = self.start([(self.w, "writer"), (self.s, "scribe"), (self.d, "judge")])
        j, _ = R.add("p.jobpack.json", pack([chat(i, "writer") for i in range(1, 9)]))
        R.act(j["id"], "start")
        self.assertTrue(wait(lambda: R.counts(j)["done"] >= 2, 15))
        self.assertTrue(next(x for x in R.state()["jobs"] if x["id"] == j["id"])["editable"])
        R.route(j["id"], "chat", [self.key(self.s)])
        self.assertTrue(finish(R, j))
        by = {}
        for r in j["runs"]:
            by.setdefault(r["id"], []).append((r["server"], r["state"]))
        self.assertEqual(sorted(by), ["c%d" % i for i in range(1, 9)])
        self.assertTrue(all(len(v) == 1 and v[0][1] == "done" for v in by.values()), by)   # each task once
        self.assertGreaterEqual(sum(1 for v in by.values() if v[0][0] == "scribe"), 4)
        self.assertEqual(len(self.w.requests) + len(self.s.requests), 8)
        self.assertIn("its servers: Chat tasks: scribe", read(os.path.join(j["dir"], "run.log")))

    def test_its_last_moments_and_a_check_are_locked(self):
        self.three()
        self.w.cfg["delay"] = 0.3
        R = self.start([(self.w, "writer"), (self.s, "scribe"), (self.d, "judge")])
        j, _ = R.add("p.jobpack.json", pack([chat(1, "writer")]))
        R.act(j["id"], "start")
        self.assertTrue(wait(lambda: j["runs"][0]["state"] == "running"))
        with self.assertRaises(jr.Bad) as e:                # its last run under way: nothing is left to route
            R.route(j["id"], "chat", [self.key(self.s)])
        self.assertEqual(str(e.exception), "its last runs are under way: nothing is left to route")
        self.assertTrue(finish(R, j))
        k = R.check_servers()
        self.assertFalse(R.pickable(k))


class Kinds(Base):
    def test_a_kind_found_after_start_leaves_its_star_runs_out(self):
        """The judge is taken as Text at first (its look says neither); the job starts with Pause while I play on,
        so nothing is sent; Check servers' look then finds it a decision server: its "*" chat runs leave the job at
        once, never sent and never counted, and the line no longer lists it."""
        self.three(props_says=False, look_status=500)
        R = self.start([(self.w, "writer"), (self.s, "scribe"), (self.d, "judge")])
        self.assertEqual(R.kind_of(self.key(self.d)), ("text", "none"))
        R.set_play(True)
        j, _ = R.add("s.jobpack.json", pack([chat(i) for i in range(1, 4)], server="*"))
        R.act(j["id"], "start")
        self.assertEqual(len([r for r in j["runs"] if r["server"] == "judge"]), 3)
        self.d.cfg["look_status"] = None
        R.detect_now()                                      # as Check servers looks
        self.assertEqual(R.kind_of(self.key(self.d)), ("decision", "route"))
        self.assertEqual([r for r in j["runs"] if r["server"] == "judge"], [])
        self.assertEqual(len(j["runs"]), 6)
        line = {x["task"]: x for x in R.routes_view(j)}["chat"]
        self.assertEqual([(v["name"], v["warn"]) for v in line["servers"]], [("writer", False), ("scribe", False)])
        self.assertEqual({t["server"]: t["kind"] for t in j["targets"]}["judge"], "decision")
        R.set_play(False)
        self.assertTrue(finish(R, j))
        self.assertEqual((R.counts(j)["done"], self.d.requests), (6, []))
        self.assertIn("3 chat tasks left the job, never sent: judge is a decision model", read(os.path.join(j["dir"], "run.log")))

    def test_a_picked_server_of_the_other_kind_keeps_its_warning_and_its_runs(self):
        self.three()
        R = self.start([(self.w, "writer"), (self.s, "scribe"), (self.d, "judge")])
        j, _ = R.add("s.jobpack.json", pack([chat(1)], server="*"))
        R.route(j["id"], "chat", [self.key(self.w), self.key(self.d)])
        line = {x["task"]: x for x in R.routes_view(j)}["chat"]
        self.assertEqual([(v["name"], v["warn"]) for v in line["servers"]], [("writer", False), ("judge", True)])
        self.go_on(j)
        self.assertEqual(sorted((r["server"], r["state"]) for r in j["runs"]), [("judge", "skipped"), ("writer", "done")])
        line = {x["task"]: x for x in R.routes_view(j)}["chat"]
        self.assertEqual([(v["name"], v["warn"]) for v in line["servers"]], [("writer", False), ("judge", True)])


class RunningNow(Base):
    def test_a_log_of_recent_runs_in_memory_only(self):
        self.three()
        self.s.cfg["status"] = 400
        R = self.start([(self.w, "writer"), (self.s, "scribe"), (self.d, "judge")])
        old = jr.RUNLOG_MAX
        jr.RUNLOG_MAX = 5
        try:
            self.go(pack([chat(i, "writer") for i in range(1, 4)]), "a.jobpack.json")
            j = self.go(pack([chat(6, "scribe"), chat(7, "judge"), dict(DECIDE, id="d1", server="judge")]), "b.jobpack.json")
        finally:
            jr.RUNLOG_MAX = old
        v = R.runlog_view(0)
        self.assertEqual(len(v["log"]), 5)                  # the newest, bounded
        self.assertEqual(v["first"], v["log"][0]["n"])
        by = {e["id"]: e for e in v["log"]}
        self.assertEqual((by["c6"]["state"], by["c6"]["server"], by["c6"]["kind"]), ("failed", "scribe", "chat"))
        self.assertIn("the server said 400", by["c6"]["why"])
        self.assertEqual((by["c7"]["state"], by["c7"]["why"]), ("skipped", jr.WRONG_SERVER["chat"]))
        self.assertEqual((by["d1"]["state"], by["d1"]["kind"], by["d1"]["jname"]), ("done", "systemone", j["title"]))
        self.assertEqual(sorted(R.runlog_r), [e["n"] for e in v["log"]])      # and their runs, no more of them
        self.assertIsInstance(by["d1"]["total"], float)
        self.assertEqual(R.runlog_view(v["v"])["log"], [])  # nothing new since
        blob = json.dumps(v)
        for bad in ("127.0.0.1", str(self.w.port), str(self.s.port), "hello", "C:/models", jr.HERE):
            self.assertNotIn(bad, blob)                     # no address, no prompt, no path
        wait(lambda: not any(n.endswith(".tmp") for n in os.listdir(j["dir"])), 5)     # its state under way to disk
        self.assertEqual(sorted(os.listdir(j["dir"])), ["jobpack.json", "payloads.jsonl", "results.jsonl", "run.log",
                                                       "state.json"])         # nothing of the log is written

    def test_each_run_keeps_its_reply_and_its_figures(self):
        """1.12: a run's box holds its reply on one line, the tokens read anew and written, their speeds and what the
        server had kept of the prompt; the kept ones only where both of the prompt's counts came; its payloads open
        from it, also after its jobpack's runs were made again, and not once it has left."""
        self.three()
        R = self.start([(self.w, "writer"), (self.s, "scribe"), (self.d, "judge")])
        j = self.go(pack([chat(1, "writer"), dict(DECIDE, id="d1", server="judge")]))
        by = {e["id"]: e for e in R.runlog_view(0)["log"]}
        res = next(r for r in j["runs"] if r["id"] == "c1")["res"]
        e = by["c1"]
        self.assertEqual(e["text"], " ".join(res["reply"].split()))
        self.assertTrue(e["text"])
        self.assertEqual((e["cut"], e["wrote"]), (False, res["usage"]["completion_tokens"]))
        self.assertGreaterEqual(e["end"], e["at"])
        d = next(r for r in j["runs"] if r["id"] == "d1")["res"]
        self.assertEqual(by["d1"]["text"], jr.so_words(d["answers"]))
        for r in ("c1", "d1"):
            at = R.runlog_run(by[r]["n"])
            self.assertEqual((at["id"], j["runs"][at["n"]]["id"]), (j["id"], r))
        with R.lock:
            R._set_runs(j, [r for r in j["runs"] if r["id"] == "d1"])
        self.assertEqual(R.runlog_run(by["d1"]["n"]), {"id": j["id"], "n": 0})
        for n in (by["c1"]["n"], 0, 999):
            with self.assertRaises(jr.Bad):
                R.runlog_run(n)

        def shown(**res):
            x = {}
            R.runlog_reply(x, {"kind": "chat"}, res)
            return x
        x = shown(reply="One\n\n two ", usage={"prompt_tokens": 1182, "completion_tokens": 31, "total_tokens": 1213},
                  timings={"prompt_n": 7, "prompt_per_second": 114.6})
        self.assertEqual(x, {"read": 7, "wrote": 31, "ptps": 115, "cached": 1175, "of": 1182, "text": "One two", "cut": False})
        x = shown(reply="", usage={"prompt_tokens": 40}, timings={"prompt_n": 40})        # the server's own count alone
        self.assertEqual((x["read"], x.get("cached"), x["text"]), (40, None, ""))
        x = shown(reply=None, usage={"prompt_tokens": 5, "total_tokens": 9}, timings={"prompt_n": 9, "prompt_per_second": True})
        self.assertEqual((x["read"], x["ptps"], x.get("cached")), (9, None, None))
        x = shown(reply="lantern " * 3000)
        self.assertEqual((len(x["text"]), x["cut"], x["read"]), (jr.RUNLOG_TEXT, True, None))

    def test_a_running_jobs_tables_follow_its_newest_done_run(self):
        """1.12: of what each server ended last, the row furthest down; a server that has ended nothing for a while no
        longer counts; nothing once the job no longer runs, and a new start looks at what ends from there on."""
        self.three()
        R = self.start([(self.w, "writer"), (self.s, "scribe")])
        j = self.go(pack([chat(i) for i in range(1, 6)], server="*"))
        runs, now = j["runs"], time.time()
        self.assertEqual(set(j["fins"]), {self.key(self.w), self.key(self.s)})
        self.assertIsNone(R.newest_done(j))                  # done: nothing to follow
        self.assertIsNone(R.detail(j["id"], 0)["last"])
        with R.lock:
            j["state"] = "running"
            j["fins"] = {"a": (now, runs[2]), "b": (now - 5, runs[7])}
            self.assertEqual(R.newest_done(j), 7)
            j["fins"]["b"] = (now - jr.NEWEST_S - 1, runs[7])
            self.assertEqual(R.newest_done(j), 2)
            j["fins"]["a"] = (now, dict(runs[2]))             # a run that left the job
            self.assertIsNone(R.newest_done(j))
            j["state"] = "paused"
            R.go(j)
            self.assertEqual((j["state"], j.get("fins")), ("running", None))
            self.assertIsNone(R.newest_done(j))
            j["state"] = "done"

    def test_the_page_reads_it_with_what_streams_now(self):
        servers = self.three()
        self.h.write_settings({"servers": [{"url": f.url, "name": n} for f, n in servers],
                               "output_dir": os.path.join(jr.HERE, "out")})
        self.app = A = LiveApp(self.h)
        st, b = A.post("/api/drop", {"name": "r.jobpack.json", "data": base64.b64encode(pack([chat(1, "writer")])).decode()})
        A.post("/api/act", {"id": b["id"], "what": "start"})
        self.assertTrue(finish(A.R, A.R.jobs[b["id"]]))
        st, v = A.get("/api/live?since=0")
        self.assertEqual(st, 200)
        self.assertEqual(set(v), {"log", "first", "v", "live"})
        self.assertEqual([(e["id"], e["state"], e["server"]) for e in v["log"]], [("c1", "done", "writer")])
        st, v2 = A.get("/api/live?since=%d" % v["v"])
        self.assertEqual(v2["log"], [])
        self.assertEqual(A.get("/api/line?n=%d" % v["log"][0]["n"]), (200, {"id": b["id"], "n": 0}))      # 1.12
        self.assertEqual(A.get("/api/line?n=99")[0], 400)
        st, r = A.post("/api/act", {"id": b["id"], "what": "again"})
        self.assertEqual(st, 200, r)
        self.assertTrue(finish(A.R, A.R.jobs[r["id"]]))
        st, v3 = A.get("/api/live?since=%d" % v["v"])
        self.assertEqual([(e["id"], e["jname"]) for e in v3["log"]], [("c1", A.R.jobs[r["id"]]["title"])])
        st, x = A.post("/api/route", {"id": r["id"], "task": "chat", "back": True})
        self.assertEqual((st, x["error"]), (400, "it is done, with nothing to retry: its servers are set"))


if __name__ == "__main__":
    unittest.main()
