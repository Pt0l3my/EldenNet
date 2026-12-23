#!/usr/bin/env python3
"""eldennet-engine speed, end to end against a stand-in provider of the test's own on this PC (a local preset, since a
cloud one takes https alone): the calls it makes, its words, its report with numbers alone, a stop at a refused request,
and that a key asked for is never repeated.

    speed_cli_test.py --engine ENGINE --work DIR
"""
import argparse
import http.server
import json
import os
import subprocess
import sys
import threading
import time

FAILURES = []
PROMPT = "A line of the invented prompt."
ANSWER = ("Cold night. ", "Keep your voice down.")
KEY = "typed-key-0123456789-of-nobody"


def need(cond, text):
    if not cond:
        FAILURES.append(text)


class Provider(http.server.BaseHTTPRequestHandler):
    seen = []
    refuse = False

    def log_message(self, *args):
        pass

    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        Provider.seen.append(body)
        if Provider.refuse:
            text = b'{"error": {"message": "no such model"}}'
            self.send_response(404)
            self.send_header("Content-Length", str(len(text)))
            self.end_headers()
            self.wfile.write(text)
            return
        self.send_response(200)
        self.send_header("Content-Type", "text/event-stream")
        self.end_headers()
        for piece in ANSWER:
            time.sleep(0.05)
            event = {"choices": [{"index": 0, "delta": {"content": piece}}], "model": body["model"]}
            self.wfile.write(b"data: " + json.dumps(event).encode() + b"\n\n")
            self.wfile.flush()
        end = {"choices": [{"index": 0, "delta": {}, "finish_reason": "stop"}],
               "usage": {"prompt_tokens": 100, "completion_tokens": 7}}
        self.wfile.write(b"data: " + json.dumps(end).encode() + b"\n\ndata: [DONE]\n\n")


def write(path, text):
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    return path


def pack(path, items):
    return write(path, json.dumps({
        "format": "jobpack/1", "name": "x", "server": "*", "defaults": {"max_tokens": 40, "temperature": 0.5},
        "items": [{"id": "i%d" % i, "messages": [{"role": "user", "content": PROMPT}]} for i in range(items)]}))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--engine", required=True)
    ap.add_argument("--work", required=True)
    a = ap.parse_args()
    os.makedirs(a.work, exist_ok=True)
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Provider)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    models = write(os.path.join(a.work, "models.toml"), """schema = 1
[preset.near.providers.here]
flavor = "openai"
kind = "local"
base_url = "http://127.0.0.1:%d/v1"
[preset.near]
dialogue = { provider = "here", model = "big" }
bark_live = { provider = "here", model = "small" }
""" % server.server_port)
    replies, shouts = pack(os.path.join(a.work, "r.json"), 9), pack(os.path.join(a.work, "s.json"), 2)
    out = os.path.join(a.work, "report.json")
    if os.path.exists(out):
        os.remove(out)

    def speed(*argv, typed=""):
        env = {k: v for k, v in os.environ.items() if k.lower() not in ("http_proxy", "all_proxy")}
        done = subprocess.run([a.engine, "speed", *argv], input=typed, capture_output=True, text=True, check=False,
                              timeout=60, env=env)
        return done.returncode, done.stdout, done.stderr

    near = ["--models", models, "--preset", "near", "--gap", "0"]
    code, said, err = speed("--replies", replies, "--shouts", shouts, "--count", "3", "--out", out, *near)
    need(code == 0, "a run against the stand-in: exit %d, %s" % (code, err))
    need([b["model"] for b in Provider.seen] == ["big"] * 3 + ["small"] * 2,
         "three replies then the pack's two shouts: %s" % [b["model"] for b in Provider.seen])
    need(all(b["messages"][-1]["content"] == PROMPT for b in Provider.seen), "a prompt was not sent as it stands")
    need("Replies: 3 of 3 answered" in said and "Answers to a shout: 2 of 2 answered" in said, "its words: " + said)
    need("500 tokens sent, 35 received." in said, "its tokens: " + said)
    if os.path.exists(out):
        with open(out, encoding="utf-8") as f:
            text = f.read()
        report = json.loads(text)
        need(len(report["calls"]) == 5 and all(c["first_ms"] >= 40 for c in report["calls"]), "the report's calls")
        need(all(c["first_ms"] <= c["sentence_ms"] <= c["total_ms"] for c in report["calls"]), "times out of order")
        for piece in (PROMPT, ANSWER[0].strip(), ANSWER[1]):
            need(piece not in text and piece not in said, "the prompt or the answer is shown")
    else:
        need(False, "no report")

    Provider.seen.clear()
    Provider.refuse = True
    code, said, err = speed("--replies", replies, *near)
    need(code == 1 and "stopped after 1 of 9 calls" in err, "a refused request stops the run: %d, %s" % (code, err))
    server.shutdown()

    # The shipped preset asks for its key; what is typed is not one here, so nothing goes out and nothing repeats it.
    code, said, err = speed("--shouts", shouts, typed=KEY + " with words\n")
    need(code == 2 and "Key for openrouter" in err and "nothing was sent" in err, "a key that is none: %d" % code)
    need(KEY not in said + err, "what was typed is repeated")
    code, said, err = speed("--shouts", shouts, typed="")
    need(code == 2 and "nothing was sent" in err, "no key: %d" % code)
    for argv in ([], ["--replies"], ["--replies", replies, "--count", "0"], ["--replies", replies, "--gap", "-1"],
                 ["--shouts", models], ["--shouts", os.path.join(a.work, "none.json")],
                 ["--shouts", shouts, "--preset", "none"]):
        code, said, err = speed(*argv)
        need(code == 2 and err, "refused: %s: %d" % (argv[:1] + argv[2:], code))

    for f in FAILURES:
        print("FAILED: " + f)
    print("speed: %s" % ("%d failures" % len(FAILURES) if FAILURES else "ok"))
    return 1 if FAILURES else 0


if __name__ == "__main__":
    sys.exit(main())
