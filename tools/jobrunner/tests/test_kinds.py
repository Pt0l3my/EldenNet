"""1.5's text and decision models, against stand-in servers of the tests' own: a text llama-server (/props,
/v1/models, /v1/chat/completions, and a /v1/systemone that answers 404 or "not a decision model") and a decision one
(its /props naming a decision type, or saying nothing of it; /v1/systemone answering in System One's reference shape;
its chat route answering a decision model's error). A server's kind by each signal and the card's switch over them; a
mixed jobpack routed by kind, named or "*"; the job card's lines and pickers, a changed pick honoured; the decision
model's error at run time marking its server Decision and skipping, not failing; System One items checked, a
malformed one refused with its reason; the results naming each run's kind, with nothing local in them; a cloud decision
model through its provider's System One route; and old jobpacks loading and running as before."""
import importlib.util
import io
import json
import os
import threading
import unittest
import zipfile

from _harness import KEY, Fake, Home, LiveApp, cfg_with, cloud, finish, jr, provider, read, runner, wait

CHOICE = {"type": "choice", "instructions": "Which team should take `ticket`?",
          "criteria": {"shipping": "Parcels.", "billing": "Charges.", "accounts": "Sign-in."}}
SCORE = {"type": "score", "instructions": "How upset is the writer?", "criteria": ["Calm.", "Annoyed.", "Angry."]}
NOUL = {"type": "noul", "instructions": "Does `ticket` ask for money back?"}
DECIDE = {"id": "d1", "kind": "systemone", "state": {"ticket": "The jar came broken; please send another."},
          "questions": {"team": CHOICE, "mood": SCORE, "refund": NOUL}}


def mixed(server=None, n_chat=2, n_dec=2, **head):
    """A jobpack of chat and decision tasks: server None names each item's (writer for chat, judge for decision)."""
    items = [dict({"id": "c%d" % i, "prompt": "hello %d" % i}, **({"server": "writer"} if server is None else {}))
             for i in range(1, n_chat + 1)]
    items += [dict(DECIDE, id="d%d" % i, **({"server": "judge"} if server is None else {})) for i in range(1, n_dec + 1)]
    h = {"format": "jobpack/1", "name": "mixed", "items": items}
    if server is not None:
        h["server"] = server
    h.update(head)
    return json.dumps(h).encode()


class Base(unittest.TestCase):
    def setUp(self):
        self.h = Home()
        self.fakes, self.R, self.app = [], None, None

    def tearDown(self):
        if self.app:
            self.app.close()
        if self.R:
            self.R.quit()
        for f in self.fakes:
            f.stop()
        self.h.cleanup()

    def fake(self, **kw):
        f = Fake(**kw)
        self.fakes.append(f)
        return f

    def three(self, **dec):
        """Two text servers and a decision one: writer, scribe and judge."""
        self.w = self.fake(alias="writer")
        self.s = self.fake(alias="scribe", model="scribe.gguf")
        self.d = self.fake(alias="judge", model="judge.gguf", **dict({"decision": True}, **dec))
        return [(self.w, "writer"), (self.s, "scribe"), (self.d, "judge")]

    def start(self, servers, **kw):
        self.R = runner(cfg_with([(f.url, n) for f, n in servers], **kw))
        return self.R

    def key(self, f):
        return "127.0.0.1:%d" % f.port

    def go(self, raw, fname="t.jobpack.json", t=20):
        j, _ = self.R.add(fname, raw)
        return self.go_on(j, t)

    def go_on(self, j, t=20):
        self.R.act(j["id"], "start")
        self.assertTrue(finish(self.R, j, t), [(r["id"], r["state"], r["error"]) for r in j["runs"]])
        return j

    def lines(self, j):
        return [json.loads(x) for x in read(os.path.join(j["dir"], "results.jsonl")).splitlines()]

    def zipped(self, j):
        data, _ = self.R.zip_bytes(j["id"])
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            return {n: z.read(n).decode("utf-8") for n in z.namelist()}


class Detection(Base):
    """Each signal, and the card's switch over them."""

    def test_props_names_a_decision_type(self):
        R = self.start(self.three())
        self.assertEqual(R.kind_of(self.key(self.d)), ("decision", "props"))
        self.assertEqual(self.d.so_requests, [])            # /props said so: no active look needed
        self.assertEqual(R.kind_of(self.key(self.w)), ("text", "route"))
        self.assertEqual(self.w.so_requests, [{}])           # the empty object, costing no generation: 404
        self.assertEqual(self.w.requests, [])                # and nothing generated anywhere
        log = read(jr.STARTLOG)
        self.assertIn("judge: a decision model (signal: its /props)", log)
        self.assertNotIn("example-d1", log.replace("example-d1-3b", ""))          # never a value of /props
        self.assertNotIn("C:/models", log)                                         # nor a path

    def test_the_active_look_alone(self):
        R = self.start(self.three(props_says=False))
        self.assertEqual(R.kind_of(self.key(self.d)), ("decision", "route"))
        self.assertEqual(self.d.so_requests, [{}])
        self.assertEqual(self.d.requests, [])
        self.assertIn("(signal: its answer to /v1/systemone)", read(jr.STARTLOG))

    def test_not_a_decision_model_is_text_and_an_answer_that_says_neither_is_text_by_default(self):
        a = self.fake(alias="writer", so_route="not")
        b = self.fake(alias="odd", look_status=500)
        R = self.start([(a, "writer"), (b, "odd")])
        self.assertEqual(R.kind_of(self.key(a)), ("text", "route"))
        self.assertEqual(R.kind_of(self.key(b)), ("text", "none"))
        self.assertTrue(R.kind_known(self.key(a)))
        self.assertFalse(R.kind_known(self.key(b)))

    def test_the_switch_wins_and_is_kept_for_its_server_and_model(self):
        self.three()
        self.h.write_settings({"servers": [{"url": f.url, "name": n} for f, n in
                                           ((self.w, "writer"), (self.s, "scribe"), (self.d, "judge"))],
                               "output_dir": os.path.join(jr.HERE, "out")})
        self.app = LiveApp(self.h)
        A = self.app
        R = A.R
        k = self.key(self.d)
        wait(lambda: R.srv[k].get("model") and R.kind_known(k))
        st, b = A.post("/api/kind", {"key": k, "kind": "text"})
        self.assertEqual((st, b["kind"]), (200, "text"))
        self.assertEqual(R.kind_of(k), ("text", "set"))
        s = json.loads(read(jr.CONFIG))
        self.assertEqual(s["kinds"], [{"server": k, "model": "judge.gguf", "kind": "text"}])
        card = next(x for x in A.get("/api/state")[1]["servers"] if x["key"] == k)
        self.assertEqual((card["mkind"], card["mkind_set"], card["mkind_by"]), ("text", "text", "set by you"))
        st, b = A.post("/api/kind", {"key": k, "kind": "sideways"})
        self.assertEqual(st, 400)
        st, b = A.post("/api/settings", dict(A.get("/api/settings")[1], autopause_min=5))   # Settings keeps it
        self.assertEqual(st, 200, b)
        self.assertEqual(json.loads(read(jr.CONFIG))["kinds"][0]["kind"], "text")
        with R.lock:                                       # another model loaded at that address: Auto again
            R.srv[k]["model"] = "example-other.gguf"
        self.assertEqual(R.switch_of(k), "auto")
        with R.lock:
            R.srv[k]["model"] = "judge.gguf"
        st, b = A.post("/api/kind", {"key": k, "kind": "auto"})
        self.assertEqual((st, b["kind"]), (200, "decision"))
        self.assertEqual(json.loads(read(jr.CONFIG))["kinds"], [])


class Routing(Base):
    def test_a_mixed_jobpack_by_its_names_with_answers_as_they_came(self):
        self.start(self.three())
        j = self.go(mixed())
        lines = self.lines(j)
        chat = [x for x in lines if x["kind"] == "chat"]
        dec = [x for x in lines if x["kind"] == "systemone"]
        self.assertEqual(([x["server"] for x in chat], [x["server"] for x in dec]), (["writer"] * 2, ["judge"] * 2))
        self.assertTrue(all(x["ok"] for x in lines))
        a = dec[0]["answers"]
        self.assertEqual(a["team"], {"type": "choice", "choice": "shipping", "confidence": 0.75,
                                     "probabilities": {"shipping": 0.84, "billing": 0.08, "accounts": 0.08}})
        self.assertEqual((a["mood"]["type"], a["mood"]["score"], a["mood"]["legend"]["2"]), ("score", 1.2, "Angry."))
        self.assertEqual(a["refund"], {"type": "noul", "noul": 0.91})
        self.assertIsInstance(dec[0]["total_s"], float)
        self.assertEqual(dec[0]["usage"], {"input_tokens": 120, "output_tokens": 9})
        self.assertEqual(dec[0]["state"], DECIDE["state"])                   # what was asked, as messages are kept
        self.assertEqual(dec[0]["model"], "judge.gguf")
        sent = [b for b in self.d.so_requests if b]
        self.assertEqual((len(sent), sent[0]["model"], set(sent[0])), (2, "judge", {"model", "state", "questions"}))
        self.assertEqual(self.d.requests, [])                                  # no chat request on the decision server
        z = self.zipped(j)
        summ = json.loads(z["summary.json"])
        self.assertEqual(summ["tasks"], {"chat": {"runs": 2, "done": 2, "servers": ["writer"]},
                                         "decision": {"runs": 2, "done": 2, "servers": ["judge"]}})
        blob = "".join(z.values()) + read(os.path.join(j["dir"], "run.log"))
        for bad in ("127.0.0.1", str(self.d.port), str(self.w.port), "C:/models", jr.HERE):
            self.assertNotIn(bad, blob)

    def test_star_across_both_kinds(self):
        R = self.start(self.three())
        j = self.go(mixed("*", n_chat=3, n_dec=2))
        by = {}
        for r in j["runs"]:
            by.setdefault((r["kind"], r["server"]), []).append(r["state"])
        self.assertEqual(by, {("chat", "writer"): ["done"] * 3, ("chat", "scribe"): ["done"] * 3,
                              ("systemone", "judge"): ["done"] * 2})
        self.assertEqual(self.d.requests, [])
        self.assertEqual([b for b in self.w.so_requests + self.s.so_requests if b], [])   # only the empty looks
        st = json.loads(read(os.path.join(j["dir"], "state.json")))
        self.assertEqual({t["server"]: t["kind"] for t in st["targets"]}, {"writer": "text", "scribe": "text",
                                                                           "judge": "decision"})
        R.quit()                                          # a restart makes the same runs from what was kept
        R2 = self.R = runner(cfg_with([(f.url, n) for f, n in ((self.w, "writer"), (self.s, "scribe"), (self.d, "judge"))]))
        R2.load_folder()
        j2 = R2.jobs[j["id"]]
        self.assertEqual(sorted((r["kind"], r["server"], r["state"]) for r in j2["runs"]),
                         sorted((r["kind"], r["server"], r["state"]) for r in j["runs"]))
        self.assertEqual(j2["runs"][-1]["res"]["answers"]["refund"]["noul"], 0.91)

    def test_the_mixed_sample(self):
        root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
        self.start(self.three())
        j = self.go(read(os.path.join(root, "samples", "sample-mixed.jobpack.json"), "rb"), "sample-mixed.jobpack.json")
        self.assertEqual(sorted((r["kind"], r["server"], r["state"]) for r in j["runs"]),
                         [("chat", "scribe", "done")] * 3 + [("chat", "writer", "done")] * 3
                         + [("systemone", "judge", "done")] * 2)
        self.assertEqual(j["warnings"], [])

    def test_a_named_server_of_the_wrong_kind_is_a_warning_on_the_card(self):
        R = self.start(self.three())
        raw = json.dumps({"format": "jobpack/1", "name": "w", "items": [
            {"id": "c1", "server": "judge", "prompt": "hi"}, dict(DECIDE, server="writer")]}).encode()
        j, _ = R.add("w.jobpack.json", raw)
        lines = {x["task"]: x for x in R.routes_view(j)}
        self.assertEqual([(v["name"], v["kind"], v["warn"]) for v in lines["chat"]["servers"]], [("judge", "decision", True)])
        self.assertEqual([(v["name"], v["kind"], v["warn"]) for v in lines["systemone"]["servers"]], [("writer", "text", True)])
        self.assertTrue(all(r["state"] == "queued" for r in j["runs"]))      # not refused silently: it may run
        R.act(j["id"], "start")
        self.assertTrue(finish(R, j))
        self.assertEqual(sorted((r["id"], r["state"]) for r in j["runs"]), [("c1", "skipped"), ("d1", "skipped")])
        self.assertEqual({r["id"]: r["error"] for r in j["runs"]}, {"c1": jr.WRONG_SERVER["chat"],
                                                                     "d1": jr.WRONG_SERVER["systemone"]})

    def test_no_decision_server_up_its_tasks_wait_and_go_when_one_is(self):
        w = self.fake(alias="writer")
        d = self.fake(alias="judge", model="judge.gguf", decision=True)
        dport = d.port
        d.stop()
        R = self.start([(w, "writer")])
        j, _ = R.add("m.jobpack.json", mixed("*", n_chat=1, n_dec=2))
        lines = {x["task"]: x for x in R.routes_view(j)}
        self.assertEqual(lines["systemone"]["wait"], "no decision server is up")
        self.assertEqual(lines["systemone"]["servers"], [])
        R.act(j["id"], "start")
        self.assertTrue(wait(lambda: j["runs"][0]["state"] == "done"))
        self.assertEqual([r["state"] for r in j["runs"] if r["kind"] == "systemone"], ["queued", "queued"])
        d2 = self.fake(alias="judge", model="judge.gguf", decision=True, port=dport)
        with R.lock:                                       # a decision server set in Settings comes up
            R.cfg = cfg_with([(w.url, "writer"), (d2.url, "judge")])
            R.sync_servers()
        self.assertTrue(finish(R, j, 20), [(r["id"], r["state"], r["hold"]) for r in j["runs"]])
        self.assertEqual(sorted((r["kind"], r["server"], r["state"]) for r in j["runs"]),
                         [("chat", "writer", "done"), ("systemone", "judge", "done"), ("systemone", "judge", "done")])


class Card(Base):
    """The job card's lines and pickers, through the page's own API."""

    def test_lines_and_a_changed_pick_honoured(self):
        servers = self.three()
        self.h.write_settings({"servers": [{"url": f.url, "name": n} for f, n in servers],
                               "output_dir": os.path.join(jr.HERE, "out")})
        self.app = A = LiveApp(self.h)
        R = A.R
        wait(lambda: all(R.kind_known(self.key(f)) for f, _ in servers))
        import base64
        st, b = A.post("/api/drop", {"name": "mix.jobpack.json", "data": base64.b64encode(mixed("*")).decode()})
        self.assertEqual(st, 200, b)
        job = next(x for x in A.get("/api/state")[1]["jobs"] if x["id"] == b["id"])
        self.assertTrue(job["editable"])
        lines = {x["task"]: x for x in job["routes"]}
        self.assertEqual((lines["chat"]["label"], [v["name"] for v in lines["chat"]["servers"]]),
                         ("Chat tasks", ["writer", "scribe"]))
        self.assertEqual((lines["systemone"]["label"], [v["name"] for v in lines["systemone"]["servers"]]),
                         ("Decision tasks", ["judge"]))
        self.assertFalse(lines["chat"]["picked"])
        st, r = A.post("/api/route", {"id": b["id"], "task": "chat", "keys": [self.key(self.s)]})   # scribe alone
        self.assertEqual(st, 200, r)
        job = next(x for x in A.get("/api/state")[1]["jobs"] if x["id"] == b["id"])
        lines = {x["task"]: x for x in job["routes"]}
        self.assertEqual(([v["name"] for v in lines["chat"]["servers"]], lines["chat"]["picked"]), (["scribe"], True))
        st, r = A.post("/api/route", {"id": b["id"], "task": "systemone", "keys": [self.key(self.d), self.key(self.w)]})
        self.assertEqual(st, 200, r)                      # a text server picked for decision tasks: allowed, flagged
        job = next(x for x in A.get("/api/state")[1]["jobs"] if x["id"] == b["id"])
        dl = {x["task"]: x for x in job["routes"]}["systemone"]
        self.assertEqual([(v["name"], v["warn"]) for v in dl["servers"]], [("judge", False), ("writer", True)])
        st, r = A.post("/api/route", {"id": b["id"], "task": "systemone", "keys": [self.key(self.d)]})
        self.assertEqual(st, 200)
        st, r = A.post("/api/act", {"id": b["id"], "what": "start"})
        self.assertEqual(st, 200, r)
        j = R.jobs[b["id"]]
        self.assertTrue(finish(R, j))
        self.assertEqual(sorted((r["kind"], r["server"], r["state"]) for r in j["runs"]),
                         [("chat", "scribe", "done")] * 2 + [("systemone", "judge", "done")] * 2)
        self.assertEqual((len(self.w.requests), len(self.s.requests)), (0, 2))       # the pick was honoured
        st, r = A.post("/api/route", {"id": b["id"], "task": "chat", "keys": [self.key(self.w)]})
        self.assertEqual((st, r["error"]), (400, "it is done, with nothing to retry: its servers are set"))   # 1.5.1
        st2 = json.loads(read(os.path.join(j["dir"], "state.json")))
        self.assertEqual([p["server"] for p in st2["picks"]["chat"]], ["scribe"])

    def test_a_kind_found_after_the_drop_routes_a_job_not_started(self):
        servers = self.three(props_says=False)
        R = self.start(servers)
        k = self.key(self.d)
        with R.lock:                                       # as if dropped before the judge's kind was known
            R.srv[k].update(ev={}, kind_said=None, info_at=0)
        j, _ = R.add("m.jobpack.json", mixed("*", n_chat=1, n_dec=1))
        self.assertIn(("chat", "judge"), [(r["kind"], r["server"]) for r in j["runs"]])
        R.probe(k)                                         # the next look: a decision server
        self.assertTrue(wait(lambda: ("chat", "judge") not in [(r["kind"], r["server"]) for r in j["runs"]]))
        self.assertEqual(sorted((r["kind"], r["server"]) for r in j["runs"]),
                         [("chat", "scribe"), ("chat", "writer"), ("systemone", "judge")])

    def test_a_server_not_looked_at_yet_is_looked_at_before_a_drop_is_routed(self):
        """1.5.1: a server whose kind has not been looked for, for the model it has now, gets its look first: a
        decision server is found before a chat run is routed to it, and no job's run goes to it before that."""
        servers = self.three(props_says=False)
        R = self.R = runner(cfg_with([(f.url, n) for f, n in servers]), monitor=False)   # no look but the test's own
        k = self.key(self.d)
        with R.lock:                                       # up, and never looked at: as just after it came up
            R.srv[k].update(ev={}, kind_said=None, info_at=0, looked=None)
        self.assertFalse(R.kind_looked(k))
        self.assertIsNone(R.pick(k))                       # no job's run goes to it until it is looked at
        n = len(self.d.so_requests)
        j, _ = R.add("m.jobpack.json", mixed("*", n_chat=1, n_dec=1))
        self.assertEqual(self.d.so_requests[n:], [{}])     # the look, at the drop, before routing
        self.assertTrue(R.kind_looked(k))
        self.assertEqual(sorted((r["kind"], r["server"]) for r in j["runs"]),
                         [("chat", "scribe"), ("chat", "writer"), ("systemone", "judge")])
        threading.Thread(target=R.monitor, daemon=True).start()
        self.go_on(j)
        self.assertEqual(self.d.requests, [])


class RunTime(Base):
    def test_a_decision_models_error_marks_it_and_skips_its_chat_tasks(self):
        """1.5.1: its "*" chat tasks not sent yet leave the job at once, never counted; the one sent stays, skipped."""
        w = self.fake(alias="writer")
        d = self.fake(alias="judge", model="judge.gguf", decision=True, props_says=False, look_status=500)
        R = self.start([(w, "writer"), (d, "judge")])
        self.assertEqual(R.kind_of(self.key(d)), ("text", "none"))          # nothing said it: taken as Text
        raw = json.dumps({"format": "jobpack/1", "name": "c11", "server": "*",
                          "items": [{"id": "p%d" % i, "prompt": "hello", "repeat": 3} for i in range(1, 5)]}).encode()
        j = self.go(raw)
        c = R.counts(j)
        self.assertEqual((len(j["runs"]), c["done"], c["failed"], c["skipped"]), (13, 12, 0, 1))
        self.assertEqual(len(d.requests), 1)              # one chat request reached it: the rest never sent
        self.assertEqual(R.kind_of(self.key(d)), ("decision", "runtime"))
        self.assertEqual({r["error"] for r in j["runs"] if r["state"] == "skipped"}, {jr.WRONG_SERVER["chat"]})
        self.assertTrue(all(r.get("off") for r in j["runs"] if r["server"] == "judge"))
        self.assertIn("11 chat tasks left the job, never sent: judge is a decision model",
                      read(os.path.join(j["dir"], "run.log")))
        line = {x["task"]: x for x in R.routes_view(j)}["chat"]
        self.assertEqual(([v["name"] for v in line["servers"]], line["off"]), (["writer"], ["judge"]))
        lines = self.lines(j)
        self.assertEqual((len(lines), {x["server"] for x in lines}), (12, {"writer"}))   # a skipped run has no line
        self.assertIn("judge: a decision model (signal: its answer to a request)", read(jr.STARTLOG))
        with self.assertRaises(jr.Bad):                   # and Chat refuses it now
            R.chat_send(self.key(d), "hello")


class Items(unittest.TestCase):
    """System One items checked against the reference; a malformed one refused, saying why."""

    def parse(self, items, **head):
        cfg = jr.settings_check({"output_dir": "/nonexistent-out"})
        raw = json.dumps(dict({"format": "jobpack/1", "name": "p", "server": "judge", "items": items}, **head)).encode()
        return jr.parse_jobpack(raw, "p.json", cfg, lambda n: ("127.0.0.1:9", None))

    def refused(self, item):
        _, runs, _ = self.parse([dict({"id": "x", "kind": "systemone"}, **item)])
        self.assertEqual(runs[0]["state"], "failed", item)
        return runs[0]["error"]

    def test_a_good_item_and_the_defaults_kind(self):
        _, runs, warn = self.parse([{"id": "a", "state": "My card was charged twice.", "questions": {"x": NOUL},
                                     "max_tokens": 9, "repeat": 2}], defaults={"kind": "systemone"})
        self.assertEqual([(r["kind"], r["state"], r["run"]) for r in runs], [("systemone", "queued", 1), ("systemone", "queued", 2)])
        self.assertEqual(runs[0]["body"], {"model": "", "state": "My card was charged twice.", "questions": {"x": NOUL}})
        self.assertEqual(warn, ["a: ignored max_tokens"])

    def test_old_items_are_chat(self):
        _, runs, warn = self.parse([{"id": "a", "prompt": "hi"}, {"id": "b", "kind": "chat", "prompt": "hi"}])
        self.assertEqual([r["kind"] for r in runs], ["chat", "chat"])
        self.assertEqual(warn, [])

    def test_malformed_items_say_why(self):
        q = {"q": NOUL}
        cases = [
            ({"kind": "decide", "state": "s", "questions": q}, "its kind is chat or systemone"),
            ({"questions": q}, "a systemone item holds a state: the text, object or array to judge"),
            ({"state": "s", "questions": q, "prompt": "hi"}, "a systemone item holds a state and questions, not a prompt or messages"),
            ({"state": "  ", "questions": q}, "its state is empty"),
            ({"state": 5, "questions": q}, "its state is text, a JSON object or an array, not empty"),
            ({"state": {"a": "x" * (260 << 10)}, "questions": q}, "its state is 256 KB at most"),
            ({"state": ["look:", {"type": "image_url", "image_url": {"url": "data:image/png;base64,AAAA"}}], "questions": q},
             "its state holds an image: images are not taken yet"),
            ({"state": "s", "questions": {}}, "its questions are a map of 1 to 64 ids to typed questions"),
            ({"state": "s", "questions": {"q%d" % i: NOUL for i in range(65)}}, "its questions are a map of 1 to 64 ids to typed questions"),
            ({"state": "s", "questions": {"bad id": NOUL}}, "a question's id is 1 to 64 of A-Z a-z 0-9 _ - (bad id)"),
            ({"state": "s", "questions": {"q": "yes?"}}, "question q is an object with its type"),
            ({"state": "s", "questions": {"q": {"type": "box", "instructions": "the jar"}}},
             "question q is a Box question, which needs an image in the state: jobpacks do not carry one yet"),
            ({"state": "s", "questions": {"q": {"type": "rank"}}}, "question q: its type is choice, score or noul"),
            ({"state": "s", "questions": {"q": {"type": "choice", "criteria": {"one": "only"}}}},
             "question q is a Choice: its criteria are 2 to 255 options, each a name and a description"),
            ({"state": "s", "questions": {"q": {"type": "choice", "criteria": {"o%d" % i: "x" for i in range(256)}}}},
             "question q is a Choice: its criteria are 2 to 255 options, each a name and a description"),
            ({"state": "s", "questions": {"q": {"type": "choice", "criteria": ["a", "b"]}}},
             "question q is a Choice: its criteria are 2 to 255 options, each a name and a description"),
            ({"state": "s", "questions": {"q": {"type": "choice", "criteria": {"a": 5, "b": "x"}}}},
             "question q's option a is text, or a JSON object or array"),
            ({"state": "s", "questions": {"q": {"type": "score", "criteria": ["only"]}}},
             "question q is a Score: its criteria are 2 to 10 levels, from the low end to the high"),
            ({"state": "s", "questions": {"q": {"type": "score", "criteria": ["l"] * 11}}},
             "question q is a Score: its criteria are 2 to 10 levels, from the low end to the high"),
            ({"state": "s", "questions": {"q": {"type": "score", "criteria": ["low", None]}}},
             "question q's level 1 is text, or a JSON object or array"),
            ({"state": "s", "questions": {"q": {"type": "noul", "criteria": {"yes": "x"}}}},
             "question q is a Noul: its criteria, if any, are \"true\" and \"false\""),
            ({"state": "s", "questions": {"q": {"type": "noul"}}}, "question q is a Noul with neither instructions nor criteria: nothing to judge"),
            ({"state": "s", "questions": {"q": {"type": "noul", "instructions": "x" * (17 << 10)}}},
             "question q's instructions is 16 KB at most"),
            ({"state": "s", "questions": {"q": dict(NOUL, instructions=7)}}, "question q's instructions is text, or a JSON object or array"),
        ]
        for item, why in cases:
            with self.subTest(why=why):
                self.assertEqual(self.refused(item), why)

    def test_unknown_question_fields_are_left_out_and_noted(self):
        _, runs, warn = self.parse([{"id": "a", "kind": "systemone", "state": {"t": "x"},
                                     "questions": {"q": dict(CHOICE, weight=3)}}])
        self.assertNotIn("weight", runs[0]["body"]["questions"]["q"])
        self.assertEqual(warn, ["a: question q: ignored weight"])

    def test_answers_are_type_checked(self):
        asked = ["a", "b", "c", "d"]
        got, usage, missing = jr.so_answers({"answers": {
            "a": {"type": "choice", "choice": "x", "probabilities": {"x": 0.9, "y": "lots"}, "confidence": True, "extra": 1},
            "b": {"type": "refusal"}, "c": "nope", "zz": {"type": "noul", "noul": 0.5}},
            "usage": {"input_tokens": 4, "output_tokens": "9", "cost": 0.001}}, asked)
        self.assertEqual(got, {"a": {"type": "choice", "choice": "x", "probabilities": {"x": 0.9}}, "b": {"type": "refusal"}})
        self.assertEqual((usage, missing), ({"input_tokens": 4, "cost": 0.001}, ["c", "d"]))
        with self.assertRaises(ValueError):
            jr.so_answers({"answer": {}}, asked)


class Checks(Base):
    def test_check_servers_checks_a_decision_server_with_system_one(self):
        R = self.start(self.three())
        j = R.check_servers()
        self.assertTrue(finish(R, j))
        rows = {x["server"]: x for x in R.check_rows(j)}
        self.assertEqual(rows["judge"]["checks"]["decision"][0], "pass")
        self.assertIn("team: shipping 0.84", rows["judge"]["checks"]["decision"][1])
        self.assertEqual(rows["judge"]["checks"]["greeting"], ["na", "a decision model"])
        self.assertEqual(rows["writer"]["checks"]["decision"], ["na", "a text model"])
        self.assertEqual(rows["writer"]["checks"]["greeting"][0], "pass")
        self.assertEqual(self.d.requests, [])

    def test_without_a_decision_server_the_check_is_as_before(self):
        w = self.fake(alias="writer")
        R = self.start([(w, "writer")])
        j = R.check_servers()
        self.assertTrue(finish(R, j))
        self.assertNotIn("decision", R.check_rows(j)[0]["checks"])
        self.assertEqual(json.loads(read(os.path.join(j["dir"], "jobpack.json")))["items"],
                         json.loads(json.dumps(jr.check_jobpack()))["items"])


class Cloud(Base):
    def test_a_cloud_decision_model_through_the_system_one_route(self):
        from fakes import DECIDER, ROUTER_MODELS
        fp = provider("openrouter", models=ROUTER_MODELS + [DECIDER])
        self.fakes.append(fp)
        self.assertTrue(jr.parse_models({"data": [DECIDER]}, "openrouter")[0]["decision"])
        self.assertFalse(jr.parse_models({"data": [DECIDER]}, "nanogpt")[0]["decision"])     # only OpenRouter's route
        c = cloud(fp, models=[("example/decider-1", "jev", False, {"in": 0.04, "out": 0.0}, False),
                              ("example/text-12b", "mini", False, {"in": 0.1, "out": 0.4}, False)])
        c["cloud_models"][0]["decision"] = True
        R = self.start([], **c)
        try:
            jkey = "cloud:" + c["cloud_models"][0]["id"]
            self.assertEqual(R.kind_of(jkey), ("decision", "list"))
            raw = json.dumps({"format": "jobpack/1", "name": "cl", "items": [
                dict(DECIDE, server="jev"), {"id": "c1", "server": "mini", "prompt": "hello"}]}).encode()
            j, _ = R.add("cl.jobpack.json", raw)
            with self.assertRaises(jr.Guard) as g:
                R.act(j["id"], "start")
            self.assertEqual(g.exception.info["requests"], 2)
            R.act(j["id"], "start", allow=2)
            self.assertTrue(finish(R, j))
            lines = {x["id"]: x for x in self.lines(j)}
            d = lines["d1"]
            self.assertEqual((d["kind"], d["ok"], d["provider"], d["model"], d["cost_usd"]),
                             ("systemone", True, "Cloudy", "example/decider-1", 0.000125))
            self.assertEqual(d["answers"]["refund"]["noul"], 0.91)
            self.assertEqual((len(fp.so_requests), fp.so_requests[0]["model"]), (1, "example/decider-1"))
            self.assertEqual(fp.auth, ["Bearer " + KEY] * len(fp.auth))
            self.assertEqual(lines["c1"]["kind"], "chat")
            blob = "".join(self.zipped(j).values())
            self.assertNotIn(KEY, blob)
            self.assertNotIn("127.0.0.1", blob)
        finally:
            jr.TEST_PROVIDERS.pop(fp.netloc, None)


class OldJobpacks(Base):
    """Old jobpacks are all chat and run as before; with a decision server up too, "*" leaves it out."""

    def test_the_samples_load_as_in_14_and_run(self):
        root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
        sv = self.three()
        R = self.start(sv)                     # 1.8: the sample is "*", so a chat task goes to the text servers alone
        raw = read(os.path.join(root, "samples", "sample.jobpack.json"), "rb")
        j = self.go(raw, "sample.jobpack.json")
        self.assertTrue(all(r["kind"] == "chat" and r["state"] == "done" for r in j["runs"]))
        self.assertEqual(self.d.requests, [])

    def test_a_star_chat_pack_leaves_the_decision_server_alone(self):
        R = self.start(self.three())
        raw = json.dumps({"format": "jobpack/1", "name": "c14-like", "server": "*",
                          "defaults": {"max_tokens": 140, "temperature": 0.8, "thinking": False},
                          "items": [{"id": "p%02d" % i, "messages": [{"role": "system", "content": "be brief"},
                                                                    {"role": "user", "content": "hello"}], "repeat": 6}
                                    for i in range(1, 6)]}).encode()
        j = self.go(raw)
        c = R.counts(j)
        self.assertEqual((len(j["runs"]), c["done"], c["failed"], c["skipped"]), (60, 60, 0, 0))
        self.assertEqual({r["server"] for r in j["runs"]}, {"writer", "scribe"})
        self.assertEqual(self.d.requests, [])

    @unittest.skipUnless(os.environ.get("JR_OLD_PACKS") and os.environ.get("JR_OLD_TOOL"),
                         "JR_OLD_PACKS (a folder of old .jobpack.json files) and JR_OLD_TOOL (1.4's llm_jobrunner.py)")
    def test_old_files_load_with_the_same_counts_as_in_14_and_run(self):
        """The owner's own old files, given by two variables: each loads with the counts 1.4 makes of it (runs,
        refused items, notes, runs per server), then runs whole on two text servers, a decision server beside them."""
        spec = importlib.util.spec_from_file_location("jr14", os.environ["JR_OLD_TOOL"])
        old = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(old)
        self.assertEqual(old.VERSION, "1.4")
        folder = os.environ["JR_OLD_PACKS"]
        names = sorted(n for n in os.listdir(folder) if n.endswith((".jobpack.json", ".jobpack.jsonl")))
        self.assertTrue(names)
        star = [("127.0.0.1:1", None, "alpha"), ("127.0.0.1:2", None, "beta")]

        def counts(mod, raw, n, st):
            cfg = mod.settings_check({"output_dir": os.path.join(jr.HERE, "x")})
            head, runs, warn = mod.parse_jobpack(raw, n, cfg, lambda name: ("127.0.0.1:1", None), lambda: st)
            per = {}
            for r in runs:
                per[r["server"]] = per.get(r["server"], 0) + 1
            return (head["name"], len(runs), sum(r["state"] == "failed" for r in runs), len(warn), per)
        R = self.start(self.three())
        for n in names:
            with self.subTest(n=n):
                raw = read(os.path.join(folder, n), "rb")
                now = counts(jr, raw, n, star + [("127.0.0.1:3", None, "judge", "decision")])
                self.assertEqual(now, counts(old, raw, n, star))
                self.assertTrue(all(r["kind"] == "chat" for r in jr.parse_jobpack(
                    raw, n, jr.settings_check({"output_dir": "/x"}), lambda name: ("k", None), lambda: star)[1]))
                j = self.go(raw, n, t=120)
                c = R.counts(j)
                self.assertEqual((c["failed"], c["skipped"], c["done"]), (0, 0, now[1]), n)
                self.assertEqual({r["server"] for r in j["runs"]}, {"writer", "scribe"})
        self.assertEqual(self.d.requests, [])


if __name__ == "__main__":
    unittest.main()
