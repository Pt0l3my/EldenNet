"""1.3.1: this PC's PandorumLLM servers, Auto, Always or Never, against a stand-in PandorumLLM folder whose ports answer
or not (1.2's rule for servers on another PC carried over as Never), and the cards' titles: since 1.7 the model a
server has loaded, and only while none is read PandorumLLM's label, then the name the server reports, then its port,
the same wherever a server is named; since 1.8 its tag, the model's short name, which jobpacks use and which follows
the model. Every name, model and address here is invented."""
import io
import json
import os
import time
import unittest
import zipfile

from _harness import Fake, Home, LiveApp, cfg_with, finish, ip, jr, read, refused_port, runner, wait


def panel(folder, slots):
    """A stand-in PandorumLLM folder: fleet-panel.py (all the tool looks for) and fleet-config.json's slots."""
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, "fleet-panel.py"), "w") as fh:
        fh.write("# a stand-in: LLM Jobrunner only looks for this file\n")
    with open(os.path.join(folder, "fleet-config.json"), "w") as fh:
        json.dump({"slots": [{"id": i, "label": lab, "port": p} for i, lab, p in slots]}, fh)
    return folder


def jobpack(server, **kw):
    return json.dumps(dict({"format": "jobpack/1", "name": "q", "server": server,
                            "items": [{"id": "a", "prompt": "Say hello."}]}, **kw)).encode()


def cards(R):
    return {x["key"]: x for x in R.state()["servers"]}


class ThisPCsPandorumLLM(unittest.TestCase):
    """The owner's gaming PC: a PandorumLLM folder beside the tool whose servers run elsewhere, and the servers it
    really uses at another PC's address."""

    def setUp(self):
        self.h = Home()
        self.fakes = []

    def tearDown(self):
        for f in self.fakes:
            f.stop()
        self.h.cleanup()

    def fake(self, **kw):
        f = Fake(**kw)
        self.fakes.append(f)
        return f

    def dead_folder(self, where=None):
        """Three slots on this PC where nothing listens, found by itself inside the tool's folder by default."""
        ports = [refused_port() for _ in range(3)]
        panel(where or os.path.join(jr.HERE, "PandorumLLM"),
              [("slot%d" % n, "server %d" % n, p) for n, p in enumerate(ports, 1)])
        return ports

    def test_auto_folds_the_slots_while_none_of_them_answers(self):
        ports = self.dead_folder()
        w = self.fake(alias="Server 2: example-12b", model="example-12b.Q4_K_M.gguf")
        R = runner(cfg_with([(w.url, "writer")]), monitor=False)
        try:
            self.assertTrue(R.panel["dir"])                                  # found by itself, inside its folder
            c = cards(R)
            dead = ["127.0.0.1:%d" % p for p in ports]
            self.assertEqual([c[k]["fold"] for k in dead], [True, True, True])
            self.assertEqual([c[k]["up"] for k in dead], [False, False, False])
            self.assertFalse(c[w.url[7:]]["fold"])
            self.assertEqual(R.state()["panel"], {"use": "auto", "read": True, "folded": 3, "looking": 0})
            self.assertEqual([x[2] for x in R.star()], ["example-12b.Q4_K_M"])   # never picked by "*" or Check servers
            j = R.check_servers()
            self.assertEqual([x["server"] for x in j["checked"]], ["example-12b.Q4_K_M"])
            with self.assertRaises(jr.Bad) as e:                             # nor by a file that names one
                R.add("q.json", jobpack("slot1"))
            self.assertIn("one of this PC's PandorumLLM servers, and none of them is running", str(e.exception))
        finally:
            R.quit()

    def test_auto_before_the_first_look_counts_them_as_looking(self):
        self.dead_folder()
        R = jr.Runner(cfg_with([]))                                       # no server looked at yet
        try:
            self.assertEqual(R.state()["panel"], {"use": "auto", "read": True, "folded": 3, "looking": 3})
        finally:
            R.quit()

    def test_auto_shows_every_slot_once_one_of_them_answers(self):
        live = self.fake(alias="scribe")
        dead = [refused_port(), refused_port()]
        panel(os.path.join(jr.HERE, "PandorumLLM"), [("slot1", "scribe", live.port), ("slot2", "server 2", dead[0]),
                                                      ("slot3", "server 3", dead[1])])
        R = runner(cfg_with([]), monitor=False)
        try:
            c = cards(R)
            self.assertEqual(sorted((x["slot"], x["up"], x["fold"]) for x in c.values()),
                             [("slot1", True, False), ("slot2", False, False), ("slot3", False, False)])
            self.assertEqual(R.state()["panel"]["folded"], 0)
            j, _ = R.add("q.json", jobpack("slot1"))                         # PandorumLLM's ids are names again
            self.assertEqual(j["runs"][0]["key"], "127.0.0.1:%d" % live.port)
            live.stop()                                                      # every one of them down: folded again
            R.probe("127.0.0.1:%d" % live.port)
            self.assertEqual(R.state()["panel"]["folded"], 3)
            self.assertEqual(R.name_keys()["slot1"], "127.0.0.1:%d" % live.port)   # its queued run keeps it, and waits
        finally:
            R.quit()

    def test_a_slot_settings_lists_is_never_folded(self):
        ports = self.dead_folder()
        R = runner(cfg_with([("http://127.0.0.1:%d" % ports[0], "writer")]), monitor=False)
        try:
            c = cards(R)
            self.assertEqual([c["127.0.0.1:%d" % p]["fold"] for p in ports], [False, True, True])
            self.assertEqual(c["127.0.0.1:%d" % ports[0]]["label"], "server 1")   # 1.8: PandorumLLM's label
            self.assertEqual(R.state()["panel"]["folded"], 2)
        finally:
            R.quit()

    def test_always_shows_them_running_or_not(self):
        folder = os.path.join(self.h.dir, "elsewhere", "PandorumLLM")
        ports = self.dead_folder(folder)
        R = runner(cfg_with([], panel_dir=folder, panel_servers="always"), monitor=False)
        try:
            c = cards(R)
            self.assertEqual([(c["127.0.0.1:%d" % p]["label"], c["127.0.0.1:%d" % p]["fold"]) for p in ports],
                             [("server 1", False), ("server 2", False), ("server 3", False)])
            self.assertEqual(R.state()["panel"]["folded"], 0)
            j, _ = R.add("q.json", jobpack("slot2"))                         # as 1.3: it waits for its server
            self.assertEqual(j["runs"][0]["key"], "127.0.0.1:%d" % ports[1])
        finally:
            R.quit()

    def test_never_does_not_read_the_folder_even_when_its_servers_answer(self):
        live = self.fake(alias="scribe")
        panel(os.path.join(jr.HERE, "PandorumLLM"), [("slot1", "scribe", live.port)])
        R = runner(cfg_with([], panel_servers="never"), monitor=False)
        try:
            self.assertEqual((R.srv, R.panel["dir"], R.state()["panel"]["read"]), ({}, "", False))
            j, _ = R.add("q.json", jobpack("slot1"))                    # 1.8: taken, and it waits for a server
            self.assertEqual((j["runs"][0]["key"], j["runs"][0]["hold"]), (None, jr._wait_words("slot1")))
        finally:
            R.quit()

    def test_the_setting_over_http(self):
        self.dead_folder()
        w = self.fake(alias="writer")
        self.h.write_settings({"servers": [{"url": w.url, "name": "writer"}], "output_dir": os.path.join(jr.HERE, "out")})
        app = LiveApp(self.h)
        try:
            st, s = app.get("/api/settings")
            self.assertEqual((s["panel_servers"], bool(s["panel_found"])), ("auto", True))     # a 1.3 file: Auto
            self.assertTrue(wait(lambda: app.get("/api/state")[1]["panel"]["folded"] == 3, 5))
            body = dict(s, panel_servers="never")
            body.pop("panel_found")
            self.assertEqual(app.post("/api/settings", body)[0], 200)
            st, s = app.get("/api/settings")
            self.assertEqual((s["panel_servers"], s["panel_found"]), ("never", os.path.join(jr.HERE, "PandorumLLM")))
            self.assertEqual([x["label"] for x in app.get("/api/state")[1]["servers"]], ["writer"])
            self.assertEqual(json.loads(read(jr.CONFIG))["panel_servers"], "never")
            st, r = app.post("/api/settings", dict(body, panel_servers="sometimes"))
            self.assertEqual((st, r["field"]), (400, "panel_servers"))
            self.assertEqual(app.post("/api/settings", dict(body, panel_servers="always"))[0], 200)
            self.assertEqual(len(app.get("/api/state")[1]["servers"]), 4)
        finally:
            app.close()


class Migration(unittest.TestCase):
    def setUp(self):
        self.h = Home()

    def tearDown(self):
        self.h.cleanup()

    def test_12_servers_on_another_pc_is_never(self):
        notes = []
        s = jr.settings_check({"remote_on": True, "remote_ip": ip(10, 1, 2, 3), "names": {"writer": 1236}}, notes)
        self.assertEqual(s["panel_servers"], "never")
        self.assertEqual(s["servers"], [{"url": "http://%s:1236" % ip(10, 1, 2, 3)}])     # 1.8: its name let go
        self.assertTrue(any("set to Never" in n for n in notes))

    def test_12_file_with_servers_on_another_pc_read_at_start(self):
        self.h.write_settings({"remote_on": True, "remote_ip": ip(10, 1, 2, 3), "names": {"judge": 1237}})
        self.assertEqual(jr.settings_load()["panel_servers"], "never")
        self.assertIn("this PC's PandorumLLM servers are set to Never", read(jr.STARTLOG))

    def test_12_on_this_pc_and_13_files_get_auto(self):
        for old in ({"remote_on": False, "remote_ip": ip(10, 1, 2, 3), "names": {"writer": 1236}},
                    {"names": {"writer": 1236}},
                    {"servers": [{"url": "http://%s:1236" % ip(10, 1, 2, 3), "name": "writer"}], "panel_dir": "",
                     "scan": {"host": ip(10, 1, 2, 3), "from": 1200, "to": 1299}}):
            with self.subTest(old=sorted(old)):
                self.assertEqual(jr.settings_check(old)["panel_servers"], "auto")

    def test_the_setting_is_checked(self):
        for v in ("sometimes", "", None, True, ["auto"]):
            with self.subTest(v=v):
                with self.assertRaises(jr.Bad) as c:
                    jr.settings_check({"panel_servers": v})
                self.assertEqual(c.exception.field, "panel_servers")
        for v in jr.PANEL_USE:
            self.assertEqual(jr.settings_check({"panel_servers": v})["panel_servers"], v)


class Titles(unittest.TestCase):
    """1.7: a card's title is the model it has loaded, by its file's name without its extension (.gguf, or any other of
    letters alone since 1.8) and without a split file's part; PandorumLLM's label and the reported name only while no
    model is read, then its port. Under it the --alias, else PandorumLLM's label, when that is neither the title nor
    PandorumLLM's id. 1.8: its tag, the chip jobpacks use, is the model's short name, read at every look; a jobpack
    names a server by that tag, by its title, or by PandorumLLM's id; names typed in Settings are let go."""

    def setUp(self):
        self.h = Home()
        self.fakes = []

    def tearDown(self):
        for f in self.fakes:
            f.stop()
        self.h.cleanup()

    def fake(self, **kw):
        f = Fake(**kw)
        self.fakes.append(f)
        return f

    def test_the_model_first_its_tag_and_the_other_name(self):
        named = self.fake(alias="Server 2: example-12b", model="example-12b.Q4_K_M.gguf")
        slot = self.fake(alias="Server 3: example-8b", model="example-8b.Q5_K_M-00001-of-00002.gguf")
        stale = self.fake(alias="example-26b", model="example-35b-a3b.Q4_K_M.gguf")  # started for the model before
        plain = self.fake(alias="", model="example-4b.Q8_0.GGUF")
        slab = self.fake(alias="Example-31B-v1.F8-NVFP4-TEXT", model="Example-31B-v1.F8-NVFP4-TEXT.slab")
        dead, bare = refused_port(), refused_port()
        folder = panel(os.path.join(self.h.dir, "PandorumLLM"), [("slot1", "scribe", slot.port),
                                                                 ("slot2", "server 2", dead)])
        R = runner(cfg_with([(named.url, "writer"), (stale.url, "example-26b"), (plain.url, ""), (slab.url, ""),
                             ("http://127.0.0.1:%d" % bare, "")], panel_dir=folder, panel_servers="always"),
                   monitor=False)
        try:
            c = cards(R)
            got = {k: (c[k]["label"], c[k]["reported"], c[k]["names"]) for k in c}
            self.assertEqual(got, {
                named.url[7:]: ("example-12b.Q4_K_M", "Server 2: example-12b", ["example-12b"]),
                "127.0.0.1:%d" % slot.port: ("example-8b.Q5_K_M", "Server 3: example-8b", ["example-8b"]),
                stale.url[7:]: ("example-35b-a3b.Q4_K_M", "example-26b", ["example-35b-a3b"]),
                plain.url[7:]: ("example-4b.Q8_0", "", ["example-4b"]),
                slab.url[7:]: ("Example-31B-v1.F8-NVFP4-TEXT", "", ["example-31b-v1"]),   # its alias is its title
                "127.0.0.1:%d" % dead: ("server 2", "", []),                 # no model read: PandorumLLM's label
                "127.0.0.1:%d" % bare: ("port %d" % bare, "", [])})
            self.assertEqual(c["127.0.0.1:%d" % slot.port]["slot"], "slot1")
            self.assertEqual(c[stale.url[7:]]["model"], "example-35b-a3b.Q4_K_M.gguf")
            for name, port in (("example-12b", named.port), ("Example-12B.Q4_K_M", named.port),
                               ("example-35b-a3b", stale.port), ("example-31b-v1", slab.port), ("slot1", slot.port)):
                j, _ = R.add("q.json", jobpack(name))               # its tag, its title (case aside), PandorumLLM's id
                self.assertEqual((j["runs"][0]["key"], j["runs"][0]["server"]), ("127.0.0.1:%d" % port, name))
            for name in ("writer", "example-26b"):                  # a name typed in Settings, a model not loaded now
                j, _ = R.add("q.json", jobpack(name))
                self.assertEqual((j["runs"][0]["key"], j["runs"][0]["hold"]), (None, jr._wait_words(name)))
        finally:
            R.quit()

    def test_a_tag_shared_by_quantisations_and_its_words(self):
        for model, tag in (("example-12b.Q4_K_M.gguf", "example-12b"), ("Example-3.3-70B-Instruct-IQ4_NL.gguf",
                           "example-3.3-70b-instruct"), ("Sample4-35B-A3B-StyleTune.i1-NVFP4-DQ6_K-IQ4_NL-hq8.slab",
                           "sample4-35b-a3b-styletune"), ("ex-light-4b-Q4_K_M.gguf", "ex-light-4b"),
                           ("example-30B-A3B-UD-Q4_K_XL-00001-of-00002.gguf", "example-30b-a3b"),
                           ("example-small-Q8_0.gguf", "example-small"), ("example-20b-mxfp4.gguf", "example-20b"),
                           ("example-8x7B-v0.1.Q4_0.gguf", "example-8x7b-v0.1"), ("scribe.gguf", "scribe"), ("", "")):
            with self.subTest(model=model):
                self.assertEqual(jr.model_tag(model), tag)
        self.assertEqual(jr.model_title("example-12b.Q4_K_M.slab"), "example-12b.Q4_K_M")
        self.assertEqual(jr.model_title("example-2.5"), "example-2.5")              # a number is not an extension

    def test_two_cards_of_one_title_both_say_so(self):
        a, b = self.fake(alias="", model="assistant.gguf"), self.fake(alias="", model="Assistant.gguf")
        n = self.fake(alias="assistant", model="judge.gguf")                # its alias is not its title
        R = runner(cfg_with([(a.url, ""), (b.url, ""), (n.url, "assistant")]), monitor=False)
        try:
            c = cards(R)
            self.assertEqual(c[a.url[7:]]["same"], [b.url[7:]])
            self.assertEqual(c[b.url[7:]]["same"], [a.url[7:]])
            self.assertEqual((c[n.url[7:]]["label"], c[n.url[7:]]["same"], c[n.url[7:]]["names"]), ("judge", [], ["judge"]))
            j, _ = R.add("q.json", jobpack("assistant"))                    # one model on two: the first card's
            self.assertEqual(j["runs"][0]["key"], a.url[7:])
        finally:
            R.quit()

    def test_the_same_name_wherever_a_server_is_named(self):
        w = self.fake(alias="Server 2: example-12b", model="example-12b.Q4_K_M.gguf", tokens=["Hello", " there."])
        u = self.fake(alias="Server 2: example-8b", model="example-8b.Q5_K_M.gguf", tokens=["Hi."])
        m = self.fake(alias="", model="example-4b.gguf", tokens=["Hey."])
        R = runner(cfg_with([(w.url, "writer"), (u.url, ""), (m.url, "")]))
        names = ["example-12b.Q4_K_M", "example-4b", "example-8b.Q5_K_M"]
        try:
            kw = w.url[7:]
            self.assertEqual(R.chat_view(kw, 0)["name"], "example-12b.Q4_K_M")            # Chat's list and log
            self.assertEqual(R.chat_export(kw)[1].splitlines()[0], "# Chat with example-12b.Q4_K_M")
            j, _ = R.add("all.json", jobpack("*"), start=True)                    # "*" and its result lines
            self.assertEqual(sorted(r["server"] for r in j["runs"]), names)
            self.assertTrue(finish(R, j))
            rows = R.feed_rows(-1)["rows"]                                        # Payloads
            self.assertEqual(sorted((r["label"], r["server"]) for r in rows), [(n, n) for n in names])
            self.assertEqual(R.payload(j["id"], 0)["label"], R.title_of(j["runs"][0]["key"]))
            data, _ = R.zip_bytes(j["id"])                                       # the result zip's summary
            with zipfile.ZipFile(io.BytesIO(data)) as z:
                summary = json.loads(z.read("summary.json"))
                lines = [json.loads(x) for x in z.read("results.jsonl").splitlines()]
            self.assertEqual(sorted(summary["servers"]), names)
            self.assertEqual(sorted((x["server"], x["model"]) for x in lines), [(n, n + ".gguf") for n in names])
            for p in (w.port, u.port, m.port):
                self.assertNotIn(str(p), json.dumps(summary) + json.dumps(lines))
            c = R.check_servers()                                                 # Check servers' rows
            order = ["example-12b.Q4_K_M", "example-8b.Q5_K_M", "example-4b"]
            self.assertEqual([x["server"] for x in c["checked"]], order)
            self.assertTrue(finish(R, c))
            self.assertEqual([(x["server"], x["model"]) for x in R.check_rows(c)], [(n, n + ".gguf") for n in order])
        finally:
            R.quit()

    def test_a_card_follows_a_model_loaded_without_a_restart(self):
        f = self.fake(alias="example-26b", model="example-26b.Q4_K_M.gguf")
        R = runner(cfg_with([(f.url, "lab")]), monitor=False)
        key = f.url[7:]
        try:
            self.assertEqual((cards(R)[key]["label"], cards(R)[key]["names"]), ("example-26b.Q4_K_M", ["example-26b"]))
            j, _ = R.add("q.json", jobpack("example-26b"))                   # queued for the model it has now
            self.assertEqual(j["runs"][0]["key"], key)
            f.cfg.update(model="example-35b-a3b.Q4_K_M.gguf", vision=True)   # the port never down
            R.probe(key)                                                     # its next look
            c = cards(R)[key]
            self.assertEqual((c["label"], c["model"], c["vision"], c["reported"], c["names"]),
                             ("example-35b-a3b.Q4_K_M", "example-35b-a3b.Q4_K_M.gguf", True, "example-26b",
                              ["example-35b-a3b"]))
            self.assertEqual((j["runs"][0]["key"], j["runs"][0]["hold"]), (None, jr._wait_words("example-26b")))
            f.cfg.update(model="example-26b.Q8_0.gguf")                       # the same model, another quantisation
            R.probe(key)
            self.assertEqual((j["runs"][0]["key"], j["runs"][0]["hold"]), (key, ""))
        finally:
            R.quit()

    def test_a_model_loaded_while_a_job_runs(self):
        """Read before every request: a run named for a model is never sent to another one. When the server loads
        another model, the runs named for the model before wait, a "*" run takes the new model's name as it is sent,
        and the card's title follows at once; when the model comes back, they go on."""
        f = self.fake(alias="example-26b", model="example-26b.Q4_K_M.gguf", tokens=["One", " two", " three."],
                      delay=0.15)
        R = runner(cfg_with([(f.url, "lab")]))
        key = f.url[7:]
        items = [{"id": "c%d" % i, "prompt": "Say hello."} for i in range(1, 7)]
        wait_words = jr._wait_words("example-26b")
        try:
            self.assertEqual(cards(R)[key]["label"], "example-26b.Q4_K_M")
            j, _ = R.add("named.json", jobpack("example-26b", items=items), start=True)
            self.assertTrue(wait(lambda: R.counts(j)["done"] >= 1, 15))
            f.cfg["model"] = "example-35b-a3b.Q4_K_M.gguf"                      # loaded without the port going down
            self.assertTrue(wait(lambda: any(r["hold"] == wait_words for r in j["runs"]), 10))
            s, _ = R.add("star.json", jobpack("*"), start=True)
            self.assertEqual(s["runs"][0]["server"], "example-35b-a3b.Q4_K_M")
            self.assertEqual(s["state"], "ready")                               # 1.9.2: in the queue behind the one waiting
            R.act(j["id"], "pause")
            R.act(s["id"], "start")                                             # Start now
            self.assertTrue(finish(R, s))
            self.assertEqual(s["runs"][0]["res"]["model"], "example-35b-a3b.Q4_K_M.gguf")
            self.assertEqual(cards(R)[key]["label"], "example-35b-a3b.Q4_K_M")
            waiting = [r for r in j["runs"] if r["state"] == "queued"]
            self.assertTrue(waiting and all(r["hold"] == wait_words for r in waiting))
            f.cfg["model"] = "example-26b.Q4_K_M.gguf"                          # back: they go on
            R.act(j["id"], "resume")
            self.assertTrue(finish(R, j))
            self.assertEqual({r["res"]["model"] for r in j["runs"]}, {"example-26b.Q4_K_M.gguf"})
            self.assertEqual([r["server"] for r in j["runs"]], ["example-26b"] * 6)   # the jobpack's name, as asked
            data, _ = R.zip_bytes(j["id"])
            with zipfile.ZipFile(io.BytesIO(data)) as z:
                summary = json.loads(z.read("summary.json"))
            self.assertNotIn("models", summary["servers"]["example-26b"])     # one model answered it
        finally:
            R.quit()

    def test_a_file_dropped_before_the_models_are_read(self):
        """1.10: its runs carry "server 1" and "server 2" only until the models are read: the card's names follow
        without a run being sent, are kept over a restart, and a run already sent keeps the name it went under."""
        a = self.fake(alias="", model="example-26b.Q4_K_M.gguf")
        b = self.fake(alias="", model="example-35b-a3b.Q4_K_M.gguf")
        cfg = cfg_with([(a.url, ""), (b.url, "")])
        R = runner(cfg, monitor=False)
        ka, kb = a.url[7:], b.url[7:]
        titles = {ka: "example-26b.Q4_K_M", kb: "example-35b-a3b.Q4_K_M"}
        try:
            read = {k: R.srv[k]["model"] for k in (ka, kb)}
            for k in read:
                R.srv[k].update(model="", alias="", label="")
            looks, R.detect_unknown = R.detect_unknown, lambda *a, **k: None     # they answer, and are still loading
            j, _ = R.add("early.json", jobpack("*", items=[{"id": "c1", "prompt": "Hello.", "repeat": 2}]))
            R.detect_unknown = looks
            self.assertEqual({r["server"] for r in j["runs"]}, {"server 1", "server 2"})
            R.refresh_jobs()                                                    # still not read: nothing better to say
            self.assertEqual({r["server"] for r in j["runs"]}, {"server 1", "server 2"})
            R.srv[ka]["model"] = read[ka]
            ver = j["ver"]
            R.refresh_jobs()
            self.assertEqual({r["key"]: r["server"] for r in j["runs"]}[ka], titles[ka])
            self.assertGreater(j["ver"], ver)                                   # the page draws it again
            R.srv[kb]["model"] = read[kb]
            R.refresh_jobs()
            self.assertEqual({(r["key"], r["server"]) for r in j["runs"]}, set(titles.items()))
            self.assertEqual({t["key"]: t["server"] for t in j["targets"]}, titles)
            ver = j["ver"]
            R.refresh_jobs()
            self.assertEqual(j["ver"], ver)                                     # nothing new: nothing drawn or written
            with open(os.path.join(j["dir"], "state.json"), encoding="utf-8") as fh:
                self.assertEqual({t["key"]: t["server"] for t in json.load(fh)["targets"]}, titles)
            j["runs"][0]["state"] = "done"                                      # sent under this name
            sent = j["runs"][0]["key"]
            R.srv[sent]["model"] = "example-9b.Q4_K_M.gguf"
            R.refresh_jobs()
            mine = [r["server"] for r in j["runs"] if r["key"] == sent]
            self.assertEqual(sorted(mine), sorted([titles[sent], "example-9b.Q4_K_M"]))
            self.assertEqual({t["key"]: t["server"] for t in j["targets"]}, titles)
        finally:
            R.quit()

    def test_replies_sent_under_a_later_name_are_kept_over_a_restart(self):
        """1.10: a job whose file was dropped before the models were read keeps every reply over a restart, whether its
        state.json says whose each name was (1.10) or not (1.9.2 and before), and nothing is sent twice."""
        a = self.fake(alias="", model="example-26b.Q4_K_M.gguf")
        b = self.fake(alias="", model="example-35b-a3b.Q4_K_M.gguf")
        cfg = cfg_with([(a.url, ""), (b.url, "")])
        ka, kb = a.url[7:], b.url[7:]
        want = sorted([("c1", 1, ka, "example-26b.Q4_K_M", "done"), ("c1", 1, kb, "example-35b-a3b.Q4_K_M", "done"),
                       ("c2", 1, ka, "example-26b.Q4_K_M", "done"), ("c2", 1, kb, "example-35b-a3b.Q4_K_M", "queued")])
        for old in (False, True):
            R = runner(cfg, monitor=False)
            read_ = {k: R.srv[k]["model"] for k in (ka, kb)}
            for k in read_:
                R.srv[k].update(model="", alias="", label="")
            looks, R.detect_unknown = R.detect_unknown, lambda *a, **k: None
            j, _ = R.add("early%d.json" % old, jobpack("*", items=[{"id": "c1", "prompt": "Hello %d." % old},
                                                                   {"id": "c2", "prompt": "Hello."}]))
            R.detect_unknown = looks
            for k in read_:
                R.srv[k]["model"] = read_[k]
            for r in j["runs"]:                                                 # three of the four are answered
                if (r["id"], r["key"]) != ("c2", kb):
                    R.star_name(j, r, r["key"])
                    r["sent_model"] = read_[r["key"]]
                    R.done(j, r, True, "", time.time(), {"reply": "of " + r["key"]})
            R.save_state(j)
            R.quit()
            if old:                                                             # as 1.9.2 wrote it
                p = os.path.join(j["dir"], "state.json")
                with open(p, encoding="utf-8") as fh:
                    st = json.load(fh)
                st.pop("names")
                for t in st["targets"]:
                    t["server"] = "server" if t["key"] == ka else "server (2)"
                with open(p, "w", encoding="utf-8") as fh:
                    json.dump(st, fh)
            R2 = runner(cfg, monitor=False)
            try:
                R2.load_folder()
                j2 = R2.jobs[j["id"]]
                R2.refresh_jobs()
                self.assertEqual(sorted((r["id"], r["run"], r["key"], r["server"], r["state"]) for r in j2["runs"]), want)
                self.assertEqual({r["res"]["reply"] for r in j2["runs"] if r["res"]}, {"of " + ka, "of " + kb})
            finally:
                R2.quit()

    def test_check_rows_and_runs_agree_on_twins_when_one_is_down(self):
        dead = refused_port()
        up = self.fake(alias="assistant")
        folder = panel(os.path.join(self.h.dir, "PandorumLLM"), [("slot1", "assistant", dead)])
        R = runner(cfg_with([(up.url, "")], panel_dir=folder, panel_servers="always"), monitor=False)
        try:
            j = R.check_servers()                     # the server up carries the plain name, in its runs and its row
            self.assertEqual({r["server"] for r in j["runs"] if r["server"]}, {"assistant"})   # "" is the image check's
            self.assertEqual([(x["server"], x["up"]) for x in j["checked"]], [("assistant (2)", False), ("assistant", True)])
            self.assertTrue(finish(R, j))
            self.assertEqual({x["server"]: x["checks"]["greeting"][0] for x in R.check_rows(j)},
                             {"assistant (2)": "na", "assistant": "pass"})
        finally:
            R.quit()


if __name__ == "__main__":
    unittest.main()
