"""The page's server: only this page gets in - its Host, its Origin on a write, Fetch Metadata, the cookie its one-time
ticket was swapped for (the review's item 21) and the token on /api/; a refused request never leaves its body on the
connection (item 4); odd requests get an answer (item 7); and a second start finds the first."""
import json
import os
import socket
import time
import unittest

from _harness import Fake, Home, LiveApp, jr, read, wait


class Guards(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.h = Home()
        cls.f = Fake()
        cls.h.write_settings({"servers": [{"url": cls.f.url, "name": "writer"}], "output_dir": os.path.join(jr.HERE, "out")})
        cls.app = LiveApp(cls.h)

    @classmethod
    def tearDownClass(cls):
        cls.app.close()
        cls.f.stop()
        cls.h.cleanup()

    def test_the_page_and_the_api_need_the_cookie(self):
        a = self.app
        self.assertEqual(a.request("GET", "/api/state")[0], 200)
        st, h, body = a.request("GET", "/", cookie=False)
        self.assertEqual(st, 403)
        self.assertIn(b"LLMJobrunner.exe", body)
        self.assertNotIn(a.token.encode(), body)
        self.assertEqual(a.request("GET", "/api/state", cookie=False)[0], 403)
        self.assertEqual(a.request("GET", "/alive", cookie=False)[0], 403)
        self.assertEqual(a.request("GET", "/api/state", headers={"Cookie": "jobrunner_%d=forged" % a.port})[0], 403)
        st, h, body = a.request("GET", "/")
        self.assertEqual(st, 200)
        self.assertIn(a.token.encode(), body)

    def test_the_ticket_is_used_once_and_a_new_one_is_written(self):
        a = self.app
        port, t1 = read(jr.PORTFILE).split()
        self.assertEqual(int(port), a.port)
        st, h, _ = a.request("GET", "/?ticket=" + t1, cookie=False)
        self.assertEqual(st, 303)
        self.assertIn("HttpOnly", h["set-cookie"])
        self.assertIn("SameSite=Strict", h["set-cookie"])
        st, _, body = a.request("GET", "/?ticket=" + t1, cookie=False)
        self.assertEqual(st, 403)
        self.assertIn(b"used already", body)
        self.assertEqual(a.request("GET", "/?ticket=" + t1)[0], 303)          # with the cookie: just the page
        t2 = read(jr.PORTFILE).split()[1]
        self.assertNotEqual(t1, t2)
        self.assertEqual(a.request("GET", "/?ticket=wrong", cookie=False)[0], 403)

    def test_host_origin_token_and_fetch_metadata(self):
        a = self.app
        self.assertEqual(a.request("GET", "/api/state", headers={"Host": "evil.example:%d" % a.port})[0], 403)
        self.assertEqual(a.request("GET", "/api/state", token=False)[0], 403)
        self.assertEqual(a.request("POST", "/api/play", {"on": False}, origin=False)[0], 403)
        self.assertEqual(a.request("POST", "/api/play", {"on": False}, headers={"Origin": "http://evil.example"})[0], 403)
        for site, code in (("cross-site", 403), ("same-site", 403), ("same-origin", 200), ("none", 200)):
            with self.subTest(site=site):
                self.assertEqual(a.request("GET", "/api/state", headers={"Sec-Fetch-Site": site})[0], code)
        st, h, _ = a.request("GET", "/api/state")
        self.assertEqual(h["cross-origin-opener-policy"], "same-origin")
        self.assertIn("default-src 'none'", h["content-security-policy"])
        self.assertNotIn("access-control-allow-origin", h)

    def test_item4_a_refused_request_closes_its_connection(self):
        a = self.app
        smuggled = b"GET /alive HTTP/1.1\r\nHost: 127.0.0.1:%d\r\n\r\n" % a.port
        s = socket.create_connection(("127.0.0.1", a.port), timeout=5)
        s.sendall(b"POST /api/play HTTP/1.1\r\nHost: 127.0.0.1:%d\r\nOrigin: http://127.0.0.1:%d\r\n"
                  b"Content-Type: application/json\r\nContent-Length: %d\r\n\r\n%s" % (a.port, a.port, len(smuggled), smuggled))
        got = b""
        while True:
            b = s.recv(65536)
            if not b:
                break
            got += b
        s.close()
        self.assertTrue(got.startswith(b"HTTP/1.1 403"), got[:40])
        self.assertIn(b"Connection: close", got)
        self.assertEqual(got.count(b"HTTP/1.1"), 1)                      # the body was never read as a request
        for hd, code in (({"Transfer-Encoding": "chunked"}, 400), ({}, 411)):
            s = socket.create_connection(("127.0.0.1", a.port), timeout=5)
            head = "".join("%s: %s\r\n" % kv for kv in hd.items())
            s.sendall(("POST /api/play HTTP/1.1\r\nHost: 127.0.0.1:%d\r\nOrigin: http://127.0.0.1:%d\r\n%s%s\r\n"
                       % (a.port, a.port, a.cookie and "Cookie: %s\r\n" % a.cookie, "X-Jobrunner-Token: %s\r\n%s" % (a.token, head))).encode())
            first = s.recv(4096)
            s.close()
            self.assertTrue(first.startswith(b"HTTP/1.1 %d" % code), first[:40])
        s = socket.create_connection(("127.0.0.1", a.port), timeout=5)    # too large: answered before the body
        s.sendall(("POST /api/settings HTTP/1.1\r\nHost: 127.0.0.1:%d\r\nOrigin: http://127.0.0.1:%d\r\nCookie: %s\r\n"
                   "X-Jobrunner-Token: %s\r\nContent-Length: 900000000\r\n\r\n" % (a.port, a.port, a.cookie, a.token)).encode())
        first = s.recv(4096)
        s.close()
        self.assertTrue(first.startswith(b"HTTP/1.1 413"), first[:40])
        self.assertEqual(jr.Handler.timeout, 30)

    def test_item7_odd_requests_get_an_answer(self):
        a = self.app
        st, _, _ = a.request("POST", "/api/settings", b"[" * 100000, raw=True)
        self.assertEqual(st, 400)
        self.assertEqual(a.post("/api/nowait", {"key": 5})[0], 400)
        self.assertEqual(a.post("/api/act", {"id": {}, "what": []})[0], 400)
        self.assertEqual(a.post("/api/chat/send", {"key": "nope", "text": 5})[0], 400)
        self.assertEqual(a.request("GET", "/api/job?id=x&ver=notanumber")[0], 400)
        self.assertEqual(a.request("DELETE", "/api/state")[0], 405)
        self.assertEqual(a.get("/api/state")[0], 200)                       # and it still answers

    def test_settings_over_http(self):
        a = self.app
        st, s = a.get("/api/settings")
        self.assertEqual(st, 200)
        body = dict(s, servers=s["servers"] + [{"url": "http://8.8.8.8:1", "name": ""}])
        body.pop("panel_found")
        st, r = a.post("/api/settings", body)
        self.assertEqual((st, r["field"]), (400, "servers.1"))
        st, r = a.post("/api/servers/add", {"url": "127.0.0.1:%d" % self.f.port})
        self.assertEqual(st, 200)
        self.assertEqual(len(r["servers"]), 1)                              # already listed: nothing added

    def test_a_second_start_finds_the_first(self):
        self.assertEqual(jr.running_port(), self.app.port)


class SecondStart(unittest.TestCase):
    def test_a_second_start_opens_the_running_page(self):
        h = Home()
        app = LiveApp(h)
        try:
            before = read(jr.PORTFILE)
            time.sleep(0.05)
            self.assertEqual(jr.main(["--no-browser"]), 0)                 # it leaves; the port file is fresh
            self.assertEqual(read(jr.PORTFILE), before)
            self.assertTrue(wait(lambda: app.get("/api/state")[0] == 200, 3))
        finally:
            app.close()
            h.cleanup()


if __name__ == "__main__":
    unittest.main()
