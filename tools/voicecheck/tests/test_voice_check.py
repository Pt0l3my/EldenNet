"""Stand-in speech servers of three kinds, and what the check says of each. Run in this folder: python3 -m unittest"""
import base64
import http.server
import io
import json
import os
import re
import sys
import tempfile
import threading
import time
import unittest
import wave

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import voice_check as V  # noqa: E402


def tone(seconds, rate=24000):
    b = io.BytesIO()
    with wave.open(b, "wb") as w:
        w.setnchannels(1), w.setsampwidth(2), w.setframerate(rate)
        w.writeframes(b"".join((4000 if i // 40 % 2 else -4000).to_bytes(2, "little", signed=True)
                               for i in range(int(seconds * rate))))
    return b.getvalue()


SECRET = r"C:\Private\someone\voices"
LAN = ".".join(("10", "9", "8", "7"))


class Stand(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    kind, seen, lock, mute = "engine", [], threading.Lock(), False

    def log_message(self, *a):
        pass

    def give(self, status, body, kind="application/json"):
        body = body if isinstance(body, bytes) else json.dumps(body).encode()
        self.send_response(status)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def body(self):
        return self.rfile.read(int(self.headers.get("Content-Length") or 0))

    def do_GET(self):
        k = self.kind
        if self.path == "/health" and k != "proxy":
            return self.give(200, {"status": "ok", "engine": SECRET})
        if k == "engine" and self.path == "/v1/models":
            return self.give(200, {"data": [{"id": "secret-name-higgs-8b"}]})
        if k == "engine" and self.path == "/v1/audio/voices":
            return self.give(200, {"voices": ["private-person"]})
        if k == "engine" and self.path == "/openapi.json":
            return self.give(200, {"paths": {"/v1/audio/speech": {}, "/v1/files": {}, "/Odd Path": {}}})
        if k == "page" and self.path == "/config":
            return self.give(200, {"version": "5.9.1", "api_prefix": "/gradio_api"})
        if k == "page" and self.path == "/gradio_api/info":
            rows = [{"parameter_default": i, "label": SECRET} for i in range(29)]
            return self.give(200, {"named_endpoints": {"/generate_audio": {"parameters": rows}}})
        if k == "proxy" and self.path == "/gradio_api/call/generate_audio/ev1" and self.mute:
            return self.give(200, b"event: error\ndata: {\"error\": null}\n\n", "text/event-stream")
        if k in ("page", "proxy") and self.path == "/gradio_api/call/generate_audio/ev1":
            self.send_response(200)
            self.send_header("Content-Type", "text/event-stream")
            self.end_headers()
            self.wfile.write(b"event: heartbeat\ndata: null\n\n")
            self.wfile.write(b"event: complete\ndata: " + json.dumps([{"path": "/tmp/x y.wav"}]).encode() + b"\n\n")
            self.close_connection = True
            return None
        if k in ("page", "proxy") and self.path == "/gradio_api/file=/tmp/x%20y.wav":
            return self.give(200, tone(1), "audio/wav")
        return self.give(404, {"error": "none"})

    def do_DELETE(self):
        self.give(200, {})

    def do_POST(self):
        body = self.body()
        if self.kind == "shut":
            return self.give(403, b"")
        if self.kind == "proxy":
            if self.path == "/gradio_api/upload":
                name = re.search(rb'filename="(voice-check-[0-9a-f]{12}\.wav)"', body)
                return self.give(200, ["/kept/ab/" + name[1].decode()]) if name else self.give(400, {"error": "no file"})
            if self.path == "/gradio_api/call/generate_audio":
                data = json.loads(body)["data"]
                assert len(data) == 27 and data[3]["path"].startswith("/kept/ab/voice-check-") and data[0] is None
                self.seen.append(data[1])
                return self.give(200, {"event_id": "ev1"})
            return self.give(404, {"error": "not found"})
        if self.kind == "page":
            if self.path == "/gradio_api/upload":
                assert b'name="files"' in body and b"RIFF" in body
                return self.give(200, [SECRET + r"\up.wav"])
            if self.path == "/gradio_api/call/generate_audio":
                data = json.loads(body)["data"]
                assert len(data) == 29 and data[3]["path"].endswith("up.wav") and data[5] == 5
                self.seen.append(data[1])
                return self.give(200, {"event_id": "ev1"})
            return self.give(404, {"detail": "Not Found"})
        if self.kind == "none":
            return self.give(500, {"error": f"model missing in {SECRET} at http://{LAN}:80/x"})
        if self.path != "/v1/audio/speech":
            return self.give(405, {"error": "no"})
        q = json.loads(body)
        self.seen.append(q)
        if q.get("model") != "secret-name-higgs-8b":
            return self.give(400, {"error": "unknown model"})
        if "voice_ref" in q and not base64.b64decode(q["voice_ref"]["data"]).startswith(b"RIFF"):
            return self.give(400, {"error": "not a WAV"})
        time.sleep(0.01)
        words = len(q["input"].split())
        if q["response_format"] == "pcm":
            return self.give(200, tone(words / 4)[44:], "audio/pcm")
        return self.give(200, tone(words / 4), "audio/wav")


def stand(kind, mute=False):
    h = type("H", (Stand,), {"kind": kind, "seen": [], "mute": mute})
    s = http.server.ThreadingHTTPServer(("127.0.0.1", 0), h)
    threading.Thread(target=s.serve_forever, daemon=True).start()
    return s, h


class TheCheck(unittest.TestCase):
    def go(self, kind, mute=False):
        s, h = stand(kind, mute)
        try:
            with tempfile.TemporaryDirectory() as d:
                where = V.address(f"localhost:{s.server_port}/v1")
                spoke, r = V.run(where, d, say=lambda *_: None, runs=2, timeout=10)
                with open(os.path.join(d, "voice-check.json"), encoding="utf-8") as f:
                    text = f.read()
                return spoke, r, text, sorted(os.listdir(d)), h
        finally:
            s.shutdown()
            s.server_close()

    def private(self, text):
        for word in ("secret", "private", "Private", "someone", "localhost", "127.0", LAN, "up.wav", ":\\\\"):
            self.assertNotIn(word, text)

    def test_a_proxy_that_does_not_say_what_it_is(self):
        spoke, r, text, files, h = self.go("proxy")
        self.assertTrue(spoke)
        self.assertEqual(r["doors"]["skyrimnet_calls"], {"status": 400})
        self.assertEqual((r["gradio"]["works"], r["gradio"]["fields"]), (True, 27))
        self.assertEqual([len(r["gradio"]["words"][n]) for n in ("5", "15", "30")], [2, 2, 2])
        self.assertIn("from-the-sample-page-30-words.wav", files)
        self.private(text)

    def test_why_nothing_was_spoken(self):
        spoke, r, _, _, _ = self.go("proxy", mute=True)
        self.assertFalse(spoke)
        self.assertIn("couldn't make the sound", V.why_not(r))
        spoke, r, _, _, _ = self.go("shut")
        self.assertFalse(spoke)
        self.assertIn("doesn't let this PC in", V.why_not(r))
        r["openai"] = {"fault": {"status": 404}}
        self.assertIn("knows none", V.why_not(r))
        r["doors"] = {"health": {"status": 0}}
        self.assertIn("Nothing answers", V.why_not(r))

    def test_the_engine(self):
        spoke, r, text, files, h = self.go("engine")
        self.assertTrue(spoke)
        o = r["openai"]
        self.assertEqual((o["works"], o["voice"], o["sound"]["form"], o["sound"]["rate"], o["silent"]),
                         (True, "none needed", "wav", 24000, False))
        self.assertEqual([len(o["words"][n]) for n in ("5", "15", "30")], [2, 2, 2])
        self.assertGreater(o["words"]["30"][0]["sound_s"], o["words"]["5"][0]["sound_s"])
        self.assertEqual((o["pcm"]["form"], o["pcm"]["rate_said"]), ("pcm", False))
        self.assertEqual(len(o["two_at_once"]["each"]), 2)
        self.assertIs(o["sample"]["voice_ref"]["broken_one_refused"], True)
        # The other two are spoken because the server passes over fields that it doesn't know: the broken one shows it.
        self.assertIs(o["sample"]["references"]["broken_one_refused"], False)
        self.assertEqual(o["sample"]["upload"]["status"], 405)
        self.assertEqual(r["doors"]["models"], {"status": 200, "count": 1, "known": ["higgs"]})
        self.assertEqual(r["doors"]["voices"]["count"], 1)
        self.assertEqual(r["doors"]["contract"]["speech_paths"], ["/v1/audio/speech"])
        self.assertIn("server-voice-30-words.wav", files)
        self.assertIn("from-the-sample-voice_ref.wav", files)
        self.private(text)

    def test_the_page(self):
        spoke, r, text, files, h = self.go("page")
        self.assertTrue(spoke)
        self.assertIs(r["openai"]["works"], False)
        g = r["gradio"]
        self.assertEqual((g["works"], g["function"], g["fields"], g["sound"]["rate"]), (True, "generate_audio", 29, 24000))
        self.assertEqual(r["doors"]["gradio_config"]["version"], "5.9.1")
        self.assertEqual(len(h.seen), 1 + 6 + 2)
        self.assertIn("from-the-sample-page-15-words.wav", files)
        self.private(text)

    def test_one_that_fails(self):
        spoke, r, text, _, _ = self.go("none")
        self.assertFalse(spoke)
        self.assertEqual(r["openai"]["fault"]["status"], 500)
        self.assertIn("PATH", r["openai"]["fault"]["words"])
        self.private(text)

    def test_nobody_there(self):
        s, _ = stand("none")
        port = s.server_port
        s.server_close()
        with tempfile.TemporaryDirectory() as d:
            spoke, r = V.run(("http", "127.0.0.1", port, ""), d, say=lambda *_: None, timeout=3)
        self.assertFalse(spoke)
        self.assertEqual(r["doors"]["health"]["status"], 0)

    def test_addresses(self):
        self.assertEqual(V.address(" http://127.0.0.1:7860/ "), ("http", "127.0.0.1", 7860, ""))
        self.assertEqual(V.address("127.0.0.1:80/v1/audio/speech")[3], "")
        for bad in ("", "ftp://127.0.0.1", "http://8.8.8.8:80", "http://a:b@127.0.0.1", "http://127.0.0.1:99999",
                    "http://127.0.0.1/?key=1"):
            with self.assertRaises(V.Refused, msg=bad):
                V.address(bad)

    def test_the_sample_that_comes_with_it(self):
        which, sound, words = V.own_sample()
        info = V.sound_of(sound, {})
        self.assertTrue(5 <= info["seconds"] <= 15 and info["form"] == "wav" and info["channels"] == 1)
        self.assertTrue(words.startswith("Sit a while"))


if __name__ == "__main__":
    unittest.main()
