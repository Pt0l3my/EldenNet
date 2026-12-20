"""Settings: 1.2's (and 1.0's) carried over (1.3, A.1; since 1.8 a server is an address alone, named by its model),
keys this version does not know left out with a note, and the review's item 7 (type errors in settings and
handlers)."""
import json
import os
import unittest

from _harness import Home, ip, jr


class Migration(unittest.TestCase):
    def setUp(self):
        self.h = Home()

    def tearDown(self):
        self.h.cleanup()

    def test_12_servers_on_another_pc_become_entries_at_its_address(self):
        ai = ip(192, 168, 0, 20)
        notes = []
        s = jr.settings_check({"port": 0, "panel_dir": "", "remote_on": True, "remote_ip": ai,
                               "names": {"writer": 1236, "judge": 1237, "seer": 1238},
                               "defaults": {"max_tokens": 300, "temperature": 0.5, "thinking": True},
                               "caps": {"file_mb": 4, "items": 2000, "runs": 5000, "max_tokens": 2048, "timeout_s": 200},
                               "output_dir": os.path.join(jr.HERE, "o"), "autopause_min": 5, "include_messages": False},
                              notes)
        self.assertEqual(s["servers"], [{"url": "http://%s:1236" % ai}, {"url": "http://%s:1237" % ai},
                                        {"url": "http://%s:1238" % ai}])      # 1.8: each named by its model
        self.assertEqual(s["scan"]["host"], ai)                   # Find servers starts on the AI PC
        self.assertEqual(s["defaults"], {"max_tokens": 300, "temperature": 0.5, "thinking": True})
        self.assertEqual((s["caps"]["file_mb"], s["caps"]["timeout_s"], s["autopause_min"], s["include_messages"]),
                         (4, 200, 5, False))
        self.assertNotIn("names", s)
        self.assertNotIn("remote_on", s)
        self.assertTrue(any("1.2" in n for n in notes))
        self.assertIn("1.8 names each server by the model it has loaded: 3 names typed in Settings let go", notes)

    def test_12_on_this_pc_keeps_the_names_here_and_the_address_for_find_servers(self):
        ai = ip(10, 1, 2, 3)
        s = jr.settings_check({"remote_on": False, "remote_ip": ai, "names": {"writer": 1236}})
        self.assertEqual(s["servers"], [{"url": "http://127.0.0.1:1236"}])
        self.assertEqual(s["scan"]["host"], ai)

    def test_12_file_read_at_start(self):
        ai = ip(192, 168, 0, 20)
        self.h.write_settings({"remote_on": True, "remote_ip": ai, "names": {"judge": 1237}, "panel_dir": ""})
        s = jr.settings_load()
        self.assertEqual(s["servers"], [{"url": "http://%s:1237" % ai}])
        with open(jr.STARTLOG, encoding="utf-8") as fh:
            self.assertIn("1.2's settings carried over", fh.read())

    def test_a_12_address_off_the_home_network_is_left_out_with_a_note(self):
        notes = []
        s = jr.settings_check({"remote_on": True, "remote_ip": "198.18.0.5", "names": {"writer": 1236}}, notes)
        self.assertEqual(s["servers"], [{"url": "http://127.0.0.1:1236"}])
        self.assertTrue(any("left out" in n for n in notes))

    def test_10_servers(self):
        s = jr.settings_check({"servers": {"writer": {"url": "http://127.0.0.1:1236/"}, "judge": {"url": "http://x:1237"}}})
        self.assertEqual(s["servers"], [{"url": "http://127.0.0.1:1236"}, {"url": "http://127.0.0.1:1237"}])

    def test_keys_this_version_does_not_know_are_left_out(self):
        notes = []
        s = jr.settings_check({"theme": "dark", "port": 0}, notes)
        self.assertNotIn("theme", s)
        self.assertTrue(any("theme" in n for n in notes))


class Checks(unittest.TestCase):
    def setUp(self):
        self.h = Home()

    def tearDown(self):
        self.h.cleanup()

    def test_item7_types(self):
        for bad in ({"defaults": [1]}, {"caps": "big"}, {"defaults": {"max_tokens": True}},
                    {"defaults": {"temperature": True}}, {"caps": {"timeout_s": 5.5}}, {"servers": "x"},
                    {"servers": [1]}, {"servers": [{"url": 5}]}, {"port": True},
                    {"port": 80}, {"autopause_min": False}, {"output_dir": ""}, {"scan": {"host": "8.8.8.8"}},
                    {"scan": {"from": 300, "to": 200}}):
            with self.subTest(bad=bad):
                with self.assertRaises(jr.Bad):
                    jr.settings_check(bad)
        with self.assertRaises(jr.Bad):
            jr.settings_check([1, 2])

    def test_item7_a_bad_file_never_stops_the_start(self):
        for text in ("[1, 2]", '{"defaults": 5}', "{not json", '{"caps": {"items": "x"}}', "[" * 100000):
            with self.subTest(text=text[:20]):
                with open(jr.CONFIG, "w", encoding="utf-8") as fh:
                    fh.write(text)
                s = jr.settings_load()
                self.assertEqual(s["caps"], jr.defaults()["caps"])
        with open(jr.STARTLOG, encoding="utf-8") as fh:
            self.assertIn("the defaults are used", fh.read())

    def test_the_server_list(self):
        a, b = ip(192, 168, 0, 20), ip(10, 1, 2, 3)
        s = jr.settings_check({"servers": [{"url": "http://%s:1236" % a, "name": "writer"},
                                           {"url": a + ":1236"},                         # adds nothing
                                           {"url": "http://%s:1236/" % a, "name": "writer"},  # the same again
                                           {"url": "http://%s:1300" % b, "name": ""},
                                           {"url": "http://[fd00::7]:1236", "name": "seer"}]})
        self.assertEqual(s["servers"], [{"url": "http://%s:1236" % a}, {"url": "http://%s:1300" % b},
                                        {"url": "http://[fd00::7]:1236"}])     # 1.8: addresses; names let go
        s = jr.settings_check({"servers": [{"url": "http://%s:1" % a, "name": "w"}, {"url": "http://%s:2" % a, "name": "w"}]})
        self.assertEqual(len(s["servers"]), 2)                        # a name twice no longer matters: none is kept
        with self.assertRaises(jr.Bad) as c:
            jr.settings_check({"servers": [{"url": "http://%s:1" % a}, {"url": "http://8.8.8.8:1"}]})
        self.assertEqual(c.exception.field, "servers.1")
        self.assertIn("home network", str(c.exception))

    def test_written_and_read_back(self):
        s = jr.settings_check({"servers": [{"url": "http://127.0.0.1:1236", "name": "writer"}]})
        with open(jr.CONFIG, "w", encoding="utf-8") as fh:
            json.dump(s, fh)
        self.assertEqual(jr.settings_load(), s)


if __name__ == "__main__":
    unittest.main()
