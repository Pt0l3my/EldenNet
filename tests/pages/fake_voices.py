#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""tests/pages/fake_voices.py: a fake speech server of the tests' own, on loopback: a proxy that takes SkyrimNet's calls
and says nothing of itself (WHY§1874; the owner's voice check, 2026-12-25). Its voice is a tone, as long as the sentence
has letters.

    server = fake_voices.FakeVoices()
    ... http://127.0.0.1:%d % server.port ...
    server.said      # the sentences, in the order they were asked for
    server.close()
"""
import http.server
import io
import json
import math
import re
import struct
import threading
import wave


def tone(seconds, rate=24000, pitch=220.0):
    """A WAV file of a tone."""
    b = io.BytesIO()
    with wave.open(b, "wb") as w:
        w.setnchannels(1), w.setsampwidth(2), w.setframerate(rate)
        w.writeframes(b"".join(struct.pack("<h", int(9000 * math.sin(i * pitch * 2 * math.pi / rate)))
                               for i in range(int(seconds * rate))))
    return b.getvalue()


class FakeVoices:
    MS_A_LETTER = 90

    def __init__(self, takes_s=0.3, port=0, breaks=0, breaks_after_s=0.0):
        """The first `breaks` sentences end in the server's own error, `breaks_after_s` after they were asked for."""
        self.said, self.names, self.unknown = [], [], []
        self.lock = threading.Lock()
        self.sounds, self.kept = {}, {}
        fake = self

        class Handler(http.server.BaseHTTPRequestHandler):
            protocol_version = "HTTP/1.1"

            def log_message(self, *args):
                pass

            def give(self, status, body, kind="application/json"):
                data = body if isinstance(body, bytes) else json.dumps(body).encode("utf-8")
                self.send_response(status)
                self.send_header("Content-Type", kind)
                self.send_header("Content-Length", str(len(data)))
                self.end_headers()
                self.wfile.write(data)

            def nothing(self):
                with fake.lock:
                    fake.unknown.append(self.path)
                self.give(404, {"error": "not found"})

            def do_GET(self):
                event = re.fullmatch(r"/gradio_api/call/generate_audio/([0-9a-f]+)", self.path)
                file = re.fullmatch(r"/gradio_api/file=/made/([0-9a-f]+)\.wav", self.path)
                with fake.lock:
                    sound = fake.sounds.get((event or file)[1]) if event or file else None
                if sound is None:
                    self.nothing()
                elif file:
                    self.give(200, sound, "audio/wav")
                elif int(event[1], 16) <= breaks:
                    threading.Event().wait(breaks_after_s)
                    self.give(500, {"error": "the model ran past the end"})
                else:
                    threading.Event().wait(takes_s)
                    made = json.dumps([{"path": "/made/%s.wav" % event[1], "meta": {"_type": "gradio.FileData"}}])
                    self.give(200, ("event: complete\ndata: %s\n\n" % made).encode("utf-8"), "text/event-stream")

            def do_POST(self):
                body = self.rfile.read(int(self.headers.get("Content-Length") or 0))
                if self.path == "/gradio_api/upload":
                    name = re.search(rb'filename="([^"]+)"', body)
                    if not name:
                        self.give(400, {"error": "no file"})
                        return
                    with fake.lock:
                        fake.names.append(name[1].decode("utf-8"))
                        fake.kept["/kept/" + fake.names[-1]] = body
                    self.give(200, ["/kept/" + name[1].decode("utf-8")])
                elif self.path == "/gradio_api/call/generate_audio":
                    data = json.loads(body.decode("utf-8")).get("data") or []
                    sample = data[3].get("path") if len(data) > 3 and isinstance(data[3], dict) else None
                    if sample not in fake.kept:
                        self.give(400, {"error": "no data"})
                        return
                    with fake.lock:
                        fake.said.append(data[1])
                        event = "%08x" % len(fake.said)
                        letters = sum(not c.isspace() for c in data[1])
                        fake.sounds[event] = tone(letters * fake.MS_A_LETTER / 1000)
                    self.give(200, {"event_id": event})
                else:
                    self.nothing()

        self.server = http.server.ThreadingHTTPServer(("127.0.0.1", port), Handler)
        self.server.daemon_threads = True
        self.port = self.server.server_address[1]
        self.thread = threading.Thread(target=self.server.serve_forever, daemon=True)
        self.thread.start()

    def close(self):
        self.server.shutdown()
        self.server.server_close()
