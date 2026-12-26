#!/usr/bin/env python3
"""Voice check: asks a speech server of your own which calls it takes and how fast it speaks.

It talks to one server, on this PC or in the home network, and to nothing else. It writes voice-check.json, which holds
times, sizes and yes or no: no address, no name of a voice, a file or a PC. The sounds it gets are kept beside it, for
you to listen to. Standard library only.
"""
import argparse
import base64
import hashlib
import http.client
import io
import ipaddress
import json
import os
import re
import socket
import sys
import threading
import time
import urllib.parse
import wave

VERSION = 2
HERE = os.path.dirname(os.path.abspath(__file__))
# Our own sentences: five, fifteen and thirty words.
LINES = {
    5: "The road is quiet tonight.",
    15: "I have kept this fire for many years, and few have ever sat beside it.",
    30: "Take the northern path if you must go, but do not trust the bridge after dark, for the old stones "
        "are loose and the river below it has never given anyone back.",
}
KNOWN = ("higgs", "chatterbox", "kokoro", "pocket", "xtts", "fish", "zonos", "qwen", "orpheus", "voxcpm", "f5",
         "indextts", "index-tts", "omnivoice", "piper", "dia", "sovits", "cosyvoice", "tts-1")
MAX_SOUND = 32 * 1024 * 1024
MAX_TEXT = 4 * 1024 * 1024


class Refused(Exception):
    """The address isn't one that this check may talk to."""


class Lost(Exception):
    """No answer, or one that broke off."""


# ---------------------------------------------------------------- where to

def address(typed):
    """(scheme, host, port, base path) of what was typed; only this PC and the home network."""
    typed = typed.strip().strip('"').rstrip("/")
    if not typed:
        raise Refused("nothing was typed")
    if "://" not in typed:
        typed = "http://" + typed
    u = urllib.parse.urlsplit(typed)
    if u.scheme not in ("http", "https") or not u.hostname:
        raise Refused("that isn't an address; it looks like http://localhost:7860")
    if u.username or u.password or u.query or u.fragment:
        raise Refused("please leave out names, passwords and anything after a question mark")
    try:
        port = u.port or (443 if u.scheme == "https" else 80)
    except ValueError:
        raise Refused("that port isn't a number from 1 to 65535") from None
    try:
        found = {x[4][0].split("%")[0] for x in socket.getaddrinfo(u.hostname, port, type=socket.SOCK_STREAM)}
    except OSError:
        raise Refused("no PC of that name was found") from None
    for ip in found:
        ip = ipaddress.ip_address(ip)
        if not (ip.is_loopback or ip.is_private or ip.is_link_local):
            raise Refused("that server is on the internet; this check only talks to this PC and your home network")
    path = re.sub(r"/v1(/audio(/speech)?)?$", "", u.path.rstrip("/"))
    return u.scheme, u.hostname, port, path


class Server:
    def __init__(self, where, timeout=120.0):
        self.scheme, self.host, self.port, self.base = where
        self.timeout = timeout

    def call(self, method, path, body=None, kind=None, timeout=None, most=MAX_TEXT, until=None):
        """One request, never redirected and never by a proxy. Gives status, headers, body and its times."""
        make = http.client.HTTPSConnection if self.scheme == "https" else http.client.HTTPConnection
        link = make(self.host, self.port, timeout=timeout or self.timeout)
        heads = {"Accept": "*/*", "User-Agent": "voice-check"}
        if kind:
            heads["Content-Type"] = kind
        start = time.perf_counter()
        try:
            link.request(method, self.base + path, body=body, headers=heads)
            r = link.getresponse()
            head_s = time.perf_counter() - start
            first_s, parts, size = None, 0, 0
            got = bytearray()
            while True:
                b = r.read1(65536)
                if not b:
                    break
                if first_s is None:
                    first_s = time.perf_counter() - start
                parts += 1
                size += len(b)
                if size > most:
                    raise Lost("the answer was too large")
                got += b
                if until and until(got):
                    break
            return {"status": r.status, "headers": {k.lower(): v for k, v in r.getheaders()}, "body": bytes(got),
                    "head_s": head_s, "first_s": first_s if first_s is not None else head_s,
                    "whole_s": time.perf_counter() - start, "parts": parts}
        except (OSError, http.client.HTTPException) as e:
            raise Lost(type(e).__name__) from None
        finally:
            link.close()

    def get_json(self, path, timeout=6.0):
        try:
            r = self.call("GET", path, timeout=timeout)
        except Lost as e:
            return {"status": 0, "why": str(e)}, None
        try:
            return {"status": r["status"]}, json.loads(r["body"].decode("utf-8")) if r["status"] == 200 else None
        except (ValueError, UnicodeDecodeError):
            return {"status": r["status"], "json": False}, None

    def post_json(self, path, body, **more):
        return self.call("POST", path, json.dumps(body).encode(), "application/json", **more)


# ---------------------------------------------------------------- sound

def sound_of(data, headers):
    """What a sound is: its form, rate and length. Raw samples are taken as 16-bit, one channel."""
    kind = headers.get("content-type", "").split(";")[0].strip().lower()
    if data[:4] == b"RIFF" and data[8:12] == b"WAVE":
        try:
            with wave.open(io.BytesIO(data)) as w:
                rate, wide, many = w.getframerate(), w.getsampwidth(), w.getnchannels()
                frames = min(w.getnframes(), max(0, len(data) - 44) // max(1, wide * many))
            return {"form": "wav", "rate": rate, "bits": wide * 8, "channels": many, "seconds": round(frames / rate, 2)}
        except (wave.Error, EOFError, ZeroDivisionError):
            return {"form": "wav, not plain samples"}
    if data[:3] == b"ID3" or data[:2] in (b"\xff\xfb", b"\xff\xf3", b"\xff\xf2"):
        return {"form": "mp3"}
    if data[:4] in (b"OggS", b"fLaC"):
        return {"form": "ogg" if data[:1] == b"O" else "flac"}
    if data[:1] in (b"{", b"[", b"<") or kind.startswith("text/") or kind == "application/json" or len(data) < 4000:
        return None
    said = re.search(r"rate=(\d+)", headers.get("content-type", ""))
    rate = int(headers.get("x-audio-sample-rate") or headers.get("x-sample-rate") or (said[1] if said else 24000))
    return {"form": "pcm", "rate": rate, "rate_said": bool(said or headers.get("x-audio-sample-rate")
                                                          or headers.get("x-sample-rate")),
            "seconds": round(len(data) / 2 / rate, 2)}


def silent(data, info):
    """Whether a sound of plain 16-bit samples is as good as silent."""
    raw = data[44:] if info["form"] == "wav" else data
    raw = raw[:len(raw) // 2 * 2]
    if info.get("bits", 16) != 16 or not raw:
        return None
    s = memoryview(raw).cast("h")
    return max(abs(s[i]) for i in range(0, len(s), 7)) < 300


def clean(text, host):
    """A server's words about a fault, without places and names."""
    text = re.sub(r"\s+", " ", text)
    if host:
        text = re.sub(re.escape(host), "HOST", text, flags=re.I)
    text = re.sub(r"\b\w+://\S+", "URL", text)
    text = re.sub(r"\S*[\\/]\S*", "PATH", text)
    text = re.sub(r"\b\d{1,3}(\.\d{1,3}){3}\b", "IP", text)
    text = re.sub(r"\S+@\S+", "NAME", text)
    return text[:160]


# ---------------------------------------------------------------- the check

class Check:
    def __init__(self, server, out, say=print, runs=3):
        self.s, self.out, self.say, self.runs = server, out, say, runs
        self.report = {"check": VERSION, "doors": {}, "openai": {}, "gradio": {}}
        self.model = self.voice = None
        self.kept = {}

    def keep(self, name, data, info):
        if info and info["form"] == "pcm":
            b = io.BytesIO()
            with wave.open(b, "wb") as w:
                w.setnchannels(1), w.setsampwidth(2), w.setframerate(info["rate"])
                w.writeframes(data[:len(data) // 2 * 2])
            data = b.getvalue()
        self.kept[name] = data
        with open(os.path.join(self.out, name), "wb") as f:
            f.write(data)

    def times(self, r, info):
        t = {"first_s": round(r["first_s"], 3), "whole_s": round(r["whole_s"], 3)}
        if info and "seconds" in info:
            t["sound_s"] = info["seconds"]
        return t

    # -- what is there
    def look(self):
        d = self.report["doors"]
        d["health"] = self.s.get_json("/health")[0]
        d["models"], models = self.s.get_json("/v1/models")
        ids = [str(m.get("id", "")) for m in (models or {}).get("data", []) if isinstance(m, dict)] \
            if isinstance(models, dict) else []
        d["models"]["count"] = len(ids)
        d["models"]["known"] = sorted({k for k in KNOWN for i in ids if k in i.lower()})
        self.model = next((i for i in ids if "higgs" in i.lower()), ids[0] if ids else None)
        d["voices"], voices = self.s.get_json("/v1/audio/voices")
        if isinstance(voices, dict):
            voices = next((v for v in (voices.get(k) for k in ("voices", "data", "uploaded_voices"))
                           if isinstance(v, list)), [])
        names = [v if isinstance(v, str) else str(v.get("id") or v.get("name") or v.get("voice_id") or "")
                 for v in voices or [] if isinstance(v, (str, dict))]
        d["voices"]["count"] = len([n for n in names if n])
        self.voice = next((n for n in names if n), None)
        d["contract"], contract = self.s.get_json("/openapi.json")
        if isinstance(contract, dict) and isinstance(contract.get("paths"), dict):
            d["contract"]["speech_paths"] = sorted(
                p for p in contract["paths"] if re.fullmatch(r"/[a-z0-9_/{}-]{1,60}", p)
                and re.search(r"speech|voice|tts|clon|audio|gener", p))[:40]
        d["gradio_config"], config = self.s.get_json("/config")
        prefix = ""
        if isinstance(config, dict):
            got = config.get("api_prefix")
            prefix = got if isinstance(got, str) and re.fullmatch(r"(/[a-z0-9_-]{1,30})?", got) else ""
            d["gradio_config"]["version"] = re.sub(r"[^0-9.]", "", str(config.get("version", "")))[:12]
        self.prefix = prefix
        d["gradio_info"], info = self.s.get_json(prefix + "/info")
        self.functions = {}
        if isinstance(info, dict) and isinstance(info.get("named_endpoints"), dict):
            for name, what in info["named_endpoints"].items():
                if re.fullmatch(r"/[A-Za-z0-9_]{1,40}", name) and isinstance(what, dict):
                    self.functions[name] = [p for p in what.get("parameters", []) if isinstance(p, dict)]
            d["gradio_info"]["functions"] = {n: len(p) for n, p in sorted(self.functions.items())[:30]}
        if not self.functions:
            self.look_for_a_quiet_page()

    def look_for_a_quiet_page(self):
        """SkyrimNet's calls behind a proxy that doesn't say it has them, as PandorumLLM's Proxy TTS: it wants a file
        where one is uploaded; whoever hasn't the call says that there is none."""
        try:
            status = self.s.call("POST", "/gradio_api/upload", b"----\r\n", "multipart/form-data; boundary=--",
                                 timeout=6.0)["status"]
        except Lost:
            status = 0
        self.report["doors"]["skyrimnet_calls"] = {"status": status}
        if status in (200, 400, 422):
            self.prefix, self.functions = "/gradio_api", {"/generate_audio": [{}] * 27}

    # -- the call that most servers know
    def ask(self, line, **more):
        body = {"input": line, "response_format": "wav"}
        if self.model:
            body["model"] = self.model
        if self.use_voice:
            body["voice"] = self.use_voice
        body.update(more)
        body = {k: v for k, v in body.items() if v is not None}
        r = self.s.post_json("/v1/audio/speech", body, most=MAX_SOUND)
        return r, sound_of(r["body"], r["headers"]) if r["status"] == 200 else None

    def fault(self, r):
        return {"status": r["status"], "words": clean(r["body"][:600].decode("utf-8", "replace"), self.s.host)}

    def openai(self):
        o = self.report["openai"]
        self.use_voice = None
        tries = []
        for voice in [None, self.voice, "default", "alloy"]:
            if voice is None and tries or voice in tries:
                continue
            tries.append(voice)
            self.use_voice = voice
            try:
                r, info = self.ask(LINES[5])
            except Lost as e:
                o["works"], o["why"] = False, str(e)
                return False
            if info:
                break
            o["fault"] = self.fault(r)
            if r["status"] in (404, 405):
                break
        o["works"] = bool(info)
        if not info:
            return False
        o.pop("fault", None)
        o["voice"] = "none needed" if self.use_voice is None else "a listed one" if self.use_voice == self.voice else \
            self.use_voice
        o["sound"] = {k: v for k, v in info.items() if k != "seconds"}
        o["first_call"] = self.times(r, info)
        o["words"] = {}
        for n, line in LINES.items():
            self.say(f"  {n} words, {self.runs} times ...")
            got = []
            for _ in range(self.runs):
                r, info = self.ask(line)
                got.append(self.times(r, info) if info else self.fault(r))
            o["words"][str(n)] = got
            if info:
                self.keep(f"server-voice-{n}-words.wav", r["body"], info)
                if n == 30:
                    o["silent"] = silent(r["body"], info)
        self.say("  raw samples, and in pieces as they are made ...")
        for name, more in (("pcm", {"response_format": "pcm"}),
                           ("pieces", {"response_format": "pcm", "stream": True, "stream_format": "audio"}),
                           ("pieces_plain", {"response_format": "pcm", "stream": True})):
            r, info = self.ask(LINES[30], **more)
            o[name] = dict(info, **self.times(r, info), parts=r["parts"]) if info else self.fault(r)
            if r["status"] == 200 and not info:
                o[name] = {"status": 200, "form": "events" if b"data:" in r["body"][:4000] else "not a sound"}
        self.say("  two at once ...")
        o["two_at_once"] = self.pair(lambda: self.ask(LINES[15]))
        return True

    def pair(self, one):
        got, start = [], time.perf_counter()

        def run():
            try:
                r, info = one()
                got.append(self.times(r, info) if info else self.fault(r))
            except Lost as e:
                got.append({"why": str(e)})
        both = [threading.Thread(target=run) for _ in range(2)]
        [t.start() for t in both]
        [t.join() for t in both]
        return {"whole_s": round(time.perf_counter() - start, 3), "each": got}

    def sample_ways(self, sample, words):
        """Which way of handing over a sample the server reads: a good one is spoken, a broken one is refused."""
        o = self.report["openai"]["sample"] = {}
        good, bad = base64.b64encode(sample).decode(), base64.b64encode(b"not a sound at all" * 40).decode()
        url = "data:audio/wav;base64,"
        ways = {
            "voice_ref": lambda b: {"voice": None, "voice_ref": {"type": "base64", "data": b}, "reference_text": words},
            "references": lambda b: {"references": [{"audio_path": url + b, "text": words}]},
            "ref_audio": lambda b: {"ref_audio": url + b, "ref_text": words, "task_type": "Base"},
        }
        for name, make in ways.items():
            self.say(f"  a voice from a sample, way '{name}' ...")
            try:
                r, info = self.ask(LINES[15], **make(good))
                w = o[name] = {"good": self.times(r, info) if info else self.fault(r)}
                if info:
                    self.keep(f"from-the-sample-{name}.wav", r["body"], info)
                    r2, info2 = self.ask(LINES[5], **make(bad))
                    w["broken_one_refused"] = not info2
                    r, info = self.ask(LINES[15], **make(good))
                    w["again"] = self.times(r, info) if info else self.fault(r)
            except Lost as e:
                o[name] = {"why": str(e)}
        o["upload"] = self.upload_voice(sample, words)

    def multipart(self, fields, field, sample):
        edge = "voicecheck" + base64.b16encode(os.urandom(12)).decode()
        # By its content: some servers keep the first sound they got under a name, for good.
        name = "voice-check-" + hashlib.sha256(sample).hexdigest()[:12] + ".wav"
        out = b""
        for k, v in fields.items():
            out += f'--{edge}\r\nContent-Disposition: form-data; name="{k}"\r\n\r\n{v}\r\n'.encode()
        out += (f'--{edge}\r\nContent-Disposition: form-data; name="{field}"; filename="{name}"\r\n'
                "Content-Type: audio/wav\r\n\r\n").encode() + sample + f"\r\n--{edge}--\r\n".encode()
        return out, "multipart/form-data; boundary=" + edge

    def upload_voice(self, sample, words):
        name = "voice-check-sample"
        body, kind = self.multipart({"name": name, "consent": "own", "ref_text": words}, "audio_sample", sample)
        try:
            r = self.s.call("POST", "/v1/audio/voices", body, kind)
            if r["status"] not in (200, 201):
                return self.fault(r)
            q, info = self.ask(LINES[15], voice=name)
            w = {"taken": True, "spoken": self.times(q, info) if info else self.fault(q)}
            if info:
                self.keep("from-the-sample-upload.wav", q["body"], info)
            w["deleted"] = self.s.call("DELETE", "/v1/audio/voices/" + name)["status"] in (200, 204)
            return w
        except Lost as e:
            return {"why": str(e)}

    # -- the page that the servers made for SkyrimNet put before their engine
    def gradio(self, sample):
        g = self.report["gradio"]
        name = "/generate_audio" if "/generate_audio" in self.functions else None
        params = self.functions.get(name, [])
        g["works"] = False
        if not name or len(params) < 27:
            g["why"] = "no such function"
            return False
        g["function"], g["fields"] = name[1:], len(params)
        body, kind = self.multipart({}, "files", sample)
        r = self.s.call("POST", self.prefix + "/upload", body, kind)
        try:
            path = json.loads(r["body"])[0] if r["status"] == 200 else None
        except (ValueError, KeyError, IndexError, TypeError):
            path = None
        if not isinstance(path, str):
            g["upload"] = self.fault(r)
            return False
        g["upload"] = {"status": 200, "whole_s": round(r["whole_s"], 3)}

        def speak(line):
            data = [p.get("parameter_default") for p in params]
            data[1], data[2], data[3], data[4] = line, "en-us", {"path": path, "meta": {"_type": "gradio.FileData"}}, None
            start = time.perf_counter()
            r = self.s.post_json(self.prefix + "/call" + name, {"data": data})
            if r["status"] != 200:
                return r, None
            event = json.loads(r["body"]).get("event_id", "")
            if not re.fullmatch(r"[A-Za-z0-9_-]{1,80}", str(event)):
                return r, None
            r = self.s.call("GET", f"{self.prefix}/call{name}/{event}",
                            until=lambda b: re.search(rb"event: (complete|error)\r?\ndata: .*\r?\n", b))
            made = time.perf_counter() - start
            done = re.search(rb"event: complete\r?\ndata: (.*)\r?\n", r["body"])
            what = json.loads(done[1])[0] if done else None
            where = what.get("path") if isinstance(what, dict) else None
            if not isinstance(where, str):
                return dict(r, status=r["status"] if not done else 0), None
            f = self.s.call("GET", f"{self.prefix}/file=" + urllib.parse.quote(where, safe="/:\\"), most=MAX_SOUND)
            f["first_s"], f["whole_s"] = made, time.perf_counter() - start
            return f, sound_of(f["body"], f["headers"]) if f["status"] == 200 else None

        r, info = speak(LINES[5])
        if not info:
            g["fault"] = self.fault(r)
            g["said_error"] = b"event: error" in r["body"]
            return False
        g["works"], g["sound"] = True, {k: v for k, v in info.items() if k != "seconds"}
        g["first_call"], g["words"] = self.times(r, info), {}
        for n, line in LINES.items():
            self.say(f"  {n} words, {self.runs} times ...")
            got = []
            for _ in range(self.runs):
                r, info = speak(line)
                got.append(self.times(r, info) if info else self.fault(r))
            g["words"][str(n)] = got
            if info:
                self.keep(f"from-the-sample-page-{n}-words.wav", r["body"], info)
                if n == 30:
                    g["silent"] = silent(r["body"], info)
        self.say("  two at once ...")
        g["two_at_once"] = self.pair(lambda: speak(LINES[15]))
        return True


def own_sample():
    """The sample of a voice and its words: yours if you put one beside the tool, or the made-up voice that came with it."""
    for name in ("my-sample", "sample"):
        wav, txt = os.path.join(HERE, name + ".wav"), os.path.join(HERE, name + ".txt")
        if os.path.isfile(wav) and os.path.getsize(wav) <= 5 * 1024 * 1024:
            with open(wav, "rb") as f:
                sound = f.read()
            words = ""
            if os.path.isfile(txt):
                with open(txt, encoding="utf-8-sig") as f:
                    words = f.read().strip()[:1000]
            return name, sound, words
    return None, None, ""


def run(where, out, say=print, runs=3, timeout=120.0):
    os.makedirs(out, exist_ok=True)
    c = Check(Server(where, timeout), out, say, runs)
    start = time.perf_counter()
    say("Looking at what the server is ...")
    c.look()
    which, sample, words = own_sample()
    c.report["sample"] = {"which": which, "words": bool(words),
                          "sound": sound_of(sample, {}) if sample else None}
    say("Asking it to speak, the call that most servers know ...")
    spoke = c.openai()
    say("  it speaks." if spoke else "  not this way.")
    if spoke and sample:
        c.sample_ways(sample, words)
    if c.functions and sample:
        say("Asking it to speak through its page ...")
        try:
            spoke = c.gradio(sample) or spoke
        except (Lost, ValueError) as e:
            c.report["gradio"]["why"] = str(e) if isinstance(e, Lost) else "an answer that isn't as expected"
        say("  it speaks." if c.report["gradio"].get("works") else "  not this way.")
    c.report["took_s"] = round(time.perf_counter() - start, 1)
    with open(os.path.join(out, "voice-check.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(c.report, f, indent=1)
    return spoke, c.report


def why_not(report):
    """Why nothing was spoken, in a sentence, from the statuses alone."""
    seen = {d.get("status", 0) for d in report["doors"].values()}
    if seen == {0}:
        return "Nothing answers at that address. Is the server running, is the port right, and does the firewall let it in?"
    said = report["openai"].get("fault", {}).get("status")
    if seen <= {0, 401, 403} or said in (401, 403):
        return "It answers, but doesn't let this PC in. Its list of allowed PCs is the place to look."
    g = report["gradio"]
    if g.get("said_error"):
        return "It takes SkyrimNet's calls, but couldn't make the sound. Is the voice model running? Its own log says why."
    if g.get("fault") or g.get("upload"):
        return "It takes SkyrimNet's calls, but not this sentence or this sample. The report says at which step."
    if said in (404, 405):
        return "It answers, but knows none of the calls that were tried."
    return "It knows the call, but didn't speak. Has it finished loading?"


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("address", nargs="?", help="such as http://localhost:7860")
    p.add_argument("--out", default=os.path.join(HERE, "results"))
    a = p.parse_args(argv)
    print("Voice check\n\nThe address of your speech server: the one SkyrimNet uses for its voices is right.\n"
          "It is used for this check only, and isn't written down.\n")
    while True:
        try:
            typed = a.address or input("Address (such as http://localhost:7860): ")
            where = address(typed)
            break
        except Refused as e:
            print("  " + str(e)[0].upper() + str(e)[1:] + ".")
            if a.address:
                return 2
        except EOFError:
            return 2
    print()
    spoke, report = run(where, a.out)
    print()
    if not spoke:
        print(why_not(report))
    print("Done in %d seconds. Please send me this one file:\n  %s" % (report["took_s"], os.path.join(a.out, "voice-check.json")))
    if spoke:
        print("The sounds beside it are for you: does a 'from-the-sample' one sound like sample.wav?")
    return 0 if spoke else 1


if __name__ == "__main__":
    sys.exit(main())
