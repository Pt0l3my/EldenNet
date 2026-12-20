"""The Chat tab (1.3, B): replies streamed from /v1/chat/completions, Stop cut upstream, attachments and their
refusals, the game-safety holds, a chat message before the next job item, Export, Clear, and nothing written."""
import json
import os
import socket
import struct
import time
import unittest

from _harness import Fake, Home, LiveApp, jr, wait

SECRET = "zebra-quartz-7731"                 # chat text: it must never reach a file


def gif():
    return b"GIF89a" + struct.pack("<HH", 3, 2) + b"\x00\x00\x00;"


def webp():
    body = b"VP8L" + struct.pack("<I", 5) + b"\x2f" + struct.pack("<I", (9 - 1) | ((7 - 1) << 14)) + b"\x00"
    return b"RIFF" + struct.pack("<I", 4 + len(body)) + b"WEBP" + body


class Chat(unittest.TestCase):
    def setUp(self):
        self.h = Home()
        self.fakes = []

    def tearDown(self):
        self.app.close()
        for f in self.fakes:
            f.stop()
        self.h.cleanup()

    def start(self, servers, **settings):
        s = {"servers": [{"url": f.url, "name": n} for f, n in servers], "output_dir": os.path.join(jr.HERE, "out")}
        s.update(settings)
        self.h.write_settings(s)
        self.app = LiveApp(self.h)
        self.fakes += [f for f, _ in servers]
        keys = ["127.0.0.1:%d" % f.port for f, _ in servers]
        wait(lambda: all(x["up"] and x["model"] for x in self.app.get("/api/state")[1]["servers"]), 5)
        return keys

    def view(self, key, ver=0):
        return self.app.get("/api/chat?key=%s&ver=%d" % (key, ver))[1]

    def last(self, key):
        v = self.view(key)
        return v["msgs"][-1] if v["msgs"] else None

    def wait_state(self, key, *states, t=10):
        return wait(lambda: (self.last(key) or {}).get("state") in states, t)

    def test_streams_and_stop_cuts_upstream(self):
        f = Fake(delay=0.04, tokens=["w%d " % i for i in range(80)])
        key, = self.start([(f, "writer")])
        self.assertEqual(self.app.post("/api/chat/send", {"key": key, "text": SECRET})[0], 200)
        seen = set()
        wait(lambda: seen.add(len((self.last(key) or {}).get("text", ""))) or len(seen) > 3, 5)
        self.assertGreater(len(seen), 3)                                  # the reply grows as it streams
        v = self.view(key)
        st, same = self.app.get("/api/chat?key=%s&ver=%d&wait=1" % (key, v["ver"]))
        self.assertTrue("msgs" in same)                                    # the long poll answers at the next token
        self.app.post("/api/chat/stop", {"key": key})
        self.assertTrue(self.wait_state(key, "stopped"))
        self.assertTrue(wait(lambda: f.stopped == 1, 5))                 # the server stopped generating
        m = self.last(key)
        self.assertTrue(m["text"].startswith("w0 w1"))
        self.assertLess(len(m["text"].split()), 80)
        self.assertEqual(f.requests[-1]["messages"][-1], {"role": "user", "content": SECRET})
        self.assertTrue(f.requests[-1]["cache_prompt"])

    def test_a_finished_reply_has_its_figures_and_the_settings_apply(self):
        f = Fake()
        key, = self.start([(f, "writer")])
        self.assertEqual(self.app.post("/api/chat/set", {"key": key, "system": "Be brief.", "temperature": 0.2,
                                                         "max_tokens": 64, "thinking": True})[0], 200)
        self.assertEqual(self.app.post("/api/chat/set", {"key": key, "temperature": 3})[0], 400)
        self.assertEqual(self.app.post("/api/chat/set", {"key": key, "max_tokens": 99999})[0], 400)
        self.app.post("/api/chat/send", {"key": key, "text": "hello"})
        self.assertTrue(self.wait_state(key, "done"))
        m = self.last(key)
        self.assertEqual(m["stats"]["completion_tokens"], 3)
        self.assertEqual(m["stats"]["prompt_tokens"], 12)
        self.assertEqual(m["stats"]["tokens_per_s"], 42.5)
        self.assertIsNotNone(m["stats"]["first_token_s"])
        b = f.requests[-1]
        self.assertEqual((b["messages"][0], b["temperature"], b["max_tokens"], b["enable_thinking"]),
                         ({"role": "system", "content": "Be brief."}, 0.2, 64, True))
        self.app.post("/api/chat/send", {"key": key, "text": "and again"})
        self.assertTrue(self.wait_state(key, "done"))
        roles = [x["role"] for x in f.requests[-1]["messages"]]
        self.assertEqual(roles, ["system", "user", "assistant", "user"])

    def test_a_turn_with_no_reply_is_left_out_so_roles_alternate(self):
        f = Fake(status=500)
        key, = self.start([(f, "writer")])
        self.app.post("/api/chat/send", {"key": key, "text": "first"})
        self.assertTrue(self.wait_state(key, "failed"))
        self.assertIn("500", self.last(key)["error"])
        self.assertNotIn(str(f.port), self.last(key)["error"])
        f.cfg["status"] = 200
        self.app.post("/api/chat/send", {"key": key, "text": "second"})
        self.assertTrue(self.wait_state(key, "done"))
        self.assertEqual([x["content"] for x in f.requests[-1]["messages"]], ["second"])

    def test_attachments(self):
        plain, seer = Fake(), Fake(vision=True, alias="seer")
        kp, ks = self.start([(plain, "writer"), (seer, "seer")])
        png = jr.check_image()
        st, r = self.app.attach(kp, "dot.png", png)
        self.assertEqual(st, 400)
        self.assertIn("no vision chip", r["error"])
        for name, data, why in (("a.pdf", b"%PDF-1.7", "not taken"), ("tool.exe", b"MZ\x90\x00", "not taken"),
                                ("fake.png", b"just text", "not a PNG"), ("bad.txt", b"\xff\xfeA\x00", "not UTF-8"),
                                ("nul.md", b"a\x00b", "NUL"), ("big.log", b"x" * (512 * 1024 + 1), "512 KB")):
            with self.subTest(name=name):
                st, r = self.app.attach(ks, name, data)
                self.assertEqual(st, 400)
                self.assertIn(why, r["error"])
        for name, data in (("a.png", png), ("b.gif", gif()), ("c.webp", webp()), ("d.jpg", b"\xff\xd8\xff\xe0" + b"\x00" * 20)):
            st, r = self.app.attach(ks, name, data)
            self.assertEqual((st, r["kind"]), (200, "image"), r)
        self.assertEqual((self.app.attach(ks, "e.png", png)[1]["error"]), "4 images a message at most")
        st, r = self.app.attach(ks, "notes.md", b"# Notes\n```\ncode\n```\n" + SECRET.encode())
        self.assertEqual(r["lang"], "md")
        for i in range(3):
            self.assertEqual(self.app.attach(ks, "f%d.py" % i, b"print(1)\n")[0], 200)
        self.assertEqual(self.app.attach(ks, "g.txt", b"x")[1]["error"], "8 files a message at most")
        v = self.view(ks)
        self.assertEqual(len(v["pending"]), 8)
        gone = v["pending"][-1]["id"]
        self.assertEqual(self.app.post("/api/chat/unattach", {"key": ks, "id": gone})[0], 200)
        st, h, body = self.app.request("GET", "/api/chat/file?key=%s&id=%s" % (ks, v["pending"][0]["id"]))
        self.assertEqual((st, h["content-type"], body), (200, "image/png", png))
        self.assertEqual(self.app.request("GET", "/api/chat/file?key=%s&id=%s" % (ks, v["pending"][4]["id"]))[0], 400)
        self.app.post("/api/chat/send", {"key": ks, "text": "What is in these?"})
        self.assertTrue(self.wait_state(ks, "done"))
        content = seer.requests[-1]["messages"][-1]["content"]
        self.assertEqual([p["type"] for p in content], ["text"] + ["image_url"] * 4)
        self.assertTrue(content[1]["image_url"]["url"].startswith("data:image/png;base64,"))
        self.assertTrue(content[2]["image_url"]["url"].startswith("data:image/gif;base64,"))
        self.assertTrue(content[3]["image_url"]["url"].startswith("data:image/webp;base64,"))
        self.assertIn("File: notes.md\n````md\n# Notes\n```\ncode\n```", content[0]["text"])
        self.assertIn("File: f0.py\n```py\nprint(1)\n```", content[0]["text"])

    def test_the_attachment_body_is_capped_before_it_is_read(self):
        f = Fake(vision=True)
        key, = self.start([(f, "writer")])
        a = self.app
        s = socket.create_connection(("127.0.0.1", a.port), timeout=5)
        s.sendall(("POST /api/chat/attach?key=%s HTTP/1.1\r\nHost: 127.0.0.1:%d\r\nOrigin: http://127.0.0.1:%d\r\n"
                   "Cookie: %s\r\nX-Jobrunner-Token: %s\r\nContent-Length: %d\r\n\r\n"
                   % (key, a.port, a.port, a.cookie, a.token, (8 << 20) + (65 << 10))).encode())
        first = s.recv(4096)
        s.close()
        self.assertTrue(first.startswith(b"HTTP/1.1 413"), first[:60])

    def test_pause_while_i_play_holds_chat(self):
        f = Fake(delay=0.05, tokens=["w%d " % i for i in range(60)])
        key, = self.start([(f, "writer")])
        self.app.post("/api/play", {"on": True})
        st, r = self.app.post("/api/chat/send", {"key": key, "text": "hi"})
        self.assertEqual((st, r["error"]), (400, "paused while you play: nothing is sent"))
        self.app.post("/api/play", {"on": False})
        self.app.post("/api/chat/send", {"key": key, "text": "hi"})
        self.assertTrue(wait(lambda: len((self.last(key) or {}).get("text", "")) > 10, 5))
        self.app.post("/api/play", {"on": True})                          # cut, and back to waiting
        self.assertTrue(wait(lambda: f.stopped == 1, 5))
        self.assertTrue(self.wait_state(key, "waiting"))
        m = self.last(key)
        self.assertTrue(m["held"])
        self.assertEqual(m["text"], "")
        self.assertIn("paused while you play", self.view(key)["wait"])
        time.sleep(0.4)
        self.assertEqual(len(f.requests), 1)
        self.app.post("/api/play", {"on": False})
        self.assertTrue(self.wait_state(key, "done"))
        self.assertEqual(len(f.requests), 2)

    def test_a_busy_or_auto_paused_server_makes_the_message_wait_with_cancel(self):
        f = Fake(busy=True)
        key, = self.start([(f, "writer")], autopause_min=10)
        self.app.post("/api/chat/send", {"key": key, "text": "hi"})
        self.assertTrue(wait(lambda: "the game used it" in self.view(key)["wait"], 5), self.view(key)["wait"])
        self.app.post("/api/chat/stop", {"key": key})                     # Cancel
        self.assertTrue(self.wait_state(key, "cancelled"))
        self.assertEqual(f.requests, [])
        self.app.close()
        f2 = Fake(busy=True)
        self.h.cleanup()
        self.h = Home()
        key, = self.start([(f2, "writer")], autopause_min=0)
        self.app.post("/api/chat/send", {"key": key, "text": "hi"})
        self.assertTrue(wait(lambda: "busy with a request this tool did not send" in self.view(key)["wait"], 5),
                        self.view(key)["wait"])
        f2.cfg["busy"] = False
        self.assertTrue(self.wait_state(key, "done"))

    def test_chat_goes_before_the_next_job_item_and_never_cuts_one(self):
        f = Fake(delay=0.05, tokens=["w%d " % i for i in range(16)])
        key, = self.start([(f, "writer")])
        raw = json.dumps({"format": "jobpack/1", "name": "q", "server": "writer",
                          "items": [{"id": "j1", "prompt": "one"}, {"id": "j2", "prompt": "two"}]}).encode()
        import base64
        st, r = self.app.post("/api/drop", {"name": "q.json", "data": base64.b64encode(raw).decode()})
        self.app.post("/api/act", {"id": r["id"], "what": "start"})
        self.assertTrue(wait(lambda: len(f.requests) == 1, 5))
        self.app.post("/api/chat/send", {"key": key, "text": SECRET})
        self.assertTrue(wait(lambda: "job item running" in self.view(key)["wait"], 3), self.view(key)["wait"])
        self.assertTrue(self.wait_state(key, "done", t=15))
        wait(lambda: len(f.requests) == 3, 10)
        order = [b["messages"][-1]["content"] for b in f.requests]
        self.assertEqual(order, ["one", SECRET, "two"])
        self.assertEqual(f.stopped, 0)

    def test_export_clear_and_nothing_on_disk(self):
        f = Fake(vision=True, alias="seer")
        key, = self.start([(f, "seer")])
        self.app.attach(key, "dot.png", jr.check_image())
        self.app.attach(key, "notes.md", b"some notes")
        self.app.post("/api/chat/send", {"key": key, "text": SECRET})
        self.assertTrue(self.wait_state(key, "done"))
        st, h, body = self.app.request("GET", "/api/chat/export?key=" + key)
        md = body.decode()
        self.assertEqual(st, 200)
        self.assertIn("attachment; filename=\"chat-seer-", h["content-disposition"])
        self.assertIn("# Chat with seer", md)
        self.assertIn("- Model: seer.gguf", md)
        self.assertIn("Attached: dot.png (image, 1 KB), notes.md (text, 1 KB)", md)
        self.assertIn(SECRET, md)
        self.assertNotIn("127.0.0.1", md)
        self.assertNotIn(str(f.port), md)
        self.assertEqual(self.app.get("/api/feed?ver=-1")[1]["rows"], [])  # chat is never in the Payloads tab
        for dp, _, fn in os.walk(jr.HERE):
            for n in fn:
                with open(os.path.join(dp, n), "rb") as fh:
                    self.assertNotIn(SECRET.encode(), fh.read(), n)
        self.app.post("/api/chat/clear", {"key": key})
        v = self.view(key)
        self.assertEqual((v["ids"], v["pending"]), ([], []))


if __name__ == "__main__":
    unittest.main()
