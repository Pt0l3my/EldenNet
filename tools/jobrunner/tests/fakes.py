"""Stand-in llama-servers for LLM Jobrunner's tests and its page's end-to-end run: threads on a loopback address
serving /slots, /props, /v1/models and a streamed /v1/chat/completions (chunked server-sent events, as llama-server
sends them). Each is set to behave one way: with vision, cutting its stream, busy with someone else's request, slow,
refusing, or answering odd JSON. FakeProvider is a cloud provider of the same kind (OpenRouter's ways or NanoGPT's),
and TestKeys the tests' stand-in for Windows' DPAPI. Every name, model, price and key here is invented. Standard
library only."""
import hashlib
import hmac
import http.server
import json
import os
import socket
import socketserver
import threading
import time
import urllib.parse

WORDS = ("the harbour wakes slowly as gulls circle over the boats and fishermen untie their ropes while bread "
         "smoke drifts along the quay and children run between the nets").split()


DECISION_ERROR = "This model is a decision model without text generation, use /v1/systemone"


def decide(body):
    """A decision model's answer in System One's reference shape (OpenRouter's "Submit a System One request"): under
    each question id, a Choice's option with a probability for each and a confidence, a Score's position with its
    legend and probabilities, a Noul's probability of yes. Invented numbers, the same for the same request."""
    out = {}
    for qid, q in (body.get("questions") or {}).items():
        t = q.get("type")
        if t == "choice":
            opts = list(q.get("criteria") or {})
            pr = {o: (0.84 if i == 0 else round(0.16 / max(1, len(opts) - 1), 4)) for i, o in enumerate(opts)}
            out[qid] = {"type": "choice", "choice": opts[0], "probabilities": pr, "confidence": 0.75}
        elif t == "score":
            lv = q.get("criteria") or []
            out[qid] = {"type": "score", "score": round((len(lv) - 1) / 2 + 0.2, 2), "confidence": 0.62,
                        "legend": {str(i): x for i, x in enumerate(lv)},
                        "probabilities": {str(i): round(1 / len(lv), 4) for i in range(len(lv))}}
        elif t == "noul":
            out[qid] = {"type": "noul", "noul": 0.91}
    return {"id": "gen-dec-0001", "model": "example-d1", "provider": "example", "answers": out,
            "usage": {"input_tokens": 120, "output_tokens": 9}}


class Fake:
    """One stand-in llama-server. Settings (all optional):
    model, alias, vision, n_ctx, slots: what /props and /v1/models say;
    busy: /slots says a request is being processed (one the tool did not send);
    no_slots: /slots answers 501, as a server started without it;
    tokens: the reply's pieces (else a reply made from the prompt); delay: seconds between pieces;
    cut: 'between' (the stream stops after a whole chunk, unfinished), 'inside' (part way into a chunk) or None;
    status: answer this HTTP status to every chat request; header_delay: seconds before the answer's headers;
    error_event: send an error event instead of a reply; drip: send bytes without a newline, slowly, forever;
    usage: send the usage chunk when the request asks for it (stream_options.include_usage), as recent builds do;
    odd: /props and /v1/models answer JSON of the wrong shapes; close_on_post: a chat request's connection is closed
    with no answer; fail_first: the first N streams are cut as 'between', the rest sent whole; no_props: no /props, as
    another kind of server.
    1.5's kinds: decision makes it a decision model (an invented one): its chat route answers chat_status (500) with a
    decision model's error, its POST /v1/systemone answers decide()'s shape, or 400 to a request without a state and
    questions (the empty object of the active look), and props_says puts a decision type in its /props (else /props
    says nothing of it, and only the active look tells). A text server's /v1/systemone answers 404, or with so_route
    "not" a 400 saying it is not a decision model. so_delay: seconds before a decision answer. look_status: the status
    the empty object (the active look) gets instead, such as 500, which says neither kind."""

    def __init__(self, host="127.0.0.1", port=0, **kw):
        self.cfg = dict(model="example-12b.Q4_K_M.gguf", alias="writer", vision=False, n_ctx=8192, slots=1,
                        busy=False, no_slots=False, tokens=None, delay=0.0, cut=None, status=200, header_delay=0.0,
                        error_event=False, drip=False, usage=True, odd=False, close_on_post=False, fail_first=0, no_props=False,
                        decision=False, props_says=True, chat_status=500, so_route="404", so_delay=0.0,
                        look_status=None)
        self.cfg.update(kw)
        if "model" not in kw and self.cfg["alias"]:   # 1.7 titles a card by its model: a stand-in's model file follows
            self.cfg["model"] = self.cfg["alias"] + ".gguf"   # its alias, so a test's names stay the names it gives
        self.requests = []            # the chat requests' bodies, as received
        self.so_requests = []         # the System One requests' bodies, as received (the active looks' too)
        self.stopped = 0              # streams the client closed before the end: the server stops generating
        self.finished = 0             # streams sent to their end
        self.lock = threading.Lock()
        fake = self

        class H(http.server.BaseHTTPRequestHandler):
            protocol_version = "HTTP/1.1"

            def log_message(self, *a):
                pass

            def _json(self, code, obj):
                b = json.dumps(obj).encode()
                self.send_response(code)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(len(b)))
                self.end_headers()
                self.wfile.write(b)

            def do_GET(self):
                c = fake.cfg
                if self.path == "/slots":
                    if c["no_slots"]:
                        return self._json(501, {"error": {"message": "slots endpoint is disabled"}})
                    return self._json(200, [{"id": 0, "is_processing": bool(c["busy"])}])
                if self.path == "/props":
                    if c["no_props"]:
                        return self._json(404, {"error": {"message": "not found"}})
                    if c["odd"]:
                        return self._json(200, {"default_generation_settings": [1, 2], "total_slots": True,
                                                "modalities": "yes", "model_path": 12})
                    props = {"default_generation_settings": {"n_ctx": c["n_ctx"]}, "total_slots": c["slots"],
                             "model_path": "C:/models/" + c["model"], "modalities": {"vision": bool(c["vision"])},
                             "chat_template": "{{ messages }}"}
                    if c["decision"] and c["props_says"]:
                        props["decision"] = {"type": "example-d1"}
                    return self._json(200, props)
                if self.path == "/v1/models":
                    if c["odd"]:
                        return self._json(200, {"data": {"id": 5}})
                    return self._json(200, {"object": "list", "data": [{"id": c["alias"] or c["model"]}]})
                return self._json(404, {"error": {"message": "not found"}})

            def do_POST(self):
                n = int(self.headers.get("Content-Length") or 0)
                body = json.loads(self.rfile.read(n) or b"{}")
                c = fake.cfg
                if self.path == "/v1/systemone":
                    with fake.lock:
                        fake.so_requests.append(body)
                    if c["look_status"] and body == {}:
                        return self._json(c["look_status"], {"error": {"message": "something else went wrong"}})
                    if not c["decision"]:
                        if c["so_route"] == "not":
                            return self._json(400, {"error": {"code": 400, "message": "This model is not a decision model"}})
                        return self._json(404, {"error": {"code": 404, "message": "File Not Found"}})
                    if not isinstance(body.get("questions"), dict) or "state" not in body:
                        return self._json(400, {"error": {"code": 400, "message": "missing field: state, questions",
                                                          "type": "invalid_request_error"}})
                    if c["so_delay"]:
                        time.sleep(c["so_delay"])
                    if c["status"] != 200:
                        return self._json(c["status"], {"error": {"message": "the model is loading"}})
                    return self._json(200, decide(body))
                if self.path != "/v1/chat/completions":
                    return self._json(404, {"error": {"message": "not found"}})
                with fake.lock:
                    fake.requests.append(body)
                    nth = len(fake.requests)
                if c["decision"]:
                    return self._json(c["chat_status"], {"error": {"code": c["chat_status"], "message": DECISION_ERROR,
                                                                   "type": "server_error"}})
                if c["close_on_post"]:
                    self.connection.shutdown(socket.SHUT_RDWR)
                    self.close_connection = True
                    return
                if c["header_delay"]:
                    time.sleep(c["header_delay"])
                if c["status"] != 200:
                    return self._json(c["status"], {"error": {"message": "the model is loading"}})
                self.send_response(200)
                self.send_header("Content-Type", "text/event-stream")
                self.send_header("Transfer-Encoding", "chunked")
                self.end_headers()
                try:
                    fake._stream(self, body, cut=c["cut"] or ("between" if nth <= c["fail_first"] else None))
                except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError, OSError):
                    with fake.lock:
                        fake.stopped += 1
                self.close_connection = True

        class S(socketserver.ThreadingMixIn, http.server.HTTPServer):
            daemon_threads = True
            allow_reuse_address = True

        self.httpd = S((host, port), H)
        self.host, self.port = host, self.httpd.server_address[1]
        self.url = "http://%s:%d" % (host, self.port)
        threading.Thread(target=self.httpd.serve_forever, kwargs={"poll_interval": 0.05}, daemon=True).start()

    def stop(self):
        self.httpd.shutdown()
        self.httpd.server_close()

    def reply_for(self, body):
        return replies(body)

    def _stream(self, h, body, cut=None):
        c = self.cfg

        def chunk(data):
            h.wfile.write(b"%x\r\n%s\r\n" % (len(data), data))
            h.wfile.flush()

        def event(obj):
            chunk(b"data: " + json.dumps(obj).encode() + b"\n\n")
        if c["drip"]:
            while True:
                chunk(b"x")
                time.sleep(0.05)
        if c["error_event"]:
            event({"error": {"code": 500, "message": "out of memory at C:\\models\\" + c["model"]}})
            chunk(b"")
            return
        think = bool(body.get("enable_thinking") or (body.get("chat_template_kwargs") or {}).get("enable_thinking"))
        pieces, reasoning = (list(c["tokens"]), []) if c["tokens"] else self.reply_for(body)
        if not think:
            reasoning = []
        sent = 0
        for r in reasoning:
            event({"choices": [{"index": 0, "delta": {"reasoning_content": r}, "finish_reason": None}]})
            time.sleep(c["delay"])
        for p in pieces:
            event({"choices": [{"index": 0, "delta": {"content": p}, "finish_reason": None}]})
            sent += 1
            if cut and sent == min(2, len(pieces)):   # cut after two pieces (or all, if fewer), before the end
                if cut == "clean":                    # the body ends properly, with no finish and no [DONE]
                    chunk(b"")
                    return
                if cut == "inside":
                    data = b"data: " + json.dumps({"choices": [{"delta": {"content": "zz"}}]}).encode() + b"\n\n"
                    h.wfile.write(b"%x\r\n%s" % (len(data), data[:10]))
                    h.wfile.flush()
                h.connection.shutdown(socket.SHUT_RDWR)
                return
            if c["delay"]:
                time.sleep(c["delay"])
        n_out = len(pieces) + len(reasoning)
        event({"choices": [{"index": 0, "delta": {}, "finish_reason": "stop"}],
               "timings": {"prompt_n": 12, "prompt_ms": 30.5, "predicted_n": n_out, "predicted_ms": 100.0,
                           "predicted_per_second": 42.5, "cache_n": 3}})
        if c["usage"] and (body.get("stream_options") or {}).get("include_usage"):
            event({"choices": [], "usage": {"prompt_tokens": 12, "completion_tokens": n_out, "total_tokens": 12 + n_out}})
        chunk(b"data: [DONE]\n\n")
        chunk(b"")
        with self.lock:
            self.finished += 1


def replies(body):
    """A reply made from the request: what a model might say to each of Check servers' questions."""
    msgs = body.get("messages") or []
    last = msgs[-1] if msgs else {}
    content = last.get("content")
    text = content if isinstance(content, str) else " ".join(
        p.get("text", "") for p in (content or []) if isinstance(p, dict) and p.get("type") == "text")
    has_img = isinstance(content, list) and any(isinstance(p, dict) and p.get("type") == "image_url" for p in content)
    if has_img:
        return ["A red ", "circle on ", "a white ", "background."], []
    if (body.get("response_format") or {}).get("type") == "json_object":
        return ['{"colour": ', '"red", ', '"number": 7}'], []
    if "sheep" in text:
        return ["9"], ["All but 9 ", "run away, ", "so 9 are left."]
    if "300 words" in text:
        return [w + " " for w in (WORDS * 13)[:300]], []
    if "hello" in text.lower():
        return ["Hello ", "there, ", "traveller."], []
    if "markdown" in text.lower():
        md = ("Here is a short plan for the scene:\n\n1. **Read** the notes you attached.\n2. Draft the *first* "
              "exchange at the cart.\n3. Ask `judge` whether it stays in the world.\n\n```json\n"
              "{\"scene\": 1, \"words\": 300}\n```\n\nThat keeps each step small.")
        return [md[i:i + 9] for i in range(0, len(md), 9)], []
    if "story" in text.lower():
        return [w + " " for w in (WORDS * 20)[:400]], []
    return ["You said: ", text[:80]], []


def refused_port():
    """A loopback port nothing listens on (bound a moment, then closed)."""
    s = socket.socket()
    s.bind(("127.0.0.1", 0))
    p = s.getsockname()[1]
    s.close()
    return p


class Silent:
    """A port that takes the connection and never answers: for the time limits."""

    def __init__(self, host="127.0.0.1"):
        self.sock = socket.socket()
        self.sock.bind((host, 0))
        self.sock.listen(16)
        self.host, self.port = host, self.sock.getsockname()[1]
        self.url = "http://%s:%d" % (host, self.port)
        self.conns = []
        threading.Thread(target=self._take, daemon=True).start()

    def _take(self):
        while True:
            try:
                c, _ = self.sock.accept()
                self.conns.append(c)
            except OSError:
                return

    def stop(self):
        try:
            self.sock.close()
        except OSError:
            pass
        for c in self.conns:
            try:
                c.close()
            except OSError:
                pass


# Invented models, as each provider's list gives them: OpenRouter's prices per token as text, NanoGPT's per million
ROUTER_MODELS = [
    {"id": "example/vision-27b", "name": "Example: Vision 27B", "context_length": 32768,
     "architecture": {"modality": "text+image->text", "input_modalities": ["text", "image"], "output_modalities": ["text"]},
     "pricing": {"prompt": "0.0000002", "completion": "0.0000008", "request": "0", "image": "0.0001"}},
    {"id": "example/text-12b", "name": "Example: Text 12B", "context_length": 8192,
     "architecture": {"modality": "text->text", "input_modalities": ["text"], "output_modalities": ["text"]},
     "pricing": {"prompt": "0.0000001", "completion": "0.0000004"}},
    {"id": "example/auto", "name": "Example: Auto", "context_length": 128000,
     "pricing": {"prompt": "-1", "completion": "-1"}},                     # a price that varies: not given
    {"id": "example/free-8b", "name": "Example: Free 8B", "context_length": 4096},
]
DECIDER = {"id": "example/decider-1", "name": "Example: Decider 1", "context_length": 262144,   # 1.5: a decision model
           "architecture": {"modality": "text->decisions", "input_modalities": ["text"], "output_modalities": ["decisions"]},
           "pricing": {"prompt": "0.00000004", "completion": "0"}}
NANO_MODELS = [
    {"id": "example-vision-27b", "object": "model", "owned_by": "example", "name": "Example Vision 27B",
     "context_length": 32768, "capabilities": {"vision": True, "reasoning": False},
     "pricing": {"prompt": 0.2, "completion": 0.8, "currency": "USD", "unit": "per_million_tokens"}},
    {"id": "example-text-12b", "object": "model", "owned_by": "example", "name": "Example Text 12B",
     "context_length": 8192, "capabilities": {"vision": False},
     "pricing": {"prompt": 0.1, "completion": 0.4, "currency": "USD", "unit": "per_million_tokens"}},
]


class FakeProvider:
    """A stand-in cloud provider with an OpenAI-style API on a loopback address (allowed by the tests' switch): GET
    {base}/models and a streamed POST {base}/chat/completions, in OpenRouter's ways (prices per token, reasoning in
    delta.reasoning, usage.cost when usage.include is asked) or NanoGPT's (?detailed=true for its prices per million,
    x_nanogpt_pricing on the last chunk). It takes only its own key and records every request with its headers.
    Settings (all optional): style "openrouter" or "nanogpt"; key, the one it takes (else 401); models; cost, report a
    cost; cost_each, its amount; delay, seconds between pieces; tokens, the reply's pieces; statuses, answers for the
    first chat requests (such as [429, 503]) with retry_after as their header; redirect, a URL every chat request is
    sent to (302); echo_key, the key it was sent put back in its reply, its reasoning and its errors."""

    def __init__(self, style="openrouter", key="sk-test-0000", base="/api/v1", **kw):
        self.style, self.key, self.base = style, key, base
        self.cfg = dict(models=None, cost=True, cost_each=0.000125, delay=0.0, tokens=None, statuses=[],
                        retry_after=None, redirect=None, echo_key=False)
        self.cfg.update(kw)
        self.statuses = list(self.cfg["statuses"])
        self.requests, self.seen, self.auth = [], [], []      # chat bodies; (method, path, Host); keys received
        self.so_requests = []                                  # System One bodies
        self.stopped = self.finished = self.flying = self.max_flying = 0
        self.lock = threading.Lock()
        fake = self

        class H(http.server.BaseHTTPRequestHandler):
            protocol_version = "HTTP/1.1"

            def log_message(self, *a):
                pass

            def _json(self, code, obj, extra=None):
                b = json.dumps(obj).encode()
                self.send_response(code)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(len(b)))
                for k, v in (extra or {}).items():
                    self.send_header(k, v)
                self.end_headers()
                self.wfile.write(b)

            def _who(self):
                a = self.headers.get("Authorization", "")
                with fake.lock:
                    fake.seen.append((self.command, self.path, self.headers.get("Host", "")))
                    if a:
                        fake.auth.append(a)
                return a == "Bearer " + fake.key, a[len("Bearer "):] if a.startswith("Bearer ") else ""

            def do_GET(self):
                ok, got = self._who()
                u = urllib.parse.urlsplit(self.path)
                if fake.cfg["redirect"]:
                    self.send_response(302)
                    self.send_header("Location", fake.cfg["redirect"])
                    self.send_header("Content-Length", "0")
                    self.end_headers()
                    return
                if u.path != fake.base + "/models":
                    return self._json(404, {"error": {"message": "not found"}})
                return self._json(200, fake.models_answer("detailed=true" in u.query))

            def do_POST(self):
                ok, got = self._who()
                n = int(self.headers.get("Content-Length") or 0)
                body = json.loads(self.rfile.read(n) or b"{}")
                if self.path == fake.base + "/systemone":       # 1.5: OpenRouter's System One route
                    with fake.lock:
                        fake.so_requests.append(body)
                    if not ok:
                        return self._json(401, {"error": {"message": "no such key"}})
                    ans = decide(body)
                    ans["usage"]["cost"] = fake.cfg["cost_each"] if fake.cfg["cost"] else None
                    if ans["usage"]["cost"] is None:
                        del ans["usage"]["cost"]
                    return self._json(200, ans)
                if self.path != fake.base + "/chat/completions":
                    return self._json(404, {"error": {"message": "not found"}})
                with fake.lock:
                    fake.requests.append(body)
                    status = fake.statuses.pop(0) if fake.statuses else 200
                c = fake.cfg
                if c["redirect"]:
                    self.send_response(302)
                    self.send_header("Location", c["redirect"])
                    self.send_header("Content-Length", "0")
                    self.end_headers()
                    return
                if not ok:
                    return self._json(401, {"error": {"message": "no such key" + (": " + got if c["echo_key"] else "")}})
                if status != 200:
                    extra = {"Retry-After": str(c["retry_after"])} if c["retry_after"] is not None else {}
                    return self._json(status, {"error": {"message": "busy, try later" +
                                                         (" (key " + got + ")" if c["echo_key"] else "")}}, extra)
                self.send_response(200)
                self.send_header("Content-Type", "text/event-stream")
                self.send_header("Transfer-Encoding", "chunked")
                self.end_headers()
                with fake.lock:
                    fake.flying += 1
                    fake.max_flying = max(fake.max_flying, fake.flying)
                try:
                    fake._stream(self, body, got)
                except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError, OSError):
                    with fake.lock:
                        fake.stopped += 1
                finally:
                    with fake.lock:
                        fake.flying -= 1
                self.close_connection = True

        class S(socketserver.ThreadingMixIn, http.server.HTTPServer):
            daemon_threads = True
            allow_reuse_address = True

        self.httpd = S(("127.0.0.1", 0), H)
        self.port = self.httpd.server_address[1]
        self.netloc = "127.0.0.1:%d" % self.port
        self.url = "http://%s%s" % (self.netloc, base)
        threading.Thread(target=self.httpd.serve_forever, kwargs={"poll_interval": 0.05}, daemon=True).start()

    def stop(self):
        self.httpd.shutdown()
        self.httpd.server_close()

    def models_answer(self, detailed):
        if self.cfg["models"] is not None:
            return {"data": self.cfg["models"]}
        if self.style == "nanogpt":
            return {"object": "list", "data": NANO_MODELS if detailed else
                    [{"id": m["id"], "object": "model", "owned_by": m["owned_by"]} for m in NANO_MODELS]}
        return {"data": ROUTER_MODELS}

    def _stream(self, h, body, got):
        c = self.cfg

        def chunk(data):
            h.wfile.write(b"%x\r\n%s\r\n" % (len(data), data))
            h.wfile.flush()

        def event(obj):
            chunk(b"data: " + json.dumps(obj).encode() + b"\n\n")
        if self.style == "openrouter":
            chunk(b": OPENROUTER PROCESSING\n\n")                  # a comment line, as OpenRouter sends while it waits
        pieces, reasoning = (list(c["tokens"]), []) if c["tokens"] else replies(body)
        if c["echo_key"]:              # a provider that should never send a key back: split across two pieces
            half = len(got) // 2
            pieces = ["The key you sent is ", got[:half], got[half:], ", as it came."] + pieces
            reasoning = ["Thinking about ", got, "..."]
        elif not (body.get("reasoning") or {}).get("enabled"):
            reasoning = []
        field = "reasoning" if self.style == "openrouter" else "reasoning_content"
        mid = body.get("model", "")
        for r in reasoning:
            event({"id": "gen-1", "model": mid, "choices": [{"index": 0, "delta": {field: r}, "finish_reason": None}]})
            time.sleep(c["delay"])
        for p in pieces:
            event({"id": "gen-1", "model": mid, "choices": [{"index": 0, "delta": {"content": p}, "finish_reason": None}]})
            if c["delay"]:
                time.sleep(c["delay"])
        n_out = len(pieces) + len(reasoning)
        event({"id": "gen-1", "model": mid, "choices": [{"index": 0, "delta": {}, "finish_reason": "stop"}]})
        usage = {"prompt_tokens": 12, "completion_tokens": n_out, "total_tokens": 12 + n_out}
        last = {"id": "gen-1", "model": mid, "choices": [], "usage": usage}
        if self.style == "openrouter" and c["cost"] and (body.get("usage") or {}).get("include"):
            usage["cost"] = c["cost_each"]
        if self.style == "nanogpt" and c["cost"]:
            last["x_nanogpt_pricing"] = {"cost": c["cost_each"], "inputTokens": 12, "outputTokens": n_out,
                                         "paymentSource": "example"}
        if (body.get("stream_options") or {}).get("include_usage"):
            event(last)
        chunk(b"data: [DONE]\n\n")
        chunk(b"")
        with self.lock:
            self.finished += 1


class TestKeys:
    """The tests' stand-in for Windows' DPAPI, given to the tool as jr.TEST_KEYS (the program never sets it): a
    keystream from a secret made here and held in memory only, and a tag that binds each blob to its entropy - so the
    keys file holds no key, and a blob moved to another provider does not read."""
    name = "the tests' store"

    def __init__(self):
        self.secret = os.urandom(32)

    def _stream(self, nonce, entropy, n):
        out, i = b"", 0
        while len(out) < n:
            out += hashlib.sha256(self.secret + nonce + entropy + i.to_bytes(4, "big")).digest()
            i += 1
        return out[:n]

    def protect(self, data, entropy):
        nonce = os.urandom(16)
        ct = bytes(a ^ b for a, b in zip(data, self._stream(nonce, entropy, len(data))))
        return b"JRTK" + nonce + ct + hmac.new(self.secret, nonce + entropy + ct, hashlib.sha256).digest()[:16]

    def unprotect(self, blob, entropy):
        if blob[:4] != b"JRTK" or len(blob) < 36:
            raise OSError("not a blob of this store")
        nonce, ct, tag = blob[4:20], blob[20:-16], blob[-16:]
        if not hmac.compare_digest(tag, hmac.new(self.secret, nonce + entropy + ct, hashlib.sha256).digest()[:16]):
            raise OSError("this blob is not for this provider")
        return bytes(a ^ b for a, b in zip(ct, self._stream(nonce, entropy, len(ct))))
