"""What LLM Jobrunner's tests share: the tool imported from the folder above, its timings made short, a home folder
of its own for each test, and the whole app started in this process and reached as the page reaches it (its ticket
swapped for the cookie, its token on every /api/ call). Standard library only."""
import http.client
import ipaddress
import json
import os
import shutil
import sys
import tempfile
import threading
import time
import urllib.parse

TESTS = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(TESTS))
sys.path.insert(0, TESTS)

import llm_jobrunner as jr  # noqa: E402
from fakes import Fake, FakeProvider, Silent, TestKeys, refused_port  # noqa: E402,F401

jr.CONNECT_S = 2
jr.PROBE_S = 1
jr.TICK_S = 0.2
jr.RETRY_S = (0.05, 0.05, 0.05)
jr.BUSY_S = 0.1
jr.SCAN_S = 0.5
jr.UP_WAIT_S = 25
jr.TEST_KEYS = TestKeys()                 # the tests' stand-in for DPAPI: the program itself never sets it
KEY = "sk-test-0000"                      # the fake providers' key: invented, and it must never reach a file


def provider(style="openrouter", **kw):
    """A fake cloud provider, its loopback address let in by the tests' switch, playing OpenRouter or NanoGPT."""
    p = FakeProvider(style, **kw)
    jr.TEST_PROVIDERS[p.netloc] = style
    return p


def cloud(fp, name="Cloudy", models=(), conc=2, key=KEY, pid="a0b1c2d3"):
    """Settings' providers and cloud_models for one fake provider, its key kept in the test's keys file; models are
    (model id, name, vision, prices, ticked). -> the settings' two lists."""
    p = {"id": pid, "name": name, "url": fp.url, "concurrency": conc}
    if key:
        jr.KEYS.put(pid, "127.0.0.1", key)
    ms = [{"id": "%08x" % (0xc0de0000 + i), "provider": pid, "model": m[0], "name": m[1], "vision": m[2],
           "ctx": 8192, "prices": m[3], "check": m[4]} for i, m in enumerate(models)]
    return {"providers": [p], "cloud_models": ms}


def ip(*b):
    """An invented IPv4 address, written as its four numbers: the tests' home-network examples."""
    return str(ipaddress.IPv4Address(bytes(b)))


def read(path, mode="r"):
    with open(path, mode) as fh:
        return fh.read()


def wait(pred, t=10.0, step=0.02):
    end = time.time() + t
    while time.time() < end:
        v = pred()
        if v:
            return v
        time.sleep(step)
    return pred()


class Home:
    """A folder of the tool's own for one test: its settings, output, port file and update files."""

    def __init__(self):
        self.dir = tempfile.mkdtemp(prefix="jr-test-")
        jr.set_home(self.dir)

    def write_settings(self, s):
        with open(jr.CONFIG, "w", encoding="utf-8") as fh:
            json.dump(s, fh)

    def cleanup(self):
        shutil.rmtree(self.dir, ignore_errors=True)


def cfg_with(servers, **kw):
    """Checked settings naming these servers [(url, name)], the output folder in the test's home."""
    s = {"servers": [{"url": u, "name": n} for u, n in servers], "output_dir": os.path.join(jr.HERE, "out")}
    s.update(kw)
    return jr.settings_check(s)


def runner(cfg, monitor=True):
    """A Runner on these settings, its monitor running and every server looked at once."""
    jr.App.started = time.time()
    R = jr.Runner(cfg)
    for k in list(R.srv):
        R.probe(k)
    if monitor:
        threading.Thread(target=R.monitor, daemon=True).start()
    return R


def finish(R, j, t=20.0):
    """Waits for a job to finish: every run done, failed or skipped."""
    return wait(lambda: j["state"] in ("done", "cancelled") and not any(
        r["state"] in ("queued", "running") for r in j["runs"]), t)


class LiveApp:
    """The whole tool, started by main() in this process on a free port, reached over HTTP as its page is."""

    def __init__(self, home, args=()):
        jr.App.sessions = set()
        jr.App.upd = None
        jr.App.stopping = None
        jr.App.update_result = None
        self.home = home
        self.thread = threading.Thread(target=jr.main, args=(["--port", "0", "--no-browser"] + list(args),),
                                       daemon=True)
        self.thread.start()
        got = wait(lambda: os.path.isfile(jr.PORTFILE) and read(jr.PORTFILE).split(), 10)
        self.port, ticket = int(got[0]), got[1]
        st, h, _ = self.request("GET", "/?ticket=" + ticket, cookie=False)
        assert st == 303, st
        self.cookie = h["set-cookie"].split(";")[0]
        self.token = jr.App.token
        self.R = jr.App.runner

    def request(self, method, path, body=None, headers=None, cookie=True, token=True, origin=True, raw=False):
        c = http.client.HTTPConnection("127.0.0.1", self.port, timeout=15)
        hd = {"Host": "127.0.0.1:%d" % self.port}
        if cookie and getattr(self, "cookie", None):
            hd["Cookie"] = self.cookie
        if token and getattr(self, "token", None):
            hd["X-Jobrunner-Token"] = self.token
        if method == "POST" and origin:
            hd["Origin"] = "http://127.0.0.1:%d" % self.port
        data = None
        if body is not None:
            data = body if raw else json.dumps(body).encode()
            hd["Content-Type"] = "application/octet-stream" if raw else "application/json"
        hd.update(headers or {})
        c.request(method, path, body=data, headers=hd)
        r = c.getresponse()
        out = r.read()
        hdrs = {k.lower(): v for k, v in r.getheaders()}
        c.close()
        return r.status, hdrs, out

    def get(self, path, **kw):
        st, h, b = self.request("GET", path, **kw)
        return st, (json.loads(b) if h.get("content-type", "").startswith("application/json") else b)

    def post(self, path, body=None, **kw):
        st, h, b = self.request("POST", path, {} if body is None else body, **kw)
        return st, (json.loads(b) if h.get("content-type", "").startswith("application/json") else b)

    def attach(self, key, name, data):
        st, h, b = self.request("POST", "/api/chat/attach?key=" + urllib.parse.quote(key), data, raw=True,
                                headers={"X-Jobrunner-Name": urllib.parse.quote(name)})
        return st, json.loads(b)

    def close(self):
        try:
            self.post("/api/quit")
        except OSError:
            pass
        self.thread.join(10)
