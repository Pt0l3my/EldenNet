"""1.9: PandorumLLM's server list (GET /fleet.json, format pandorum-fleet/1, its 3.98 patch60), read every 10 s from the
address in Settings, or on the PC where PandorumLLM runs from its panel's default port: each card gets PandorumLLM's
label, state and engine, and its model's own name, family and size while the server runs the model the list names.
Titles, tags and results keep the file's name. Every name, model, label and address here is invented."""
import http.server
import json
import os
import threading
import time
import unittest

from _harness import Fake, Home, cfg_with, ip, jr, refused_port, runner, wait
from test_servers import cards, panel


def doc(*servers, fmt="pandorum-fleet/1"):
    return {"format": fmt, "panel": "v0.0-example", "at": 1797770000, "servers": list(servers)}


def entry(sid, port, model="", state="running", **kw):
    e = {"id": sid, "label": "Server %s: example card" % sid[-1], "port": port, "state": state, "engine": "llama.cpp",
         "forwarded": True, "model": model, "ctx": 8192 if state == "running" else None}
    e.update(kw)
    return e


class FakeFleet:
    """A stand-in PandorumLLM panel port: GET /fleet.json answers its document, or the status set."""

    def __init__(self, document=None, status=200):
        self.document, self.status, self.gets = document or doc(), status, 0
        fake = self

        class H(http.server.BaseHTTPRequestHandler):
            def log_message(self, *a):
                pass

            def do_GET(self):
                fake.gets += 1
                ok = self.path == "/fleet.json" and fake.status == 200
                b = json.dumps(fake.document if ok else {"error": "no"}).encode()
                self.send_response(200 if ok else fake.status if self.path == "/fleet.json" else 404)
                self.send_header("Content-Type", "application/json; charset=utf-8")
                self.send_header("Cache-Control", "no-store")
                self.send_header("Content-Length", str(len(b)))
                self.end_headers()
                self.wfile.write(b)

        self.httpd = http.server.ThreadingHTTPServer(("127.0.0.1", 0), H)
        self.port = self.httpd.server_address[1]
        self.url = "http://127.0.0.1:%d/fleet.json" % self.port
        threading.Thread(target=self.httpd.serve_forever, daemon=True).start()

    def stop(self):
        self.httpd.shutdown()
        self.httpd.server_close()


class TheAddress(unittest.TestCase):
    def test_an_address_is_checked_and_kept_whole(self):
        self.assertIsNone(jr.fleet_url(""))
        self.assertIsNone(jr.fleet_url("  "))
        self.assertEqual(jr.fleet_url("http://%s:50607/fleet.json" % ip(192, 168, 7, 20)), (ip(192, 168, 7, 20), 50607))
        self.assertEqual(jr.fleet_url("127.0.0.1:50607/fleet.json"), ("127.0.0.1", 50607))
        for bad in ("http://127.0.0.1:50607/", "http://127.0.0.1:50607/fleet.json?x=1", "https://127.0.0.1:50607/fleet.json",
                    "http://%s:50607/fleet.json" % ip(8, 8, 4, 4), "http://example.org:50607/fleet.json",
                    "http://127.0.0.1/fleet.json", 12):
            with self.assertRaises(jr.Bad, msg=bad):
                jr.fleet_url(bad)

    def test_settings_keep_it_written_one_way_and_refuse_a_wrong_one_by_its_field(self):
        h = Home()
        try:
            s = cfg_with([], fleet_url=" 127.0.0.1:50607/fleet.json ")
            self.assertEqual(s["fleet_url"], "http://127.0.0.1:50607/fleet.json")
            self.assertEqual(cfg_with([])["fleet_url"], "")
            with self.assertRaises(jr.Bad) as c:
                cfg_with([], fleet_url="http://127.0.0.1:50607/panel")
            self.assertEqual(c.exception.field, "fleet_url")
        finally:
            h.cleanup()


class TheDocument(unittest.TestCase):
    def test_its_keys_are_read_and_a_wrong_value_dropped_never_guessed(self):
        got = jr.fleet_parse(doc(
            entry("slot1", 1236, "Example-31B.F8-NVFP4.basalt", engine="basalt", model_label="Example 31B",
                  model_kind="main", family="Example 4", size="31B", extra={"ignored": True}),
            entry("slot2", 1237, "C:/models/example-12b.Q4_K_M.gguf", state="starting", model_kind="draft-mtp"),
            entry("slot3", 1238, "", state="stopped", forwarded=False),
            entry("slot4", 1239, state="flying", engine="other", forwarded="yes", ctx=True, model_kind="Not Ok"),
            entry("slot1", 1240),                                   # an id again: the first is kept
            entry("bad id", 1241), entry("slot6", 0), entry("slot7", True), "not an object"))
        self.assertEqual([g["slot"] for g in got], ["slot1", "slot2", "slot3", "slot4"])
        a, b, c, d = got
        self.assertEqual((a["engine"], a["model_label"], a["family"], a["size"], a["ctx"], a["state"]),
                         ("Basalt", "Example 31B", "Example 4", "31B", 8192, "running"))
        self.assertEqual((b["model"], b["state"], b["ctx"], b["model_kind"]), ("example-12b.Q4_K_M.gguf", "starting",
                                                                             None, "draft-mtp"))
        self.assertEqual((c["model"], c["forwarded"]), ("", False))
        self.assertEqual((d["state"], d["engine"], d["forwarded"], d["ctx"], d["model_kind"]), ("", "", None, None, ""))

    def test_another_format_is_not_read(self):
        self.assertIsNone(jr.fleet_parse(doc(entry("slot1", 1236), fmt="pandorum-fleet/2")))
        self.assertIsNone(jr.fleet_parse([]))
        self.assertIsNone(jr.fleet_parse({"format": "pandorum-fleet/1", "servers": {}}))


class TheMerge(unittest.TestCase):
    """fleet_merge on its own: which servers of the list get a card, and which cards get its word."""

    def merge(self, want, fleet, fhost):
        jr.Runner.fleet_merge(want, jr.fleet_parse(doc(*fleet)), fhost)
        return want

    def test_another_pc_gives_cards_only_for_servers_it_forwards_and_that_are_not_stopped(self):
        pc = ip(192, 168, 7, 20)
        w = self.merge({}, [entry("slot1", 1236, "a.gguf"), entry("slot2", 1237, "b.gguf", forwarded=False),
                            entry("slot3", 1238, "", state="stopped"), entry("slot4", 1239, "d.gguf", state="error")], pc)
        self.assertEqual(sorted(w), ["%s:1236" % pc, "%s:1239" % pc])
        x = w["%s:1236" % pc]
        self.assertEqual((x["host"], x["listed"], x["label"], x["slot"], x["fleet"]["model"]),
                         (pc, False, "Server 1: example card", "slot1", "a.gguf"))

    def test_a_line_of_settings_at_that_address_gets_its_word_its_label_and_its_id(self):
        pc = ip(192, 168, 7, 20)
        want = {"%s:1237" % pc: {"host": pc, "port": 1237, "label": "", "slot": "", "listed": True}}
        w = self.merge(want, [entry("slot2", 1237, "b.gguf", forwarded=False)], pc)
        self.assertEqual((w["%s:1237" % pc]["slot"], w["%s:1237" % pc]["fleet"]["forwarded"]), ("slot2", False))

    def test_this_pcs_list_joins_the_folders_servers_by_id_and_port_and_adds_what_the_folder_lacks(self):
        want = {"127.0.0.1:1236": {"host": "127.0.0.1", "port": 1236, "label": "folder's label", "slot": "slot1",
                                   "listed": False}}
        w = self.merge(want, [entry("slot1", 1236, "a.gguf"), entry("slot2", 1237, "b.gguf", forwarded=False),
                              entry("slot3", 1238, "", state="stopped")], "127.0.0.1")
        self.assertEqual(sorted(w), ["127.0.0.1:1236", "127.0.0.1:1237"])     # this PC reaches what is not forwarded
        self.assertEqual(w["127.0.0.1:1236"]["label"], "folder's label")      # the folder's label stays
        self.assertEqual(w["127.0.0.1:1236"]["fleet"]["model"], "a.gguf")
        self.assertTrue(jr.on_this_pc("127.0.0.2") and jr.on_this_pc("::1") and jr.on_this_pc("localhost"))
        self.assertFalse(jr.on_this_pc(ip(192, 168, 7, 20)))


class OnTheCards(unittest.TestCase):
    def setUp(self):
        self.h = Home()
        self.stops = []
        self.fleet_port = jr.FLEET_PORT

    def tearDown(self):
        jr.FLEET_PORT = self.fleet_port
        for f in self.stops:
            f.stop()
        self.h.cleanup()

    def keep(self, f):
        self.stops.append(f)
        return f

    def test_a_running_server_is_headed_by_its_models_own_name_and_keeps_its_files_name_as_its_title(self):
        srv = self.keep(Fake(alias="", model="Example-31B.F8-NVFP4.basalt"))
        down = refused_port()
        fl = self.keep(FakeFleet(doc(
            entry("slot1", srv.port, "Example-31B.F8-NVFP4.basalt", engine="basalt", model_label="Example 31B",
                  family="Example 4", size="31B", model_kind="decision"),
            entry("slot2", down, "example-12b.Q4_K_M.gguf", state="starting"),
            entry("slot3", refused_port(), "", state="stopped"))))
        R = runner(cfg_with([], fleet_url=fl.url, panel_servers="never"), monitor=False)
        c = cards(R)
        self.assertEqual(sorted(c), sorted(["127.0.0.1:%d" % srv.port, "127.0.0.1:%d" % down]))
        a = c["127.0.0.1:%d" % srv.port]
        self.assertEqual((a["label"], a["heading"], a["reported"], a["engine"], a["family"], a["pkind"]),
                         ("Example-31B.F8-NVFP4", "Example 31B", "Server 1: example card", "Basalt", "Example 4 31B",
                          "decision"))
        self.assertEqual(a["names"], ["example-31b"])                  # its tag, as 1.8 reads it, unchanged
        self.assertEqual(R.title_of("127.0.0.1:%d" % srv.port), "Example-31B.F8-NVFP4")
        b = c["127.0.0.1:%d" % down]
        self.assertEqual((b["pstate"], b["starting"], b["label"], b.get("heading")),
                         ("starting", "example-12b.Q4_K_M.gguf", "Server 2: example card", None))
        self.assertEqual(R.name_keys().get("slot2"), "127.0.0.1:%d" % down)    # its id, as a folder's
        self.assertIn("read: 3 servers", R.fleet["said"])

    def test_a_server_running_another_model_than_the_list_names_gets_none_of_its_models_words(self):
        srv = self.keep(Fake(alias="", model="example-8b.Q5_K_M.gguf"))
        fl = self.keep(FakeFleet(doc(entry("slot1", srv.port, "Example-31B.F8.basalt", model_label="Example 31B",
                                           family="Example 4", size="31B"))))
        R = runner(cfg_with([], fleet_url=fl.url, panel_servers="never"), monitor=False)
        a = cards(R)["127.0.0.1:%d" % srv.port]
        self.assertEqual((a["label"], a.get("heading"), a.get("family"), a["engine"]),
                         ("example-8b.Q5_K_M", None, None, "llama.cpp"))

    def test_on_pandorumllms_pc_its_default_port_is_looked_at_and_joins_its_folder(self):
        srv = self.keep(Fake(alias="", model="example-12b.Q4_K_M.gguf"))
        fl = self.keep(FakeFleet(doc(entry("slot1", srv.port, "example-12b.Q4_K_M.gguf", model_label="Example 12B"))))
        jr.FLEET_PORT = fl.port
        panel(os.path.join(jr.HERE, "PandorumLLM"), [("slot1", "folder label", srv.port)])
        R = runner(cfg_with([]), monitor=False)
        c = cards(R)
        self.assertEqual(list(c), ["127.0.0.1:%d" % srv.port])
        self.assertEqual((c["127.0.0.1:%d" % srv.port]["heading"], c["127.0.0.1:%d" % srv.port]["reported"]),
                         ("Example 12B", "folder label"))
        self.assertTrue(R.fleet["auto"])

    def test_never_and_no_folder_look_at_no_port_by_themselves(self):
        fl = self.keep(FakeFleet(doc()))
        jr.FLEET_PORT = fl.port
        R = runner(cfg_with([], panel_servers="never"), monitor=False)
        self.assertEqual((fl.gets, R.fleet["url"]), (0, ""))

    def test_a_list_switched_off_says_so_and_gives_no_cards(self):
        fl = self.keep(FakeFleet(doc(entry("slot1", refused_port(), "a.gguf")), status=404))
        R = runner(cfg_with([], fleet_url=fl.url, panel_servers="never"), monitor=False)
        self.assertEqual(cards(R), {})
        self.assertIn("Server list is off", R.fleet["said"])
        fl.status = 403
        R.sync_servers()
        self.assertIn("Remote Access is off", R.fleet["said"])

    def test_with_the_list_off_or_missing_the_cards_are_1_8s_exactly(self):
        """The owner's rule for 1.9: a list not switched on, refused, or from a PandorumLLM before patch60 changes
        nothing: the cards are read as 1.8 reads them (the folder, Settings' lines, each server's loaded model)."""
        mine = self.keep(Fake(alias="", model="example-12b.Q4_K_M.gguf"))
        other = self.keep(Fake(alias="", model="example-8b.Q5_K_M.gguf"))
        panel(os.path.join(jr.HERE, "PandorumLLM"), [("slot1", "folder label", mine.port)])
        lines = [("http://127.0.0.1:%d" % other.port, "")]
        base = cards(runner(cfg_with(lines), monitor=False))           # nothing at the default port: 1.8's read
        page = self.keep(FakeFleet(doc(entry("slot1", mine.port, "example-12b.Q4_K_M.gguf", model_label="Example 12B"))))
        for status in (404, 403):
            page.status = status
            jr.FLEET_PORT = page.port                                   # switched off, or this PC not let in
            self.assertEqual(cards(runner(cfg_with(lines), monitor=False)), base, status)
        page.status, page.document = 200, {"error": "an older panel's answer"}      # before patch60
        self.assertEqual(cards(runner(cfg_with(lines), monitor=False)), base)
        set_ = cards(runner(cfg_with(lines, fleet_url="http://127.0.0.1:%d/fleet.json" % refused_port()), monitor=False))
        self.assertEqual(set_, base)                                    # an address set where nothing answers
        self.assertEqual(sorted(base), sorted(["127.0.0.1:%d" % mine.port, "127.0.0.1:%d" % other.port]))
        self.assertNotIn("heading", base["127.0.0.1:%d" % mine.port])

    def test_one_missed_look_keeps_its_last_word_for_a_while_then_lets_it_go(self):
        srv = self.keep(Fake(alias="", model="example-12b.Q4_K_M.gguf"))
        fl = FakeFleet(doc(entry("slot1", srv.port, "example-12b.Q4_K_M.gguf", model_label="Example 12B")))
        R = runner(cfg_with([], fleet_url=fl.url, panel_servers="never"), monitor=False)
        fl.stop()
        R.sync_servers()
        self.assertEqual(cards(R)["127.0.0.1:%d" % srv.port]["heading"], "Example 12B")
        self.assertIn("nothing answers", R.fleet["said"])
        R.fleet["good"] = time.time() - 40
        R.sync_servers()
        self.assertEqual(cards(R), {})

    def test_settings_show_how_the_list_was_read(self):
        fl = self.keep(FakeFleet(doc()))
        R = runner(cfg_with([], fleet_url=fl.url, panel_servers="never"), monitor=False)
        self.assertEqual((R.fleet["url"], R.fleet["auto"], R.fleet["said"]), (fl.url, False, "read: 0 servers"))


if __name__ == "__main__":
    unittest.main()
