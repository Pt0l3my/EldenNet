"""llm_jobrunner.py - runs jobpacks of prompts on your llama-servers and cloud models, and chats with them, from a page
in your browser.

Drop jobpack files on the page; it runs their items on the servers in its list (one request at a time per server) and
writes one result zip per file to download and share. The Chat tab talks to one server at a time. Work comes only from
a file you drop or a message you type, and the page answers only this PC (127.0.0.1) and only itself.

  - The servers: those Settings lists as http://HOST:PORT, on this PC or your home network (Find servers looks for
    them on a host), and, on the PC where PandorumLLM runs, PandorumLLM's own, read from its folder every 10 s
    (fleet-config.json; its logs, for the Terminal tab), read only. Each card shows the model the server has loaded.
  - Game safety: "Pause while I play" holds jobs and chat, and frees a server at once; a busy check before every
    request; and a server seen busy with a request the tool did not send waits until it has been idle for the minutes
    set (auto-pause).
  - A jobpack is data: read, checked item by item, never run, evaluated or used as a template.
  - The result zip holds no address, port, path, machine or user name, and no cache figures. Chat lives in the tool's
    memory only: never written to disk.
  - Update: a release zip dropped on the Update pop-up is checked whole (its manifest, its name, its version) before
    anything is written; the files are backed up and swapped and the tool restarts; if the new version does not come
    up, the backup is put back.
  - Cloud providers (1.4): OpenAI-style APIs you add by hand (NanoGPT, OpenRouter, any other), https and a public host
    name only. A key is typed once: kept with Windows' DPAPI for your account, never shown again, sent only to its own
    provider's host. A model from a provider's list becomes a card, as a server's; nothing goes to the cloud before
    the page's spending guard asks, and caps per jobpack and per session hold the rest. Results name the provider by
    your name for it, never its address or key.
  - Text and decision models (1.5): each server is a text model (chat) or a decision model (System One: a state and
    typed questions at POST /v1/systemone, typed answers back), found with no generation spent and kept apart; a
    jobpack's task is "chat" or "systemone", and each goes to a model of its kind. The job card says where each kind
    runs, and the owner may change it.
  - Redo and follow (1.5.1): a job's Tasks section shows each task's server and state, its servers change at any time
    but its last moments; a stopped or finished job's failed and skipped runs go again (Retry), or the whole file runs
    again as a new job (Run again); "*" leaves a server of the wrong kind out once its kind is known; Running now is a
    log of the last 2,000 runs, each with its reply under it (1.12), kept in memory only.
  - Folders and archives (1.6): a folder dropped or chosen is walked in the browser; a zip, 7z or tar archive (or one
    job file compressed alone) is opened here in memory, by its first bytes, under caps, and each job file in it is
    checked and queued as if dropped alone. No member is written to disk, used as a path, or run.
  - A running log (1.10): logs/jobrunner.log beside the tool, a line with its time for all it does, and Download logs,
    every log in one .7z. No prompt, reply, key, address or folder is in either.
  - A card's border says how far its job is (1.11): not done yet, done, done and its results downloaded. A running
    job's tables follow its newest done task until you scroll one yourself (1.12).
  - A queue of jobpacks (1.9.2): one started while another runs waits its turn. Each server goes through the queue on
    its own (1.13): with its part of one jobpack finished it starts on the next, whether or not the other servers are
    done. Check servers goes beside whatever runs.

    LLMJobrunner.exe, or: python llm_jobrunner.py [--port N] [--no-browser]

A second start opens the page of the one already running. Quit, on the page, stops it.

Standard library only, Python 3.10 or newer. Not part of PandorumLLM.
"""
import argparse, base64, binascii, glob, hashlib, hmac, http.client, http.server, io, ipaddress, json, math, os, re, \
    secrets, shutil, socket, socketserver, ssl, stat, statistics, struct, subprocess, sys, tarfile, threading, time, \
    traceback, unicodedata, urllib.parse, webbrowser, zipfile, zlib

VERSION = "1.13"
TOOL = "llm_jobrunner"
NAME = "LLM Jobrunner"
TOP = "LLMJobrunner"                                          # a release zip's one folder
SCRIPT = "llm_jobrunner.py"
MANIFEST = "manifest.sha256.txt"


def set_home(d):
    """The folder the tool keeps its settings, keys, port file, start log and update files in: its own."""
    global HERE, CONFIG, KEYFILE, PORTFILE, STARTLOG, UPDATES, LOGDIR
    HERE = os.path.abspath(d)
    CONFIG = os.path.join(HERE, "llm_jobrunner.config.json")
    KEYFILE = os.path.join(HERE, "llm_jobrunner.keys.json")  # the providers' keys, each protected by DPAPI: never plain
    PORTFILE = os.path.join(HERE, "llm_jobrunner.port")      # where the page is, and its ticket: the exe reads it
    STARTLOG = os.path.join(HERE, "llm_jobrunner-start.log")  # why a start failed: no console under pythonw
    UPDATES = os.path.join(HERE, "update")
    LOGDIR = os.path.join(HERE, "logs")                       # the running log (1.10): JLog, and Download logs


set_home(os.path.dirname(os.path.abspath(__file__)))

ID_RX = re.compile(r"[A-Za-z0-9_-]{1,64}")
NAME_RX = re.compile(r"[A-Za-z0-9_-]{1,32}")
SAMPLING = ("max_tokens", "temperature", "top_p", "top_k", "min_p", "seed", "stop", "thinking", "response_format")
FLOATS = {"temperature": (0.0, 2.0), "top_p": (0.0, 1.0), "min_p": (0.0, 1.0)}
INTS = {"top_k": (0, 200), "seed": (0, 2 ** 32 - 1), "repeat": (1, 1000)}
ITEM_KEYS = {"id", "server", "kind", "system", "prompt", "messages", "repeat"} | set(SAMPLING)
HEAD_KEYS = {"format", "name", "description", "server", "defaults", "items"}
# 1.5: a task's kind and a server's. A chat task (today's messages) goes to a text model; a System One task (a state and
# typed questions, POST /v1/systemone) to a decision model, which writes no text.
TASKS = ("chat", "systemone")
TASK_WORD = {"chat": "chat", "systemone": "decision"}          # "Chat tasks", "Decision tasks"
SRV_KINDS = ("text", "decision")
KIND_OF_TASK = {"chat": "text", "systemone": "decision"}      # the kind of server a task's kind goes to
KIND_SET = ("auto", "text", "decision")                       # a card's switch: Auto, or the owner's word
WRONG_SERVER = {"chat": "its server is a decision model, which writes no text: chat tasks go to text servers",
                "systemone": "its server is a text model, not a decision model: decision tasks go to decision servers"}
KIND_WORDS = {"set": "set by you", "runtime": "its answer to a request", "props": "its /props",
              "route": "its answer to /v1/systemone", "list": "its provider's list", "none": "nothing either way"}
SO_ITEM_KEYS = {"id", "server", "kind", "state", "questions", "repeat"}
SO_PATH = "/v1/systemone"
Q_TYPES = ("choice", "score", "noul")                         # box needs an image in the state: not taken yet
Q_KEYS = {"choice": {"type", "instructions", "criteria"}, "score": {"type", "instructions", "criteria"},
          "noul": {"type", "instructions", "criteria"}}
QUESTIONS_MAX = 64                                            # questions an item (the reference sets none)
OPTIONS_MAX = 255                                             # a Choice's options, as the reference takes them
LEVELS = (2, 10)                                              # a Score's levels: two at least, ten at most
GUIDE_MAX = 16 << 10                                          # one instructions' or criterion's JSON
STATE_MAX = 256 << 10                                         # a state's JSON
ANSWER_KEYS = ("type", "choice", "score", "noul", "box", "confidence", "probabilities", "legend")
TIMINGS = ("prompt_n", "prompt_ms", "prompt_per_token_ms", "prompt_per_second", "predicted_n", "predicted_ms",
           "predicted_per_token_ms", "predicted_per_second", "draft_n", "draft_n_accepted")     # never cache_n
USAGE = ("prompt_tokens", "completion_tokens", "total_tokens")
IMG_MAX, IMG_SIDE = 8 << 20, 4096
CUT_RX = re.compile(r"(?:(?<![A-Za-z])[A-Za-z]:[\\/]|\\\\|//|https?:|\[[0-9A-Fa-f:.%]+\]|[0-9A-Fa-f]*::[0-9A-Fa-f:]*"
                    r"|\b(?:localhost|\d{1,3}(?:\.\d{1,3}){3})\b).*", re.S)
LOG_FIRST = 256 << 10                                         # a terminal opens on a log's last 256 KB
LOG_FILE, LOG_KEEP = 4 << 20, 6                               # the running log: a file's size, how many are kept (1.10)
FEED_MAX = 2000                                               # the Payloads tab's rows
RUNLOG_MAX = 2000                                             # Running now's runs: in memory only
RUNLOG_TEXT = 4000                                            # and the characters of a reply it shows (1.12)
NEWEST_S = 20                                                 # a table follows the servers that ended a run this lately
ZIPS_NOTED = 1798222080                                       # 1.11, 25 December 2026: downloads are noted from here on
RETRIED_MAX = 50                                              # a job's retries kept (their times stay on this PC)
JOB_ID_RX = re.compile(r"[0-9a-f]{12}(?:-[0-9]{1,4})?")       # a job: its file's sha256, and -2, -3... for Run again
DESC_MAX = 600                                                # a jobpack's description

# Timings, in seconds (the tests make them shorter)
CONNECT_S = 5                                                 # a connection to a server
PROBE_S = 3                                                   # a look at a server: /slots, /props, /v1/models
LOG_BEAT_S = 60                                               # a running job's line in the running log
TICK_S = 2                                                    # the monitor's round
RETRY_S = (2, 5, 15)                                          # a network fault's waits
BUSY_S = 2                                                    # a busy server is asked again after
SCAN_S = 1.0                                                  # each request of Find servers
UP_WAIT_S = 45                                                # a new version has this long to come up
REPLY_MAX = 8 << 20                                           # a streamed reply's bytes
LINE_MAX = 1 << 20                                            # one line of a stream


class Bad(Exception):
    """An item, a file or a request refused, in words the page shows; field names the setting, if one."""

    def __init__(self, text, field=""):
        super().__init__(text)
        self.field = field


class Guard(Bad):
    """Cloud requests the owner has not let go yet: info is what the page's spending guard shows before it asks
    (how many requests go to which provider, an estimate where prices are known, the caps)."""

    def __init__(self, info):
        super().__init__("it sends %d request%s to cloud providers: the page asks you first"
                         % (info["requests"], "" if info["requests"] == 1 else "s"))
        self.info = info


def said(text, n=300):
    """A server's or a network error's own words, cut before any path, address or host, and with no provider's key in
    them: nothing local leaves, and no key."""
    return CUT_RX.sub("\u2026", " ".join(scrub(clean(str(text))).split()))[:n]


_SECRETS = set()           # the providers' keys typed or read this session, in memory only: scrub() takes them out


def scrub(text):
    """Text with every provider key this session knows taken out: no reply, error, log line or export carries one."""
    if not isinstance(text, str) or not _SECRETS:
        return text
    for k in list(_SECRETS):
        if k and k in text:
            text = text.replace(k, "[key]")
    return text


_SURR = re.compile("[\ud800-\udfff]")


def clean(s):
    """Text with every lone surrogate made U+FFFD, so it always encodes as UTF-8."""
    return _SURR.sub("\ufffd", s) if isinstance(s, str) else s


def clean_name(s, n=200):
    """A name from outside (a dropped file's, an attachment's): lone surrogates made U+FFFD, and no control, format
    or line-separator character (no right-to-left override, no zero-width character)."""
    s = clean(str(s))
    return "".join(c for c in s if unicodedata.category(c) not in ("Cc", "Cf", "Zl", "Zp")).strip()[:n]


def jbytes(o, indent=None):
    """JSON as UTF-8 that never fails: a lone surrogate that got in is replaced."""
    return json.dumps(o, ensure_ascii=False, indent=indent).encode("utf-8", "replace")


def write_atomic(path, data):
    tmp = "%s.%d.%s.tmp" % (path, os.getpid(), secrets.token_hex(3))
    done = False
    try:
        with open(tmp, "wb") as fh:
            fh.write(data)
            fh.flush()
            os.fsync(fh.fileno())
        os.replace(tmp, path)
        done = True
    finally:
        if not done:
            try:
                os.remove(tmp)
            except OSError:
                pass


def stamp(t=None):
    """A log line's time: the PC's own clock to the millisecond, with its distance from UTC."""
    t = time.time() if t is None else t
    z = time.strftime("%z", time.localtime(t))
    return "%s.%03d %s:%s" % (time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(t)), int(t * 1000) % 1000, z[:3], z[3:])


class JLog:
    """The running log (1.10): logs/jobrunner.log beside the tool, every line with its time, its level and its part -
    the tool, the page, the servers, the jobs and each of their runs, Chat, the cloud and updates. Each line goes
    through said(): no address, no path and no key. No prompt, reply, chat text or typed name of a file's folder is
    given to it at all. A file is LOG_FILE long at most, and the last LOG_KEEP are kept (jobrunner.1.log is the one
    before this). A log that does not write stops nothing."""

    def __init__(self):
        self.lock = threading.Lock()
        self.last = {}                                        # said_once: a line's words -> when

    def path(self, n=0):
        return os.path.join(LOGDIR, "jobrunner%s.log" % (".%d" % n if n else ""))

    def __call__(self, part, text, level="info"):
        words = said(text, 600) or "-"
        line = "%s %-5s %-7s %s\n" % (stamp(), level.upper(), part, words)
        with self.lock:
            try:
                os.makedirs(LOGDIR, exist_ok=True)
                try:
                    full = os.path.getsize(self.path()) + len(line) > LOG_FILE
                except OSError:
                    full = False
                if full:
                    for n in range(LOG_KEEP - 1, 0, -1):
                        if os.path.exists(self.path(n - 1)):
                            os.replace(self.path(n - 1), self.path(n))
                with open(self.path(), "a", encoding="utf-8", errors="replace", newline="\n") as fh:
                    fh.write(line)
            except OSError:
                pass

    def warn(self, part, text):
        self(part, text, "warn")

    def error(self, part, text):
        self(part, text, "error")

    def once(self, part, text, every=60.0):
        """A line that would come again and again (a page of another program knocking): once in every seconds."""
        now = time.monotonic()
        if now - self.last.get((part, text), -1e9) >= every:
            if len(self.last) > 500:
                self.last.clear()
            self.last[(part, text)] = now
            self.warn(part, text)

    def fault(self, part, what, e):
        """A fault with where it came from, the deepest last: file names, lines and functions, never a folder."""
        self.error(part, "%s: %s: %s" % (what, type(e).__name__, said(e, 300)))
        try:
            for f in traceback.extract_tb(e.__traceback__)[-12:]:
                self.error(part, "  at %s line %s in %s" % (os.path.basename(f.filename), f.lineno, f.name))
        except Exception:
            pass

    def files(self):
        """The log's files there are, the oldest first: (name, bytes)."""
        out = []
        with self.lock:
            for n in range(LOG_KEEP - 1, -1, -1):
                try:
                    with open(self.path(n), "rb") as fh:
                        out.append((os.path.basename(self.path(n)), fh.read(LOG_FILE + 4096)))
                except OSError:
                    pass
        return out


LOG = JLog()


def start_log(text, level="warn"):
    LOG("tool", text, level)
    try:
        with open(STARTLOG, "a", encoding="utf-8", errors="replace") as fh:
            fh.write("%s %s\n" % (time.strftime("%Y-%m-%d %H:%M:%S"), text))
    except OSError:
        pass


def _ver(v):
    return tuple(int(x) for x in v.split("."))


# ---------------------------------------------------------------------------------------------------------- addresses
HOST_RULE = ("a server is on this PC or your home network: 127/8, 10/8, 172.16/12, 192.168/16, 169.254/16, ::1, "
             "fc00::/7 or fe80::/10 as an IP address, or localhost")


def _home(a):
    """Loopback, private or link-local, by the address's own bytes: the networks HOST_RULE names, and no other."""
    b = a.packed
    if a.version == 4:
        return b[0] in (10, 127) or (b[0] == 172 and 16 <= b[1] <= 31) or (b[0], b[1]) in ((192, 168), (169, 254))
    return a == ipaddress.IPv6Address(1) or (b[0] & 0xFE) == 0xFC or (b[0] == 0xFE and (b[1] & 0xC0) == 0x80)


def host_check(h):
    """A server's host as the tool keeps it, or Bad: an IP literal (v4 or v6) on this PC or the home network, or
    localhost. Nothing else, so the tool only ever talks to the owner's own machines."""
    if not isinstance(h, str) or not h.strip():
        raise Bad(HOST_RULE)
    h = h.strip()
    if h.startswith("[") and h.endswith("]"):
        h = h[1:-1]
    if h.lower() == "localhost":
        return "localhost"
    zone = ""
    if "%" in h:
        h, zone = h.split("%", 1)
        if not re.fullmatch(r"[A-Za-z0-9_.-]{1,32}", zone):
            raise Bad("an IPv6 address's zone is a network's name or number")
    try:
        a = ipaddress.ip_address(h)
    except ValueError:
        raise Bad("%s is not an IP address: %s" % (said(h, 60) or "that", HOST_RULE))
    if not _home(a):
        raise Bad("%s is not on this PC or your home network: %s" % (a, HOST_RULE))
    if zone and not (a.version == 6 and a.packed[0] == 0xFE):
        raise Bad("only a link-local IPv6 address takes a zone")
    return str(a) + ("%" + zone if zone else "")


def host_key(host, port):
    """A server's key, and the part of its URL after http://: HOST:PORT, an IPv6 host in brackets."""
    return ("[%s]:%d" if ":" in host else "%s:%d") % (host, port)


def connect_host(host):
    """The address a connection goes to: localhost is 127.0.0.1 here, never a name looked up."""
    return "127.0.0.1" if host == "localhost" else host


def server_url(u):
    """'http://HOST:PORT' (a trailing slash allowed; HOST:PORT alone too) -> (key, host, port). Raises Bad."""
    if not isinstance(u, str) or not u.strip():
        raise Bad("a server is http://HOST:PORT")
    s = u.strip()
    if len(s) > 200:
        raise Bad("a server's address is 200 characters at most")
    if "://" not in s:
        s = "http://" + s
    try:
        sp = urllib.parse.urlsplit(s)
    except ValueError:
        raise Bad("a server is http://HOST:PORT")
    if sp.scheme.lower() != "http":
        raise Bad("a server's address starts http:// - llama-server speaks plain HTTP on a home network")
    if "@" in sp.netloc:
        raise Bad("a server's address holds no user name or password")
    if sp.path not in ("", "/") or sp.query or sp.fragment:
        raise Bad("a server's address is http://HOST:PORT alone, with no path")
    m = re.fullmatch(r"\[([^\]]+)\]:(\d{1,5})", sp.netloc) or re.fullmatch(r"([^:\[\]]+):(\d{1,5})", sp.netloc)
    if not m:
        raise Bad("a server's address names its port: http://HOST:PORT")
    host, port = host_check(urllib.parse.unquote(m.group(1))), int(m.group(2))
    if not 1 <= port <= 65535:
        raise Bad("a server's port is 1 to 65535")
    return host_key(host, port), host, port


# ---------------------------------------------------------------------------------------------------------- cloud providers
# The tests' two switches, and theirs alone: nothing in this program sets either - no setting, page, file, argument
# or environment variable reaches them. TEST_PROVIDERS maps a loopback "HOST:PORT" where the tests' own fake
# provider listens to the kind of provider it plays, so that address alone may be a provider over plain http;
# TEST_KEYS is the tests' stand-in for DPAPI (protect and unprotect), used in its place off Windows.
TEST_PROVIDERS = {}
TEST_KEYS = None

PROVIDER_RULE = ("a provider's address is https:// and a public host name, such as https://nano-gpt.com/api/v1: no IP "
                 "address, and no name of this PC or a home network")
PICKS = (("NanoGPT", "https://nano-gpt.com/api/v1"), ("OpenRouter", "https://openrouter.ai/api/v1"))
KINDS = {"nano-gpt.com": "nanogpt", "openrouter.ai": "openrouter"}   # its host says which API's ways a provider has
NOT_PUBLIC = {"localhost", "local", "localdomain", "lan", "home", "internal", "intranet", "corp", "private", "test",
              "example", "invalid", "onion", "arpa", "alt", "domain", "workgroup"}   # last parts that are never public
UA = "LLM-Jobrunner"                                          # the client's name a provider sees: nothing of yours
_LABEL = re.compile(r"(?!-)[a-z0-9-]{1,63}(?<!-)")


def host_public(h):
    """A public host name by its form: a DNS name of two parts or more, in ASCII, whose last part is a word (never an
    IP address, in any of its forms) and not one only this PC or a home network answers to. Where it leads is checked
    each time it is reached (public_addrs)."""
    if not isinstance(h, str) or not h or len(h) > 253:
        return False
    parts = h.split(".")
    if len(parts) < 2 or not all(_LABEL.fullmatch(p) for p in parts):
        return False
    tld = parts[-1]
    if not (re.fullmatch(r"[a-z]{2,63}", tld) or re.fullmatch(r"xn--[a-z0-9-]{1,59}", tld)):
        return False
    return tld not in NOT_PUBLIC


def provider_url(u):
    """A provider's base URL as the tool keeps it, or Bad: https://, a public host name, an optional port, and the
    API's base path (a trailing slash, /chat/completions or /models after it is taken off). The tests' fake provider
    alone may be http:// at a loopback address, by their switch. -> {url, host, port, path, tls, kind}."""
    if not isinstance(u, str) or not u.strip():
        raise Bad(PROVIDER_RULE)
    s = u.strip()
    if len(s) > 300:
        raise Bad("a provider's address is 300 characters at most")
    try:
        sp = urllib.parse.urlsplit(s)
        port = sp.port
    except ValueError:
        raise Bad(PROVIDER_RULE)
    if port == 0:
        raise Bad("a provider's port is 1 to 65535")
    if "@" in sp.netloc:
        raise Bad("a provider's address holds no user name or password: its key goes in the key's own field")
    if sp.query or sp.fragment:
        raise Bad("a provider's address has no ? or # part: it is the API's base, such as https://nano-gpt.com/api/v1")
    test = TEST_PROVIDERS.get(sp.netloc) if sp.scheme == "http" else None
    host = (sp.hostname or "").rstrip(".")
    if test is None:
        if sp.scheme.lower() != "https":
            raise Bad("a provider's address starts https://: a key never crosses the internet in plain text")
        if not re.fullmatch(r"[A-Za-z0-9.-]+(?::\d{1,5})?", sp.netloc.rstrip(".")) or not host_public(host):
            try:
                ipaddress.ip_address(host)
                ip = True
            except ValueError:
                ip = bool(re.fullmatch(r"[0-9.]+|0x[0-9a-f.x]+", host))
            if ip:
                raise Bad("a provider is named by its host name, never by an IP address: " + PROVIDER_RULE)
            raise Bad("%s is not a public host name: %s" % (
                "localhost" if host == "localhost" else said(host, 60) or "that", PROVIDER_RULE))
    path = sp.path.rstrip("/")
    for tail in ("/chat/completions", "/models"):
        if path.endswith(tail):
            path = path[:-len(tail)]
            break
    if len(path) > 200 or (path and not re.fullmatch(r"(?:/[A-Za-z0-9._~-]+)+", path)) \
            or any(x in (".", "..") for x in path.split("/")):
        raise Bad("a provider's path is its API's base, such as /api/v1")
    tls = test is None
    port = port or (443 if tls else 80)
    keep = "%s://%s%s%s" % ("https" if tls else "http", host, "" if tls and port == 443 else ":%d" % port, path)
    return {"url": keep, "host": host, "port": port, "path": path, "tls": tls,
            "kind": test if test is not None else KINDS.get(host, "openai")}


def _global(a):
    """An address on the public internet: a global unicast one, never this PC's, a home network's or a reserved one
    (an IPv4 address written as IPv6 is judged as itself)."""
    if a.version == 6 and a.ipv4_mapped:
        a = a.ipv4_mapped
    return a.is_global and not (a.is_private or a.is_loopback or a.is_link_local or a.is_multicast or a.is_reserved
                                or a.is_unspecified)


def public_addrs(host, port, lookup=None):
    """The addresses a provider's host name leads to now, every one of them public, or Bad: a name that leads to this
    PC or a home network is never sent a request, nor a key. The connection goes to these very addresses."""
    try:
        infos = (lookup or socket.getaddrinfo)(host, port, 0, socket.SOCK_STREAM)
    except (OSError, UnicodeError):
        raise Bad("its host name does not resolve: is this PC online?")
    out = []
    for fam, _t, _p, _c, sa in infos:
        try:
            a = ipaddress.ip_address(str(sa[0]).split("%")[0])
        except ValueError:
            continue
        if not _global(a):
            raise Bad("its host name leads to %s, not to the internet, so nothing was sent"
                      % ("this PC" if a.is_loopback else "a private or reserved address"))
        if (fam, sa) not in out:
            out.append((fam, sa))
    if not out:
        raise Bad("its host name does not resolve: is this PC online?")
    return out


class PinnedHTTPS(http.client.HTTPSConnection):
    """HTTPS to a provider, at an address public_addrs checked: its certificate checked against its host name (SNI
    too), by the system's own roots; no proxy and no tunnel."""

    def __init__(self, host, port, addrs, timeout):
        super().__init__(host, port, timeout=timeout, context=ssl.create_default_context())
        self._addrs = addrs

    def connect(self):
        err = None
        for fam, sa in self._addrs:
            s = socket.socket(fam, socket.SOCK_STREAM)
            try:
                s.settimeout(self.timeout)
                s.connect(sa)
            except OSError as e:
                err = e
                s.close()
                continue
            try:
                self.sock = self._context.wrap_socket(s, server_hostname=self.host)
            except BaseException:
                s.close()
                raise
            return
        raise err or OSError("no address to connect to")


def provider_conn(p, timeout):
    """A connection to a provider's own host, and to nowhere else: https at its checked public addresses, or, by the
    tests' switch alone, plain http to their fake provider on loopback."""
    if p["tls"]:
        return PinnedHTTPS(p["host"], p["port"], public_addrs(p["host"], p["port"]), timeout)
    if TEST_PROVIDERS.get(host_key(p["host"], p["port"])) is None:
        raise Bad("a provider is reached over https only")
    return http.client.HTTPConnection(p["host"], p["port"], timeout=timeout)


def provider_get(p, path, key, timeout, limit=16 << 20):
    """One GET to a provider (its /models list), the key in its header when it has one: no redirect is followed, and
    no answer is read past limit. -> its JSON, or raises."""
    c = provider_conn(p, timeout)
    try:
        h = {"Accept": "application/json", "User-Agent": UA}
        if key:
            h["Authorization"] = "Bearer " + key
        c.request("GET", p["path"] + path, headers=h)
        r = c.getresponse()
        data = r.read(limit + 1)
        if 300 <= r.status < 400:
            raise Bad("it answered %d, a redirect, and LLM Jobrunner follows none" % r.status)
        if r.status != 200:
            raise HTTPStatus(r.status)
        if len(data) > limit:
            raise ValueError("an answer over %d MB" % (limit >> 20))
        return json.loads(data)
    finally:
        c.close()


# ---------------------------------------------------------------------------------------------------------- provider keys
KEY_RX = re.compile(r"[\x21-\x7e]{8,512}")                    # visible ASCII: a header's value, nothing more


def dpapi(crypt32=None, kernel32=None):
    """Windows' DPAPI for the current user, through ctypes: an object with protect(data, entropy) and unprotect(blob,
    entropy), each raising OSError when Windows refuses; None off Windows. crypt32.dll is loaded by its full path in
    the system folder. (crypt32 and kernel32 may be given: a stand-in library, to check this code off Windows.)"""
    import ctypes
    if crypt32 is None:
        if sys.platform != "win32":
            return None
        kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)            # a known DLL: the system's own
        buf = ctypes.create_unicode_buffer(600)
        n = kernel32.GetSystemDirectoryW(buf, 600)
        if not 0 < n < 600:
            return None
        crypt32 = ctypes.WinDLL(os.path.join(buf.value, "crypt32.dll"), use_last_error=True)

    class Blob(ctypes.Structure):                                            # DATA_BLOB: a DWORD and a BYTE*
        _fields_ = [("cbData", ctypes.c_uint32), ("pbData", ctypes.POINTER(ctypes.c_char))]
    P = ctypes.POINTER(Blob)
    crypt32.CryptProtectData.argtypes = [P, ctypes.c_wchar_p, P, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_uint32, P]
    crypt32.CryptProtectData.restype = ctypes.c_int
    crypt32.CryptUnprotectData.argtypes = [P, ctypes.c_void_p, P, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_uint32, P]
    crypt32.CryptUnprotectData.restype = ctypes.c_int
    kernel32.LocalFree.argtypes = [ctypes.c_void_p]
    kernel32.LocalFree.restype = ctypes.c_void_p
    last = getattr(ctypes, "get_last_error", lambda: 0)

    def call(fn, data, entropy, descr):
        data, entropy = bytes(data), bytes(entropy)
        dbuf = ctypes.create_string_buffer(data, max(1, len(data)))
        ebuf = ctypes.create_string_buffer(entropy, max(1, len(entropy)))
        din = Blob(len(data), ctypes.cast(dbuf, ctypes.POINTER(ctypes.c_char)))
        ein = Blob(len(entropy), ctypes.cast(ebuf, ctypes.POINTER(ctypes.c_char)))
        out = Blob()
        try:
            if not fn(ctypes.byref(din), descr, ctypes.byref(ein), None, None, 0x1, ctypes.byref(out)):  # UI_FORBIDDEN
                raise OSError("Windows' DPAPI refused (error %d)" % last())
            try:
                return ctypes.string_at(out.pbData, out.cbData)
            finally:
                kernel32.LocalFree(ctypes.cast(out.pbData, ctypes.c_void_p))
        finally:
            ctypes.memset(dbuf, 0, len(dbuf))                             # this copy of the key, wiped

    class DPAPI:
        name = "DPAPI"

        def protect(self, data, entropy):
            return call(crypt32.CryptProtectData, data, entropy, "LLM Jobrunner provider key")

        def unprotect(self, blob, entropy):
            return call(crypt32.CryptUnprotectData, blob, entropy, None)
    return DPAPI()


class Keys:
    """The providers' keys. Each is protected by DPAPI for this Windows user, bound to its provider and host, and kept
    in a file of its own beside the settings (llm_jobrunner.keys.json), written atomically: never a key in plain text,
    never in the settings, the page, a log, a result or an export. A key is typed once; after that it is replaced or
    removed, never shown. Off Windows only the tests' stand-in is used; with neither, no key is kept at all."""

    def __init__(self):
        self.lock = threading.Lock()
        self._dpapi = None

    def protector(self):
        if TEST_KEYS is not None:
            return TEST_KEYS
        if self._dpapi is None:
            try:
                self._dpapi = dpapi() or False
            except Exception as e:                                # no DPAPI to be had: no key is kept
                start_log("Windows' DPAPI did not load: %s" % type(e).__name__)
                self._dpapi = False
        return self._dpapi or None

    def why_not(self):
        """'' when keys can be kept here, else why not, in words the page shows. A round trip of a random probe
        first: a DPAPI that does not give it back, or hands back a blob holding it, keeps no key."""
        p = self.protector()
        if p is None:
            return ("keys are kept with Windows' DPAPI, for your Windows account, and this is not Windows: here LLM "
                    "Jobrunner keeps no key, so no provider can be given one")
        probe, ent = secrets.token_bytes(24), b"llm_jobrunner self-check"
        try:
            blob = p.protect(probe, ent)
            if not isinstance(blob, bytes) or probe in blob or p.unprotect(blob, ent) != probe:
                return "Windows' DPAPI did not give a probe back as it was: no key is kept"
        except Exception as e:
            return "Windows' DPAPI did not work here (%s): no key is kept" % type(e).__name__
        return ""

    @staticmethod
    def _entropy(pid, host):
        return ("llm_jobrunner provider key\x00%s\x00%s" % (pid, host)).encode("utf-8")

    def _read(self):
        try:
            with open(KEYFILE, "rb") as fh:
                d = json.loads(fh.read(1 << 20))
        except FileNotFoundError:
            return {}
        except (OSError, ValueError, RecursionError):
            start_log("the keys file did not read: the providers' keys must be set again")
            return {}
        k = d.get("keys") if isinstance(d, dict) and d.get("format") == "llm_jobrunner-keys/1" else None
        return {a: b for a, b in k.items() if isinstance(a, str) and re.fullmatch(r"[0-9a-f]{8}", a)
                and isinstance(b, str)} if isinstance(k, dict) else {}

    def _write(self, keys):
        if not keys:
            try:
                os.remove(KEYFILE)
            except FileNotFoundError:
                pass
            return
        write_atomic(KEYFILE, jbytes({"format": "llm_jobrunner-keys/1",
                                      "note": "each key protected by DPAPI for one Windows user: no key in plain text",
                                      "keys": keys}, indent=1))

    def has(self, pid):
        with self.lock:
            return pid in self._read()

    def put(self, pid, host, key):
        """A key typed on the page, kept: protected, then written. Raises Bad naming the field, never the key."""
        if not isinstance(key, str) or not KEY_RX.fullmatch(key):
            raise Bad("a key is 8 to 512 visible characters, with no space", "key")
        why = self.why_not()
        if why:
            raise Bad(why, "key")
        _SECRETS.add(key)
        try:
            blob = self.protector().protect(key.encode("ascii"), self._entropy(pid, host))
        except Exception as e:
            raise Bad("Windows' DPAPI did not protect the key (%s): it was not kept" % type(e).__name__, "key")
        if not isinstance(blob, bytes) or key.encode("ascii") in blob:
            raise Bad("Windows' DPAPI did not protect the key: it was not kept", "key")
        with self.lock:
            d = self._read()
            d[pid] = base64.b64encode(blob).decode("ascii")
            self._write(d)

    def get(self, pid, host):
        """A provider's key, read for one request: Bad when it has none or it does not read here."""
        with self.lock:
            b = self._read().get(pid)
        if b is None:
            raise Bad("it has no key: set one in Settings, Cloud providers")
        p = self.protector()
        if p is None:
            raise Bad(self.why_not())
        try:
            key = p.unprotect(base64.b64decode(b, validate=True), self._entropy(pid, host)).decode("ascii")
        except Exception:
            raise Bad("its key does not read on this Windows account: set it again in Settings")
        if not KEY_RX.fullmatch(key):
            raise Bad("its key does not read on this Windows account: set it again in Settings")
        _SECRETS.add(key)
        return key

    def drop(self, pid):
        with self.lock:
            d = self._read()
            if pid in d:
                del d[pid]
                self._write(d)

    def prune(self, keep):
        """The keys of providers no longer set, removed."""
        with self.lock:
            d = self._read()
            k = {a: b for a, b in d.items() if a in keep}
            if k != d:
                self._write(k)


KEYS = Keys()


class Holdback:
    """A reply's text as it streams, with no provider key in it: what could be the start of a key waits for the next
    piece (a key split across two pieces is caught), and end() gives the rest."""

    def __init__(self):
        self.keys = sorted((k for k in _SECRETS if k), key=len, reverse=True)
        self.keep = max((len(k) for k in self.keys), default=1) - 1
        self.buf = ""

    def _scrub(self, s):
        for k in self.keys:
            s = s.replace(k, "[key]")
        return s

    def feed(self, s):
        if not s:
            return ""
        self.buf = self._scrub(self.buf + s)
        cut = len(self.buf) - self.keep
        if cut <= 0:
            return ""
        out, self.buf = self.buf[:cut], self.buf[cut:]
        return out

    def end(self):
        out, self.buf = self._scrub(self.buf), ""
        return out


# ---------------------------------------------------------------------------------------------------------- cloud models
MODELS_MAX = 5000
MODEL_RX = re.compile(r"[\x21-\x7e]{1,200}")                  # a cloud model's id, as its provider lists it
RETRY_AFTER_MAX = 120                                         # a provider's Retry-After past this fails the request
CLOUD_TRIES = 3                                               # a cloud request is sent three times at most


def _money(v):
    return isinstance(v, (int, float)) and not isinstance(v, bool) and math.isfinite(v) and 0 <= v < 1e6


def _price(v, per_token):
    """One list price, in US dollars per million tokens (a number, or text of one); None when not given as one."""
    if isinstance(v, str):
        if not re.fullmatch(r"\s*\d{1,12}(?:\.\d{1,20})?(?:[eE][-+]?\d{1,3})?\s*", v):
            return None
        v = float(v)
    if not _money(v):
        return None
    return round(v * 1e6 if per_token else float(v), 6)


def model_prices(m, kind):
    """A model's list prices in US dollars a million tokens, {"in", "out"} and "req" (a request's own price) where
    given; None otherwise. Only a unit the list names, or OpenRouter's own (per token, by its documentation): a price
    that was not given is never guessed."""
    pr = m.get("pricing")
    if not isinstance(pr, dict):
        return None
    cur, unit = pr.get("currency"), pr.get("unit")
    if cur is not None and (not isinstance(cur, str) or cur.upper() != "USD"):
        return None
    if unit == "per_million_tokens":
        per_token = False
    elif unit == "per_token" or (unit is None and kind == "openrouter"):
        per_token = True
    else:
        return None
    i, o = _price(pr.get("prompt"), per_token), _price(pr.get("completion"), per_token)
    if i is None or o is None:
        return None
    out = {"in": i, "out": o}
    rq = _price(pr.get("request"), False) if pr.get("request") is not None else None
    if rq:
        out["req"] = rq
    return out


def model_vision(m):
    """Whether a provider's list says a model reads images (OpenRouter's input modalities, NanoGPT's capabilities, or
    an OpenAI-style modalities list); False when it says nothing, so no image is sent on a guess."""
    a = m.get("architecture")
    if isinstance(a, dict):
        im = a.get("input_modalities")
        if isinstance(im, list) and "image" in im:
            return True
        mo = a.get("modality")
        if isinstance(mo, str) and "image" in mo.split("->")[0]:
            return True
    c = m.get("capabilities")
    if isinstance(c, dict) and c.get("vision") is True:
        return True
    for k in ("input_modalities", "modalities"):
        v = m.get(k)
        if isinstance(v, list) and "image" in v:
            return True
    return False


def model_decision(m, kind):
    """Whether a provider's list says a model is a System One (decision) model: its output modalities name decisions,
    as OpenRouter's catalogue filters them (output_modalities=decisions). Only OpenRouter's, whose System One route
    (POST {base}/systemone) its reference documents for Jev: no other provider's route is known here, so their models
    are Text. The list's field is not in that reference: a wrong guess is put right by the card's switch."""
    if kind != "openrouter":
        return False
    a = m.get("architecture")
    om = a.get("output_modalities") if isinstance(a, dict) else None
    return isinstance(om, list) and any(isinstance(x, str) and x.lower() in ("decisions", "decision", "systemone")
                                        for x in om[:16])


def model_ctx(m):
    for k in ("context_length", "context_window", "max_context_length"):
        if _int(m.get(k), 1, 1 << 30):
            return m[k]
    tp = m.get("top_provider")
    return tp["context_length"] if isinstance(tp, dict) and _int(tp.get("context_length"), 1, 1 << 30) else None


def parse_models(j, kind):
    """A provider's /models answer -> [{id, name, ctx, vision, prices}], each field type-checked; odd entries left out."""
    d = j.get("data") if isinstance(j, dict) else j
    if not isinstance(d, list):
        raise Bad("its /models answer holds no list of models")
    out, seen = [], set()
    for m in d[:MODELS_MAX]:
        if not isinstance(m, dict) or not isinstance(m.get("id"), str):
            continue
        mid = m["id"].strip()
        if not MODEL_RX.fullmatch(mid) or mid in seen:
            continue
        seen.add(mid)
        nm = m.get("name")
        out.append({"id": mid, "name": clean_name(nm, 120) if isinstance(nm, str) else "", "ctx": model_ctx(m),
                    "vision": model_vision(m), "prices": model_prices(m, kind), "decision": model_decision(m, kind)})
    return out


def cloud_body(mid, msgs, p, kind):
    """A cloud model's request: OpenAI's fields alone - the model, the messages, streamed with its usage asked for,
    and the sampling fields the jobpack or the chat set - and OpenRouter's usage accounting, which reports the cost.
    Thinking on asks OpenRouter's and NanoGPT's models to reason; off asks nothing, so a model's own way holds."""
    b = {"model": mid, "messages": msgs, "stream": True, "stream_options": {"include_usage": True},
         "max_tokens": p["max_tokens"]}
    for k in ("temperature", "top_p", "top_k", "min_p", "seed", "stop", "response_format"):
        if k in p:
            b[k] = p[k]
    if p.get("thinking") and kind in ("openrouter", "nanogpt"):
        b["reasoning"] = {"enabled": True}
    if kind == "openrouter":
        b["usage"] = {"include": True}
    return b


def retry_wait(header, sent):
    """How long a cloud request waits before it is sent again after a 429 or 5xx answer: the provider's Retry-After
    (seconds, or a date), else 2 s and then 5 s; None when the provider asks for more than RETRY_AFTER_MAX."""
    w = None
    if isinstance(header, str) and header.strip():
        h = header.strip()
        if re.fullmatch(r"\d{1,9}", h):
            w = int(h)
        else:
            try:
                import email.utils
                w = max(0.0, email.utils.parsedate_to_datetime(h).timestamp() - time.time())
            except (TypeError, ValueError, IndexError, OverflowError):
                w = None
    if w is None:
        return RETRY_S[min(max(sent, 1), len(RETRY_S)) - 1]
    return None if w > RETRY_AFTER_MAX else w


def prompt_chars(msgs):
    return sum(len(m["content"]) if isinstance(m.get("content"), str) else
               sum(len(p.get("text") or "") for p in m.get("content") or [] if isinstance(p, dict)) for m in msgs or [])


def estimate_usd(r, pr):
    """A run's cost at list prices, for the spending guard alone: its prompt at about 4 characters a token, its reply
    at its max tokens, and a request's own price; never recorded as a cost."""
    if r.get("kind") == "systemone":                   # a decision task: its state and questions; it writes no reply
        tin, tout = math.ceil(len(jbytes(r.get("so") or {})) / 4), 0
    else:
        tin = math.ceil(prompt_chars(r.get("messages")) / 4) + 8 * len(r.get("messages") or [])
        tout = (r.get("params") or {}).get("max_tokens") or 0
    return (tin * pr["in"] + tout * pr["out"]) / 1e6 + pr.get("req", 0)


def usd(v):
    """Money as the page and the notes say it: US$ with as many places as a small cost needs."""
    v = float(v or 0)
    return "US$%.2f" % v if v >= 1 or v == 0 else "US$%.4f" % v if v >= 0.0001 else "US$%.6f" % v


# ---------------------------------------------------------------------------------------------------------- settings
PANEL_USE = ("auto", "always", "never")       # this PC's PandorumLLM servers: while one answers, always, never read


def defaults():
    return {
        "port": 0,
        "panel_dir": "",                                      # PandorumLLM's folder, on its own PC: found when blank
        "panel_servers": "auto",                              # its servers on the page: PANEL_USE
        "fleet_url": "",                    # 1.9: PandorumLLM's server list, http://HOST:PORT/fleet.json; blank: this PC's
        "servers": [],                                        # [{"url": "http://HOST:PORT", "name": "writer"}]
        "scan": {"host": "", "from": 1200, "to": 1299},       # Find servers: the last host and ports used
        "defaults": {"max_tokens": 256, "temperature": 0.8, "thinking": False},
        "caps": {"file_mb": 2, "items": 2000, "runs": 5000, "max_tokens": 2048, "timeout_s": 300},
        "output_dir": os.path.join(HERE, "jobrunner-out"),
        "autopause_min": 10,
        "include_messages": True,
        "providers": [],             # [{"id", "name", "url": "https://...", "concurrency": 2}]: their keys are elsewhere
        "cloud_models": [],     # [{"id", "provider", "model", "name", "vision", "ctx", "prices", "check", "decision"}]
        "spend": {"job_requests": 100, "job_usd": 1.0, "session_requests": 300, "session_usd": 3.0},   # 0: no cap
        "kinds": [],            # a card's switch set to Text or Decision: [{"server": key, "model": file, "kind"}]
    }


def _int(v, lo, hi):
    return isinstance(v, int) and not isinstance(v, bool) and lo <= v <= hi


def _migrate(s, notes):
    """1.0's and 1.2's settings in this version's form, without loss: 1.2's AI PC address and each name and port
    become servers (on this PC when Servers on another PC was off, as 1.2 used them), and the address is Find servers'
    host. With Servers on another PC on, 1.2 never read this PC's PandorumLLM folder (its servers are not theirs):
    this PC's PandorumLLM servers become Never. A 1.3 file has no such word, and gets Auto, the default."""
    if isinstance(s.get("servers"), dict) and "names" not in s:             # 1.0: {"name": {"url": ...}}
        out = []
        for k, v in s["servers"].items():
            url = v.get("url") if isinstance(v, dict) else None
            try:
                key = server_url(url)[0]
            except Bad:
                m = re.search(r":(\d{1,5})/?$", str(url or ""))
                if not m or not 1 <= int(m.group(1)) <= 65535:
                    continue
                key = "127.0.0.1:%d" % int(m.group(1))
            out.append({"url": "http://" + key, "name": k if isinstance(k, str) and NAME_RX.fullmatch(k) else ""})
        s["servers"] = out
        notes.append("1.0's servers carried over: %d" % len(out))
    if any(k in s for k in ("names", "remote_on", "remote_ip")):            # 1.2
        names, on, ip = s.pop("names", None), s.pop("remote_on", False), s.pop("remote_ip", "")
        ip = ip.strip() if isinstance(ip, str) else ""
        if ip:
            try:
                ip = host_check(ip)
            except Bad:
                notes.append("1.2's AI PC address is not one on a home network: it was left out")
                ip = ""
        host = ip if on is True and ip else "127.0.0.1"
        if not isinstance(s.get("servers"), list):
            s["servers"] = []
        n = 0
        for k, v in (names if isinstance(names, dict) else {}).items():
            if isinstance(k, str) and NAME_RX.fullmatch(k) and _int(v, 1, 65535):
                s["servers"].append({"url": "http://" + host_key(host, v), "name": k})
                n += 1
        if ip:
            sc = s.get("scan") if isinstance(s.get("scan"), dict) else {}
            if not sc.get("host"):
                s["scan"] = dict(sc, host=ip)
        notes.append("1.2's settings carried over: %d server name%s at %s" % (n, "" if n == 1 else "s",
                                                                             "the AI PC" if host == ip else "this PC"))
        if on is True:
            s.setdefault("panel_servers", "never")
            notes.append("1.2's Servers on another PC was on, so this PC's PandorumLLM servers are set to Never")
    typed = [e for e in (s["servers"] if isinstance(s.get("servers"), list) else [])
             if isinstance(e, dict) and isinstance(e.get("name"), str) and e["name"].strip()]
    if typed:                                                               # 1.7 and before
        notes.append("1.8 names each server by the model it has loaded: %d name%s typed in Settings let go"
                     % (len(typed), "" if len(typed) == 1 else "s"))


def settings_check(s, notes=None):
    """The settings as the page sent them or the file holds them, checked whole (1.0's and 1.2's carried over
    first): -> the settings, every key this version has. Raises Bad naming the setting."""
    if not isinstance(s, dict):
        raise Bad("the settings are one object")
    notes = [] if notes is None else notes
    s = json.loads(json.dumps(s))
    _migrate(s, notes)
    out = defaults()
    for k in sorted(set(s) - set(out)):
        notes.append("a setting this version does not know was left out: %s" % said(k, 40))
    for k, v in out.items():
        if k not in s:
            continue
        if isinstance(v, dict):
            if not isinstance(s[k], dict):
                raise Bad("%s is an object" % k, k)
            out[k] = dict(v, **{a: b for a, b in s[k].items() if a in v})
        else:
            out[k] = s[k]
    if not _int(out["port"], 0, 65535) or 0 < out["port"] < 1024:
        raise Bad("the page's port is 0 (any free one) or 1024 to 65535", "port")
    if not isinstance(out["panel_dir"], str) or "\x00" in out["panel_dir"]:
        raise Bad("PandorumLLM's folder is a path, or blank to find it", "panel_dir")
    p = out["panel_dir"].strip()
    out["panel_dir"] = os.path.abspath(os.path.expanduser(p)) if p else ""
    if out["panel_servers"] not in PANEL_USE:
        raise Bad("this PC's PandorumLLM servers are shown auto, always or never", "panel_servers")
    try:
        fu = fleet_url(out["fleet_url"])
    except Bad as e:
        raise Bad(str(e), "fleet_url")
    out["fleet_url"] = "http://%s%s" % (host_key(*fu), FLEET_PATH) if fu else ""
    sv = out["servers"]
    if not isinstance(sv, list) or len(sv) > 64:
        raise Bad("up to 64 servers", "servers")
    keep, names = [], {}
    for i, e in enumerate(sv):       # 1.8: an address alone. A name an older version kept is let go: a server is named
        f = "servers.%d" % i         # by the model it has loaded (model_tag), never by a name typed for another model
        if not isinstance(e, dict):
            raise Bad("a server is an address: http://HOST:PORT", f)
        try:
            key = server_url(e.get("url"))[0]
        except Bad as x:
            raise Bad(str(x), f)
        if key not in keep:          # the same address twice adds nothing
            keep.append(key)
    out["servers"] = [{"url": "http://" + k} for k in keep]
    sc = out["scan"]
    if sc["host"] not in ("", None):
        try:
            sc["host"] = host_check(sc["host"])
        except Bad as x:
            raise Bad(str(x), "scan.host")
    else:
        sc["host"] = ""
    if not (_int(sc["from"], 1, 65535) and _int(sc["to"], 1, 65535) and sc["from"] <= sc["to"]):
        raise Bad("Find servers' ports are 1 to 65535, the first not above the last", "scan")
    d = out["defaults"]
    if not _int(d["max_tokens"], 1, 32768):
        raise Bad("the default max_tokens is a whole number, 1 to 32768", "defaults.max_tokens")
    if not isinstance(d["temperature"], (int, float)) or isinstance(d["temperature"], bool) or not 0 <= d["temperature"] <= 2:
        raise Bad("the default temperature is 0 to 2", "defaults.temperature")
    d["thinking"] = d["thinking"] is True
    c = out["caps"]
    for k, lo, hi in (("file_mb", 1, 64), ("items", 1, 100000), ("runs", 1, 1000000), ("max_tokens", 1, 32768),
                      ("timeout_s", 10, 3600)):
        if not _int(c[k], lo, hi):
            raise Bad("the cap %s is a whole number, %d to %d" % (k, lo, hi), "caps." + k)
    if d["max_tokens"] > c["max_tokens"]:
        raise Bad("the default max_tokens is above its cap", "defaults.max_tokens")
    if not isinstance(out["output_dir"], str) or not out["output_dir"].strip() or "\x00" in out["output_dir"]:
        raise Bad("an output folder is needed", "output_dir")
    out["output_dir"] = os.path.abspath(os.path.expanduser(out["output_dir"].strip()))
    if not _int(out["autopause_min"], 0, 240):
        raise Bad("auto-pause is 0 (off) to 240 minutes", "autopause_min")
    out["include_messages"] = out["include_messages"] is not False
    _cloud_check(out, names)
    _kinds_check(out)
    return out


def _kinds_check(out):
    """The cards' switches set to Text or Decision, each kept for its server's address (or its cloud card) and the
    model file it had loaded then, as the owner's word: another model at that address is Auto again. Auto keeps no
    line. At most 256, the newest last; a line twice keeps the newest."""
    kv = out["kinds"]
    if not isinstance(kv, list) or len(kv) > 1024:
        raise Bad("a server's kind is a list of its switches", "kinds")
    clouds = {"cloud:" + m["id"] for m in out["cloud_models"]}
    got = {}
    for i, e in enumerate(kv):
        f = "kinds.%d" % i
        if not isinstance(e, dict) or e.get("kind") not in SRV_KINDS or not isinstance(e.get("model"), str) \
                or not isinstance(e.get("server"), str):
            raise Bad("a server's switch is its server, its model and Text or Decision", f)
        srv = e["server"]
        if srv.startswith("cloud:"):
            if srv not in clouds:
                continue                                      # its card was removed: the switch goes with it
        else:
            try:
                srv = server_url("http://" + srv)[0]
            except Bad as x:
                raise Bad(str(x), f)
        model = clean_name(e["model"], 200)
        got.pop((srv, model), None)
        got[(srv, model)] = e["kind"]
    out["kinds"] = [{"server": s, "model": m, "kind": k} for (s, m), k in list(got.items())[-256:]]


def _cloud_check(out, names):
    """The cloud providers, their models on the page and the spending caps, checked whole: each provider's address
    by provider_url's rules; a model's name shares one namespace with the servers' names (names: name -> key)."""
    pv = out["providers"]
    if not isinstance(pv, list) or len(pv) > 16:
        raise Bad("up to 16 cloud providers", "providers")
    provs, seen = [], set()
    for i, p in enumerate(pv):
        f = "providers.%d" % i
        if not isinstance(p, dict) or not isinstance(p.get("id"), str) or not re.fullmatch(r"[0-9a-f]{8}", p["id"]) \
                or any(x["id"] == p["id"] for x in provs):
            raise Bad("a cloud provider is an id, a name, an address and its concurrency", f)
        nm = clean_name(p["name"], 40) if isinstance(p.get("name"), str) else ""
        if not nm:
            raise Bad("a provider has a name of 1 to 40 characters", f)
        if nm.casefold() in seen:
            raise Bad("%s names two providers" % nm, f)
        seen.add(nm.casefold())
        try:
            u = provider_url(p.get("url"))
        except Bad as x:
            raise Bad(str(x), f)
        conc = p.get("concurrency", 2)
        if not _int(conc, 1, 8):
            raise Bad("a provider takes 1 to 8 requests at a time", f)
        provs.append({"id": p["id"], "name": nm, "url": u["url"], "concurrency": conc})
    out["providers"] = provs
    cm = out["cloud_models"]
    if not isinstance(cm, list) or len(cm) > 200:
        raise Bad("up to 200 cloud models", "cloud_models")
    pids, cms, pairs = {p["id"] for p in provs}, [], set()
    for i, m in enumerate(cm):
        f = "cloud_models.%d" % i
        if not isinstance(m, dict) or not isinstance(m.get("id"), str) or not re.fullmatch(r"[0-9a-f]{8}", m["id"]) \
                or any(x["id"] == m["id"] for x in cms):
            raise Bad("a cloud model is an id, its provider, the model and an optional name", f)
        if m.get("provider") not in pids:
            raise Bad("a cloud model's provider is not set", f)
        mid = m.get("model")
        if not isinstance(mid, str) or not MODEL_RX.fullmatch(mid):
            raise Bad("a cloud model is named by its provider's id for it", f)
        if (m["provider"], mid) in pairs:
            raise Bad("%s is on the page twice" % said(mid, 60), f)
        pairs.add((m["provider"], mid))
        nm = m.get("name") if m.get("name") is not None else ""
        if not isinstance(nm, str):
            raise Bad("a cloud model's name is text", f)
        nm = nm.strip()
        if nm and not NAME_RX.fullmatch(nm):
            raise Bad("a name jobpacks use is 1 to 32 of A-Z a-z 0-9 _ - (%s)" % said(nm, 40), f)
        if nm and nm in names:
            raise Bad("%s names two servers" % nm, f)
        if nm:
            names[nm] = "cloud:" + m["id"]
        pr = m.get("prices")
        if pr is not None:
            if not isinstance(pr, dict) or not _money(pr.get("in")) or not _money(pr.get("out")) \
                    or ("req" in pr and not _money(pr["req"])):
                raise Bad("a cloud model's list prices are numbers", f)
            pr = {k: float(pr[k]) for k in ("in", "out", "req") if k in pr}
        ctx = m.get("ctx")
        cms.append({"id": m["id"], "provider": m["provider"], "model": mid, "name": nm, "vision": m.get("vision") is True,
                    "ctx": ctx if _int(ctx, 1, 1 << 30) else None, "prices": pr, "check": m.get("check") is True,
                    "decision": m.get("decision") is True})
    out["cloud_models"] = cms
    sp = out["spend"]
    for k in ("job_requests", "session_requests"):
        if not _int(sp[k], 0, 1000000):
            raise Bad("a cap of cloud requests is a whole number, 0 (no cap) to 1000000", "spend." + k)
    for k in ("job_usd", "session_usd"):
        if not _money(sp[k]) or sp[k] > 100000:
            raise Bad("a cap of money is in US dollars, 0 (no cap) to 100000", "spend." + k)
        sp[k] = float(sp[k])


def settings_load():
    """The settings file, checked; any fault, of any kind, is logged and the defaults are used."""
    notes = []
    try:
        with open(CONFIG, encoding="utf-8") as fh:
            s = settings_check(json.load(fh), notes)
    except FileNotFoundError:
        return settings_check({})
    except Exception as e:                                    # a hand-edited file never stops the start
        start_log("the settings file did not read (%s: %s): the defaults are used" % (type(e).__name__, said(e, 120)))
        return settings_check({})
    for n in notes:
        start_log("settings: " + n)
    return s


# ---------------------------------------------------------------------------------------------------------- PandorumLLM
def _is_panel(d):
    return bool(d) and os.path.isfile(os.path.join(d, "fleet-panel.py"))


def panel_find(cfg):
    """PandorumLLM's folder: the one set in Settings, else this tool's own folder, the one above it, or a folder beside
    or inside it holding fleet-panel.py."""
    if cfg["panel_dir"]:
        return cfg["panel_dir"] if _is_panel(cfg["panel_dir"]) else ""
    up = os.path.dirname(HERE)
    cands = [HERE, up]
    for base in (up, HERE):
        try:
            cands += [os.path.join(base, n) for n in sorted(os.listdir(base)) if os.path.isdir(os.path.join(base, n))]
        except OSError:
            pass
    return next((d for d in cands if _is_panel(d)), "")


def panel_read(d):
    """(its servers [{slot, label, port}], its log folder) from PandorumLLM's fleet-config.json - read, never written."""
    try:
        if os.path.getsize(os.path.join(d, "fleet-config.json")) > 16 << 20:
            return [], ""
        with open(os.path.join(d, "fleet-config.json"), encoding="utf-8-sig") as fh:
            j = json.load(fh)
    except (OSError, ValueError, RecursionError):
        return [], ""
    out = []
    for s in (j.get("slots") or [] if isinstance(j, dict) else []):
        if not isinstance(s, dict):
            continue
        try:
            port = int(s.get("port"))
        except (TypeError, ValueError):
            continue
        if 1 <= port <= 65535 and isinstance(s.get("id"), str) and re.fullmatch(r"[A-Za-z0-9_.-]{1,64}", s["id"]):
            out.append({"slot": s["id"], "label": clean_name(s.get("label") or s["id"], 80), "port": port})
    st = j.get("settings") if isinstance(j, dict) else None
    ld = (st.get("logDir") if isinstance(st, dict) else "") or os.path.join(d, "logs")
    return out, str(ld)


def srv_log(ld, slot):
    """A PandorumLLM server's newest log: srv_<slot>_<n>.log, by when it was written."""
    if not ld or not slot:
        return ""
    try:
        files = sorted(glob.glob(os.path.join(ld, "srv_%s_*.log" % glob.escape(slot))), key=os.path.getmtime, reverse=True)
    except OSError:
        return ""
    return files[0] if files else ""


# PandorumLLM's server list (1.9): GET /fleet.json on its panel's port, format pandorum-fleet/1, from its 3.98 patch60.
# Read only, every 10 s with the folder; it can start, stop or change nothing. Off in PandorumLLM by default (404).
FLEET_PORT = 50607                  # the panel's port by default: looked at on this PC when no address is set
FLEET_PATH = "/fleet.json"
FLEET_STATES = ("running", "starting", "error", "stopped")
FLEET_ENGINES = {"llama.cpp": "llama.cpp", "basalt": "Basalt"}


def on_this_pc(host):
    """Whether a host is this PC: localhost, or a loopback address (127/8, ::1)."""
    if host == "localhost":
        return True
    try:
        return ipaddress.ip_address(str(host).split("%")[0]).is_loopback
    except ValueError:
        return False


def fleet_url(u):
    """PandorumLLM's server list, 'http://HOST:PORT/fleet.json' (HOST:PORT/fleet.json alone too) -> (host, port), on
    this PC or the home network as a server is; "" -> None. Raises Bad."""
    if u is None or (isinstance(u, str) and not u.strip()):
        return None
    if not isinstance(u, str) or len(u.strip()) > 220:
        raise Bad("PandorumLLM's server list is http://HOST:PORT/fleet.json")
    s = u.strip() if "://" in u else "http://" + u.strip()
    try:
        sp = urllib.parse.urlsplit(s)
    except ValueError:
        raise Bad("PandorumLLM's server list is http://HOST:PORT/fleet.json")
    if sp.path != FLEET_PATH or sp.query or sp.fragment:
        raise Bad("PandorumLLM's server list is http://HOST:PORT/fleet.json, on its panel's port")
    _, host, port = server_url("%s://%s" % (sp.scheme, sp.netloc))
    return host, port


def _fleet_text(v, n):
    return clean_name(v, n).strip() if isinstance(v, str) else ""


def fleet_parse(j):
    """PandorumLLM's server list (pandorum-fleet/1) -> [{slot, label, port, state, engine, forwarded, model, ctx,
    model_label, model_kind, family, size}], or None for any other document. Keys it does not know are left; a value
    of the wrong kind is dropped, never guessed."""
    if not isinstance(j, dict) or j.get("format") != "pandorum-fleet/1" or not isinstance(j.get("servers"), list):
        return None
    out, seen = [], set()
    for s in j["servers"][:64]:
        if not isinstance(s, dict):
            continue
        port, sid = s.get("port"), s.get("id")
        if not _int(port, 1, 65535) or not isinstance(sid, str) or not re.fullmatch(r"[A-Za-z0-9_.-]{1,64}", sid) \
                or sid in seen:
            continue
        seen.add(sid)
        kind = s.get("model_kind") if isinstance(s.get("model_kind"), str) else ""
        out.append({"slot": sid, "label": _fleet_text(s.get("label"), 80) or sid, "port": port,
                    "state": s.get("state") if s.get("state") in FLEET_STATES else "",
                    "engine": FLEET_ENGINES.get(s.get("engine"), ""),
                    "forwarded": s.get("forwarded") if isinstance(s.get("forwarded"), bool) else None,
                    "model": re.split(r"[\\/]", _fleet_text(s.get("model"), 200))[-1],
                    "ctx": s.get("ctx") if _int(s.get("ctx"), 1, 1 << 24) else None,
                    "model_label": _fleet_text(s.get("model_label"), 80),
                    "model_kind": kind if re.fullmatch(r"[a-z0-9-]{1,32}", kind) else "",
                    "family": _fleet_text(s.get("family"), 40), "size": _fleet_text(s.get("size"), 16)})
    return out


def fleet_read(host, port, timeout=2.0):
    """(its servers, or None, and a word on how the read went) from PandorumLLM's server list at HOST:PORT."""
    try:
        got = fleet_parse(json.loads(_http(host, port, FLEET_PATH, timeout, limit=256 << 10)))
    except HTTPStatus as e:
        return None, {404: "it answers 404: its Server list is off (PandorumLLM's Settings, Permissions, Remote Access)",
                      403: "it answers 403: PandorumLLM's Remote Access is off, or does not let this PC in",
                      405: "it answers 405 to a look"}.get(e.code, "it answers %d to a look" % e.code)
    except NET_ERRORS as e:
        refused = isinstance(e, ConnectionRefusedError)
        return None, "nothing answers there" if refused else "it did not answer as PandorumLLM's server list"
    if got is None:
        return None, "it is not PandorumLLM's server list (format pandorum-fleet/1)"
    return got, "read: %d server%s" % (len(got), "" if len(got) == 1 else "s")


# ---------------------------------------------------------------------------------------------------------- jobpacks
def _depth(o):
    stack, deepest = [(o, 1)], 0
    while stack:
        x, d = stack.pop()
        deepest = max(deepest, d)
        if deepest > 32:
            return deepest
        if isinstance(x, dict):
            stack.extend((v, d + 1) for v in x.values())
        elif isinstance(x, list):
            stack.extend((v, d + 1) for v in x)
    return deepest


def _strings(o):
    stack = [o]
    while stack:
        x = stack.pop()
        if isinstance(x, str):
            yield x
        elif isinstance(x, dict):
            stack.extend(x.keys())
            stack.extend(x.values())
        elif isinstance(x, list):
            stack.extend(x)


def _text_ok(o, what):
    if _depth(o) > 32:
        raise Bad("%s is nested more than 32 deep" % what)
    for s in _strings(o):
        try:
            s.encode("utf-8")
        except UnicodeEncodeError:
            raise Bad("%s holds an unpaired surrogate" % what)


def _image(url):
    """A data: image, checked before a server sees it: PNG or JPEG by its bytes, 8 MB and 4096 x 4096 at most."""
    m = re.fullmatch(r"data:image/(png|jpeg);base64,([A-Za-z0-9+/=\s]+)", url)
    if not m:
        raise Bad("an image is a data:image/png or data:image/jpeg base64 URL")
    if len(m.group(2)) > IMG_MAX * 4 // 3 + 16:
        raise Bad("an image is 8 MB at most")
    try:
        b = base64.b64decode(re.sub(r"\s+", "", m.group(2)), validate=True)
    except (binascii.Error, ValueError):
        raise Bad("an image's base64 does not decode")
    if len(b) > IMG_MAX:
        raise Bad("an image is 8 MB at most")
    w, h = _dims("png" if m.group(1) == "png" else "jpeg", b)
    if m.group(1) == "png" and b[:8] != b"\x89PNG\r\n\x1a\n":
        raise Bad("an image says PNG and is not one")
    if m.group(1) == "jpeg" and b[:2] != b"\xff\xd8":
        raise Bad("an image says JPEG and is not one")
    if not (0 < w <= IMG_SIDE and 0 < h <= IMG_SIDE):
        raise Bad("an image is %d x %d at most (read %d x %d)" % (IMG_SIDE, IMG_SIDE, w, h))
    return url


def _dims(kind, b):
    """An image's width and height from its own header, (0, 0) when they do not read."""
    try:
        if kind == "png" and b[:8] == b"\x89PNG\r\n\x1a\n" and b[12:16] == b"IHDR" and len(b) >= 24:
            return int.from_bytes(b[16:20], "big"), int.from_bytes(b[20:24], "big")
        if kind == "gif" and len(b) >= 10:
            return int.from_bytes(b[6:8], "little"), int.from_bytes(b[8:10], "little")
        if kind == "webp" and len(b) >= 30:
            if b[12:16] == b"VP8X":
                return 1 + int.from_bytes(b[24:27], "little"), 1 + int.from_bytes(b[27:30], "little")
            if b[12:16] == b"VP8L" and b[20] == 0x2F:
                v = int.from_bytes(b[21:25], "little")
                return 1 + (v & 0x3FFF), 1 + ((v >> 14) & 0x3FFF)
            if b[12:16] == b"VP8 " and b[23:26] == b"\x9d\x01\x2a":
                return int.from_bytes(b[26:28], "little") & 0x3FFF, int.from_bytes(b[28:30], "little") & 0x3FFF
        if kind == "jpeg" and b[:2] == b"\xff\xd8":
            i = 2
            while i + 9 < len(b):
                if b[i] != 0xFF:
                    return 0, 0
                mk, ln = b[i + 1], int.from_bytes(b[i + 2:i + 4], "big")
                if 0xC0 <= mk <= 0xCF and mk not in (0xC4, 0xC8, 0xCC):
                    return int.from_bytes(b[i + 7:i + 9], "big"), int.from_bytes(b[i + 5:i + 7], "big")
                if mk == 0xD9 or ln < 2:
                    return 0, 0
                i += 2 + ln
    except IndexError:
        pass
    return 0, 0


def _content(c, vision):
    """A message's content: text, or parts - an image only where the server's model is not known to refuse one (its
    model is read again before the run)."""
    if isinstance(c, str):
        return c, False
    if not isinstance(c, list) or not c:
        raise Bad("a message's content is text or a list of parts")
    parts, img = [], False
    for p in c:
        if not isinstance(p, dict) or p.get("type") not in ("text", "image_url"):
            raise Bad("a part is text or an image")
        if p["type"] == "text":
            if not isinstance(p.get("text"), str):
                raise Bad("a text part holds no text")
            parts.append({"type": "text", "text": p["text"]})
            continue
        if vision is False:
            raise Bad("its server's model takes no images")
        u = p.get("image_url")
        u = u.get("url") if isinstance(u, dict) else None
        if not isinstance(u, str):
            raise Bad("an image part holds no URL")
        parts.append({"type": "image_url", "image_url": {"url": _image(u)}})
        img = True
    return parts, img


def _num(v, k, kind, lo, hi):
    if isinstance(v, bool) or not isinstance(v, (int, float)) or (kind is int and not isinstance(v, int)):
        raise Bad("%s is a%s number" % (k, "" if kind is float else " whole"))
    if not lo <= v <= hi:
        raise Bad("%s is %s to %s" % (k, lo, hi))
    return kind(v)


def _params(src, cfg):
    """The sampling fields of a header's defaults or an item, checked; the item's override the file's."""
    out = {}
    for k in SAMPLING:
        if k not in src:
            continue
        v = src[k]
        if k == "max_tokens":
            out[k] = _num(v, k, int, 1, cfg["caps"]["max_tokens"])
        elif k in FLOATS:
            out[k] = _num(v, k, float, *FLOATS[k])
        elif k in INTS:
            out[k] = _num(v, k, int, *INTS[k])
        elif k == "stop":
            st = [v] if isinstance(v, str) else v
            if not isinstance(st, list) or len(st) > 4 or not all(isinstance(x, str) and 0 < len(x) <= 64 for x in st):
                raise Bad("stop is up to 4 strings of up to 64 characters")
            out[k] = st
        elif k == "thinking":
            if not isinstance(v, bool):
                raise Bad("thinking is true or false")
            out[k] = v
        else:
            if not isinstance(v, dict) or v.get("type") not in ("json_object", "json_schema") or len(json.dumps(v)) > 16384:
                raise Bad("response_format is json_object or a json_schema of 16 KB at most")
            out[k] = v
    return out


def _has_image(o):
    """Whether a state or a question holds an image part (an image_url object, or one the TypeSafe way): none is taken
    yet - Box questions, which need one, are for a later version."""
    stack, n = [o], 0
    while stack and n < 200000:
        x = stack.pop()
        n += 1
        if isinstance(x, dict):
            if x.get("type") in ("image_url", "input_image", "image") or "image_url" in x:
                return True
            stack.extend(x.values())
        elif isinstance(x, list):
            stack.extend(x)
    return False


def _guide(v, what, null=True):
    """One instructions or criterion as System One's reference takes it: a plain string, or a JSON object or array of
    structured guidance (null where the reference allows it), 16 KB at most, and no image."""
    if v is None:
        if null:
            return None
        raise Bad("%s is text, or a JSON object or array" % what)
    if isinstance(v, str):
        if len(v.encode("utf-8", "replace")) > GUIDE_MAX:
            raise Bad("%s is 16 KB at most" % what)
        return v
    if isinstance(v, (dict, list)) and not isinstance(v, bool):
        if len(jbytes(v)) > GUIDE_MAX:
            raise Bad("%s is 16 KB at most" % what)
        if _has_image(v):
            raise Bad("%s holds an image: images are not taken yet" % what)
        return v
    raise Bad("%s is text, or a JSON object or array" % what)


def _label(k, what):
    """An option's name, as it comes back in an answer: text of 1 to 200 characters, no control character."""
    if not isinstance(k, str) or not k.strip() or len(k) > 200 or re.search(r"[\x00-\x1f\x7f]", k):
        raise Bad("%s is text of 1 to 200 characters, with no control character" % what)
    return k


def _question(qid, q, notes):
    """One typed question, checked against System One's reference: its type (Choice, Score or Noul; Box needs an
    image), its instructions and its criteria, each type's own: a Choice's 2 to 255 options by name, a Score's 2 to 10
    levels from low to high, a Noul's true and false (optional). Fields it does not know are left out and noted."""
    w = "question %s" % qid
    if not isinstance(q, dict):
        raise Bad("%s is an object with its type" % w)
    t = q.get("type")
    if t == "box":
        raise Bad("%s is a Box question, which needs an image in the state: jobpacks do not carry one yet" % w)
    if t not in Q_TYPES:
        raise Bad("%s: its type is choice, score or noul" % w)
    extra = sorted(str(k) for k in q if k not in Q_KEYS[t])
    if extra:
        notes.append("%s: ignored %s" % (w, ", ".join(extra)))
    out = {"type": t}
    if "instructions" in q:
        out["instructions"] = _guide(q["instructions"], "%s's instructions" % w)
    c = q.get("criteria")
    if t == "choice":
        if not isinstance(c, dict) or not 2 <= len(c) <= OPTIONS_MAX:
            raise Bad("%s is a Choice: its criteria are 2 to %d options, each a name and a description" % (w, OPTIONS_MAX))
        out["criteria"] = {_label(k, "%s's option name" % w): _guide(v, "%s's option %s" % (w, k[:40])) for k, v in c.items()}
    elif t == "score":
        if not isinstance(c, list) or not LEVELS[0] <= len(c) <= LEVELS[1]:
            raise Bad("%s is a Score: its criteria are %d to %d levels, from the low end to the high" % (w, LEVELS[0], LEVELS[1]))
        out["criteria"] = [_guide(v, "%s's level %d" % (w, n), null=False) for n, v in enumerate(c)]
    elif c is not None:
        if not isinstance(c, dict) or not c or set(c) - {"true", "false"}:
            raise Bad("%s is a Noul: its criteria, if any, are \"true\" and \"false\"" % w)
        out["criteria"] = {k: _guide(v, "%s's %s" % (w, k)) for k, v in c.items()}
    if t == "noul" and out.get("instructions") is None and "criteria" not in out:
        raise Bad("%s is a Noul with neither instructions nor criteria: nothing to judge" % w)
    return out


def so_task(it, notes):
    """A System One item's state and questions, checked: (state, questions). The state is text, a JSON object or an
    array (256 KB at most, no image); the questions a map of 1 to 64 ids (1 to 64 of A-Z a-z 0-9 _ -) to typed
    questions. Answers come back under those ids."""
    if "prompt" in it or "messages" in it or "system" in it:
        raise Bad("a systemone item holds a state and questions, not a prompt or messages")
    if "state" not in it:
        raise Bad("a systemone item holds a state: the text, object or array to judge")
    st = it["state"]
    if isinstance(st, str):
        if not st.strip():
            raise Bad("its state is empty")
    elif not isinstance(st, (dict, list)) or not st:
        raise Bad("its state is text, a JSON object or an array, not empty")
    if len(jbytes(st)) > STATE_MAX:
        raise Bad("its state is %d KB at most" % (STATE_MAX >> 10))
    if _has_image(st):
        raise Bad("its state holds an image: images are not taken yet")
    qs = it.get("questions")
    if not isinstance(qs, dict) or not 1 <= len(qs) <= QUESTIONS_MAX:
        raise Bad("its questions are a map of 1 to %d ids to typed questions" % QUESTIONS_MAX)
    out = {}
    for qid, q in qs.items():
        if not ID_RX.fullmatch(qid):
            raise Bad("a question's id is 1 to 64 of A-Z a-z 0-9 _ - (%s)" % said(qid, 40))
        out[qid] = _question(qid, q, notes)
    return st, out


def _finite(v):
    return isinstance(v, (int, float)) and not isinstance(v, bool) and math.isfinite(v)


def so_answers(j, asked):
    """A System One answer as it came, each field type-checked: under each question id asked, its type and the
    option, score, Noul value or box, the probabilities, the legend and the confidence; a refusal as it is. Text from a
    provider is cleared of keys. -> (answers, usage, the ids that got no answer)."""
    a = j.get("answers") if isinstance(j, dict) else None
    if not isinstance(a, dict):
        raise ValueError("its answer holds no answers")
    out = {}
    for qid in asked:
        x = a.get(qid)
        if not isinstance(x, dict) or not isinstance(x.get("type"), str):
            continue
        y = {"type": said(x["type"], 16)}
        if isinstance(x.get("choice"), str):
            y["choice"] = scrub(clean(x["choice"]))[:200]
        for k in ("score", "noul", "confidence"):
            if _finite(x.get(k)):
                y[k] = x[k]
        p = x.get("probabilities")
        if isinstance(p, dict):
            y["probabilities"] = {scrub(clean(str(k)))[:200]: v for k, v in list(p.items())[:OPTIONS_MAX + 1] if _finite(v)}
        lg = x.get("legend")
        if isinstance(lg, dict) and len(jbytes(lg)) <= 64 << 10:
            y["legend"] = {str(k)[:8]: (scrub(clean(v)) if isinstance(v, str) else v) for k, v in list(lg.items())[:LEVELS[1]]}
        b = x.get("box")
        if isinstance(b, dict) and all(_finite(b.get(k)) for k in ("top", "bottom", "left", "right")):
            y["box"] = {k: b[k] for k in ("top", "bottom", "left", "right")}
        out[qid] = y
    u = j.get("usage") if isinstance(j.get("usage"), dict) else {}
    usage = _numbers(u, ("input_tokens", "output_tokens", "prompt_tokens", "completion_tokens", "total_tokens"))
    if _finite(u.get("cost")) and _money(u["cost"]):
        usage["cost"] = u["cost"]
    return out, usage, [q for q in asked if q not in out]


def so_words(answers):
    """A decision run's answers in a few words, for the Items table: "team: payments 0.84, urgency 1.99, bug 0.96"."""
    bits = []
    for qid, x in (answers or {}).items():
        t = x.get("type")
        if t == "choice" and "choice" in x:
            p = (x.get("probabilities") or {}).get(x["choice"])
            bits.append("%s: %s%s" % (qid, x["choice"], " %.2f" % p if isinstance(p, (int, float)) else ""))
        elif t in ("score", "noul") and isinstance(x.get(t), (int, float)):
            bits.append("%s %.2f" % (qid, x[t]))
        elif t == "box" and x.get("box"):
            bits.append("%s: a box" % qid)
        else:
            bits.append("%s: %s" % (qid, t))
    return " \u00b7 ".join(bits)


def so_body(model, st, qs):
    """A System One request (POST /v1/systemone): the model, the state and the questions, nothing else."""
    return {"model": model, "state": st, "questions": qs}


def body_for(msgs, p, cache=False):
    """The request a server is sent: the allowlisted fields alone, streamed with its usage asked for, the prompt cache
    skipped for jobs (their timings stay honest) and used for chat (a conversation reuses its prefix)."""
    b = {"messages": msgs, "stream": True, "stream_options": {"include_usage": True}, "cache_prompt": bool(cache),
         "max_tokens": p["max_tokens"]}
    for k in ("temperature", "top_p", "top_k", "min_p", "seed", "stop", "response_format"):
        if k in p:
            b[k] = p[k]
    on = p.get("thinking", False)        # every form a llama.cpp build reads, as PandorumLLM's proxy writes them
    b.update(chat_template_kwargs={"enable_thinking": on}, enable_thinking=on, reasoning={"enabled": on})
    if not on:
        b["reasoning_effort"] = "none"
    return b


def _stem(fname):
    """A file's name without its extension, nor a .jobpack before it: c14-probes.jobpack.json is c14-probes."""
    s = os.path.splitext(os.path.basename(str(fname)))[0].strip()
    return re.sub(r"(?i)\.jobpack$", "", s).strip() or "jobpack"


def _items_of(raw, fname):
    """(header, items): a JSON jobpack, or JSON Lines with an optional header first (a first line with no id and a
    header's key is the header)."""
    try:
        text = raw.decode("utf-8-sig")
    except UnicodeDecodeError:
        raise Bad("the file is not UTF-8 text")
    whole = None
    try:
        whole = json.loads(text)
    except RecursionError:
        raise Bad("the file is nested too deep")
    except ValueError as e:
        if "Extra data" not in str(e):
            raise Bad("the file is not JSON: %s" % said(e, 120))
    if whole is not None:
        if not isinstance(whole, dict):
            raise Bad("a JSON jobpack is one object with its items")
        if "items" not in whole and "id" in whole:            # JSON Lines of one item, with no header
            return {"name": _stem(fname)}, [whole]
        whole.setdefault("name", _stem(fname))
        return whole, whole.get("items")
    head, items = {}, []
    for i, line in enumerate(text.split("\n"), 1):            # "\n" alone: JSON allows U+2028 and U+0085 in strings
        line = line[:-1] if line.endswith("\r") else line
        if not line.strip():
            continue
        try:
            o = json.loads(line)
        except RecursionError:
            raise Bad("line %d is nested too deep" % i)
        except ValueError as e:
            raise Bad("line %d is not JSON: %s" % (i, said(e, 100)))
        if not isinstance(o, dict):
            raise Bad("line %d is not an object" % i)
        if not items and not head and "id" not in o and set(o) & HEAD_KEYS:
            head = o
        else:
            items.append(o)
    head.setdefault("name", _stem(fname))
    return head, items


def describe_images(msgs):
    """Messages for a result line: each image's data URL said by its type, size and sha256, never its bytes."""
    def part(p):
        if isinstance(p, dict) and p.get("type") == "image_url":
            u = (p.get("image_url") or {}).get("url", "")
            m = re.match(r"data:image/([a-z]+);base64,", u)
            try:
                b = base64.b64decode(re.sub(r"\s+", "", u[m.end():])) if m else b""
            except (binascii.Error, ValueError):
                b = b""
            return {"type": "image_url", "image_url": {"image": m.group(1) if m else "?", "bytes": len(b),
                                                       "sha256": hashlib.sha256(b).hexdigest()}}
        return p
    return [dict(x, content=[part(p) for p in x["content"]]) if isinstance(x.get("content"), list) else x for x in msgs]


def _star_kind(t):
    """A "*" target's kind, from (key, vision, name[, kind]): one with none is a text server, as 1.4 took them all."""
    return t[3] if len(t) > 3 and t[3] in SRV_KINDS else "text"


def _wait_words(name):
    """Why a run named for a server waits (1.8): nothing answers to its name now - no server up has that model loaded,
    or its PandorumLLM server or cloud model is gone."""
    return "nothing answers to %s now: no server up has that model loaded" % said(name, 64) if name else \
        "its server is no longer set"


def parse_jobpack(raw, fname, cfg, where, star=None, bodies=None, route=None):
    """A dropped file read whole: (header facts, runs, warnings). where(name) is (the server's key, its vision: None
    while its model is not read) for a jobpack's server name, or raises Bad; star() is [(key, vision, name[, kind])]
    for "*", the servers that are up now, each a text or a decision server: a chat task goes to the text ones and a
    System One task to the decision ones. route is the owner's choice on the job's card, {task kind: [(key, vision,
    name, kind)]}: every task of that kind goes to those servers, whatever its file names (none: they wait until the
    owner picks one, 1.5.1). bodies(key, messages,
    params) is a chat run's request for its server (a llama-server's by default). A file-level fault raises Bad; an
    item's fault is that item's own, a run that fails alone and is never sent. A "*" task whose kind has no server up
    waits, saying so, until one is (its want: its kind). Every run carries its item's place in the file (item, from
    1) and its kind."""
    bodies = bodies or (lambda key, msgs, q: body_for(msgs, q))
    route = route or {}
    if len(raw) > cfg["caps"]["file_mb"] << 20:
        raise Bad("the file is over %d MB" % cfg["caps"]["file_mb"])
    head, items = _items_of(raw, fname)
    warn = []
    _text_ok({k: v for k, v in head.items() if k != "items"}, "the header")
    if head.get("format", "jobpack/1") != "jobpack/1":
        raise Bad("the format is jobpack/1")
    name = head.get("name")
    if not isinstance(name, str) or not name.strip() or len(name) > 100:
        raise Bad("the name is text of 1 to 100 characters")
    desc = head.get("description")
    if desc is not None and (not isinstance(desc, str) or not desc.strip() or len(desc) > DESC_MAX
                             or re.search(r"[\x00-\x09\x0b-\x1f\x7f]", desc)):
        raise Bad("the description is text of 1 to %d characters: a newline starts a line, and no other control "
                  "character is taken" % DESC_MAX)
    unknown = sorted(str(k) for k in head if k not in HEAD_KEYS)
    if unknown:
        warn.append("ignored in the header: " + ", ".join(unknown))
    fserver = head.get("server")
    if fserver is not None:
        if not isinstance(fserver, str):
            raise Bad("the file's server is a name")
        if fserver != "*":
            where(fserver)
    dflt = head.get("defaults", {})
    if not isinstance(dflt, dict):
        raise Bad("defaults is an object")
    unknown = sorted(str(k) for k in dflt if k not in SAMPLING and k != "kind")
    if unknown:
        warn.append("ignored in defaults: " + ", ".join(unknown))
    dkind = dflt.get("kind", "chat")
    if dkind not in TASKS:
        raise Bad("the defaults' kind is chat or systemone")
    base = dict(cfg["defaults"])
    base.update(_params(dflt, cfg))
    if not isinstance(items, list) or not items:
        raise Bad("the file holds no items")
    if len(items) > cfg["caps"]["items"]:
        raise Bad("%d items: the cap is %d" % (len(items), cfg["caps"]["items"]))
    runs, seen, total = [], set(), 0
    for n, it in enumerate(items, 1):
        r = {"item": n, "id": "item-%d" % n, "run": 1, "server": fserver if fserver and fserver != "*" else "",
             "key": None, "state": "queued", "error": "", "res": None, "attempts": 0, "body": None, "messages": None,
             "params": None, "images": False, "hold": "", "kind": dkind}
        try:
            if not isinstance(it, dict):
                raise Bad("an item is an object")
            if not isinstance(it.get("id"), str) or not ID_RX.fullmatch(it["id"]):
                raise Bad("its id is 1 to 64 of A-Z a-z 0-9 _ -")
            r["id"] = it["id"]
            if it["id"] in seen:
                raise Bad("its id is used before in this file")
            seen.add(it["id"])
            _text_ok(it, "the item")
            kind = it.get("kind", dkind)
            if kind not in TASKS:
                raise Bad("its kind is chat or systemone")
            r["kind"] = kind
            srv = it.get("server", fserver)
            if not isinstance(srv, str):
                raise Bad("its server is a name" if srv is not None else "it names no server, nor does its file")
            picked = route.get(kind)
            targets, vision = None, None
            if picked is not None:                        # the owner's choice on the card: every task of its kind
                targets = list(picked)
            elif srv == "*":
                if star is None:
                    raise Bad("its server * is for a file dropped on the page")
                targets = [t for t in star() if _star_kind(t) == KIND_OF_TASK[kind]]
            else:
                key, vision = where(srv)
                targets = [(key, vision, srv)]
                r.update(server=srv, key=key)
            img, so, msgs, p = False, None, None, None
            if kind == "systemone":
                unknown = sorted(k for k in it if k not in SO_ITEM_KEYS)
                if unknown:
                    warn.append("%s: ignored %s" % (it["id"], ", ".join(unknown)))
                qnotes = []
                st, qs = so_task(it, qnotes)
                warn.extend("%s: %s" % (it["id"], x) for x in qnotes)
                so = {"state": st, "questions": qs}
            else:
                unknown = sorted(k for k in it if k not in ITEM_KEYS)
                if unknown:
                    warn.append("%s: ignored %s" % (it["id"], ", ".join(unknown)))
                if "messages" in it:
                    if "prompt" in it or "system" in it:
                        raise Bad("it holds messages or a prompt, not both")
                    m = it["messages"]
                    if not isinstance(m, list) or not 1 <= len(m) <= 64:
                        raise Bad("messages is a list of 1 to 64")
                    msgs = []
                    for x in m:
                        if not isinstance(x, dict) or x.get("role") not in ("system", "user", "assistant"):
                            raise Bad("a message's role is system, user or assistant")
                        c, i2 = _content(x.get("content"), vision)
                        img = img or i2
                        msgs.append({"role": x["role"], "content": c})
                else:
                    if not isinstance(it.get("prompt"), str) or not it["prompt"].strip():
                        raise Bad("it holds no prompt and no messages")
                    if "system" in it and not isinstance(it["system"], str):
                        raise Bad("system is text")
                    msgs = ([{"role": "system", "content": it["system"]}] if it.get("system") else []) \
                        + [{"role": "user", "content": it["prompt"]}]
                p = dict(base)
                p.update(_params(it, cfg))
            if (picked or srv == "*") and img:
                targets = [t for t in targets if t[1] is True]
                if not targets and not (picked is not None and not picked):
                    raise Bad("none of the servers picked for its kind takes images" if picked else
                              "no server that is up takes images")
            rep = _num(it.get("repeat", 1), "repeat", int, *INTS["repeat"])
            total += rep * max(1, len(targets))
            if total > cfg["caps"]["runs"]:
                raise Bad("the file's runs pass the cap of %d" % cfg["caps"]["runs"])
            seed0 = (p or {}).get("seed", 0)
            if not targets:              # "*", and no server of its kind is up (or none picked): it waits for one
                for k in range(rep):
                    q = dict(p) if p is not None else None
                    if q is not None and rep > 1:
                        q["seed"] = (seed0 + k) % 2 ** 32
                    runs.append(dict(r, run=k + 1, server="", key=None, params=q, messages=msgs, so=so, images=img,
                                     star=True, picked=picked is not None, want=kind,
                                     hold=("no %s server is picked" if picked is not None else "no %s server is up")
                                     % KIND_OF_TASK[kind]))
                continue
            for t in targets:
                key, sname = t[0], t[2]
                for k in range(rep):
                    if kind == "systemone":
                        runs.append(dict(r, run=k + 1, server=sname, key=key, so=so, body=so_body("", so["state"],
                                         so["questions"]), star=picked is not None or srv == "*",
                                         picked=picked is not None, hold="" if key else _wait_words(sname)))
                        continue
                    q = dict(p)
                    if rep > 1:
                        q["seed"] = (seed0 + k) % 2 ** 32
                    runs.append(dict(r, run=k + 1, server=sname, key=key, params=q, messages=msgs,
                                     body=bodies(key, msgs, q), images=img, star=picked is not None or srv == "*",
                                     picked=picked is not None, hold="" if key else _wait_words(sname)))
        except Bad as e:
            total += 1
            runs.append(dict(r, state="failed", error=str(e)))
    return {"name": name.strip(), "server": fserver or "", "description": (desc or "").strip()}, runs, warn


# ---------------------------------------------------------------------------------------------------------- archives
# 1.6: the job files of an archive dropped whole (a zip, a 7z, a tar, or one job file compressed alone), opened here in
# memory by its first bytes. Every archive is untrusted: no member is written to disk or used as a path, nothing in one
# is run, imported or evaluated, and no count or size read from one is trusted before it is checked against the caps
# and the bytes that are there. A fault is a Bad with its reason, never another exception, a hang or a huge allocation.
try:
    import bz2
except ImportError:                                   # a Python built without it: such an archive is refused, saying so
    bz2 = None
try:
    import lzma
except ImportError:
    lzma = None

ARC_MAX = 128 << 20                                   # an archive, posted whole: checked before its body is read
ARC_MEMBERS = 10000                                   # members listed in one archive
ARC_JOBS = 200                                        # job files taken from one drop: a folder, or an archive
ARC_UNPACKED = 512 << 20                              # bytes unpacked in all, for one archive
ARC_META = 1 << 20                                    # a tar's long name or extended header; a results summary.json
ARC_HEAD = 32 << 20                                   # a 7z archive's list of files, unpacked
ARC_PIECE = 64 << 10                                  # bytes read, or unpacked, at a time
ARC_XZ_MEM = 256 << 20                                # the memory an xz stream may ask for, to unpack it
ARC_NAMED = 50                                        # archives inside an archive named on the notice
ARC_RECORDS = 100000                                  # a tar's pax records, in all
ARC_PROPS = 64                                        # a 7z header's properties in one list
JOB_FILE_RX = re.compile(r"(?i)\.jsonl?$")
ARC_INNER_RX = re.compile(r"(?i)\.(zip|7z|rar|tar|tgz|tbz2?|txz|gz|bz2|xz|zst|lz4|lzma|cab|arj|lzh|iso|wim)$")
ARC_SYSTEM = ("__macosx", "thumbs.db", "desktop.ini")
ARC_TAKES = ("a zip, 7z or tar archive (a tar plain, or gzip, bzip2 or xz compressed), or one .json or .jsonl file "
             "compressed as .gz, .bz2 or .xz")
REPACK = "repack it as a zip, or as 7z with LZMA2"
SEVENZIP_SIG = b"7z\xbc\xaf\x27\x1c"
_7Z_READ = {b"\x00": "copy", b"\x03\x01\x01": "lzma", b"\x21": "lzma2", b"\x04\x01\x08": "deflate",
            b"\x04\x02\x02": "bzip2"}
_7Z_NAMES = {b"\x06\xf1\x07\x01": "encrypted (7zAES)", b"\x03\x04\x01": "packed with PPMd",
             b"\x04\x01\x09": "packed with Deflate64", b"\x03\x03\x01\x03": "packed with the BCJ filter",
             b"\x03\x03\x01\x1b": "packed with the BCJ2 filter", b"\x03\x03\x02\x05": "packed with the PPC filter",
             b"\x03\x03\x04\x01": "packed with the IA64 filter", b"\x03\x03\x05\x01": "packed with the ARM filter",
             b"\x03\x03\x07\x01": "packed with the ARMT filter", b"\x03\x03\x08\x05": "packed with the SPARC filter",
             b"\x03": "packed with the Delta filter", b"\x0a": "packed with the ARM64 filter",
             b"\x0b": "packed with the RISC-V filter", b"\x04\xf7\x11\x01": "packed with Zstandard"}
_ZIP_NAMES = {1: "Shrink", 6: "Implode", 9: "Deflate64", 10: "PKWARE's DCL Implode", 18: "IBM TERSE", 19: "IBM LZ77",
              93: "Zstandard", 95: "xz", 96: "JPEG", 97: "WavPack", 98: "PPMd"}
_CUT = "it is cut short or damaged"
_7Z_BAD = "it is damaged: its list of files does not read"


def arc_parts(name):
    """A member's name split on / and \\ alike, with no empty, . or .. part: a name to read, never a path."""
    return [p for p in re.split(r"[/\\]", name) if p not in ("", ".", "..")]


def arc_hidden(parts):
    """A hidden or system entry, or one inside such a folder: a name starting with a dot, __MACOSX, Thumbs.db or
    desktop.ini."""
    return any(p.startswith(".") or p.casefold() in ARC_SYSTEM for p in parts)


def _need(mod, what):
    if mod is None:
        raise Bad("this Python has no %s module, so LLM Jobrunner cannot unpack %s here" % (what, what))
    return mod


class _Budget:
    """The bytes an archive may still unpack: every decompressor's output is taken from it."""

    def __init__(self, n=ARC_UNPACKED, why=None):
        self.left, self.why = n, why or "it unpacks to more than %d MB" % (ARC_UNPACKED >> 20)

    def take(self, n):
        self.left -= n
        if self.left < 0:
            raise Bad(self.why)


class _Src:
    """Bytes in memory (start to end of them), read in pieces and never copied whole."""

    def __init__(self, data, start=0, end=None):
        self.mv, self.p = memoryview(data), start
        self.end = len(data) if end is None else end

    def read(self, n):
        n = max(0, min(n, self.end - self.p))
        self.p += n
        return self.mv[self.p - n:self.p].tobytes()

    def skip(self, n):
        k = max(0, min(n, self.end - self.p))
        self.p += k
        return k == n


class _Copy:
    """A 7z Copy coder, or a stored zip member: its bytes as they are, counted."""

    def __init__(self, src, budget):
        self.src, self.budget = src, budget

    def read(self, n):
        b = self.src.read(n)
        self.budget.take(len(b))
        return b


class _Limit:
    """At most size bytes of a reader."""

    def __init__(self, r, size):
        self.r, self.left = r, size

    def read(self, n):
        if self.left <= 0:
            return b""
        b = self.r.read(min(n, self.left))
        self.left -= len(b)
        return b


class _ZlibD:
    """zlib's decompressor in the shape of bz2's and lzma's (needs_input, eof, unused_data, decompress(data, n)),
    keeping the input it has not used yet for the next call."""

    def __init__(self, wbits):
        self.o = zlib.decompressobj(wbits)

    eof = property(lambda self: self.o.eof)
    unused_data = property(lambda self: self.o.unused_data)
    needs_input = property(lambda self: not self.o.unconsumed_tail)

    def decompress(self, data, n):
        return self.o.decompress(self.o.unconsumed_tail + data, n)


class _Unpack:
    """A decompressor read in bounded pieces: each read gives at most n bytes, from at most ARC_PIECE bytes of new
    input, and every byte out is taken from the archive's budget, so a small input that inflates hugely stops at a
    cap. multi: streams one after another (gzip, bzip2 and xz allow it), zero padding between them skipped; whatever
    follows the last whole stream is not another, and is ignored. finished: a stream reached its own end, its checks
    passed (a CRC); a read that gives nothing before then means its input ended first."""

    def __init__(self, src, make, budget, multi=False):
        self.src, self.make, self.budget, self.multi = src, make, budget, multi
        self.d, self.inp, self.full, self.trial, self.idle, self.finished = make(), b"", False, False, 0, False

    def read(self, n):
        n = max(1, n)                                     # 0 would mean "no limit" to zlib
        while not self.finished:
            d = self.d
            if d.eof:
                if not (self.multi and self._again()):
                    self.finished = True
                continue
            if self.inp:
                inp, self.inp = self.inp, b""
            elif self.full or not d.needs_input:
                inp = b""
            else:
                inp = self.src.read(ARC_PIECE)
                if not inp:
                    return b""                            # its input ended before the stream did
            try:
                out = d.decompress(inp, n)
            except Exception:                             # noqa - every decompressor's own error, judged below
                if self.trial:                            # bytes after the last whole stream: not another stream
                    self.finished = True
                    return b""
                raise
            self.full = len(out) >= n
            if out:
                self.trial, self.idle = False, 0
                self.budget.take(len(out))
                return out
            self.idle = 0 if inp else self.idle + 1
            if self.idle > 8:
                raise Bad("it is damaged: it does not unpack")
        return b""

    def _again(self):
        """Another stream after a whole one, if one follows (zero padding skipped)."""
        rest = self.d.unused_data
        while True:
            rest = rest.lstrip(b"\0")
            if rest:
                break
            rest = self.src.read(ARC_PIECE)
            if not rest:
                return False
        self.d, self.inp, self.full, self.trial, self.idle = self.make(), rest, False, True, 0
        return True


def _exact(r, n):
    """n bytes of a reader, read in pieces: fewer only when it ends first."""
    parts, got = [], 0
    while got < n:
        b = r.read(min(ARC_PIECE, n - got))
        if not b:
            break
        parts.append(b)
        got += len(b)
    return b"".join(parts)


def _skip(r, n):
    """Passes n bytes of a reader, reading (or unpacking) them in pieces: False when it ends first."""
    if isinstance(r, _Src):
        return r.skip(n)
    while n > 0:
        b = r.read(min(n, ARC_PIECE))
        if not b:
            return False
        n -= len(b)
    return True


def _dict_size(size, need):
    """An LZMA dictionary never larger than the bytes it is to give, since no distance reaches further: a size an
    archive states allocates no more than the caps allow."""
    return max(4096, min(size, need, ARC_UNPACKED))


def _lzma1(props, need):
    """A 7z or zip LZMA coder's five bytes of properties as lzma's raw filter."""
    _need(lzma, "lzma")
    if len(props) != 5 or props[0] >= 9 * 5 * 5:
        raise Bad("it is damaged: its LZMA properties do not read")
    d = props[0]
    return [{"id": lzma.FILTER_LZMA1, "lc": d % 9, "lp": d // 9 % 5, "pb": d // 45,
             "dict_size": _dict_size(struct.unpack("<I", bytes(props[1:5]))[0], need)}]


def _lzma2(props, need):
    """A 7z LZMA2 coder's one byte of properties (its dictionary's size) as lzma's raw filter."""
    _need(lzma, "lzma")
    if len(props) != 1 or props[0] > 40:
        raise Bad("it is damaged: its LZMA2 properties do not read")
    p = props[0]
    size = 0xFFFFFFFF if p == 40 else (2 | (p & 1)) << (p // 2 + 11)
    return [{"id": lzma.FILTER_LZMA2, "dict_size": _dict_size(size, need)}]


def _stream(data, comp, budget):
    """A gzip, bzip2 or xz file, unpacked as it is read."""
    if comp == "gzip":
        make = lambda: _ZlibD(31)                                                    # noqa: E731
    elif comp == "bzip2":
        make = _need(bz2, "bzip2").BZ2Decompressor
    else:
        _need(lzma, "xz")
        make = lambda: lzma.LZMADecompressor(lzma.FORMAT_XZ, memlimit=ARC_XZ_MEM)   # noqa: E731
    return _Unpack(_Src(data), make, budget, multi=True)


def _is_tar(b):
    """A tar's first block: a header whose checksum adds up, or the end of an empty tar."""
    if len(b) < 512:
        return False
    if bytes(b[:512]).count(0) == 512:
        return True
    try:
        tarfile.TarInfo.frombuf(bytes(b[:512]), "utf-8", "surrogateescape")
        return True
    except Exception:                                     # noqa - not a tar header, whatever tarfile says why
        return False


class _Member:
    """One entry of an archive: its name (cleaned, never a path) and its parts, its kind (file, dir, link or other),
    its size as the archive states it, and where the format keeps it."""
    __slots__ = ("name", "parts", "kind", "size", "ref", "crc", "folder", "offset", "index", "kept")

    def __init__(self, name, kind, size=0, ref=None):
        self.name = clean(str(name))
        self.parts = arc_parts(self.name)
        self.kind, self.size, self.ref = kind, size, ref
        self.crc = self.folder = self.offset = self.index = self.kept = None

    def is_job(self):
        return (self.kind == "file" and bool(self.parts) and not arc_hidden(self.parts)
                and bool(JOB_FILE_RX.search(self.parts[-1])))


class _Zip:
    """A zip: its list read by zipfile, each member's bytes found by its local header and unpacked here in bounded
    pieces (stored, deflate, bzip2 or lzma), its CRC checked."""
    fmt = "zip"

    def __init__(self, data, budget):
        self.data, self.budget = data, budget
        if data.count(b"PK\x01\x02") > ARC_MEMBERS:     # zipfile lists no more entries than these signatures
            raise Bad("it holds more than %d files" % ARC_MEMBERS)
        try:
            infos = zipfile.ZipFile(io.BytesIO(data)).infolist()
        except Exception:                                 # noqa - a damaged zip, whatever zipfile says why
            raise Bad("it is damaged or cut short: it does not read as a zip")
        self.members = []
        for zi in infos:
            name = zi.orig_filename
            kind = "dir" if name.endswith(("/", "\\")) else "link" if _is_link(zi) else "file"
            self.members.append(_Member(name, kind, zi.file_size, zi))

    def read(self, m, cap):
        zi, d = m.ref, self.data
        ct = zi.compress_type
        if zi.flag_bits & 0x1 or ct == 99:
            raise Bad("it is encrypted, and LLM Jobrunner reads no encrypted file: zip it again without a password")
        if ct not in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED, zipfile.ZIP_BZIP2, zipfile.ZIP_LZMA):
            raise Bad("it is packed with %s, which LLM Jobrunner does not read: %s"
                      % (_ZIP_NAMES.get(ct, "method %d" % ct), REPACK))
        if zi.file_size > cap:
            raise Bad("the file is over %d MB" % max(1, cap >> 20))
        off = zi.header_offset
        if not 0 <= off <= len(d) - 30 or d[off:off + 4] != b"PK\x03\x04":
            raise Bad("it is damaged: its place in the zip does not read")
        start = off + 30 + sum(struct.unpack_from("<HH", d, off + 26))
        if zi.compress_size > len(d) - start:
            raise Bad(_CUT)
        src = _Src(d, start, start + zi.compress_size)
        if ct == zipfile.ZIP_STORED:
            r = _Copy(src, self.budget)
        elif ct == zipfile.ZIP_DEFLATED:
            r = _Unpack(src, lambda: _ZlibD(-15), self.budget)
        elif ct == zipfile.ZIP_BZIP2:
            r = _Unpack(src, _need(bz2, "bzip2").BZ2Decompressor, self.budget)
        else:                                             # LZMA: a version, its properties' length, then them
            h = src.read(4)
            if len(h) < 4:
                raise Bad(_CUT)
            flt = _lzma1(src.read(struct.unpack("<H", h[2:4])[0]), zi.file_size)
            r = _Unpack(src, lambda: lzma.LZMADecompressor(lzma.FORMAT_RAW, filters=flt), self.budget)
        raw = _exact(r, zi.file_size)
        if len(raw) < zi.file_size:
            raise Bad(_CUT)
        if zlib.crc32(raw) != zi.CRC:
            raise Bad("it is damaged: its CRC does not match")
        return raw

    def reset(self):
        pass


class _Single:
    """One job file compressed alone (name.json.gz, name.jsonl.xz...): named as its file is, less that suffix."""

    def __init__(self, data, comp, name, budget):
        self.data, self.comp, self.budget, self.fmt = data, comp, budget, comp
        self.members = [_Member(name, "file", 0)]

    def read(self, m, cap):
        r = _stream(self.data, self.comp, self.budget)
        raw = _exact(r, cap + 1)
        if len(raw) > cap:
            raise Bad("the file is over %d MB" % max(1, cap >> 20))
        if not r.finished:
            raise Bad(_CUT)
        return raw

    def reset(self):
        pass


class _Tar:
    """A tar, plain or gzip, bzip2 or xz compressed: its headers read here (tarfile's own reading of one header, its
    checksum checked), regular files only taken; links, devices and the rest skipped. Read through once to list it
    (and pass the stream's own check), and again, once, to take its job files: neither reading past the caps."""

    def __init__(self, data, comp, budget):
        self.data, self.comp, self.walk, self.at, self.ent = data, comp, None, -1, None
        self.fmt = "tar" if comp is None else "tar." + {"gzip": "gz", "bzip2": "bz2", "xz": "xz"}[comp]
        src = self._open(budget)
        self.members, kept = [], 0
        for name, kind, size, part in self._entries(src):
            m = _Member(name, kind, size)
            m.index = len(self.members)
            if kind == "file" and m.parts and m.parts[-1].casefold() == "summary.json" and size <= ARC_META and kept < 8:
                m.kept, kept = _exact(part, size), kept + 1
            self.members.append(m)
        if comp:                                          # read to its end: the stream's own check (a CRC) passed
            while src.read(ARC_PIECE):
                pass
            if not src.finished:
                raise Bad(_CUT)

    def _open(self, budget):
        return _Src(self.data) if self.comp is None else _stream(self.data, self.comp, budget)

    def _entries(self, src):
        """(name, kind, size, the data's reader) for each entry; what the reader of one leaves is passed over."""
        heads = n = 0
        longname, pax, records = None, {}, [0]
        while True:
            hdr = _exact(src, 512)
            if not hdr:
                return                                    # a tar may end without its two empty blocks
            if len(hdr) < 512:
                raise Bad(_CUT)
            if hdr.count(0) == 512:
                return
            try:
                ti = tarfile.TarInfo.frombuf(hdr, "utf-8", "surrogateescape")
            except Exception:                             # noqa - a header that does not read, whatever the reason
                raise Bad("it is damaged: a header in it does not read")
            heads += 1
            if heads > 3 * ARC_MEMBERS:
                raise Bad("it holds more than %d files" % ARC_MEMBERS)
            t, size = ti.type, ti.size
            if size < 0:
                raise Bad("it is damaged: a header in it does not read")
            if t in (tarfile.GNUTYPE_LONGNAME, tarfile.GNUTYPE_LONGLINK, tarfile.XHDTYPE, tarfile.XGLTYPE,
                     tarfile.SOLARIS_XHDTYPE):
                if size > ARC_META:
                    raise Bad("it is damaged: a header in it is over %d MB" % (ARC_META >> 20))
                body = _exact(src, size)
                if len(body) < size or not _skip(src, -size % 512):
                    raise Bad(_CUT)
                if t == tarfile.GNUTYPE_LONGNAME:
                    longname = body.split(b"\0", 1)[0].decode("utf-8", "surrogateescape")
                elif t in (tarfile.XHDTYPE, tarfile.SOLARIS_XHDTYPE):
                    pax.update(_pax(body, records))
                continue
            name = pax.get("path", longname if longname is not None else ti.name)
            size = pax.get("size", size)
            longname, pax = None, {}
            n += 1
            if n > ARC_MEMBERS:
                raise Bad("it holds more than %d files" % ARC_MEMBERS)
            if t == tarfile.GNUTYPE_SPARSE:               # its extra sparse headers come before its data
                ext = hdr[482]
                while ext:
                    blk = _exact(src, 512)
                    heads += 1
                    if len(blk) < 512 or heads > 3 * ARC_MEMBERS:
                        raise Bad(_CUT)
                    ext = blk[504]
            if t in (tarfile.REGTYPE, tarfile.AREGTYPE, tarfile.CONTTYPE):
                kind = "dir" if name.endswith("/") else "file"
            else:
                kind = "dir" if t == tarfile.DIRTYPE else "other"
            if kind != "file" and t in (tarfile.LNKTYPE, tarfile.SYMTYPE, tarfile.CHRTYPE, tarfile.BLKTYPE,
                                        tarfile.DIRTYPE, tarfile.FIFOTYPE):
                size = 0                                  # these carry no data, whatever their size says (as tarfile)
            part = _Limit(src, size)
            yield name, kind, size, part
            if not _skip(src, part.left + (-size % 512)):
                raise Bad(_CUT)

    def read(self, m, cap):
        if m.size > cap:
            raise Bad("the file is over %d MB" % max(1, cap >> 20))
        if m.kept is not None:
            return m.kept
        if self.walk is None or self.at >= m.index:
            self.walk, self.at = self._entries(self._open(_Budget())), -1
        while self.at < m.index:
            self.ent = next(self.walk, None)
            if self.ent is None:
                self.walk = None
                raise Bad(_CUT)
            self.at += 1
        raw = _exact(self.ent[3], m.size)
        if len(raw) < m.size:
            raise Bad(_CUT)
        return raw

    def reset(self):
        self.walk = None


def _pax(body, records):
    """A pax extended header's records ("LENGTH KEY=VALUE\\n"): the path and size it sets, if it does. records
    counts them for the whole tar: ARC_RECORDS at most."""
    out, p = {}, 0
    while p < len(body) and body[p] != 0:
        records[0] += 1
        if records[0] > ARC_RECORDS:
            raise Bad("it is damaged: its headers hold more than %d records" % ARC_RECORDS)
        m = re.match(rb"([0-9]{1,7}) ", body[p:p + 8])
        n = int(m.group(1)) if m else 0
        if not m or n <= len(m.group(0)) or p + n > len(body) or body[p + n - 1] != 0x0A:
            raise Bad("it is damaged: a header in it does not read")
        key, eq, val = body[p + len(m.group(0)):p + n - 1].partition(b"=")
        if not eq:
            raise Bad("it is damaged: a header in it does not read")
        if key == b"path":
            out["path"] = val.decode("utf-8", "surrogateescape")
        elif key == b"size":
            if not re.fullmatch(rb"[0-9]{1,20}", val):
                raise Bad("it is damaged: a header in it does not read")
            out["size"] = int(val)
        p += n
    return out


class _Head:
    """A 7z header's bytes, read with every number and count checked against the bytes left."""

    def __init__(self, b):
        self.b, self.p = b, 0

    def left(self):
        return len(self.b) - self.p

    def byte(self):
        if self.p >= len(self.b):
            raise Bad(_7Z_BAD)
        self.p += 1
        return self.b[self.p - 1]

    def take(self, n):
        if n < 0 or n > self.left():
            raise Bad(_7Z_BAD)
        self.p += n
        return self.b[self.p - n:self.p]

    def num(self):
        """7z's NUMBER: the first byte's high bits say how many bytes follow (little-endian), its other bits the top."""
        first, mask, v = self.byte(), 0x80, 0
        for i in range(8):
            if not first & mask:
                return v | ((first & (mask - 1)) << (8 * i))
            v |= self.byte() << (8 * i)
            mask >>= 1
        return v

    def count(self, most, each=1):
        """A count, at most most, and no larger than the bytes left allow at each a piece."""
        n = self.num()
        if n > most or n * each > self.left():
            raise Bad(_7Z_BAD)
        return n

    def u32(self):
        return struct.unpack("<I", bytes(self.take(4)))[0]

    def bits(self, n):
        raw = self.take((n + 7) >> 3)
        return [bool(raw[i >> 3] & (0x80 >> (i & 7))) for i in range(n)]

    def defined(self, n):
        return [True] * n if self.byte() else self.bits(n)

    def digests(self, n):
        return [self.u32() if d else None for d in self.defined(n)]

    def end(self, nid):
        if nid != 0:
            raise Bad(_7Z_BAD)


class _Folder:
    """A 7z folder: its coders (id, in streams, out streams, properties), bind pairs and packed streams, the size of
    each out stream, its own CRC, and (when every coder is one LLM Jobrunner reads) the order they unpack in."""
    __slots__ = ("coders", "binds", "packed", "sizes", "main", "crc", "pack", "chain", "bad")

    @property
    def size(self):
        return self.sizes[self.main]


def _7z_folder(h):
    f = _Folder()
    f.coders, f.crc, f.pack, f.chain, f.bad = [], None, [], [], ""
    n_in = n_out = 0
    for _ in range(h.count(32)):
        flag = h.byte()
        if flag & 0xC0:                                   # alternative methods, or a reserved bit: not in the format now
            raise Bad(_7Z_BAD)
        cid = bytes(h.take(flag & 0x0F))
        ins, outs = (h.count(32), h.count(32)) if flag & 0x10 else (1, 1)
        props = bytes(h.take(h.count(1 << 16))) if flag & 0x20 else b""
        f.coders.append((cid, ins, outs, props))
        n_in, n_out = n_in + ins, n_out + outs
    if not f.coders or n_out < 1:
        raise Bad(_7Z_BAD)
    f.binds = []
    for _ in range(n_out - 1):
        i, o = h.num(), h.num()
        if i >= n_in or o >= n_out:
            raise Bad(_7Z_BAD)
        f.binds.append((i, o))
    npk = n_in - (n_out - 1)
    if npk < 1:
        raise Bad(_7Z_BAD)
    if npk == 1:
        f.packed = [i for i in range(n_in) if all(b[0] != i for b in f.binds)]
    else:
        f.packed = [h.num() for _ in range(npk)]
    mains = [o for o in range(n_out) if all(b[1] != o for b in f.binds)]
    if len(f.packed) != npk or any(i >= n_in for i in f.packed) or len(mains) != 1:
        raise Bad(_7Z_BAD)
    f.main = mains[0]
    for cid, ins, outs, _p in f.coders:                   # every coder named, the first that is not read wins
        if cid not in _7Z_READ:
            word = _7Z_NAMES.get(cid, "packed with a method LLM Jobrunner does not know (id %s)" % (cid.hex() or "-"))
            f.bad = "%s, which LLM Jobrunner does not read: %s" % (word, REPACK)
            return f
    if any(ins != 1 or outs != 1 for _c, ins, outs, _p in f.coders) or npk != 1:
        f.bad = "packed in a way LLM Jobrunner does not read: " + REPACK
        return f
    out, seen = f.main, set()                             # simple coders: coder k's in and out streams are both k
    while True:
        if out in seen:
            raise Bad(_7Z_BAD)
        seen.add(out)
        f.chain.append(out)
        src = [o for i, o in f.binds if i == out]
        if not src:
            if f.packed != [out]:
                raise Bad(_7Z_BAD)
            break
        out = src[0]
    if len(seen) != len(f.coders):
        raise Bad(_7Z_BAD)
    f.chain.reverse()                                     # from the packed stream to the folder's output
    return f


def _7z_streams(h):
    """StreamsInfo: (pack position, pack sizes, folders, each folder's substreams as [(size, CRC or None)])."""
    pos, sizes, folders, subs = 0, [], [], None
    nid = h.byte()
    if nid == 0x06:                                       # PackInfo
        pos = h.num()
        n = h.count(ARC_MEMBERS)
        if h.byte() != 0x09:
            raise Bad(_7Z_BAD)
        sizes = [h.num() for _ in range(n)]
        nid = h.byte()
        if nid == 0x0A:
            h.digests(n)                                  # the packed streams' CRCs: each file's own is checked
            nid = h.byte()
        h.end(nid)
        nid = h.byte()
    if nid == 0x07:                                       # CodersInfo
        if h.byte() != 0x0B:
            raise Bad(_7Z_BAD)
        nf = h.count(ARC_MEMBERS, 2)
        if h.byte() != 0:
            raise Bad("its folders are kept in a way LLM Jobrunner does not read: " + REPACK)
        folders = [_7z_folder(h) for _ in range(nf)]
        if h.byte() != 0x0C:
            raise Bad(_7Z_BAD)
        for f in folders:
            f.sizes = [h.num() for _ in range(sum(c[2] for c in f.coders))]
        nid = h.byte()
        if nid == 0x0A:
            for f, c in zip(folders, h.digests(nf)):
                f.crc = c
            nid = h.byte()
        h.end(nid)
        nid = h.byte()
    if nid == 0x08:                                       # SubStreamsInfo
        subs = _7z_subs(h, folders)
        nid = h.byte()
    h.end(nid)
    if subs is None:
        subs = [[(f.size, f.crc)] for f in folders]
    return pos, sizes, folders, subs


def _7z_subs(h, folders):
    nums, nid, total = [1] * len(folders), h.byte(), len(folders)
    if nid == 0x0D:
        nums, total = [], 0
        for _ in folders:
            nums.append(h.count(ARC_MEMBERS, 0))
            total += nums[-1]
            if total > ARC_MEMBERS:
                raise Bad("it holds more than %d files" % ARC_MEMBERS)
        nid = h.byte()
    sizes = []
    for f, n in zip(folders, nums):
        got, s = [], 0
        if n and nid == 0x09:
            for _ in range(n - 1):
                got.append(h.num())
                s += got[-1]
        elif n > 1:
            raise Bad(_7Z_BAD)
        if n:
            if s > f.size:
                raise Bad(_7Z_BAD)
            got.append(f.size - s)
        sizes.append(got)
    if nid == 0x09:
        nid = h.byte()
    unknown = sum(n for f, n in zip(folders, nums) if not (n == 1 and f.crc is not None))
    crcs = iter([None] * unknown)
    if nid == 0x0A:
        crcs = iter(h.digests(unknown))
        nid = h.byte()
    h.end(nid)
    return [[(ss[0], f.crc)] if n == 1 and f.crc is not None else [(s, next(crcs)) for s in ss]
            for f, n, ss in zip(folders, nums, sizes)]


def _7z_offsets(subs):
    """(folder, offset in its output, size, CRC) of each substream, folder by folder: the files with data, in order."""
    for fi, ss in enumerate(subs):
        off = 0
        for size, crc in ss:
            yield fi, off, size, crc
            off += size


class _SevenZip:
    """A 7z archive, read from the format's own description (7-Zip's 7zFormat.txt): the signature header, the next
    header (plain, or encoded: packed with a coder read here), folders, coders, bind pairs, substreams, empty streams
    and files, names in UTF-16LE. Coders read: Copy, LZMA and LZMA2 (lzma's raw format, with the coder's properties),
    Deflate (zlib, raw) and BZip2 (bz2); any other (AES, PPMd, BCJ and other filters, Deflate64...) is refused, named.
    Each stream's CRC is checked where the archive gives one."""
    fmt = "7z"

    def __init__(self, data, budget):
        self.data, self.budget, self.cur, self.folders, self.members, self.need = data, budget, None, [], [], {}
        if len(data) < 32:
            raise Bad(_CUT)
        if data[6] != 0:
            raise Bad("it is a 7z archive of a version LLM Jobrunner does not read: " + REPACK)
        if zlib.crc32(data[12:32]) != struct.unpack("<I", data[8:12])[0]:
            raise Bad("it is damaged: its start header's CRC does not match")
        off, size, crc = struct.unpack("<QQI", data[12:32])
        if size == 0:
            return                                        # an empty archive
        if off > len(data) - 32 or size > len(data) - 32 - off:
            raise Bad(_CUT)
        head = memoryview(data)[32 + off:32 + off + size]
        if zlib.crc32(head) != crc:
            raise Bad("it is damaged: its header's CRC does not match")
        for _ in range(4):
            h = _Head(head)
            nid = h.byte()
            if nid == 0x01:
                self._header(h)
                return
            if nid != 0x17:
                raise Bad(_7Z_BAD)
            head = self._unpack_head(*_7z_streams(h))
        raise Bad(_7Z_BAD)

    def _packs(self, pos, sizes, folders):
        """Each folder's packed streams: (where in the archive, how long), checked against the bytes there are."""
        at, k = 32 + pos, 0
        if pos > len(self.data):
            raise Bad(_CUT)
        for f in folders:
            f.pack = []
            for _ in f.packed:
                if k >= len(sizes) or sizes[k] > len(self.data) - at:
                    raise Bad(_CUT if k < len(sizes) else _7Z_BAD)
                f.pack.append((at, sizes[k]))
                at, k = at + sizes[k], k + 1

    def _reader(self, f, need, budget):
        """A folder's output, unpacked as it is read: its coders one after another from its packed stream."""
        at, size = f.pack[0]
        r = _Src(self.data, at, at + size)
        for k in f.chain:
            cid, _i, _o, props = f.coders[k]
            out = f.sizes[k]
            want = min(out, need) if k == f.main else out
            how = _7Z_READ[cid]
            if how == "copy":
                r = _Copy(r, budget)
            elif how in ("lzma", "lzma2"):
                flt = (_lzma1 if how == "lzma" else _lzma2)(props, want)
                r = _Unpack(r, lambda flt=flt: lzma.LZMADecompressor(lzma.FORMAT_RAW, filters=flt), budget)
            elif how == "deflate":
                r = _Unpack(r, lambda: _ZlibD(-15), budget)
            else:
                r = _Unpack(r, _need(bz2, "bzip2").BZ2Decompressor, budget, multi=True)
            r = _Limit(r, out)
        return r

    def _unpack_head(self, pos, sizes, folders, subs):
        """An encoded header: its folders unpacked whole, 32 MB at most, each stream's CRC checked."""
        self._packs(pos, sizes, folders)
        budget, out = _Budget(ARC_HEAD, "its list of files unpacks to more than %d MB" % (ARC_HEAD >> 20)), []
        for f, ss in zip(folders, subs):
            if f.bad:
                raise Bad("its list of files is " + f.bad)
            if f.size > ARC_HEAD:
                raise Bad(budget.why)
            r = self._reader(f, f.size, budget)
            for size, crc in ss:
                b = _exact(r, size)
                if len(b) < size:
                    raise Bad(_CUT)
                if crc is not None and zlib.crc32(b) != crc:
                    raise Bad("it is damaged: its list of files' CRC does not match")
                out.append(b)
        return memoryview(b"".join(out))

    def _header(self, h):
        nid = h.byte()
        if nid == 0x02:                                   # ArchiveProperties: none is needed
            for k in range(ARC_PROPS + 1):
                if k == ARC_PROPS:
                    raise Bad(_7Z_BAD)
                if not h.byte():
                    break
                h.take(h.num())
            nid = h.byte()
        if nid == 0x03:                                   # AdditionalStreamsInfo: only for data kept outside, refused
            _7z_streams(h)
            nid = h.byte()
        subs = []
        if nid == 0x04:
            pos, sizes, self.folders, subs = _7z_streams(h)
            self._packs(pos, sizes, self.folders)
            nid = h.byte()
        if nid == 0x05:
            self.members = self._files(h, subs)
            nid = h.byte()
        h.end(nid)
        for m in self.members:                            # each folder unpacked as far as its last file taken, no further
            if m.folder is not None and (m.is_job() or (m.parts and m.parts[-1].casefold() == "summary.json")):
                self.need[m.folder] = max(self.need.get(m.folder, 0), m.offset + m.size)

    def _files(self, h, subs):
        n = h.num()
        if n > ARC_MEMBERS:
            raise Bad("it holds more than %d files" % ARC_MEMBERS)
        empty, efile, anti, names, attrs = [False] * n, None, None, None, [None] * n
        for k in range(ARC_PROPS + 1):
            t = h.byte()
            if t == 0:
                break
            if k == ARC_PROPS:
                raise Bad(_7Z_BAD)
            p = _Head(h.take(h.num()))
            if t == 0x0E:
                empty = p.bits(n)
            elif t in (0x0F, 0x10):                       # EmptyFile, Anti: one bit for each empty stream
                bits = p.bits(sum(empty))
                efile, anti = (bits, anti) if t == 0x0F else (efile, bits)
            elif t == 0x11:
                if p.byte() != 0:
                    raise Bad("its names are kept in a way LLM Jobrunner does not read: " + REPACK)
                raw = bytes(p.take(p.left()))
                names = raw.decode("utf-16-le", "surrogatepass").split("\0") if len(raw) % 2 == 0 else []
                if len(names) != n + 1 or names[-1] != "":
                    raise Bad(_7Z_BAD)
                names.pop()
            elif t == 0x15:
                d = p.defined(n)
                if p.byte() != 0:
                    raise Bad("its attributes are kept in a way LLM Jobrunner does not read: " + REPACK)
                attrs = [p.u32() if x else None for x in d]
        ne = sum(empty)
        if (efile is not None and len(efile) != ne) or (anti is not None and len(anti) != ne):
            raise Bad(_7Z_BAD)
        streams = _7z_offsets(subs)
        out, ei = [], 0
        for i in range(n):
            a = attrs[i]
            if empty[i]:
                is_file, is_anti = bool(efile and efile[ei]), bool(anti and anti[ei])
                ei += 1
                if is_anti:
                    continue
                m = _Member(names[i] if names else "", "file" if is_file else "dir", 0)
            else:
                s = next(streams, None)
                if s is None:
                    raise Bad(_7Z_BAD)
                m = _Member(names[i] if names else "", "file", s[2])
                m.folder, m.offset, m.crc = s[0], s[1], s[3]
            if m.kind == "file" and a is not None and ((a & 0x8000 and stat.S_ISLNK(a >> 16)) or a & 0x400):
                m.kind = "link"
            elif m.kind == "file" and a is not None and a & 0x10:
                m.kind = "other"
            out.append(m)
        if next(streams, None) is not None:
            raise Bad(_7Z_BAD)
        return out

    def read(self, m, cap):
        if m.size > cap:
            raise Bad("the file is over %d MB" % max(1, cap >> 20))
        if m.folder is None:
            return b""
        f = self.folders[m.folder]
        if f.bad:
            raise Bad("it is " + f.bad)
        cur = self.cur
        if m.offset + m.size > self.budget.left:
            raise Bad(self.budget.why)
        if cur is None or cur[0] != m.folder or cur[2] > m.offset:
            need = min(max(self.need.get(m.folder, 0), m.offset + m.size), self.budget.left)
            self.cur = cur = [m.folder, self._reader(f, need, self.budget), 0]
        if not _skip(cur[1], m.offset - cur[2]):
            self.cur = None
            raise Bad(_CUT)
        raw = _exact(cur[1], m.size)
        cur[2] = m.offset + len(raw)
        if len(raw) < m.size:
            self.cur = None
            raise Bad(_CUT)
        if m.crc is not None and zlib.crc32(raw) != m.crc:
            raise Bad("it is damaged: its CRC does not match")
        return raw

    def reset(self):
        self.cur = None


def _arc_open(data, fname, budget):
    """An archive by its first bytes, never by its name alone (a name says only whether a .gz, .bz2 or .xz that
    holds no tar is one job file)."""
    head = bytes(data[:8])
    if head[:4] in (b"PK\x03\x04", b"PK\x05\x06", b"PK\x07\x08"):
        return _Zip(data, budget)
    if head[:6] == SEVENZIP_SIG:
        return _SevenZip(data, budget)
    comp = ("gzip" if head[:2] == b"\x1f\x8b" else "bzip2" if head[:3] == b"BZh" and head[3:4] in
            (b"1", b"2", b"3", b"4", b"5", b"6", b"7", b"8", b"9") else "xz" if head[:6] == b"\xfd7zXZ\x00" else None)
    if comp is None:
        if _is_tar(data[:512]):
            return _Tar(data, None, budget)
        if head[:6] == b"Rar!\x1a\x07":
            raise Bad("it is a RAR archive, which LLM Jobrunner does not read. It takes " + ARC_TAKES)
        raise Bad("it is not an archive LLM Jobrunner reads. It takes " + ARC_TAKES)
    if _is_tar(_exact(_stream(data, comp, _Budget()), 512)):
        return _Tar(data, comp, budget)
    parts = arc_parts(clean(str(fname)))
    inner = re.sub(r"(?i)\.(gz|bz2|xz)$", "", parts[-1] if parts else "")
    if JOB_FILE_RX.search(inner):
        return _Single(data, comp, inner, budget)
    raise Bad("a %s file is taken when it holds a tar archive, or when its name ends in .json.%s or .jsonl.%s"
              % ((comp,) + ({"gzip": "gz", "bzip2": "bz2"}.get(comp, comp),) * 2))


def _not_jobs(arc):
    """A release of LLM Jobrunner, or the results of one of its jobs: refused whole, as neither is jobs."""
    dirs = {}
    for m in arc.members:
        if m.kind == "file" and m.parts:
            dirs.setdefault(tuple(p.casefold() for p in m.parts[:-1]), {})[m.parts[-1].casefold()] = m
    for d, files in dirs.items():
        if len(d) <= 1 and SCRIPT in files and MANIFEST in files:
            raise Bad("it is an LLM Jobrunner update: use Update")
    for s in [f["summary.json"] for f in dirs.values() if "summary.json" in f and "results.jsonl" in f][:8]:
        if s.size <= ARC_META:
            try:
                doc = json.loads(arc.read(s, ARC_META).decode("utf-8"))
            except Exception:                             # noqa - not a summary that reads: not Jobrunner's results
                arc.reset()
                continue
            if isinstance(doc, dict) and doc.get("tool") == TOOL:
                raise Bad("it holds the results of a job, not jobs")


def arc_jobs(data, fname, cap, take, room=ARC_JOBS):
    """1.6: the job files of an archive posted whole, each handed to take(name, raw) under its own base name as if
    it had been dropped alone: take answers what the notice says of it, or raises Bad to refuse it. Inside the
    archive, a member whose name ends in .json or .jsonl (any case) is a job file, once hidden and system names are
    skipped; an archive inside is not opened, and is named; every other member is counted as skipped. At most room
    (200 at most) job files are taken; each within cap bytes. A fault of the whole archive raises Bad; one job file's
    fault refuses that file alone, and never stops the others. -> {format, jobs, refused: [{name, error}], skipped,
    archives (named, ARC_NAMED at most), nested (how many), over (job files past room)}."""
    budget = _Budget()
    try:
        arc = _arc_open(data, fname, budget)
        if len(arc.members) > ARC_MEMBERS:
            raise Bad("it holds more than %d files" % ARC_MEMBERS)
        _not_jobs(arc)
    except Bad:
        raise
    except Exception:                                     # noqa - every other fault of a hostile archive is a Bad
        raise Bad("it is damaged or cut short: it does not read")
    out = {"format": arc.fmt, "jobs": [], "refused": [], "skipped": 0, "archives": [], "nested": 0, "over": 0}
    room = max(0, min(ARC_JOBS, room))
    for m in arc.members:
        if m.kind == "dir":
            continue
        base = clean_name(m.parts[-1]) if m.parts else ""
        if not m.is_job():
            if m.kind == "file" and base and not arc_hidden(m.parts) and ARC_INNER_RX.search(base):
                out["nested"] += 1
                if len(out["archives"]) < ARC_NAMED:
                    out["archives"].append(base)
            else:
                out["skipped"] += 1
            continue
        base = base or "jobpack.json"
        if len(out["jobs"]) + len(out["refused"]) >= room:
            out["over"] += 1
            continue
        try:
            raw = arc.read(m, cap)
        except Bad as e:
            out["refused"].append({"name": base, "error": str(e)})
            continue
        except Exception:                                 # noqa - a member that does not unpack, whatever the reason
            arc.reset()
            out["refused"].append({"name": base, "error": "it is damaged: it does not unpack"})
            continue
        try:
            out["jobs"].append(take(base, raw))
        except Bad as e:
            out["refused"].append({"name": base, "error": str(e)})
        except (ValueError, TypeError, KeyError, RecursionError):
            out["refused"].append({"name": base, "error": "it could not be read as a jobpack"})
    return out


# ---------------------------------------------------------------------------------------------------------- Check servers
def png_bytes(w, h, px):
    """A PNG of our own drawing: px(x, y) gives each pixel's (red, green, blue)."""
    raw = b"".join(b"\x00" + bytes(c for x in range(w) for c in px(x, y)) for y in range(h))

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def check_image():
    """Check servers' picture, drawn here in code: a red disc on white, 96 x 96."""
    return png_bytes(96, 96, lambda x, y: (214, 40, 40) if (x - 47.5) ** 2 + (y - 47.5) ** 2 <= 900 else (255, 255, 255))


CHECKS = (("greeting", "Greeting"), ("json", "JSON answer"), ("reasoning", "Reasoning, thinking on"),
          ("long", "Longer answer"), ("vision", "Image"), ("decision", "Decision questions"))
CHECK_NAME = "server-check"
DECIDE_CHECK = {           # Check servers' System One task, in our own words: one of each type the reference has
    "id": "decision", "kind": "systemone",
    "state": {"message": "The parcel came today, but the jar inside was broken. Could you send a new one?",
              "order": {"id": "A-17", "items": 1, "paid": True}},
    "questions": {
        "replacement": {"type": "noul", "instructions": "Does `message` ask for a replacement?"},
        "team": {"type": "choice", "instructions": "Which team should answer `message`?",
                 "criteria": {"shipping": "Lost, late or broken parcels.", "billing": "Charges, refunds and invoices.",
                              "accounts": "Sign-in and profile settings."}},
        "mood": {"type": "score", "instructions": "How upset is the writer of `message`?",
                 "criteria": ["Calm and friendly.", "Disappointed but polite.", "Angry."]}}}


def check_jobpack(when="", clouds=0, chat=True, decide=False):
    """Check servers' jobpack, made here: every text server that is up gets a greeting, a short JSON answer, a
    reasoning question with thinking on and a longer answer; each with vision gets the picture above to describe; and,
    with decide (a decision server is up), each decision server gets one System One task of a Noul, a Choice and a
    Score. when, the time the button was pressed, makes each press its own file (samples/server-check.jobpack.json has
    none); clouds, the cloud cards ticked for it, tells a press with them from one without in the same second."""
    img = "data:image/png;base64," + base64.b64encode(check_image()).decode("ascii")
    items = [
        {"id": "greeting", "prompt": "Say hello in one short sentence.", "max_tokens": 48},
        {"id": "json", "prompt": "Reply with a JSON object only, with two keys: \"colour\", a colour's name, and "
                                 "\"number\", a whole number from 1 to 10.",
         "response_format": {"type": "json_object"}, "max_tokens": 64},
        {"id": "reasoning", "prompt": "A shepherd has 17 sheep. All but 9 run away. How many sheep are left? "
                                      "Think it through, then give the number alone on the last line.",
         "thinking": True, "max_tokens": 1536},
        {"id": "long", "prompt": "Write about 300 words describing a quiet harbour town at dawn: its boats, its "
                                 "sounds and its people. Plain prose, no title.", "max_tokens": 480},
        {"id": "vision", "messages": [{"role": "user", "content": [
            {"type": "text", "text": "Describe this picture in one sentence: its colours and the shape in it."},
            {"type": "image_url", "image_url": {"url": img}}]}], "max_tokens": 80},
    ] if chat else []
    if decide:
        items.append(json.loads(json.dumps(DECIDE_CHECK)))
    return {
        "format": "jobpack/1", "name": CHECK_NAME, "server": "*",
        "description": "LLM Jobrunner's check of every server that is up: a greeting (time to first token), a short "
                       "JSON answer, a reasoning question with thinking on, a longer answer of about 300 tokens "
                       "(tokens per second) and, for a server with vision, a picture the tool draws itself."
                       + (" A decision server gets one System One task instead: a Noul, a Choice and a Score."
                          if decide else "")
                       + (" Made %s%s." % (when, ", with %d cloud model%s ticked" % (clouds, "" if clouds == 1 else "s")
                                            if clouds else "") if when else ""),
        "defaults": {"temperature": 0, "thinking": False},
        "items": items,
    }


def _is_check(head, runs):
    return head.get("name") == CHECK_NAME and {r["id"] for r in runs} <= {k for k, _ in CHECKS}


def judge(cid, r):
    """('pass' or 'fail', why) for one check's run, from its reply alone."""
    res = r["res"] or {}
    if r["state"] != "done":
        return "fail", r["error"] or r["state"]
    if cid == "decision":            # every question answered, each with its own type's value
        a, want = res.get("answers") or {}, {k: q["type"] for k, q in DECIDE_CHECK["questions"].items()}
        bad = [k for k, t in want.items() if (a.get(k) or {}).get("type") != t or t not in a.get(k, {})]
        if bad:
            return "fail", ("no typed answer for " if a else "no answer for ") + ", ".join(bad)
        return "pass", said(so_words({k: a[k] for k in want}), 120)
    reply = (res.get("reply") or "").strip()
    ct = (res.get("usage") or {}).get("completion_tokens")
    tps = (res.get("timings") or {}).get("predicted_per_second", res.get("tokens_per_s"))
    if not reply and cid != "reasoning":
        return "fail", "the reply is empty"
    if cid == "greeting":
        f = res.get("first_token_s")
        return "pass", "first token in %.2f s" % f if isinstance(f, (int, float)) else "answered"
    if cid == "json":
        t = re.sub(r"^```(?:json)?\s*|\s*```$", "", reply)
        try:
            ok = isinstance(json.loads(t), dict)
        except (ValueError, RecursionError):
            ok = False
        return ("pass", "a JSON object") if ok else ("fail", "not a JSON object: " + said(reply, 60))
    if cid == "reasoning":
        nums = re.findall(r"-?\d+", reply)
        think = "thinking seen" if (res.get("reasoning") or "").strip() else "no thinking came back"
        if not nums:
            return "fail", "no number in the reply (%s)" % think
        return ("pass", "9 (%s)" % think) if nums[-1] == "9" else ("fail", "answered %s, not 9 (%s)" % (nums[-1], think))
    if cid == "long":
        n = ct if isinstance(ct, int) else len(reply.split())
        rate = " at %.1f tokens/s" % tps if isinstance(tps, (int, float)) else ""
        return ("pass" if n >= 150 else "fail"), "%d token%s%s%s" % (n, "" if n == 1 else "s", rate,
                                                                      "" if n >= 150 else ", fewer than 150")
    if cid == "vision":
        low = reply.lower()
        ok = "red" in low or any(w in low for w in ("circle", "disc", "disk", "round", "dot", "ball"))
        return ("pass", said(reply, 80)) if ok else ("fail", "names neither the colour nor the shape: " + said(reply, 60))
    return "fail", "not a check"


# ---------------------------------------------------------------------------------------------------------- HTTP to servers
class HTTPStatus(Exception):
    def __init__(self, code):
        super().__init__("HTTP %d" % code)
        self.code = code


def _http(host, port, path, timeout, limit=4 << 20):
    """One GET to a server, by http.client: no proxy, no redirect followed. -> its body, or raises."""
    c = http.client.HTTPConnection(connect_host(host), port, timeout=timeout)
    try:
        c.request("GET", path, headers={"Accept": "application/json"})
        r = c.getresponse()
        data = r.read(limit + 1)
        if r.status != 200:
            raise HTTPStatus(r.status)
        if len(data) > limit:
            raise ValueError("an answer over %d bytes" % limit)
        return data
    finally:
        c.close()


def _get_json(host, port, path, timeout):
    return json.loads(_http(host, port, path, timeout))


def _busy_of(slots):
    return any(isinstance(x, dict) and x.get("is_processing") is True for x in (slots if isinstance(slots, list) else []))


NET_ERRORS = (OSError, ValueError, http.client.HTTPException, HTTPStatus, RecursionError)


def _numbers(d, keys):
    """The numbers among a server's figures: int or float, never bool, never text."""
    return {k: d[k] for k in keys if isinstance(d, dict) and k in d and isinstance(d[k], (int, float))
            and not isinstance(d[k], bool)}


def _props_model(p):
    """The model file's name in a llama-server's /props (model_path, its folders dropped), or ""."""
    mp = p.get("model_path") if isinstance(p, dict) and isinstance(p.get("model_path"), str) else ""
    return clean_name(re.split(r"[\\/]", mp)[-1], 200) if mp else ""


def _first_id(m):
    """The first model id in an OpenAI-style /v1/models list, or ""."""
    d = m.get("data") if isinstance(m, dict) else None
    first = d[0] if isinstance(d, list) and d and isinstance(d[0], dict) else {}
    return first.get("id") if isinstance(first.get("id"), str) else ""


def read_model(host, port, timeout):
    """The model a server has loaded now, named as read_info names it: /props, else /v1/models' first id ("" when
    neither says). Read before every request (1.7), so a run records the model that answered it, and a server that
    loaded another model since its last look is looked at again before anything is sent to it."""
    try:
        m = _props_model(_get_json(host, port, "/props", timeout))
        if m:
            return m
    except HTTPStatus:
        pass
    try:
        return re.split(r"[\\/]", clean_name(_first_id(_get_json(host, port, "/v1/models", timeout)), 200))[-1]
    except HTTPStatus:
        return ""


def model_title(model):
    """A server's title from the model it has loaded (1.7): the file's name without its extension (.gguf or any other
    of letters alone, 1.8) and without a split file's part (-00001-of-00003), so the title always names what answers.
    "" when no model is known."""
    t = re.sub(r"\.[A-Za-z]{2,12}$", "", str(model or "").strip())
    return re.sub(r"-\d{5}-of-\d{5}$", "", t, flags=re.I).strip()[:80]


_TAG_SPLIT = re.compile(r"[-\s]+|(?<!\d)\.|\.(?!\d)")     # dashes, spaces, and dots not inside a number (3.3 stays)
_TAG_SIZE = re.compile(r"(?:\d+x)?\d+(?:\.\d+)?[bm]|[ae]\d+(?:\.\d+)?b", re.I)       # 31B, 0.5B, 8x7B, A3B, E4B
_TAG_QUANT = re.compile(r"[a-z]{0,2}q\d+(?:_[a-z0-9]+)*|i\d|imat(?:rix)?|(?:nv|mx)?fp\d+|bf16|f(?:8|16|32)|int[48]|"
                        r"gguf|ggml|awq|gptq|exl\d|mlx|ud|\d+(?:\.\d+)?bpw", re.I)


def model_tag(model):
    """A server's tag (1.8): the short name of the model it has loaded, read from its file's name at each look - its
    family, size and fine-tune, without its quantisation or format. The name is cut at the first quantisation word
    after its size (Q4_K_M, IQ4_NL, i1, NVFP4, F8, BF16, UD...), or after its first word when it names no size;
    lower case, words joined by dashes: Example-4-Rose-31B-v1.F8-NVFP4 is example-4-rose-31b-v1. Two quantisations of
    one model share a tag; the title names the file. "" when no model is known."""
    parts = [p for p in _TAG_SPLIT.split(model_title(model)) if p]
    if not parts:
        return ""
    sizes = [i for i, p in enumerate(parts) if _TAG_SIZE.fullmatch(p)]
    start = sizes[0] + 1 if sizes else 1
    cut = next((i for i in range(start, len(parts)) if _TAG_QUANT.fullmatch(parts[i])), len(parts))
    tag = re.sub(r"[^a-z0-9._]+", "-", "-".join(parts[:cut]).lower())
    return re.sub(r"-{2,}", "-", tag).strip("-._")[:64]


def read_info(host, port, timeout):
    """What a llama-server says of itself: its model's file name, the --alias it was started with, its context,
    slots and vision, from /props, else /v1/models alone (another kind of server); and whether its /props names System
    One or a decision type (decision: the first of the signals for a server's kind, props_decision)."""
    info = {"model": "", "alias": "", "n_ctx": None, "slots": None, "vision": None, "kind": "", "decision": False}
    try:
        p = _get_json(host, port, "/props", timeout)
    except HTTPStatus:
        p = None
    if isinstance(p, dict):
        info["kind"] = "llama-server"
        g = p.get("default_generation_settings")
        g = g if isinstance(g, dict) else {}
        n = g.get("n_ctx", p.get("n_ctx"))
        info["n_ctx"] = n if _int(n, 1, 1 << 30) else None
        info["slots"] = p.get("total_slots") if _int(p.get("total_slots"), 0, 4096) else None
        mods = p.get("modalities")
        info["vision"] = isinstance(mods, dict) and mods.get("vision") is True
        info["model"] = _props_model(p)
        info["decision"] = props_decision(p)
    mid = ""
    try:
        m = _get_json(host, port, "/v1/models", timeout)
        d = m.get("data") if isinstance(m, dict) else None
        mid = _first_id(m)
        if not info["kind"] and isinstance(d, list):
            info["kind"] = "openai"
    except HTTPStatus:
        if not info["kind"]:
            raise
    mid = clean_name(mid, 200)
    info["model"] = info["model"] or re.split(r"[\\/]", mid)[-1]
    # PandorumLLM starts a server with --alias, its name: the name a card shows when no folder gives one
    info["alias"] = mid[:80] if mid and not re.search(r"[\\/]|\.gguf$", mid, re.I) else ""
    return info


# A server's kind, Text or Decision, from these signals, each costing no generation (Runner.kind_of says which won):
#   "set"     the owner's switch on its card (Text or Decision), kept for its address and model file;
#   "runtime" what a request was answered: a chat request answered with a decision model's error ("This model is a
#             decision model without text generation, use /v1/systemone"), or a System One request answered "not a
#             decision model"; it holds until the server loads another model;
#   "props"   its /props names System One or a decision type, by a key or a text value (props_decision);
#   "route"   POST /v1/systemone with an empty object (route_check): a validation error is a decision server's
#             answer; 404 (no such route), 405, 501 or "not a decision model" is a text server's;
#   "list"    a cloud model: its provider's list (model_decision);
#   "none"    nothing said either way: Text, as every server was before 1.5.
# Only which signal it was is logged, never what /props held nor a path. llama-server's own System One route is not
# documented in the reference this was written from (OpenRouter's and TypeSafe's): the decision model's error names
# /v1/systemone, and its answer is read in the reference's shape.
DECISION_KEY_RX = re.compile(r"(?i)system[ _.-]?one|decision")
DECISION_TEXT_RX = re.compile(r"(?i)\bsystem[ _.-]?one\b|\bdecision[ _.-]?(?:model|type)\b|/v1/systemone")
NOT_DECISION_RX = re.compile(r"(?i)\bnot\b.{0,16}\bdecision\b|\bno decision model|\bdecision models? only\b|"
                             r"(?:requires|needs) a decision model|\bnot (?:a )?system[ _.-]?one\b")
CHAT_DECISION_RX = re.compile(r"(?i)\bdecision model\b|use /v1/systemone|\bwithout text generation\b")


def props_decision(p):
    """Whether a llama-server's /props names System One or a decision type, by a key (such as a decision type's) or a
    text value (such as a template named systemone). Only whether it does is kept, never what it says; model_path is
    passed over (a file's name is not its kind). Bounded: 5000 values, 8 deep, 256 KB a text."""
    stack, n = [(p, 0)], 0
    while stack and n < 5000:
        x, d = stack.pop()
        n += 1
        if isinstance(x, dict):
            for k, v in list(x.items())[:500]:
                if k == "model_path":
                    continue
                if isinstance(k, str) and DECISION_KEY_RX.search(k[:200]):
                    return True
                if d < 8:
                    stack.append((v, d + 1))
        elif isinstance(x, list):
            if d < 8:
                stack.extend((v, d + 1) for v in x[:200])
        elif isinstance(x, str) and DECISION_TEXT_RX.search(x[:256 << 10]):
            return True
    return False


def _err_words(data):
    """An error answer's own words: its JSON error's message, else its text, cut and cleaned."""
    try:
        j = json.loads(data or b"{}")
        e = j.get("error") if isinstance(j, dict) else None
        m = e.get("message") if isinstance(e, dict) else e if isinstance(e, str) else (
            j.get("message") if isinstance(j, dict) else None)
        if isinstance(m, str):
            return said(m)
    except (ValueError, RecursionError):
        pass
    return said(data[:600].decode("utf-8", "replace") if isinstance(data, bytes) else "")


def route_check(host, port, timeout):
    """The active look at a server's kind, which costs no generation: POST /v1/systemone with an empty object. A
    decision server answers that the request is not valid (400 or 422); a text server answers 404 (no such route),
    405 or 501, or says it is not a decision model. -> "decision", "text", or None: no answer, or one that says
    neither (a 401 of a server with a key, a 5xx, an odd 200)."""
    c = http.client.HTTPConnection(connect_host(host), port, timeout=timeout)
    try:
        c.request("POST", SO_PATH, body=b"{}", headers={"Content-Type": "application/json", "Accept": "application/json"})
        r = c.getresponse()
        data = r.read(64 << 10)
    except NET_ERRORS:
        return None
    finally:
        c.close()
    if r.status in (404, 405, 501) or NOT_DECISION_RX.search(_err_words(data)):
        return "text"
    if r.status in (400, 422):
        return "decision"
    if r.status == 200:
        try:
            j = json.loads(data)
        except (ValueError, RecursionError):
            return None
        return "decision" if isinstance(j, dict) and isinstance(j.get("answers"), dict) else None
    return None


def decision_error(msg):
    """Whether a chat request's error is a decision model's: it writes no text, and names System One's route."""
    return bool(msg) and bool(CHAT_DECISION_RX.search(msg)) and not NOT_DECISION_RX.search(msg)


def not_decision_error(msg):
    """Whether a System One request's error says its server is no decision model."""
    return bool(msg) and bool(NOT_DECISION_RX.search(msg))


class Upstream:
    """One streamed request to a server's /v1/chat/completions. cut(why) shuts its socket down from another thread,
    so the read in hand returns at once: Stop, Cancel, Pause while I play, Quit and the time limit (a timer). Every
    read is bounded: REPLY_MAX bytes in all, LINE_MAX a line."""

    path = "/v1/chat/completions"
    cloud = False

    def __init__(self, host, port, body, timeout):
        self.host, self.port, self.body, self.timeout = connect_host(host), port, body, timeout
        self.why = None
        self.sock = None
        self.lock = threading.Lock()
        self.first = None
        self.bytes = 0
        self.hold = None                 # a cloud reply's Holdbacks: (its text's, its reasoning's)
        self.retry_after = None          # a 429 or 5xx answer's Retry-After, as it came

    def _connection(self):
        return http.client.HTTPConnection(self.host, self.port, timeout=CONNECT_S)

    def _headers(self):
        return {"Content-Type": "application/json", "Accept": "text/event-stream"}

    def cut(self, why):
        with self.lock:
            if self.why is None:
                self.why = why
            s = self.sock
        if s is not None:
            try:
                s.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass

    def _end(self, kind, x=None):
        return ("cut", self.why) if self.why else (kind, x)

    def run(self, on_delta):
        """-> ('ok', result) or why it ended: ('cut', why), ('refused'|'noanswer'|'broke'|'early'|'stopped'|
        'toolarge', None), ('http', (code, message)) or ('error', the server's words)."""
        timer = threading.Timer(self.timeout, self.cut, args=("deadline",))
        timer.daemon = True
        timer.start()
        try:
            conn = self._connection()
        except Bad as e:                                  # a cloud provider's name that leads home: nothing is sent
            timer.cancel()
            return self._end("blocked", str(e))
        try:
            try:
                conn.connect()
            except ConnectionRefusedError:
                return self._end("refused")
            except (socket.timeout, TimeoutError):
                return self._end("noanswer")
            except ssl.SSLError as e:
                return self._end("tls", said(getattr(e, "verify_message", "") or getattr(e, "reason", "") or "", 80))
            except OSError:
                return self._end("broke")
            with self.lock:
                self.sock = conn.sock
                cut = self.why
            if cut:
                return ("cut", cut)
            conn.sock.settimeout(self.timeout)                # the time limit before the first byte, too
            try:
                conn.request("POST", self.path, body=json.dumps(self.body).encode("utf-8"), headers=self._headers())
                resp = conn.getresponse()
            except (socket.timeout, TimeoutError):
                return self._end("stopped")
            except (OSError, http.client.HTTPException):
                return self._end("broke")
            if resp.status != 200:
                self.retry_after = resp.getheader("Retry-After")
                try:
                    j = json.loads(resp.read(1 << 16) or b"{}")
                    e = j.get("error") if isinstance(j, dict) else None
                    msg = e.get("message", "") if isinstance(e, dict) else (e if isinstance(e, str) else "")
                except (OSError, ValueError, http.client.HTTPException, RecursionError):
                    msg = ""
                return self._end("http", (resp.status, said(msg) or said(resp.reason or "")))
            return self._stream(resp, on_delta)
        finally:
            timer.cancel()
            conn.close()

    def _stream(self, resp, on_delta):
        text, thought, fin, timings, usage, saw_end, part = [], [], None, None, None, False, b""
        nano = None                                   # NanoGPT's pricing block, on a cloud stream's last chunk
        try:
            while True:
                raw = resp.readline(LINE_MAX)
                if not raw:
                    break
                self.bytes += len(raw)
                if self.bytes > REPLY_MAX:
                    return self._end("toolarge")
                if not raw.endswith(b"\n"):
                    part += raw
                    if len(part) > LINE_MAX:
                        return self._end("toolarge")
                    continue
                line, part = (part + raw).strip(), b""
                if not line.startswith(b"data:"):
                    continue
                line = line[5:].strip()
                if line == b"[DONE]":
                    saw_end = True
                    break
                try:
                    ev = json.loads(line)
                except (ValueError, RecursionError):
                    continue
                if not isinstance(ev, dict):
                    continue
                err = ev.get("error")
                if err:
                    m = err.get("message", "") if isinstance(err, dict) else err
                    return self._end("error", said(m if isinstance(m, str) else json.dumps(m)))
                chs = ev.get("choices")
                for ch in chs if isinstance(chs, list) else []:
                    if not isinstance(ch, dict):
                        continue
                    d = ch.get("delta")
                    d = d if isinstance(d, dict) else {}
                    c = d.get("content") if isinstance(d.get("content"), str) else ""
                    rc = d.get("reasoning_content") if isinstance(d.get("reasoning_content"), str) else ""
                    if self.cloud and not rc and isinstance(d.get("reasoning"), str):   # OpenRouter's own field
                        rc = d["reasoning"]
                    if c or rc:
                        c, rc = clean(c), clean(rc)
                        if self.first is None:
                            self.first = time.time()
                        if self.hold:                 # no key streams back: a piece that could start one waits
                            c, rc = self.hold[0].feed(c), self.hold[1].feed(rc)
                        if c:
                            text.append(c)
                        if rc:
                            thought.append(rc)
                        if c or rc:
                            on_delta(c, rc)
                    if isinstance(ch.get("finish_reason"), str) and ch["finish_reason"]:
                        fin, saw_end = ch["finish_reason"], True
                if isinstance(ev.get("timings"), dict):
                    timings = ev["timings"]
                if isinstance(ev.get("usage"), dict):
                    usage = ev["usage"]
                if self.cloud and isinstance(ev.get("x_nanogpt_pricing"), dict):
                    nano = ev["x_nanogpt_pricing"]
        except (socket.timeout, TimeoutError):
            return self._end("stopped")
        except (OSError, ValueError, http.client.HTTPException):
            return self._end("broke")
        if self.why:
            return ("cut", self.why)
        if not saw_end:
            return ("early", None)
        tm = _numbers(timings, TIMINGS)
        us = _numbers(usage, USAGE)
        if "prompt_tokens" not in us and "prompt_n" in tm:            # no usage chunk: the server's own counts
            us["prompt_tokens"] = tm["prompt_n"]
        if "completion_tokens" not in us and "predicted_n" in tm:
            us["completion_tokens"] = tm["predicted_n"]
        out = {"reply": "".join(text), "reasoning": "".join(thought), "finish_reason": fin, "usage": us,
               "timings": tm, "first_token_s": None}
        if self.cloud:            # the cost a provider reports (OpenRouter's usage, NanoGPT's pricing), never a guess
            u, xp = usage if isinstance(usage, dict) else {}, nano or {}
            cost = u.get("cost") if _money(u.get("cost")) else xp.get("cost") if _money(xp.get("cost")) else None
            for k, n in (("prompt_tokens", "inputTokens"), ("completion_tokens", "outputTokens")):
                if k not in us and _int(xp.get(n), 0, 1 << 40):
                    us[k] = xp[n]
            if cost is not None:
                out["cost_usd"] = float(cost)
            out["finish_reason"] = said(fin, 40) if isinstance(fin, str) else fin
        if "total_tokens" not in us and "prompt_tokens" in us and "completion_tokens" in us:
            us["total_tokens"] = us["prompt_tokens"] + us["completion_tokens"]
        return ("ok", out)


class CloudUpstream(Upstream):
    """One streamed request to a cloud model, at its provider's own host and nowhere else: https (its addresses
    checked public, its certificate checked), the key in the Authorization header alone, no redirect followed, and
    nothing that comes back carrying a key - the reply's text and reasoning pass a Holdback, errors pass said()."""
    cloud = True

    def __init__(self, p, key, body, timeout):
        super().__init__(p["host"], p["port"], body, timeout)
        self.host, self.p, self.key = p["host"], p, key            # a name: never one looked up but by public_addrs
        self.path = p["path"] + "/chat/completions"

    def _connection(self):
        return provider_conn(self.p, CONNECT_S)

    def _headers(self):
        return {"Content-Type": "application/json", "Accept": "text/event-stream", "User-Agent": UA,
                "Authorization": "Bearer " + self.key}

    def run(self, on_delta):
        self.hold = (Holdback(), Holdback())
        kind, x = super().run(on_delta)
        rest = (self.hold[0].end(), self.hold[1].end())            # what waited for a next piece: a reply's end
        if rest[0] or rest[1]:
            try:
                on_delta(*rest)
            except Exception:
                pass
            if kind == "ok":
                x["reply"] += rest[0]
                x["reasoning"] += rest[1]
        return kind, x


def so_read(up, resp):
    """A System One answer read whole (8 MB at most; no stream) and type-checked, for SystemOneUpstream and
    CloudSystemOne: ('ok', its answers, usage and the ids no answer came for), or why it ended as Upstream.run says."""
    try:
        data = resp.read(REPLY_MAX + 1)
    except (socket.timeout, TimeoutError):
        return up._end("stopped")
    except (OSError, ValueError, http.client.HTTPException):
        return up._end("broke")
    if up.why:
        return ("cut", up.why)
    up.bytes = len(data)
    if len(data) > REPLY_MAX:
        return up._end("toolarge")
    up.first = time.time()
    try:
        j = json.loads(data)
    except (ValueError, RecursionError):
        return ("error", "its answer is not JSON")
    if isinstance(j, dict) and j.get("error"):
        e = j["error"]
        m = e.get("message", "") if isinstance(e, dict) else e
        return ("error", said(m if isinstance(m, str) else json.dumps(m)))
    try:
        answers, usage, missing = so_answers(j, list((up.body.get("questions") or {}).keys()))
    except ValueError as e:
        return ("error", str(e))
    out = {"answers": answers, "usage": usage, "missing": missing, "first_token_s": None}
    if up.cloud and _money(usage.get("cost")):                 # the cost a provider reports, never a guess
        out["cost_usd"] = float(usage["cost"])
    return ("ok", out)


class SystemOneUpstream(Upstream):
    """One System One request to a decision server's POST /v1/systemone: the model, the state and the questions; its
    answer not streamed but read whole and type-checked. It ends the ways a chat request does, so the queue treats
    both alike (cut, refused, broke, http, error...)."""
    path = SO_PATH

    def _headers(self):
        return {"Content-Type": "application/json", "Accept": "application/json"}

    def _stream(self, resp, on_delta):
        return so_read(self, resp)


class CloudSystemOne(CloudUpstream):
    """A System One request to a cloud decision model through its provider's System One route ({base}/systemone, as
    OpenRouter's reference has it for Jev), with CloudUpstream's rules: its own host, https, the key in the header
    alone, no redirect, nothing that comes back carrying a key."""

    def __init__(self, p, key, body, timeout):
        super().__init__(p, key, body, timeout)
        self.path = p["path"] + "/systemone"

    def _headers(self):
        return dict(super()._headers(), Accept="application/json")

    def _stream(self, resp, on_delta):
        return so_read(self, resp)

    def run(self, on_delta):
        return Upstream.run(self, on_delta)                   # no stream, so no piece waits in a Holdback


def outcome_words(kind, x, timeout):
    """Why a request ended, in words that hold no address or port (they reach results.jsonl, the zip and run.log)."""
    return {"refused": "refused", "noanswer": "no answer within %d s" % CONNECT_S, "broke": "the connection broke",
            "early": "the stream ended early", "stopped": "stopped at %d s" % timeout,
            "toolarge": "the reply passed %d MB" % (REPLY_MAX >> 20),
            "blocked": str(x), "tls": "its certificate did not check out%s" % (": " + x if x else "")}.get(kind, kind)


# ---------------------------------------------------------------------------------------------------------- chat
IMG_KINDS = {"png": "image/png", "jpeg": "image/jpeg", "webp": "image/webp", "gif": "image/gif"}
IMG_EXT = {"png": "png", "jpg": "jpeg", "jpeg": "jpeg", "jfif": "jpeg", "webp": "webp", "gif": "gif"}
TEXT_EXT = set("txt text md markdown rst json jsonl ndjson csv tsv log xml yaml yml toml ini cfg conf properties py "
               "pyi js mjs cjs ts tsx jsx c h cc cpp cxx hpp hh hxx inl cs java kt kts go rs rb php pl pm lua sh "
               "bash zsh ps1 psm1 bat cmd sql html htm css scss less vue svelte swift m mm r scala dart gradle cmake "
               "mk makefile dockerfile patch diff tex srt vtt glsl hlsl shader".split())
TEXT_MAX = 512 << 10
ATT_IMAGES = 4
ATT_FILES = 8
CHAT_HOLD_MAX = 64 << 20                                      # attachments one conversation holds
CHAT_TEXT_MAX = 64 << 10                                      # a message's typed text


def image_kind(b):
    if b[:8] == b"\x89PNG\r\n\x1a\n":
        return "png"
    if b[:3] == b"\xff\xd8\xff":
        return "jpeg"
    if b[:6] in (b"GIF87a", b"GIF89a"):
        return "gif"
    if b[:4] == b"RIFF" and b[8:12] == b"WEBP":
        return "webp"
    return ""


def attachment(name, data, vision):
    """A file given to the chat, checked: an image (PNG, JPEG, WebP or GIF by its bytes, 8 MB at most) for a server
    whose model has vision, or a UTF-8 text file of a kind listed (512 KB at most). Raises Bad with the reason."""
    name = clean_name(name, 120) or "file"
    ext = name.rsplit(".", 1)[-1].lower() if "." in name else name.lower()
    kind = image_kind(data[:16])
    if kind or ext in IMG_EXT:
        if not kind:
            raise Bad("%s is not a PNG, JPEG, WebP or GIF image by its bytes" % name)
        if vision is not True:
            raise Bad("%s is an image, and this server's model takes none (its card has no vision chip)" % name)
        if len(data) > IMG_MAX:
            raise Bad("%s is %.1f MB: an image is 8 MB at most" % (name, len(data) / 1048576))
        w, h = _dims(kind, data)
        return {"kind": "image", "name": name, "mime": IMG_KINDS[kind], "size": len(data), "w": w, "h": h, "data": data}
    if ext not in TEXT_EXT:
        raise Bad("%s is not taken: the chat takes images (PNG, JPEG, WebP, GIF) and text files (txt, md, json, jsonl, "
                  "csv, log, xml, yaml, toml, ini and source code)" % name)
    if len(data) > TEXT_MAX:
        raise Bad("%s is %d KB: a text file is 512 KB at most" % (name, len(data) >> 10))
    try:
        text = data.decode("utf-8-sig")
    except UnicodeDecodeError:
        raise Bad("%s is not UTF-8 text" % name)
    if "\x00" in text:
        raise Bad("%s holds NUL characters: it is not a text file" % name)
    return {"kind": "text", "name": name, "mime": "text/plain", "size": len(data), "lang": ext, "text": text}


def fenced(name, text, lang):
    """A text file inlined in a message: its name, then its text in a fence longer than any it holds."""
    run = max((len(m) for m in re.findall(r"`+", text)), default=0)
    f = "`" * max(3, run + 1)
    return "File: %s\n%s%s\n%s\n%s" % (name, f, lang if re.fullmatch(r"[a-z0-9]{1,12}", lang) else "",
                                       text.rstrip("\n"), f)


# ---------------------------------------------------------------------------------------------------------- the runner
def _own_lines(runs, got, names):
    """The result lines of a job's "*" runs that went out under another name than their server had as the file was
    dropped (1.10): a model read late, or one loaded meanwhile. -> {(item, id, run, server's key): the name its line
    carries}. Whose a name is, state.json says (names); one from before 1.10 is told by the lines: two servers never
    answered the same run under one name, so a name belongs to no server whose own name stands beside it on a run."""
    mine, by, out = {}, {}, {}
    for r in runs:
        if r.get("star") and r["key"] and r["server"] and not r.get("want") and not r.get("off"):
            mine.setdefault(r["key"], r["server"])
    for item, rid, srv, run in got:
        if item is not None and isinstance(srv, str):
            by.setdefault((item, rid, run), []).append(srv)
    said_by = {s for x in by.values() for s in x}
    names = names if isinstance(names, dict) else {}
    for n in sorted(said_by - {r["server"] for r in runs}):
        key = names.get(n)
        if key not in mine:
            beside = {s for x in by.values() if n in x for s in x if s != n}
            free = [k for k, own in mine.items() if own not in beside and not any(
                out.get(w + (k,)) not in (None, n) for w, x in by.items() if n in x)]
            key = next((k for k in free if mine[k] not in said_by), free[0] if free else None)
        if key is not None:
            for w, x in by.items():
                if n in x and mine[key] not in x:
                    out[w + (key,)] = n
    return out


def _targets(lst):
    """A job's kept servers (its "*" snapshot, or the owner's picks for a kind) as parse_jobpack takes them: (key,
    vision, the name its runs carry, kind), each field type-checked, a kind not said being Text."""
    return [(t["key"], t.get("vision") if isinstance(t.get("vision"), bool) else None, t["server"],
             t.get("kind") if t.get("kind") in SRV_KINDS else "text")
            for t in (lst if isinstance(lst, list) else []) if isinstance(t, dict) and isinstance(t.get("key"), str)
            and isinstance(t.get("server"), str)]


class Runner:
    def __init__(self, cfg):
        self.cfg = cfg
        self.lock = threading.RLock()
        self.wake = threading.Condition(self.lock)
        self.chat_cv = threading.Condition(self.lock)
        self.jobs, self.order = {}, []
        self.q_seq = 0                 # 1.9.2: the queue's tickets, and the turns of the jobs that run
        self.play_pause = False
        self.srv = {}                  # key (HOST:PORT) -> what the cards show and the queue needs
        self.panel = {"dir": "", "logdir": "", "mtime": None, "slots": []}
        self.fleet = {"url": "", "auto": False, "said": "", "at": 0, "servers": []}   # PandorumLLM's server list (1.9)
        self.feed, self.feed_ver = [], 0
        self.stop = False
        self.workers = {}
        self.chats = {}                # key -> one conversation, in memory only
        self.chat_seq = 0
        self.scan = Scan(self)
        self.syncing = threading.Lock()   # sync_servers, one at a time; never taken under self.lock
        self.providers = {}            # id -> a cloud provider as its lanes need it (never its key)
        self.key_bad = set()           # providers whose key did not read on this Windows account
        self.lives = {}                # a cloud lane ("id#n") -> the request it streams now
        self.flying = set()            # the cloud requests under way, for Quit
        self.model_lists = {}          # provider id -> (when, its /models list), read when Settings asks
        self.spend = {"requests": 0, "usd": 0.0, "costed": 0, "by": {}}     # this session's cloud requests and costs
        self.logged, self.beat = {}, 0.0                          # log_servers: each card as last logged (1.10)
        self.runlog, self.runlog_n, self.runlog_v = [], 0, 0      # Running now's lines (1.5.1): in memory only
        self.runlog_r = {}                                        # and each line's run, for its payloads (1.12)
        self.sync_servers()

    # -- servers: the ones Settings lists, and PandorumLLM's when its folder is on this PC
    def sync_servers(self):
        """The servers read again: on every save of Settings, and by monitor every 10 s. One at a time (1.12.1): a read
        that began before a save would else end after it, and put a server just taken out back for ten seconds."""
        with self.syncing:
            self._sync_servers()

    def _sync_servers(self):
        # Never: this PC's PandorumLLM folder is not read, as 1.2 did for servers on another PC (they are not its)
        d = panel_find(self.cfg) if self.cfg["panel_servers"] != "never" else ""
        slots, ld = [], ""
        if d:
            try:
                mt = os.path.getmtime(os.path.join(d, "fleet-config.json"))
            except OSError:
                mt = None
            if d == self.panel["dir"] and mt == self.panel["mtime"]:
                slots, ld = self.panel["slots"], self.panel["logdir"]
            else:
                slots, ld = panel_read(d)
            self.panel.update(dir=d, logdir=ld, mtime=mt, slots=slots)
        else:
            self.panel.update(dir="", logdir="", mtime=None, slots=[])
        fleet, fhost = self.fleet_sync(bool(d))
        want = {}
        for s in slots:
            want.setdefault(host_key("127.0.0.1", s["port"]), {"host": "127.0.0.1", "port": s["port"], "listed": False,
                                                                  "label": s["label"], "slot": s["slot"]})
        for e in self.cfg["servers"]:                # 1.8: an address alone; a server is named by its model (tags_of)
            key, host, port = server_url(e["url"])
            w = want.setdefault(key, {"host": host, "port": port, "label": "", "slot": ""})
            w["listed"] = True                       # a line of Settings: its card is always shown
        self.fleet_merge(want, fleet, fhost)
        provs, clouds = {}, {}                       # the cloud providers, and their models on the page: cards too
        for p in self.cfg["providers"]:
            try:
                u = provider_url(p["url"])
            except Bad:
                continue
            provs[p["id"]] = dict(u, id=p["id"], name=p["name"], concurrency=p["concurrency"], has_key=KEYS.has(p["id"]))
        for m in self.cfg["cloud_models"]:
            if m["provider"] in provs:
                clouds["cloud:" + m["id"]] = m
        with self.lock:
            for key in list(self.srv):
                if key not in want and key not in clouds:
                    del self.srv[key]
            for i, (key, w) in enumerate(want.items()):
                s = self.srv.get(key)
                if s is None:
                    s = self.srv[key] = {"key": key, "host": w["host"], "port": w["port"], "up": None, "model": "",
                                         "alias": "", "n_ctx": None, "slots": None, "vision": None, "busy": None,
                                         "slots_ok": None, "game_seen": 0, "inflight": False, "ours_end": 0,
                                         "down": False, "error": "", "live": None, "info_at": 0, "probing": False,
                                         "ev": {}, "kind_said": None}
                s.update(label=w["label"], slot=w["slot"], names=[], listed=w["listed"], order=i, fleet=w.get("fleet"))
                if key not in self.workers or not self.workers[key].is_alive():
                    t = threading.Thread(target=self.worker, args=(key,), daemon=True, name="worker " + key)
                    self.workers[key] = t
                    t.start()
            for i, (key, m) in enumerate(clouds.items()):
                p = provs[m["provider"]]
                s = self.srv.get(key)
                if s is None:
                    s = self.srv[key] = {"key": key, "cloud": True, "host": "", "port": 0, "slot": "", "label": "",
                                         "alias": "", "listed": True, "slots": None, "busy": None, "slots_ok": True,
                                         "game_seen": 0, "inflight": False, "ours_end": 0, "down": False, "error": "",
                                         "live": None, "info_at": 0, "probing": False}
                s.update(provider=p["id"], pname=p["name"], mid=m["model"], model=m["model"],
                         names=[m["name"]] if m["name"] else [], vision=m["vision"], n_ctx=m["ctx"], prices=m["prices"],
                         check=m["check"], up=p["has_key"] and p["id"] not in self.key_bad, order=len(want) + i,
                         decides=m["decision"] and p["kind"] == "openrouter")
                s.setdefault("ev", {})
                s.setdefault("kind_said", None)
            self.providers = provs
            for pid, p in provs.items():             # each provider's lanes: its concurrency, 2 by default
                for n in range(p["concurrency"]):
                    wk = "cloud %s#%d" % (pid, n)
                    if wk not in self.workers or not self.workers[wk].is_alive():
                        t = threading.Thread(target=self.cloud_worker, args=(pid, n), daemon=True, name="worker " + wk)
                        self.workers[wk] = t
                        t.start()
            self.reresolve()
            self.wake.notify_all()

    def fleet_sync(self, panel_here):
        """PandorumLLM's server list, read again (1.9): from the address in Settings, else, while its folder is read on
        this PC, from its panel's default port here. -> (its servers, the host they run on). A list that does not
        answer gives none, and says why on Settings; the folder's servers stay as they were read."""
        try:
            fu = fleet_url(self.cfg.get("fleet_url"))
        except Bad:
            fu = None
        auto = fu is None and panel_here
        if auto:
            fu = ("127.0.0.1", FLEET_PORT)
        if fu is None:
            self.fleet.update(url="", auto=False, said="", at=0, servers=[])
            return [], ""
        url, now = "http://%s%s" % (host_key(*fu), FLEET_PATH), time.time()
        got, said_ = fleet_read(fu[0], fu[1])
        if got is None and self.fleet["url"] == url and self.fleet["servers"] and now - self.fleet.get("good", 0) < 35:
            got = self.fleet["servers"]          # one look missed: its last word holds for 35 s, so no card flickers
        elif got is not None:
            self.fleet["good"] = now
        self.fleet.update(url=url, auto=auto, said=said_, at=now, servers=got or [])
        return got or [], fu[0]

    @staticmethod
    def fleet_merge(want, fleet, fhost):
        """PandorumLLM's word on each server, joined to its card (1.9): to a folder's server by its id and port, else to
        the card at its address; a server of the list with no card yet gets one when this PC can reach it (on this PC,
        or one PandorumLLM forwards to this PC) and it is not stopped. Its label names it as the folder's does."""
        by_slot = {(w["slot"], w["port"]): k for k, w in want.items() if w.get("slot")}
        here = on_this_pc(fhost)
        for f in fleet:
            key = by_slot.get((f["slot"], f["port"]))
            if key is None:
                key = host_key(fhost, f["port"])
                if key not in want:
                    if not (here or f["forwarded"]) or f["state"] == "stopped":
                        continue
                    want[key] = {"host": fhost, "port": f["port"], "listed": False, "label": f["label"], "slot": f["slot"]}
            w = want[key]
            w["fleet"] = f
            if not w.get("slot"):            # a line of Settings that PandorumLLM runs: its label and id, as a folder's
                w.update(label=f["label"], slot=f["slot"])

    def fleet_view(self, s):
        """What a card shows of PandorumLLM's word (1.9): the model's own name as its heading while the server runs the
        model the list names (the file's name stays its title everywhere else: results, Chat, Payloads), its engine,
        family and size, PandorumLLM's state while it does not answer, and the model it is starting."""
        f = s.get("fleet")
        if not f:
            return {}
        same = bool(s.get("model")) and model_title(f["model"]) == model_title(s.get("model"))
        out = {"engine": f["engine"], "pstate": f["state"], "forwarded": f["forwarded"]}
        if same:
            out.update(heading=f["model_label"], family=" ".join(x for x in (f["family"], f["size"]) if x),
                       pkind=f["model_kind"] if f["model_kind"] not in ("", "main") else "")
        elif not s.get("model") and f["state"] == "starting" and f["model"]:
            out["starting"] = f["model"]
        return out

    def folded(self):
        """The servers folded away now: with Auto (This PC's PandorumLLM servers, in Settings), PandorumLLM's servers on
        this PC that no line of Settings lists, while none of its servers answers here (one not looked at yet counts
        as not answering). Always and Never fold nothing; Never does not read the folder at all."""
        if self.cfg["panel_servers"] != "auto":
            return set()
        with self.lock:
            slots = {k: s for k, s in self.srv.items() if s.get("slot") and on_this_pc(s.get("host"))}
            if any(s.get("up") is True for s in slots.values()):
                return set()
            return {k for k, s in slots.items() if not s.get("listed")}

    def tags_of(self, key):
        """A server's names that come from the model it has loaded now (1.8): its tag (model_tag) and its title, in
        the form names are compared in (_same); none while it is down or its model is not read. A cloud card has none:
        its model never changes, and its name is the owner's."""
        s = self.srv.get(key) or {}
        if s.get("cloud") or s.get("up") is not True or not s.get("model"):
            return []
        return list(dict.fromkeys(n for n in (model_tag(s["model"]), _same(model_title(s["model"]))) if n))

    def name_keys(self, shown=False):
        """A jobpack's server names and the servers they mean, all read, none typed (1.8): each model loaded now, by
        its tag and by its title, meaning the first server by card order that holds it and is up; PandorumLLM's ids
        (slot1, slot2...), whatever model each holds; and each cloud model's name. Model names are kept in the form
        names are compared in (lookup). shown: without the servers folded away now, for a file dropped now."""
        with self.lock:
            off = self.folded() if shown else set()
            out = {}
            for k, s in sorted(self.srv.items(), key=lambda x: x[1].get("order", 0)):
                if k not in off:
                    for n in self.tags_of(k):
                        out.setdefault(n, k)
            out.update({s["slot"]: k for k, s in self.srv.items() if s.get("slot") and k not in off})
            for m in self.cfg["cloud_models"]:           # a cloud model's name, as a server's: one namespace
                if m["name"] and "cloud:" + m["id"] in self.srv:
                    out[m["name"]] = "cloud:" + m["id"]
            return out

    @staticmethod
    def lookup(nk, name):
        """The server a name means in name_keys' map: as written, else as a model's name (case and spaces aside)."""
        return nk.get(name) or nk.get(_same(name))

    def where(self, name):
        """The server a dropped jobpack's server name means, and its vision as last read (None: its model not read
        yet). A name no server answers to now is taken, and its runs wait for a server that loads that model (1.8:
        the names are the models', so one not loaded now may be loaded later). A server folded away is not running,
        and is never picked: the item is refused, saying so."""
        key = self.lookup(self.name_keys(shown=True), name)
        if key is None:
            with self.lock:
                off = any(s.get("slot") == name for s in self.srv.values())
            if off:
                raise Bad("its server %s is one of this PC's PandorumLLM servers, and none of them is running" % name[:32])
            return None, None
        s = self.srv.get(key) or {}
        return key, s.get("vision") if s.get("model") else None

    def title_of(self, key, last=None):
        """A server's name wherever it is named - its card, Chat, Terminal, Payloads, Running now, Check servers, a "*"
        run's results: the model it has loaded now, by its file's name (model_title), so the name is never one given
        for another model (1.7). While no model is read: PandorumLLM's label, for this PC's servers; else the name it
        reports (the --alias it was started with); else its port, or last where no port may go (a result, an export).
        Its tag (model_tag) is the chip jobpacks use (1.8)."""
        s = self.srv.get(key) or {}
        if s.get("cloud"):                               # a cloud card: its name, else its model, never a port
            return (s.get("names") or [""])[0] or s.get("mid") or (last if last is not None else "a cloud model")
        t = model_title(s.get("model")) or (s.get("label") if s.get("slot") else "") or s.get("alias") or ""
        return t or (last if last is not None else "port %d" % s.get("port", 0))

    def other_name(self, key):
        """The name under a card's title (1.7): the --alias the server reports, else PandorumLLM's label, when it is
        neither the title nor PandorumLLM's id (a chip of its own). It may name a model the server loaded before."""
        s = self.srv.get(key) or {}
        title, slot = _same(self.title_of(key)), _same(s.get("slot") or "")
        for n in (s.get("alias") or "", s.get("label") or "" if s.get("slot") else ""):
            if n and _same(n) not in (title, slot) and _same(model_title(n)) != title:   # 1.9: nor the file's name
                return n
        return ""

    def nth(self, key):
        """A server's name while its model is not read (1.10): "server 3" for the third card on the page. It was
        "server" for the first such one and "server (2)" for the next, which read as the page's second server."""
        with self.lock:
            off = self.folded()
            keys = [k for k, s in sorted(self.srv.items(), key=lambda x: x[1].get("order", 0)) if k not in off or k == key]
            return "server %d" % (keys.index(key) + 1) if key in keys else "server"

    def star_name(self, j, r, key):
        """A "*" run's server name as it is sent (1.7): its card's title now, the model it has loaded, with (2),
        (3)... when another server of this job already carries that name. So a model loaded while a job runs gives
        the runs it answers a name of its own, never the name of the model before. Check servers keeps the names of
        its rows."""
        used = j.get("star_names")
        if used is None:                                  # the names its runs carry, each held by its server
            used = j["star_names"] = {}
            for x in j["runs"]:
                if x.get("star") and x.get("key") and x.get("server"):
                    used.setdefault(x["server"], x["key"])
        base = self.title_of(key, self.nth(key))
        name, k = base, 1
        while used.get(name, key) != key:
            k += 1
            name = "%s (%d)" % (base, k)
        used[name] = key
        r["server"] = name
        self._name_target(j, key, name)

    def _name_target(self, j, key, name):
        """The job's kept "*" server (its targets, and the ones the owner picked) by the name its runs carry now
        (1.10), so that a restart gives its runs the same names. Kept while a run that was sent carries the old one."""
        lists = [j.get("targets") or []] + list((j.get("picks") or {}).values())
        for t in [t for x in lists for t in x if isinstance(t, dict) and t.get("key") == key and t.get("server") != name]:
            if not any(r["key"] == key and r["server"] == t.get("server") and r["state"] != "queued" for r in j["runs"]):
                t["server"] = name

    def name_waiting(self, j):
        """A "*" job's runs not sent yet by their servers' titles now (1.10). A file dropped before a server's model was
        read gave its runs a name in its place (nth), which stood on the card until each was sent. A server that is
        down, or whose model is not read, changes no name."""
        names = {}
        for r in j["runs"]:
            key = r.get("key")
            if not r.get("star") or r["state"] != "queued" or not key or r.get("want"):
                continue
            if key not in names:
                s = self.srv.get(key) or {}
                names[key] = None
                if s.get("up") is True and s.get("model") and not s.get("cloud"):
                    self.star_name(j, r, key)
                    names[key] = r["server"]
            elif names[key]:
                r["server"] = names[key]

    def run_name(self, key, used):
        """The name a "*" run's result line and Check servers' row carry: the server's title, never its address or
        port (its number among the cards in its place: nth), with (2), (3)... for a second server of the same name."""
        base = self.title_of(key, self.nth(key))
        name, k = base, 1
        while name in used:
            k += 1
            name = "%s (%d)" % (base, k)
        used.add(name)
        return name

    def star(self):
        """The servers that are up now, for a jobpack's "*" and Check servers: (key, vision, the name its runs carry,
        its kind: a chat task goes to the text ones, a System One task to the decision ones). A cloud card only when
        it is ticked for Check servers: each of its checks is a paid request."""
        with self.lock:
            used, out = set(), []
            for key, s in sorted(self.srv.items(), key=lambda x: x[1].get("order", 0)):
                if s.get("up") is True and (not s.get("cloud") or s.get("check")):
                    out.append((key, s.get("vision") if s.get("model") else None, self.run_name(key, used),
                                self.kind_of(key)[0]))
            return out

    def is_cloud(self, key):
        return isinstance(key, str) and key.startswith("cloud:")

    def switch_of(self, key):
        """The owner's switch on a server's card: Text or Decision for the model it has loaded now, else Auto."""
        s = self.srv.get(key) or {}
        model = s.get("mid") if s.get("cloud") else s.get("model") or ""
        for e in reversed(self.cfg["kinds"]):
            if e["server"] == key and e["model"] == model:
                return e["kind"]
        return "auto"

    def kind_of(self, key):
        """A server's kind, Text or Decision, and the signal that decided it (the list above route_check): the owner's
        switch first, then a request's answer, then its /props, then POST /v1/systemone's answer; a cloud model by
        its provider's list. Nothing either way is Text, as every server was before 1.5."""
        s = self.srv.get(key) or {}
        sw = self.switch_of(key)
        if sw != "auto":
            return sw, "set"
        ev = s.get("ev") or {}
        if ev.get("runtime"):
            return ev["runtime"], "runtime"
        if s.get("cloud"):
            return ("decision" if s.get("decides") else "text"), "list"
        if ev.get("props"):
            return "decision", "props"
        if ev.get("route"):
            return ev["route"], "route"
        return "text", "none"

    def kind_known(self, key):
        """Whether a server's kind rests on a signal for the model it has loaded now (or on the owner's switch)."""
        s = self.srv.get(key) or {}
        k, by = self.kind_of(key)
        if by in ("set", "list"):
            return True
        return bool(s.get("up") and s.get("model") and (s.get("ev") or {}).get("model") == s.get("model") and by != "none")

    def kind_looked(self, key):
        """1.5.1: whether a server's kind has been looked for, for the model it has now (its /props read and, when that
        said nothing, POST /v1/systemone asked), or the owner's switch says it, or it is a cloud card (its provider's
        list). A job's run goes to a server only then, so a decision server is found before a chat run reaches it."""
        s = self.srv.get(key) or {}
        if s.get("cloud") or self.switch_of(key) != "auto":
            return True
        return bool(s.get("up") is True and s.get("looked") is not None and s.get("looked") == s.get("model"))

    def kind_note(self, key):
        """A kind as it changes, in the start log: which signal it was, never what /props held nor a path. A kind
        known now leaves that server out of every started job's "*" tasks of the other kind (drop_wrong)."""
        k, by = self.kind_of(key)
        s = self.srv.get(key) or {}
        if s.get("kind_said") != (k, by):
            s["kind_said"] = (k, by)                      # a job not started yet follows it (refresh_jobs)
            if by != "none":
                start_log("%s: a %s model (signal: %s)" % (self.title_of(key), k, KIND_WORDS[by]), "info")
            self.drop_wrong(key)

    def body_of(self, key, msgs, p):
        """A run's request for its server: a llama-server's, or a cloud model's (its model named, OpenAI's fields)."""
        s = self.srv.get(key) or {}
        if s.get("cloud"):
            return cloud_body(s["mid"], msgs, p, (self.providers.get(s.get("provider")) or {}).get("kind", "openai"))
        return body_for(msgs, p)

    def reresolve(self):
        """After a change of servers, or of a server's model or state (1.8): each queued run's name looked up again, so
        a run named for a model goes to a server that holds it now; one no server answers to waits, and says so, until
        a server loads that model (or comes back) or the job is stopped. A "*" run keeps the server it was given; a
        run that now goes to another kind of server (a cloud model, or a llama-server) gets that kind's request."""
        nk = self.name_keys()
        for j in self.jobs.values():
            moved = False
            for r in j["runs"]:
                if r["state"] != "queued" or r.get("want"):      # one waiting for a server of its kind: refresh_jobs
                    continue
                key = r["key"] if r.get("star") else self.lookup(nk, r["server"])
                if r.get("star") and key and key not in self.srv and self.is_cloud(key):
                    key = None                       # a "*" run's cloud card removed: it waits, as a named one does
                if r["kind"] == "chat" and (key != r["key"] or (key and self.is_cloud(key) != bool((r.get("body") or {}).get("model")))):
                    if key and r["messages"] is not None and r["params"] is not None:
                        r["body"], moved = self.body_of(key, r["messages"], r["params"]), True
                if not r.get("star") or not key:
                    hold = "" if key else _wait_words(r["server"])
                    moved = moved or (r["key"], r["hold"]) != (key, hold)
                    r["key"], r["hold"] = key, hold
            if moved:
                self.touch(j)

    def down_words(self, key, e, timeout):
        """Why a server does not answer, for its card only (results never hold an address): Windows reports a port
        nothing listens on only after about 2 s."""
        s = self.srv.get(key) or {}
        at, local = key, s.get("host") in ("localhost", "127.0.0.1", "::1")
        refused = isinstance(e, ConnectionRefusedError) or isinstance(getattr(e, "reason", None), ConnectionRefusedError)
        if refused and local:
            return "nothing listens at %s on this PC" % at
        if refused:
            return ("nothing answers at %s - PandorumLLM on that PC opens a server's port to this PC when this PC is "
                    "its Remote PC (Proxy Setup, PC IP Addresses) and the server is running" % at)
        if isinstance(e, (socket.timeout, TimeoutError)) or "timed out" in str(e):
            return "%s did not answer within %d s%s" % (at, timeout, "" if local else " - is that PC on, and the address right?")
        if isinstance(e, HTTPStatus):
            return "it answers %d to a look at it" % e.code
        return "it does not answer as a llama-server: " + said(e, 120)

    def probe(self, key):
        """One look at a server: up, its slot, the game's use of it; its model and context when it comes up and now and
        then - a server restarted may hold another model."""
        with self.lock:
            s = self.srv.get(key)
            if s is None or s["probing"] or s.get("cloud"):          # a cloud card is never looked at: no request
                return
            s["probing"] = True
        try:
            self._probe(key, s)
        except Exception as e:                       # never the monitor's end: the card says what went wrong
            with self.lock:
                s.update(up=False, busy=None, error="its answer did not read: " + said(e, 120))
                self.reresolve()
        finally:
            s["probing"] = False

    def _renamed(self, s, was):
        """1.8: a server's model or state changed since was ((up, model)): the names it answers to changed with it, so
        each queued run's server is looked up again (reresolve). Called with the lock held."""
        if (s.get("up") is True, s.get("model") or "") != was:
            self.reresolve()

    def _probe(self, key, s):
        was = (s.get("up") is True, s.get("model") or "")
        try:
            slots = _get_json(s["host"], s["port"], "/slots", PROBE_S)
            busy, slots_ok, why = _busy_of(slots), True, ""
        except HTTPStatus as e:
            busy, slots_ok = None, False
            why = "it answers no /slots (%d): its use by the game cannot be seen, so nothing is sent" % e.code
        except NET_ERRORS as e:
            with self.lock:
                s.update(up=False, busy=None, error=self.down_words(key, e, PROBE_S), model="", alias="", info_at=0,
                         looked=None)
                self._renamed(s, was)
            return
        now = time.time()
        due = now - s["info_at"] > 30 or not s["up"] or not s["model"] or s.get("redetect")
        if not due:                                   # 1.7: its model at every look, so its card names a model
            try:                                      # loaded without a restart at its next look, not 30 s on
                m = read_model(s["host"], s["port"], PROBE_S)
                due = bool(m) and m != s.get("model")
                if due:
                    with self.lock:
                        s["redetect"] = True          # its kind, vision and context looked at again too
            except NET_ERRORS:
                pass
        if due:
            try:
                info = read_info(s["host"], s["port"], PROBE_S)
                with self.lock:
                    s.update(model=info["model"], alias=info["alias"], n_ctx=info["n_ctx"], slots=info["slots"],
                             vision=info["vision"], info_at=now)
                    ev = s["ev"] if s["ev"].get("model") == info["model"] else {"model": info["model"]}
                    ev["props"] = info["decision"]
                    again = "route" not in ev or not s["up"] or s.pop("redetect", False)
                if again and not ev["props"]:             # the active look, only when /props said nothing
                    ev["route"] = route_check(s["host"], s["port"], PROBE_S)
                with self.lock:
                    s["ev"] = ev
            except NET_ERRORS:
                pass
            with self.lock:                               # looked for, for the model it has now (kind_looked)
                s["looked"] = s.get("model") or ""
                s["looks"] = s.get("looks", 0) + 1
                s.pop("redetect", None)
        with self.lock:
            if busy and not s["inflight"] and now - s["ours_end"] > 3:     # a request the runner did not send
                s["game_seen"] = now
            s.update(up=True, busy=busy, slots_ok=slots_ok, error=why, down=False if slots_ok else s["down"])
            self.kind_note(key)
            self._renamed(s, was)
            self.wake.notify_all()

    def monitor(self):
        n = 0
        while not self.stop:
            try:
                if n % 5 == 0:
                    self.sync_servers()                    # PandorumLLM's servers, read again every 10 s
            except Exception as e:
                start_log("the server list did not read: %s" % said(e, 120))
            ts = [threading.Thread(target=self.probe, args=(k,), daemon=True) for k in list(self.srv)
                  if not self.is_cloud(k)]
            for t in ts:
                t.start()
            for t in ts:
                t.join(PROBE_S * 3 + 2)
            try:
                self.refresh_jobs()                        # kinds found since a file was dropped; tasks waiting for a kind
            except Exception as e:
                start_log("the jobs' servers did not refresh: %s" % said(e, 120))
            try:
                self.log_servers()
            except Exception as e:
                LOG.fault("server", "the servers' lines did not write", e)
            n += 1
            for _ in range(int(TICK_S * 10)):
                if self.stop:
                    return
                time.sleep(0.1)

    def log_servers(self):
        """The running log's lines on the servers (1.10): each card as it changes - there, up or down and why, the
        model it has loaded, its kind, its slots, what holds its queue - and, every LOG_BEAT_S while a job runs, how
        far it is and what each server has left."""
        with self.lock:
            now, lines = {}, []
            for key, s in sorted(self.srv.items(), key=lambda x: x[1].get("order", 0)):
                hold = re.sub(r" until .*", "", self.gate(key))
                now[key] = {"up": s.get("up"), "model": s.get("model") or s.get("mid") or "", "kind": self.kind_of(key)[0],
                            "vision": bool(s.get("vision")), "hold": hold, "why": said(s.get("error") or "", 160)}
                was, x = self.logged.get(key), now[key]
                name = "%s%s" % (self.nth(key), " (cloud)" if s.get("cloud") else "")
                if was is None:
                    lines.append("%s is on the page" % name)
                    was = {}
                if was.get("up") != x["up"] and x["up"] is not None:
                    lines.append("%s is %s" % (name, "up" if x["up"] else "down" + (": " + x["why"] if x["why"] else "")))
                if was.get("model", "") != x["model"]:
                    lines.append("%s has %s loaded%s" % (name, x["model"] or "no model it names",
                                                         " (before: %s)" % was["model"] if was.get("model") else ""))
                if x["model"] and (was.get("kind"), was.get("vision")) != (x["kind"], x["vision"]):
                    lines.append("%s is a %s model%s" % (name, x["kind"], ", reads pictures" if x["vision"] else ""))
                if was.get("hold", "") != x["hold"] and x["hold"] != "down":
                    lines.append("%s: %s" % (name, "its queue waits: " + x["hold"] if x["hold"] else "its queue goes on"))
            lines += ["%s left the page" % (self.logged[k].get("model") or "a server") for k in self.logged if k not in now]
            self.logged = now
            beats, line = [], self.line()
            if line and time.monotonic() - self.beat >= LOG_BEAT_S:
                self.beat = time.monotonic()
                for run in line:
                    c, left = self.counts(run), {}
                    for r in run["runs"]:
                        if r["state"] in ("queued", "running"):
                            left[r["server"] or "no server yet"] = left.get(r["server"] or "no server yet", 0) + 1
                    beats.append("%s: %d done, %d failed, %d running, %d queued; left: %s" % (
                        run["title"], c["done"], c["failed"], c["running"], c["queued"],
                        ", ".join("%s %d" % x for x in sorted(left.items())) or "nothing"))
        for x in lines:
            LOG("server", x)
        for x in beats:
            LOG("job", x)

    def game_until(self, key):
        """Until when a server the game used waits: its last sight busy and the minutes set - so a change of the
        minutes counts at once, and 0 turns it off."""
        s, m = self.srv[key], self.cfg["autopause_min"]
        return s["game_seen"] + 60 * m if m > 0 and s["game_seen"] else 0

    def gate(self, key):
        """Why a server's queue (its chat and its jobs) waits now, or "". A cloud card's: Pause while I play, its key
        and the session's caps alone - the busy and auto-pause checks are for the game's own servers."""
        s = self.srv[key]
        if self.play_pause:
            return "paused while you play"
        if s.get("cloud"):
            if s.get("provider") in self.key_bad:
                return "its key does not read on this Windows account: set it again in Settings"
            if not s.get("up"):
                return "its provider has no key"
            return self.cap_wait()
        if self.game_until(key) > time.time():
            return "the game used it: waits until %s" % time.strftime("%H:%M", time.localtime(self.game_until(key)))
        if s["slots_ok"] is False:
            return "no /slots"
        if s["up"] is not True or s["down"]:
            return "down"
        return ""

    # -- a server's next request: a chat message first, then the runs of the jobs that run, then those of the queue
    def pick(self, key):
        """A server's next request, or None. A run of a job still in the queue (1.13) is one only when no job that
        runs has one left for this server; the job starts as that run does (job_begin)."""
        best = None
        for c in self.chats.values():
            if c["key"] == key and c["msgs"] and c["msgs"][-1]["state"] == "waiting":
                if best is None or c["msgs"][-1]["queued"] < best["msgs"][-1]["queued"]:
                    best = c
        if best is not None:
            return ("chat", best, best["msgs"][-1])
        if not self.kind_looked(key):                     # 1.5.1: its kind is looked for before a job's run goes
            return None
        for j in self.line() + self.next_jobs():
            for r in j["runs"]:
                if r["state"] == "queued" and r["key"] == key and not r["hold"] and not self.wrong_star(r):
                    return ("job", j, r)
        return None

    def wrong_star(self, r):
        """A "*" task (not the owner's pick) whose server is known now to be of the other kind: it leaves its job
        (drop_wrong) and is never sent."""
        return bool(r.get("star") and not r.get("picked") and r["key"] and self.kind_known(r["key"])
                    and self.kind_of(r["key"])[0] != KIND_OF_TASK[r["kind"]])

    def worker(self, key):
        while not self.stop:
            task = None
            try:
                with self.lock:
                    if key not in self.srv:
                        return
                    task = self.pick(key)
                    why = self.gate(key) if task else "idle"
                    if why:
                        self.wake.wait(1.0)
                        continue
                    s = self.srv[key]
                try:                                        # the busy check before every request
                    busy = _busy_of(_get_json(s["host"], s["port"], "/slots", PROBE_S))
                except NET_ERRORS:
                    with self.lock:
                        s.update(down=True)
                    time.sleep(0.5)
                    continue
                if busy:                                     # someone else's request: the queue waits, nothing fails
                    with self.lock:
                        s["busy"] = True
                        if time.time() - s["ours_end"] > 3:  # not the tail of the runner's own last request
                            s["game_seen"] = time.time()
                    time.sleep(BUSY_S)
                    continue
                try:                                         # 1.7: the model it has now, read before every request
                    model = read_model(s["host"], s["port"], PROBE_S)
                except NET_ERRORS:
                    with self.lock:
                        s.update(down=True)
                    time.sleep(0.5)
                    continue
                if model and model != s.get("model"):         # another model since its last look: looked at again
                    with self.lock:                          # (kind, vision, context), then the queue is picked again
                        s["redetect"] = True
                    self.probe(key)
                    time.sleep(0.2)
                    continue
                with self.lock:
                    now = self.pick(key)
                    if not (now and now[0] == task[0] and now[1] is task[1] and now[2] is task[2]) or self.gate(key):
                        continue
                    if task[0] == "chat":
                        ok = self.chat_begin(key, task[1], task[2])
                    else:
                        ok = self.job_begin(key, task[1], task[2])
                    if not ok:
                        continue
                    s["inflight"] = True
                try:
                    if task[0] == "chat":
                        self.chat_execute(key, task[1], task[2])
                    else:
                        self.execute(key, task[1], task[2])
                finally:
                    with self.lock:
                        s.update(inflight=False, ours_end=time.time(), live=None)
                        if task[0] == "job":
                            self.runlog_end(task[2])
                            self.touch(task[1])
                            self.feed_ver += 1
                            self.finish_check(task[1])
                        self.wake.notify_all()
            except Exception as e:                          # a fault of any kind never ends the worker
                start_log("a server's worker met %s: %s" % (type(e).__name__, said(e, 120)))
                LOG.fault("run", "a server's worker", e)
                try:
                    with self.lock:
                        if task and task[0] == "job" and task[2]["state"] == "running":
                            r = task[2]                     # back in the queue; six faults and it fails, as any
                            if r["attempts"] >= 6:
                                self.done(task[1], r, False, "it met an internal fault: " + type(e).__name__, time.time())
                            else:
                                r["state"], r["hold"] = "queued", ""
                        if task and task[0] == "chat" and task[2]["state"] in ("waiting", "streaming"):
                            self._chat_end(task[1], task[2], "failed", "it met an internal fault: " + type(e).__name__)
                        if task and task[0] == "job":
                            self.finish_check(task[1])
                except Exception:
                    pass
                time.sleep(1)

    # -- cloud lanes: a provider's concurrency (2 by default), taking its models' chat first, then their jobs' runs
    def cap_wait(self, j=None):
        """Why cloud requests wait at a cap now, or "": this session's (its requests, and the money its providers
        reported), and for a job's runs that job's own - a jobpack's, or a press of Check servers. 0 is no cap."""
        sp, c = self.cfg["spend"], self.spend
        if sp["session_requests"] and c["requests"] >= sp["session_requests"]:
            return "this session's cap of %d cloud requests is reached" % sp["session_requests"]
        if sp["session_usd"] and c["usd"] >= sp["session_usd"]:
            return "this session's cap of %s in reported costs is reached" % usd(sp["session_usd"])
        if j is not None:
            if sp["job_requests"] and j["cloud"]["requests"] >= sp["job_requests"]:
                return "its cap of %d cloud requests is reached" % sp["job_requests"]
            if sp["job_usd"] and j["cloud"]["usd"] >= sp["job_usd"]:
                return "its cap of %s in reported costs is reached" % usd(sp["job_usd"])
        return ""

    def pick_cloud(self, pid):
        """A provider's next request: a waiting chat message to one of its cloud models first, then the next run of a
        running job the owner let go to the cloud - each under the caps, and none before its time to go again. Then the
        queue's (1.13), once no job that runs has a run left for this provider: one whose requests wait (at a cap, for
        a go-ahead, or a moment after a fault) keeps its turn."""
        keys = {k for k, s in self.srv.items() if s.get("cloud") and s.get("provider") == pid and s.get("up")}
        if not keys or pid in self.key_bad or self.cap_wait():
            return None
        now, best = time.time(), None
        for c in self.chats.values():
            m = c["msgs"][-1] if c["msgs"] else None
            if c["key"] in keys and m and m["state"] == "waiting" and m.get("not_before", 0) <= now:
                if best is None or m["queued"] < best["msgs"][-1]["queued"]:
                    best = c
        if best is not None:
            return ("chat", best, best["msgs"][-1])
        def left(j):
            return [r for r in j["runs"] if r["state"] == "queued" and r["key"] in keys and not r["hold"]
                    and not self.wrong_star(r)]
        keep = False
        for j in self.line():
            rs = left(j)
            if j["cloud"]["allowed"] and not self.cap_wait(j):
                r = next((r for r in rs if r.get("not_before", 0) <= now), None)
                if r is not None:
                    return ("job", j, r)
            keep = keep or bool(rs and j.get("kind") != "check")
        for j in [] if keep else self.next_jobs():
            rs = left(j)
            if rs and not self.cap_wait(j):
                return ("job", j, rs[0])
        return None

    def count_cloud(self, pid, j=None, n=1):
        """A cloud request counted as it is about to go, for this session, its provider and its job (n=-1: one that
        was never sent after all)."""
        by = self.spend["by"].setdefault(pid, {"requests": 0, "usd": 0.0, "costed": 0})
        for d in (self.spend, by, j["cloud"] if j is not None else None):
            if d is not None:
                d["requests"] = max(0, d["requests"] + n)

    def count_cost(self, pid, cost, j=None):
        """A cost a provider reported for a request, counted against the caps: never one guessed."""
        by = self.spend["by"].setdefault(pid, {"requests": 0, "usd": 0.0, "costed": 0})
        for d in (self.spend, by, j["cloud"] if j is not None else None):
            if d is not None:
                d["usd"] = round(d["usd"] + cost, 9)
                d["costed"] += 1

    def cloud_worker(self, pid, n):
        """One of a provider's lanes. No busy check and no auto-pause (the game's own servers' rules); Pause while I
        play holds what has not started; a lane past the provider's concurrency, or of a provider removed, ends."""
        lane = "%s#%d" % (pid, n)
        while not self.stop:
            task = None
            try:
                with self.lock:
                    p = self.providers.get(pid)
                    if p is None or n >= p["concurrency"]:
                        return
                    task = None if self.play_pause else self.pick_cloud(pid)
                    if task is None:
                        self.wake.wait(1.0)
                        continue
                    kind, obj, item = task
                    if kind == "chat":
                        ok = self.chat_begin(obj["key"], obj, item, lane)
                    else:
                        ok = self.job_begin(item["key"], obj, item)
                    if not ok:
                        continue
                    self.count_cloud(pid, obj if kind == "job" else None)
                try:
                    if kind == "chat":
                        self.chat_execute(obj["key"], obj, item, lane)
                    else:
                        self.execute_cloud(lane, obj, item)
                finally:
                    with self.lock:
                        self.lives.pop(lane, None)
                        if kind == "job":
                            self.runlog_end(item)
                            self.touch(obj)
                            self.feed_ver += 1
                            self.finish_check(obj)
                        self.wake.notify_all()
            except Exception as e:                          # a fault of any kind never ends the lane
                start_log("a cloud provider's lane met %s: %s" % (type(e).__name__, said(e, 120)))
                LOG.fault("run", "a cloud provider's lane", e)
                try:
                    with self.lock:
                        if task and task[0] == "job" and task[2]["state"] == "running":
                            r = task[2]
                            if r["attempts"] >= CLOUD_TRIES:
                                self.done(task[1], r, False, "it met an internal fault: " + type(e).__name__, time.time())
                            else:
                                r["state"], r["hold"] = "queued", ""
                        if task and task[0] == "chat" and task[2]["state"] in ("waiting", "streaming"):
                            self._chat_end(task[1], task[2], "failed", "it met an internal fault: " + type(e).__name__)
                        if task and task[0] == "job":
                            self.finish_check(task[1])
                except Exception:
                    pass
                time.sleep(1)

    def job_begin(self, key, j, r):
        if j.get("queue") and r["state"] == "queued":     # 1.13: a server free before the others takes the next job
            self.turn(j, "its turn: started on %s, which has nothing left to do in the jobs before it"
                      % self.title_of(key, r["server"] or "a server"))
        if r["state"] != "queued" or j["state"] != "running":
            return False
        if self.cannot(key, r):                           # its server answered so already: skipped, never sent
            self.done(j, r, False, WRONG_SERVER[r["kind"]], time.time(), skipped=True)
            self.runlog_add(j, r)
            self.touch(j)
            self.finish_check(j)
            return False
        if r["images"] and self.srv[key].get("vision") is False:
            self.done(j, r, False, "its server's model takes no images", time.time())
            self.runlog_add(j, r)
            self.touch(j)
            self.finish_check(j)
            return False
        r["state"] = "running"
        r["attempts"] += 1
        r["started"] = time.time()
        r.pop("note", None)
        s = self.srv[key]                                 # 1.7: the model it is sent to, read just before (worker)
        r["sent_model"] = (s.get("mid") if s.get("cloud") else s.get("model")) or ""
        if r.get("star") and j.get("kind") != "check":
            self.star_name(j, r, key)
        self.touch(j)
        self.feed_add(j, r)
        self.runlog_add(j, r)
        return True

    # -- Running now (1.5.1): a log of recent runs, kept in memory only and never written anywhere
    def runlog_add(self, j, r):
        """A run's line as it starts (or as it ends without being sent): its server by the name its card shows, its
        job, item, kind and time. While it runs the page streams its reply from live(); once it has ended the reply
        stands under it (1.12). No address and no prompt."""
        self.runlog_n += 1
        self.runlog_v += 1
        e = {"n": self.runlog_n, "v": self.runlog_v, "at": r.get("started") or time.time(), "job": j["id"],
             "jname": j["title"], "item": r["item"], "id": r["id"], "run": r["run"], "kind": r.get("kind") or "chat",
             "server": self.title_of(r["key"], r["server"] or "a server") if r["key"] else (r["server"] or "a server"),
             "cloud": self.is_cloud(r["key"]), "state": r["state"], "why": "", "total": None, "tps": None,
             "end": None, "read": None, "wrote": None, "ptps": None, "cached": None, "of": None, "text": "", "cut": False}
        self.runlog.append(e)
        self.runlog_r[e["n"]] = r
        for x in self.runlog[:-RUNLOG_MAX]:
            self.runlog_r.pop(x["n"], None)
        del self.runlog[:-RUNLOG_MAX]
        if r["state"] == "running":
            LOG("run", "%s: %s#%d sent to %s, %s%s%s, try %d" % (
                e["jname"], r["id"], r["run"], self.nth(r["key"]) if not e["cloud"] else "the cloud", r["server"],
                " (%s)" % r["sent_model"] if r.get("sent_model") and not r["sent_model"].startswith(r["server"]) else "",
                ", a decision task" if e["kind"] == "systemone" else "", r["attempts"]))
        r["logn"] = e["n"]
        if r["state"] != "running":
            self.runlog_end(r)

    def runlog_end(self, r):
        """A run's line once its request has ended: done, failed and why, skipped and why, or back in the queue."""
        n = r.get("logn")
        e = next((x for x in reversed(self.runlog) if x["n"] == n), None) if n else None
        if e is None:
            return
        res = r.get("res") or {}
        e["state"] = r["state"] if r["state"] != "running" else "running"
        if r["state"] == "queued":
            e["state"] = "again"
            e["why"] = said(r.get("note") or ("back in the queue: paused while you play" if self.play_pause else
                                               "back in the queue"), 200)
        elif r["state"] in ("failed", "skipped"):
            e["why"] = said(r["error"] or r["state"], 200)
        if r["state"] in ("done", "failed"):
            e["total"] = res.get("total_s") if isinstance(res.get("total_s"), (int, float)) else None
            tps = (res.get("timings") or {}).get("predicted_per_second", res.get("tokens_per_s"))
            e["tps"] = round(tps, 1) if isinstance(tps, (int, float)) and not isinstance(tps, bool) else None
            self.runlog_reply(e, r, res)
        e["end"] = time.time()
        self.runlog_v += 1
        e["v"] = self.runlog_v
        self.run_words(e, r, res)

    @staticmethod
    def runlog_reply(e, r, res):
        """What a run's line shows of its answer (1.12): the tokens its server read anew and wrote, how fast it read,
        how many it had kept from the prompt before, and the reply (a decision task's answers) on one line. The kept
        ones are the prompt's less those read, so they are known only where the server reported both."""
        use, t = res.get("usage") or {}, res.get("timings") or {}
        whole, anew = use.get("prompt_tokens"), t.get("prompt_n")
        e["read"] = anew if _int(anew, 0, 1 << 40) else whole if _int(whole, 0, 1 << 40) else None
        e["wrote"] = use.get("completion_tokens") if _int(use.get("completion_tokens"), 0, 1 << 40) else None
        fast = t.get("prompt_per_second")
        e["ptps"] = round(fast) if isinstance(fast, (int, float)) and not isinstance(fast, bool) and 0 <= fast < 1e9 else None
        if _int(whole, 1, 1 << 40) and _int(anew, 0, whole) and _int(use.get("total_tokens"), 1, 1 << 40):
            e["cached"], e["of"] = whole - anew, whole
        text = so_words(res.get("answers")) if r.get("kind") == "systemone" else res.get("reply") or ""
        text = " ".join(text[:RUNLOG_TEXT * 2].split())
        e["text"], e["cut"] = text[:RUNLOG_TEXT], len(text) > RUNLOG_TEXT

    def run_words(self, e, r, res):
        """The running log's line for a run that ended: how, how long, how much it read and wrote, and why it failed."""
        use, bits = res.get("usage") or {}, []
        if r["state"] in ("done", "failed"):
            for k, word in (("first_token_s", "first token %.2f s"), ("total_s", "whole %.2f s")):
                if isinstance(res.get(k), (int, float)):
                    bits.append(word % res[k])
            for k, word in (("prompt_tokens", "%d tokens in"), ("completion_tokens", "%d out")):
                if _int(use.get(k), 0, 1 << 40):
                    bits.append(word % use[k])
            if e["tps"] is not None:
                bits.append("%.1f a second" % e["tps"])
            if isinstance(res.get("finish_reason"), str):
                bits.append("ended by " + said(res["finish_reason"], 40))
        word = {"again": "back in the queue"}.get(e["state"], e["state"])
        LOG("run", "%s: %s#%d %s on %s%s%s" % (e["jname"], r["id"], r["run"], word, r["server"] or "no server",
                                              ", " + ", ".join(bits) if bits else "",
                                              ": " + e["why"] if e["why"] and e["state"] != "again" else ""),
            "warn" if e["state"] == "failed" else "info")

    def runlog_view(self, since):
        """Running now's lines changed since the page's last read (all of them for since 0), the oldest kept, and the
        version now."""
        return {"log": [dict(e) for e in self.runlog if e["v"] > since], "first": self.runlog[0]["n"] if self.runlog else
                self.runlog_n + 1, "v": self.runlog_v}

    def runlog_run(self, n):
        """The job and the row of a line's run (1.12): its payloads open from the line, as from the job's table."""
        with self.lock:
            e = next((x for x in self.runlog if x["n"] == n), None)
            if not e:                                           # a page that is read further up still shows it (1.12.1)
                raise Bad("that run is no longer among the last 2,000; its jobpack's Items table still has it")
            j, r = self.jobs.get(e["job"]), self.runlog_r.get(n)
            i = next((i for i, x in enumerate(j["runs"]) if x is r), None) if j else None
            if i is None:
                raise Bad("that run has left its jobpack")
            return {"id": j["id"], "n": i}

    def feed_add(self, j, r):
        """A row in the Payloads tab: each request as it starts, its outcome once it ends (the same run's row)."""
        key = (j["id"], j["runs"].index(r))
        if not self.feed or self.feed[-1] != key:
            self.feed = [k for k in self.feed if k != key] + [key]
            del self.feed[:-FEED_MAX]
        self.feed_ver += 1

    def cannot(self, key, r):
        """Whether a server's own answer to a request (the runtime signal, for the model it has now) says it cannot
        take a task of this kind, and the owner's switch does not say otherwise."""
        s = self.srv.get(key) or {}
        ev, model = s.get("ev") or {}, s.get("mid") if s.get("cloud") else s.get("model")
        return bool(ev.get("runtime") and ev.get("model") == model and ev["runtime"] != KIND_OF_TASK[r["kind"]]
                    and self.switch_of(key) == "auto")

    def mark(self, key, kind):
        """A request's answer said what a server is (the "runtime" signal): a chat request answered with a decision
        model's error, or a System One request answered "not a decision model". It holds until the server loads
        another model. In every started job, its "*" tasks of the other kind leave that server's share at once
        (drop_wrong: not sent, not counted); each other queued task of that kind for it (a server its file names, or
        the owner's pick) is skipped with the reason - never failed, and never sent."""
        s = self.srv.get(key)
        if s is None:
            return
        model = s.get("mid") if s.get("cloud") else s.get("model")
        ev = dict(s.get("ev") or {}) if (s.get("ev") or {}).get("model") == model else {"model": model}
        ev["runtime"] = kind
        s["ev"] = ev
        self.kind_note(key)
        self.drop_wrong(key)
        task = "chat" if kind == "decision" else "systemone"
        for j in self.jobs.values():
            n = 0
            for r in j["runs"]:
                if r["state"] == "queued" and r["key"] == key and r["kind"] == task and not self.editable(j):
                    r["state"], r["error"], r["hold"] = "skipped", WRONG_SERVER[task], ""
                    r.pop("not_before", None)
                    n += 1
            if n:
                self.log(j, "%d %s task%s on %s skipped: %s" % (n, TASK_WORD[task], "" if n == 1 else "s",
                                                                 self.title_of(key, "a server"), WRONG_SERVER[task]))
                self.touch(j)
                self.finish_check(j)

    def so_model(self, key):
        """The model a System One request names: a cloud card's model id; a server's --alias, else its model file's name
        (a llama-server serves the one model it loaded), never a path."""
        s = self.srv.get(key) or {}
        return s.get("mid") if s.get("cloud") else (s.get("alias") or s.get("model") or "default")

    def execute(self, key, j, r):
        if r["kind"] == "systemone":
            return self.execute_so(key, j, r)
        t0 = time.time()
        timeout = self.cfg["caps"]["timeout_s"]
        s = self.srv[key]
        live = {"job": j["id"], "id": r["id"], "run": r["run"], "text": "", "reasoning": "", "tokens": 0, "t0": t0,
                "first": None}
        up = Upstream(s["host"], s["port"], r["body"], timeout)
        with self.lock:
            s["live"], s["up_req"] = live, up
            r["upstream"] = up
            if self.play_pause:
                up.cut("pause")
            if r.get("abort"):
                up.cut("cancel")

        def on_delta(c, rc):
            if c:
                live["text"] = (live["text"] + c)[-6000:]
            if rc:
                live["reasoning"] = (live["reasoning"] + rc)[-3000:]
            if live["first"] is None:
                live["first"] = time.time()
            live["tokens"] += 1
        try:
            kind, x = up.run(on_delta)
        finally:
            with self.lock:
                r.pop("upstream", None)
                s.pop("up_req", None)
        if kind == "ok":
            x["first_token_s"] = round(up.first - t0, 3) if up.first else None
            return self.done(j, r, True, "", t0, res=x)
        if kind == "cut":
            if x == "cancel":
                return self.done(j, r, False, "cancelled", t0, skipped=True)
            if x in ("pause", "quit"):                       # back in the queue, the attempt not counted
                with self.lock:
                    r["state"] = "queued"
                    r["attempts"] = max(0, r["attempts"] - 1)
                    if x == "pause":
                        self.log(j, "%s#%d %s back in the queue: paused while you play" % (r["id"], r["run"], r["server"]))
                return None
            return self.done(j, r, False, "stopped at %d s" % timeout, t0)
        if kind in ("stopped", "toolarge"):                  # the request was sent: never sent again
            return self.done(j, r, False, outcome_words(kind, x, timeout), t0)
        if kind in ("http", "error") and decision_error(x[1] if kind == "http" else x):
            with self.lock:                               # a decision model: this and its other chat tasks skipped
                self.mark(key, "decision")
            return self.done(j, r, False, WRONG_SERVER["chat"], t0, skipped=True)
        if kind == "http":
            code, msg = x
            if code >= 500 and r["attempts"] < 4:
                return self.again(key, j, r, "the server said %d" % code, None)
            return self.done(j, r, False, "the server said %d%s" % (code, ": " + msg if msg else ""), t0)
        if kind == "error":
            return self.done(j, r, False, "the server said: " + x, t0)
        return self.again(key, j, r, outcome_words(kind, x, timeout), kind)

    def execute_so(self, key, j, r):
        """A job's System One task on a decision server: POST /v1/systemone with the server's model, the state and the
        questions; its answers saved as they came, with the time it took. The queue's rules as for a chat task: a
        network fault or a 5xx goes again, Pause while I play puts it back, Stop cancels it; a text server's "not a
        decision model" skips it and that server's other decision tasks."""
        t0 = time.time()
        timeout = self.cfg["caps"]["timeout_s"]
        s = self.srv[key]
        body = so_body(self.so_model(key), r["so"]["state"], r["so"]["questions"])
        live = {"job": j["id"], "id": r["id"], "run": r["run"], "text": "", "reasoning": "", "tokens": 0, "t0": t0,
                "first": None, "so": len(r["so"]["questions"])}
        up = SystemOneUpstream(s["host"], s["port"], body, timeout)
        with self.lock:
            r["body"] = body
            s["live"], s["up_req"] = live, up
            r["upstream"] = up
            if self.play_pause:
                up.cut("pause")
            if r.get("abort"):
                up.cut("cancel")
        try:
            kind, x = up.run(lambda c, rc: None)
        finally:
            with self.lock:
                r.pop("upstream", None)
                s.pop("up_req", None)
        if kind == "ok":
            return self.so_done(j, r, x, t0)
        if kind == "cut":
            if x == "cancel":
                return self.done(j, r, False, "cancelled", t0, skipped=True)
            if x in ("pause", "quit"):
                with self.lock:
                    r["state"] = "queued"
                    r["attempts"] = max(0, r["attempts"] - 1)
                    if x == "pause":
                        self.log(j, "%s#%d %s back in the queue: paused while you play" % (r["id"], r["run"], r["server"]))
                return None
            return self.done(j, r, False, "stopped at %d s" % timeout, t0)
        if kind in ("stopped", "toolarge"):
            return self.done(j, r, False, outcome_words(kind, x, timeout), t0)
        if (kind == "http" and x[0] in (404, 405, 501)) or (kind in ("http", "error") and not_decision_error(
                x[1] if kind == "http" else x)):          # no System One route, or "not a decision model": a text model,
            with self.lock:                               # so this and its other decision tasks are skipped
                self.mark(key, "text")
            return self.done(j, r, False, WRONG_SERVER["systemone"], t0, skipped=True)
        if kind == "http":
            code, msg = x
            if code >= 500 and r["attempts"] < 4:
                return self.again(key, j, r, "the server said %d" % code, None)
            return self.done(j, r, False, "the server said %d%s" % (code, ": " + msg if msg else ""), t0)
        if kind == "error":
            return self.done(j, r, False, "the server said: " + x, t0)
        return self.again(key, j, r, outcome_words(kind, x, timeout), kind)

    def so_done(self, j, r, x, t0):
        """A System One answer: done when every question asked has its answer (a refusal counts), else failed, naming
        the questions left without one; either way its answers are kept as they came."""
        missing = x.pop("missing", [])
        return self.done(j, r, not missing, "no answer came for %s" % ", ".join(missing[:8]) if missing else "", t0, res=x)

    def again(self, key, j, r, why, kind):
        """A network fault: the run is queued again after 2, 5 and 15 s; past that its server is down and its queue
        waits until it answers. A run that met six faults fails, so an item that drops a server cannot loop. why holds
        no address or port; the card's own words do."""
        with self.lock:
            if r["attempts"] >= 6:
                return self.done(j, r, False, "it met %d faults: %s" % (r["attempts"], why), time.time())
            r["state"] = "queued"
            r["note"] = "goes again: " + why
            self.log(j, "%s#%d %s tried again: %s" % (r["id"], r["run"], r["server"], why))
            if r["attempts"] > 3:
                s = self.srv.get(key)
                if s is not None:
                    s.update(down=True, error="%s: %s" % (key, why))
                return None
        end = time.time() + RETRY_S[min(r["attempts"], len(RETRY_S)) - 1]
        while time.time() < end and not self.stop:
            time.sleep(0.05)
        return None

    def execute_cloud(self, lane, j, r):
        """A job's run on a cloud model: its provider's key read for this one request, the request built for its
        model and streamed (time to first token, tokens per second from the usage), the usage and any cost the
        provider reports recorded. A 429 or 5xx answer, or a network fault, sends it again (again_cloud)."""
        t0 = time.time()
        timeout = self.cfg["caps"]["timeout_s"]
        with self.lock:
            s = self.srv.get(r["key"]) if r["key"] else None
            p = self.providers.get((s or {}).get("provider"))
            if s is None or p is None:                    # removed meanwhile: it waits, as any run whose server goes
                self.count_cloud(lane.split("#")[0], j, -1)
                r["state"], r["attempts"] = "queued", max(0, r["attempts"] - 1)
                return None
        try:
            key = KEYS.get(p["id"], p["host"])
        except Bad as e:                                  # nothing sent: its cards say why, and its runs wait
            with self.lock:
                self.key_bad.add(p["id"])
                for x in self.srv.values():
                    if x.get("provider") == p["id"]:
                        x.update(up=False, error="%s: %s" % (p["name"], e))
                self.count_cloud(p["id"], j, -1)
                r["state"], r["attempts"] = "queued", max(0, r["attempts"] - 1)
            return None
        so = r["kind"] == "systemone"                     # a cloud decision model, through the System One route
        if so:
            body = so_body(s["mid"], r["so"]["state"], r["so"]["questions"])
            up = CloudSystemOne(p, key, body, timeout)
        else:
            body = self.body_of(r["key"], r["messages"], r["params"])
            up = CloudUpstream(p, key, body, timeout)
        live = {"job": j["id"], "id": r["id"], "run": r["run"], "text": "", "reasoning": "", "tokens": 0, "t0": t0,
                "first": None, "key": r["key"]}
        if so:
            live["so"] = len(r["so"]["questions"])
        with self.lock:
            r["body"] = body
            r["upstream"], r["live"] = up, live
            self.lives[lane] = live
            self.flying.add(up)
            if r.get("abort"):
                up.cut("cancel")
            if self.stop:
                up.cut("quit")

        def on_delta(c, rc):
            if c:
                live["text"] = (live["text"] + c)[-6000:]
            if rc:
                live["reasoning"] = (live["reasoning"] + rc)[-3000:]
            if live["first"] is None:
                live["first"] = time.time()
            live["tokens"] += 1
        try:
            kind, x = up.run(on_delta)
        finally:
            with self.lock:
                r.pop("upstream", None)
                r.pop("live", None)
                self.flying.discard(up)
        name = p["name"]
        if kind == "ok" and so:
            with self.lock:
                if "cost_usd" in x:
                    self.count_cost(p["id"], x["cost_usd"], j)
                s["error"] = ""
            return self.so_done(j, r, x, t0)
        if kind in ("http", "error") and (not_decision_error if so else decision_error)(x[1] if kind == "http" else x):
            with self.lock:                               # the other kind of model: this task and its like skipped
                self.mark(r["key"], "text" if so else "decision")
            return self.done(j, r, False, WRONG_SERVER[r["kind"]], t0, skipped=True)
        if kind == "ok":
            x["first_token_s"] = round(up.first - t0, 3) if up.first else None
            ct = x["usage"].get("completion_tokens")
            if isinstance(ct, int) and ct > 0 and up.first:
                x["tokens_per_s"] = round(ct / max(time.time() - up.first, 1e-6), 1)
            with self.lock:
                if "cost_usd" in x:
                    self.count_cost(p["id"], x["cost_usd"], j)
                s["error"] = ""
            return self.done(j, r, True, "", t0, res=x)
        if kind == "cut":
            if x == "cancel":
                return self.done(j, r, False, "cancelled", t0, skipped=True)
            if x in ("pause", "quit"):                       # back in the queue, the attempt not counted
                with self.lock:
                    r["state"] = "queued"
                    r["attempts"] = max(0, r["attempts"] - 1)
                return None
            return self.done(j, r, False, "stopped at %d s" % timeout, t0)
        if kind in ("stopped", "toolarge"):                  # the request was sent: never sent again
            return self.done(j, r, False, outcome_words(kind, x, timeout), t0)
        if kind in ("blocked", "tls"):                       # nothing was sent, and nothing will be
            words = "%s: %s" % (name, outcome_words(kind, x, timeout))
            with self.lock:
                self.count_cloud(p["id"], j, -1)
                s["error"] = words
            return self.done(j, r, False, words, t0)
        if kind == "http":
            code, msg = x
            words = "%s said %d%s" % (name, code, ": " + msg if msg else "")
            if 300 <= code < 400:
                return self.done(j, r, False, "%s answered %d, a redirect, and LLM Jobrunner follows none: nothing "
                                              "more was sent" % (name, code), t0)
            if code == 429 or code >= 500:
                return self.again_cloud(j, r, words, up.retry_after, t0)
            if code in (401, 403):
                with self.lock:
                    s["error"] = "%s refused its key (%d)%s" % (name, code, ": " + msg if msg else "")
            return self.done(j, r, False, words, t0)
        if kind == "error":
            return self.done(j, r, False, "%s said: %s" % (name, x), t0)
        if kind in ("refused", "noanswer"):                  # it never reached the provider
            with self.lock:
                self.count_cloud(p["id"], j, -1)
        return self.again_cloud(j, r, outcome_words(kind, x, timeout), None, t0)

    def again_cloud(self, j, r, why, retry_after, t0):
        """A cloud request that met a 429 or 5xx answer, or a network fault: back in the queue, to go again after the
        provider's Retry-After or a short wait (2 s, then 5 s), so a lane is never held waiting; sent three times at
        most, then it fails with why. A wait the provider asks past RETRY_AFTER_MAX fails it at once."""
        with self.lock:
            if r["attempts"] >= CLOUD_TRIES:
                return self.done(j, r, False, "it was sent %d times: %s" % (r["attempts"], why), t0)
            w = retry_wait(retry_after, r["attempts"])
            if w is None:
                return self.done(j, r, False, "%s, and asks to wait more than %d s" % (why, RETRY_AFTER_MAX), t0)
            r["state"], r["not_before"] = "queued", time.time() + w
            r["note"] = "goes again in %d s: %s" % (math.ceil(w), why)
            self.log(j, "%s#%d %s goes again in %d s: %s" % (r["id"], r["run"], r["server"], math.ceil(w), why))
        return None

    def done(self, j, r, ok, err, t0, res=None, skipped=False):
        total = round(time.time() - t0, 3)
        with self.lock:
            r["state"] = "skipped" if skipped else ("done" if ok else "failed")
            r["error"] = err
            r.pop("not_before", None)
            r.pop("note", None)
            if skipped:
                return
            s = self.srv.get(r["key"]) or {}         # the model it was sent to, never one loaded since (1.7)
            r["res"] = dict(res or {}, total_s=total, model=r.get("sent_model") or s.get("model", ""))
            if s.get("cloud"):                            # a cloud item names its provider, by the owner's name
                r["res"]["provider"] = s.get("pname") or ""
            j.setdefault("fins", {})[r["key"]] = (time.time(), r)      # what each server ended last (newest_done)
            self.write_result(j, r)
            self.log(j, "%s#%d %s %s %.1fs" % (r["id"], r["run"], r["server"], "ok" if ok else "failed", total), False)
            if s.get("cloud"):
                self.save_state(j)                        # its cloud requests and costs, kept for a restart

    # -- files
    def log(self, j, line, both=True):
        """A line in the job's own run.log, and in the running log as well (both), where a run's end has a fuller one."""
        if both:
            LOG("job", "%s: %s" % (j["title"], line))
        try:
            with open(os.path.join(j["dir"], "run.log"), "a", encoding="utf-8", errors="replace") as fh:
                fh.write("%s %s\n" % (time.strftime("%Y-%m-%d %H:%M:%S"), line))
        except OSError:
            pass

    def result_line(self, r, with_messages, cache=None):
        res = r["res"] or {}
        if r.get("kind") == "systemone":                 # a decision task: its answers as they came, and its timing
            o = {"item": r["item"], "id": r["id"], "run": r["run"], "ok": r["state"] == "done", "kind": "systemone",
                 "server": r["server"], "model": res.get("model", ""), "answers": res.get("answers") or {},
                 "usage": res.get("usage") or {}, "total_s": res.get("total_s")}
            if res.get("provider"):
                o["provider"] = res["provider"]
                if _money(res.get("cost_usd")):
                    o["cost_usd"] = res["cost_usd"]
            if r["error"]:
                o["error"] = said(r["error"], 400)
            if with_messages and r.get("so"):
                o["state"], o["questions"] = r["so"]["state"], r["so"]["questions"]
            return o
        o = {"item": r["item"], "id": r["id"], "run": r["run"], "ok": r["state"] == "done", "kind": "chat", "server": r["server"],
             "model": res.get("model", ""), "reply": res.get("reply", ""), "finish_reason": res.get("finish_reason"),
             "usage": res.get("usage") or {}, "timings": res.get("timings") or {},
             "first_token_s": res.get("first_token_s"), "total_s": res.get("total_s"), "params": r["params"]}
        if res.get("reasoning"):
            o["reasoning"] = res["reasoning"]
        if res.get("provider"):                           # a cloud item: its provider by the owner's name for it
            o["provider"] = res["provider"]
            if isinstance(res.get("tokens_per_s"), (int, float)):
                o["tokens_per_s"] = res["tokens_per_s"]
            if _money(res.get("cost_usd")):              # only a cost the provider reported
                o["cost_usd"] = res["cost_usd"]
        if r["error"]:
            o["error"] = said(r["error"], 400)
        if with_messages and r["messages"] is not None:
            cache = {} if cache is None else cache            # a repeat's runs share their messages: described once
            k = id(r["messages"])
            if k not in cache:
                cache[k] = describe_images(r["messages"]) if r["images"] else r["messages"]
            o["messages"] = cache[k]
        return o

    def write_result(self, j, r):
        """Each result written as it arrives: results.jsonl for the zip, payloads.jsonl the request and the reply as
        sent and received, for the payload log."""
        try:
            line = jbytes(self.result_line(r, True))
            pay = jbytes({"item": r["item"], "id": r["id"], "run": r["run"], "server": r["server"], "at": time.time(),
                          "request": _short_images(r["body"]), "response": r["res"], "error": r["error"]})
            for f, s in (("results.jsonl", line), ("payloads.jsonl", pay)):
                with open(os.path.join(j["dir"], f), "ab") as fh:
                    fh.write(s + b"\n")
                    fh.flush()
                    os.fsync(fh.fileno())
        except Exception as e:
            j["warnings"].append("a result did not write: %s" % said(e, 120))

    def save_state(self, j):
        try:
            st = {k: j.get(k) for k in ("id", "name", "title", "file", "sha", "state", "removed", "created", "started",
                                        "ended", "description", "kind", "targets", "checked", "picks", "retried",
                                        "retry_words", "zipped")}
            st["off"] = [[r["item"], r["id"], r["run"], r["server"], r["key"], r["kind"], r["state"], r["error"]]
                         for r in j["runs"] if r.get("off") and r["state"] in ("done", "failed", "skipped")]
            st["cloud"] = {k: j["cloud"][k] for k in ("requests", "usd", "costed")}    # never the go-ahead: asked again
            st["names"] = {r["server"]: r["key"] for r in j["runs"]           # 1.10: each "*" run's name, whose it is
                           if r.get("star") and r["key"] and r["server"] and not r.get("want")}
            write_atomic(os.path.join(j["dir"], "state.json"), jbytes(st))
        except OSError:
            pass

    def touch(self, j):
        j["ver"] += 1

    def finish_check(self, j):
        if j["state"] == "running" or (j["state"] == "paused" and j.get("held")):    # its last run, after Pause
            if not any(r["state"] in ("queued", "running") for r in j["runs"]):
                j["state"], j["ended"] = "done", time.time()
                c = self.counts(j)
                self.log(j, "finished: %s" % ", ".join("%d %s" % (c[k], k) for k in ("done", "failed", "skipped")))
                self.touch(j)
                self.save_state(j)
                self.leaves(j)

    # -- the queue of jobs (1.9.2): started while another runs, a job waits its turn, in the order they were started. Each
    # server goes through it on its own (1.13): with nothing left in the jobs that run, it starts on the next one that
    # has something for it, so two jobs or more may run at once, each server's work still in the queue's order.
    def line(self):
        """The jobs that run now, in the order they started: a server takes its runs from the first that has one for
        it. Check servers' own is among them."""
        return sorted((j for j in self.jobs.values() if j["state"] == "running" and not j["removed"]),
                      key=lambda j: j.get("turn", 0))

    def current(self):
        """The first of the jobs that run now, or None. Check servers' own is not one: it goes beside whatever runs."""
        return next((j for j in self.line() if j.get("kind") != "check"), None)

    def waiting_jobs(self):
        """The jobs in the queue, the next to start first. A queued job is still "ready" or "paused": the ticket it
        holds (its "queue") is all that says it was started, and a restart drops it, as it pauses the ones running."""
        return sorted((j for j in self.jobs.values() if j.get("queue") and not j["removed"]), key=lambda j: j["queue"])

    def paused_jobs(self):
        """The jobs paused on their turn, which they keep ("held"): nothing of the queue starts while there is one."""
        return sorted((j for j in self.jobs.values() if j.get("held") and j["state"] == "paused" and not j["removed"]),
                      key=lambda j: j.get("turn", 0))

    def next_jobs(self):
        """The queue's jobs that a server with nothing left to do may start on."""
        return [] if self.paused_jobs() else self.waiting_jobs()

    def go(self, j):
        """A job let go, ready or paused, its guard passed: it runs now, or, while another does, it takes a ticket.
        -> whether it runs. One paused on its turn goes on with it. The cloud requests the guard let go for a queued one
        are counted (its "let"), so that no more than those go when its turn comes."""
        check = j.get("kind") == "check"
        cur = self.current() if not check and not j.get("held") and any(r["state"] == "queued" for r in j["runs"]) else None
        if cur is not None and cur is not j:
            j["let"] = len(self.cloud_queued(j))
            if not j.get("queue"):
                self.q_seq += 1
                j["queue"] = self.q_seq
                self.log(j, "queued: a server starts on it once it has finished its part of the jobs before it")
            return False
        if not check and not j.get("held"):               # Start now, past a paused job: that one gives up its turn
            for x in self.paused_jobs():
                x["held"] = False
        self.begin(j)
        return True

    def begin(self, j):
        """It runs from here on, behind the jobs that run already, or where it stood when it was paused."""
        if not j.get("held"):
            self.q_seq += 1
            j["turn"] = self.q_seq
        j["queue"], j["held"], j["cloud"]["allowed"] = 0, False, True
        j["state"], j["started"] = "running", j["started"] or time.time()
        j.pop("fins", None)                               # its tables follow what ends from here on (1.12)
        for r in j["runs"]:
            if r["state"] == "queued":
                r["attempts"] = 0

    def turn(self, j, words="its turn: started"):
        """A queued job's turn has come: it leaves the queue and starts. -> whether it runs."""
        j["queue"] = 0
        if j.get("broken") or j["state"] not in ("ready", "paused"):
            return False
        if self.asks(j) and len(self.cloud_queued(j)) > j.get("let", 0):         # its servers changed meanwhile
            self.log(j, "left the queue: more of its requests go to a cloud model now, and wait for your go-ahead")
            self.touch(j)
            return False
        self.begin(j)
        self.log(j, words)
        self.touch(j)
        self.save_state(j)
        return True

    def leaves(self, j):
        """A job finished, was stopped or was removed: it keeps no turn, and with none running the next one starts."""
        j["queue"], j["held"] = 0, False
        while not self.paused_jobs() and self.current() is None:
            n = next(iter(self.waiting_jobs()), None)
            if n is None:
                break
            if self.turn(n):
                self.finish_check(n)                      # nothing left to send: done, and the next one's turn
        self.wake.notify_all()

    def queue_view(self, j, cur, waits):
        """A queued job's place for its card: its number, the job it waits behind ("" for more than one), whether that
        one is paused, and whether Start now would start it (nothing else runs)."""
        if not j.get("queue"):
            return None
        held = next(iter(self.paused_jobs()), None)
        of = held or (cur if sum(1 for x in self.line() if x.get("kind") != "check") == 1 else None)
        return {"n": waits.index(j) + 1, "of": of["title"] if of else "", "paused": held is not None, "now": cur is None}

    # -- jobs
    def cloud_queued(self, j):
        return [r for r in j["runs"] if r["state"] == "queued" and self.is_cloud(r["key"])]

    def asks(self, j):
        """A job that would send cloud requests the owner has not let go yet: it starts only from the page's guard."""
        return bool(not j["cloud"]["allowed"] and self.cloud_queued(j))

    def _resume(self, j):
        j["removed"] = False
        if j["state"] in ("paused", "ready") and not self.asks(j):
            self.go(j)
        if j["id"] not in self.order:
            self.order.append(j["id"])
        self.touch(j)
        self.save_state(j)
        self.wake.notify_all()

    def add(self, fname, raw, start=False, allow=0, again=None):
        """A file dropped (or Check servers' own): a new job, or the same file again resuming its job (the newest of
        that file, when Run again made more). again: Run again's - a new job whatever, the old one's picks carried
        over (_carry), started at once once the guard let its cloud requests go."""
        fname = clean_name(fname or "jobpack.json") or "jobpack.json"
        sha = hashlib.sha256(raw).hexdigest()
        with self.lock:
            for j in (sorted(self.jobs.values(), key=lambda x: -x["created"]) if again is None else []):
                if j["sha"] == sha:                       # the same file again: it resumes where it left off
                    if j.get("broken"):                   # its folder read again, with today's settings
                        self._load_one(j["dir"])
                        j = self.jobs.get(j["id"], j)
                        if j.get("broken"):
                            raise Bad(j["warnings"][0] if j["warnings"] else "its jobpack does not read")
                    self._resume(j)
                    return j, True
        self.detect_unknown()                             # 1.5.1: kinds looked for first, so "*" goes by them
        snap = self.star()                                # "*": the servers up as the file lands, one list for all
        with self.lock:
            picks = self._carry(again) if again is not None else {}
        head, runs, warn = parse_jobpack(raw, fname, self.cfg, self.where, lambda: snap, self.body_of,
                                         {k: _targets(v) for k, v in picks.items()})
        if again is not None:
            cq = [r for r in runs if r["state"] == "queued" and self.is_cloud(r["key"])]
            if cq and len(cq) > allow:
                raise Guard(self.guard_info(cq))
        title = safe_name(job_title(fname, time.time()))
        out = self.cfg["output_dir"]
        os.makedirs(out, exist_ok=True)
        for k in range(1, 1000):                          # the same title twice in a day: each its own folder
            name = title if k == 1 else "%s (%d)" % (title, k)
            d = os.path.join(out, name)
            try:
                os.makedirs(d)
                break
            except FileExistsError:
                continue
        else:
            raise Bad("999 folders of that title today: remove some from the output folder")
        try:
            write_atomic(os.path.join(d, "jobpack.json"), raw)
        except BaseException:
            shutil.rmtree(d, ignore_errors=True)
            raise
        with self.lock:
            jid = self._free_id(sha) if again is not None else sha[:12]
        j = {"id": jid, "name": head["name"], "title": name, "file": os.path.basename(fname)[:200], "sha": sha,
             "dir": d, "state": "ready", "removed": False, "created": time.time(), "started": 0, "ended": 0,
             "runs": runs, "warnings": warn, "ver": 1, "description": head["description"],
             "kind": "check" if _is_check(head, runs) else "", "targets": None, "checked": None, "picks": picks,
             "cloud": {"requests": 0, "usd": 0.0, "costed": 0, "allowed": False}, "retried": []}
        if any(r.get("star") for r in runs):              # kept, so a restart gives "*" the same servers
            j["targets"] = [{"server": n, "key": k, "vision": v, "kind": kd} for k, v, n, kd in snap]
        if j["kind"] == "check":     # a row per server on show (a cloud card when ticked): those up carry their runs' names
            with self.lock:
                off, up = self.folded(), {t[0]: t[2] for t in snap}
                used = set(up.values())
                j["checked"] = [dict({"server": up.get(k) or self.run_name(k, used), "up": k in up,
                                      "vision": s.get("vision") is True, "model": s.get("model") or "",
                                      "kind": self.kind_of(k)[0]},
                                     **({"provider": s.get("pname") or ""} if s.get("cloud") else {}))
                                for k, s in sorted(self.srv.items(), key=lambda x: x[1].get("order", 0))
                                if k not in off and (not s.get("cloud") or k in up)]
        with self.lock:
            for o in (self.jobs.values() if again is None else []):   # a twin drop of the same file finished first
                if o["sha"] == sha and not o.get("broken"):
                    shutil.rmtree(d, ignore_errors=True)
                    self._resume(o)
                    return o, True
            if j["id"] in self.jobs:                      # Run again twice at once: the next id
                j["id"] = self._free_id(sha)
            for r in runs:
                if r["state"] == "failed":                # an item refused: its result is its error
                    r["res"] = {"total_s": 0, "model": ""}
                    self.write_result(j, r)
            if start:                    # Check servers and Run again: its cloud runs as the guard let them go
                cq = self.cloud_queued(j)
                self.go(j)                                # Run again's waits its turn while another job runs
                if len(cq) > allow:
                    j["cloud"]["allowed"] = False
            self.jobs[j["id"]] = j
            self.order.append(j["id"])
            self.save_state(j)
            self.log(j, "added: %d runs, %d refused" % (len(runs), sum(r["state"] == "failed" for r in runs)))
            self.wake.notify_all()
        return j, False

    def add_archive(self, fname, data, room=ARC_JOBS):
        """1.6: an archive dropped whole: each job file in it queued as if it had been dropped alone (add), under its
        own base name, through the same checks and caps; at most room of them (200 from one drop). -> what the drop's
        notice says (arc_jobs): what was queued or seen before, each job file refused and why, and what was skipped."""
        def take(name, raw):
            try:
                j, again = self.add(name, raw)
            except OSError as e:
                raise Bad("it could not be kept: %s" % said(e, 120))
            return {"name": name, "id": j["id"], "again": again, "ask": bool(self.asks(j)) and j["state"] != "running"}
        return arc_jobs(data, clean_name(fname) or "archive", self.cfg["caps"]["file_mb"] << 20, take, room)

    def check_servers(self, allow=0):
        """Check servers: the check's jobpack, made here, queued as a dropped file is and started at once - on every
        server up and every cloud card ticked for it. Cloud checks go only once the page's guard let as many go
        (allow): until then Guard, with what the page shows."""
        self.detect_now()                                 # each server's kind looked at again, before it is chosen
        snap = self.star()
        if not snap:
            raise Bad("no server is up to check")
        clouds = sum(1 for t in snap if self.is_cloud(t[0]))
        raw = jbytes(check_jobpack(time.strftime("%Y-%m-%d %H:%M:%S"), clouds, chat=any(t[3] == "text" for t in snap),
                                   decide=any(t[3] == "decision" for t in snap)), indent=1)
        if clouds:
            _h, runs, _w = parse_jobpack(raw, CHECK_NAME + ".jobpack.json", self.cfg, self.where, lambda: snap,
                                         self.body_of)
            cq = [r for r in runs if r["state"] == "queued" and self.is_cloud(r["key"])]
            if len(cq) > allow:
                raise Guard(self.guard_info(cq))
        j, _ = self.add(CHECK_NAME + ".jobpack.json", raw, start=True, allow=allow)
        return j

    def detect_now(self):
        """Check servers: every server on this PC or the home network that is up looked at again at once, its kind
        with it (POST /v1/systemone too, as when it came up), before the check's servers are chosen."""
        with self.lock:
            keys = [k for k, s in self.srv.items() if not s.get("cloud") and s.get("up") is True]
        self._look(keys)

    def _look(self, keys):
        """These servers looked at now, each its kind with it, bounded in time: a look the monitor had begun counts once
        it ends, and one that began before the ask is followed by another (1.5.1: so the kinds are the ones now)."""
        with self.lock:
            seen = {k: (self.srv.get(k) or {}).get("looks", 0) for k in keys}
            for k in keys:
                if k in self.srv:
                    self.srv[k]["redetect"] = True
        end = time.time() + PROBE_S * 4 + 2
        while time.time() < end:
            with self.lock:
                todo = [k for k in keys if k in self.srv and self.srv[k].get("up") is not False
                        and self.srv[k].get("looks", 0) == seen[k]]
                idle = [k for k in todo if not self.srv[k].get("probing")]
            if not todo:
                return
            ts = [threading.Thread(target=self.probe, args=(k,), daemon=True) for k in idle]
            for t in ts:
                t.start()
            for t in ts:
                t.join(max(0.0, end - time.time()))
            time.sleep(0.02)

    def editable(self, j):
        """Whether a job's servers may still change on its card: until it starts."""
        return not j["started"] and j["state"] in ("ready", "paused") and not j.get("broken") and j["kind"] != "check"

    def route(self, jid, task, keys):
        """The owner's choice on a job's card, before it starts: every task of that kind goes to these servers, one
        run each (none: the file's own servers again). A server of the other kind may be picked; its line says so."""
        if task not in TASKS:
            raise Bad("a task's kind is chat or systemone")
        if not isinstance(keys, list) or len(keys) > 64 or not all(isinstance(k, str) for k in keys):
            raise Bad("the servers picked are a list of up to 64")
        with self.lock:
            j = self.jobs.get(jid)
            if not j:
                raise Bad("no such job")
            if not self.editable(j):
                raise Bad("it has started: its servers are set" if j["started"] else "its servers cannot change now")
            if not any(r["kind"] == task for r in j["runs"]):
                raise Bad("it holds no %s tasks" % TASK_WORD[task])
            off, used, picks = self.folded(), set(), []
            for k in dict.fromkeys(keys):
                sv = self.srv.get(k)
                if sv is None or k in off:
                    raise Bad("no such server")
                picks.append({"server": self.run_name(k, used), "key": k,
                              "vision": sv.get("vision") if sv.get("model") else None, "kind": self.kind_of(k)[0]})
            new = dict(j.get("picks") or {})
            if picks:
                new[task] = picks
            else:
                new.pop(task, None)
        if not self._reroute(j, new, None, "%s tasks: %s" % (TASK_WORD[task].capitalize(), ", ".join(
                x["server"] for x in picks) if picks else "the file's own servers again")):
            raise Bad("it has started: its servers are set")
        return {"ok": True}

    def _reroute(self, j, picks, targets, why):
        """A job not started yet made again from its file: its "*" tasks to the servers kept for it (each a chat task's
        or a System One task's by its kind now) and each kind the owner picked to those servers. Its refused items'
        lines are written again; nothing was sent."""
        try:
            with open(os.path.join(j["dir"], "jobpack.json"), "rb") as fh:
                raw = fh.read()
        except OSError as e:
            raise Bad("its jobpack.json does not read: " + said(e, 120))
        tg = _targets(targets if targets is not None else j.get("targets"))
        lenient = dict(self.cfg, caps=dict(self.cfg["caps"], file_mb=64, items=100000, runs=1000000, max_tokens=32768))
        nk = self.name_keys()            # it was checked whole when dropped: a server it names that is gone now waits
        _h, runs, warn = parse_jobpack(raw, j["file"], lenient, lambda name: (self.lookup(nk, name), None), lambda: tg,
                                       self.body_of, {k: _targets(v) for k, v in picks.items()})
        with self.lock:
            if not self.editable(j) or any(r["state"] == "running" for r in j["runs"]):
                return False                                  # it started meanwhile: what it has, it keeps
            j["runs"], j["picks"], j["warnings"] = runs, picks, warn
            if targets is not None:
                j["targets"] = targets
            self._write_refused(j)
            self.touch(j)
            self.save_state(j)
            self.log(j, "its servers: " + why)
            self.wake.notify_all()
        return True

    def _write_refused(self, j):
        """results.jsonl and payloads.jsonl of a job not started: its refused items' lines alone, written again."""
        lines, pays = [], []
        for r in j["runs"]:
            if r["state"] == "failed":
                r["res"] = {"total_s": 0, "model": ""}
                lines.append(jbytes(self.result_line(r, True)))
                pays.append(jbytes({"item": r["item"], "id": r["id"], "run": r["run"], "server": r["server"],
                                    "at": time.time(), "request": None, "response": r["res"], "error": r["error"]}))
        try:
            for f, data in (("results.jsonl", lines), ("payloads.jsonl", pays)):
                write_atomic(os.path.join(j["dir"], f), b"".join(x + b"\n" for x in data))
        except OSError as e:
            j["warnings"].append("a result did not write: %s" % said(e, 120))

    def refresh_jobs(self):
        """Each round of the monitor. A job not started yet: its "*" tasks follow the servers' kinds (a chat task to
        the text servers among those kept for it, a System One task to the decision ones), so a kind found or set
        after the file was dropped counts. And a "*" task waiting for a server of its kind, started or not, gets
        every server of that kind up now. And each server whose kind is known leaves out the "*" tasks of the other kind
        of every started job (drop_wrong), so a job loaded from its folder follows the kinds found before it loaded."""
        with self.lock:
            for k in list(self.srv):
                self.drop_wrong(k)
            star = self.star()
            todo = []
            for jid in list(self.order):
                j = self.jobs.get(jid)
                if not j or j.get("broken") or j["removed"] or j["state"] in ("done", "cancelled") or j["kind"] == "check":
                    continue
                was = [r["server"] for r in j["runs"]]
                self.name_waiting(j)
                if was != [r["server"] for r in j["runs"]]:
                    self.touch(j)
                    self.save_state(j)
                picks = j.get("picks") or {}
                waiting = {r["want"] for r in j["runs"] if r["state"] == "queued" and r.get("want")} - set(picks)
                tg = [dict(t) for t in (j.get("targets") or []) if isinstance(t, dict)]
                if self.editable(j):
                    for t in tg:
                        if t.get("key") in self.srv and self.kind_known(t["key"]):
                            t["kind"] = self.kind_of(t["key"])[0]
                have, kinds = {t.get("key") for t in tg}, {KIND_OF_TASK[w] for w in waiting}
                up = [{"server": n, "key": k, "vision": v, "kind": kd} for k, v, n, kd in star if kd in kinds]
                add = [t for t in up if t["key"] not in have]
                if self.editable(j) and (add or tg != (j.get("targets") or [])):
                    todo.append((j, tg + add, add))
                elif not self.editable(j) and up:         # a started job's waiting tasks: every such server up
                    todo.append((j, None, up))
        for j, tg, add in todo:
            try:
                if tg is not None:
                    self._reroute(j, j.get("picks") or {}, tg, "a server's kind, or a server of a kind it waited for")
                else:
                    self._fill(j, add)
            except Exception as e:                            # never the monitor's end
                start_log("a job's servers did not route again: %s" % said(e, 120))

    def _fill(self, j, add):
        """A started job's "*" tasks that waited for a server of their kind: each now one run on every such server up
        that it has no run on yet (an image only on one with vision), the waiting run itself the first of them, so a
        run already in the Payloads tab keeps its row. A kind the owner picked no server for waits for a pick."""
        with self.lock:
            if j["state"] not in ("running", "paused"):
                return
            old, picks = j["runs"], j.get("picks") or {}
            runs, more, filled = list(old), [], []
            for r in old:
                if r["state"] != "queued" or not r.get("want") or r["want"] in picks:
                    continue
                kd = KIND_OF_TASK[r["want"]]
                has = {x["key"] for x in old if x is not r and x["key"] and not x.get("off")
                       and (x["item"], x["id"], x["run"]) == (r["item"], r["id"], r["run"])}
                tg = [t for t in add if t["kind"] == kd and (not r["images"] or t["vision"] is True)
                      and t["key"] not in has]
                if not tg:
                    continue
                for n, t in enumerate(tg):
                    c = r if n == 0 else dict(r)
                    c.update(server=t["server"], key=t["key"], hold="")
                    c.pop("want", None)
                    c.pop("logn", None)
                    c["body"] = (so_body("", r["so"]["state"], r["so"]["questions"]) if r["kind"] == "systemone"
                                 else self.body_of(t["key"], r["messages"], r["params"]))
                    if n:
                        more.append(c)
                filled.append(r)
            if not filled:
                return
            runs.extend(more)
            runs.sort(key=lambda x: x["item"])
            self._set_runs(j, runs)
            have = {t.get("key") for t in (j.get("targets") or []) if isinstance(t, dict)}
            j["targets"] = (j.get("targets") or []) + [t for t in add if t["key"] not in have]
            self.save_state(j)
            self.log(j, "%d waiting task%s routed to %s" % (len(filled), "" if len(filled) == 1 else "s",
                                                            ", ".join(t["server"] for t in add)))
            self.wake.notify_all()

    # -- 1.5.1: a job's plan changed once it has started; a server of the wrong kind left out; Retry; Run again
    def _set_runs(self, j, runs):
        """A job's runs made again: each run that stays keeps its row in the Payloads tab, at its new place; a run that
        left takes its row with it."""
        where = {id(r): i for i, r in enumerate(runs)}
        moved = {n: where.get(id(r)) for n, r in enumerate(j["runs"])}
        self.feed = [(jid, moved[n] if jid == j["id"] else n) for jid, n in self.feed
                     if jid != j["id"] or moved.get(n) is not None]
        j["runs"] = runs
        self.feed_ver += 1
        self.touch(j)

    def pickable(self, j):
        """Whether a job's servers may change on its card (1.5.1): before Start; while it runs or is paused, for its
        runs not yet sent (none left: its last runs are under way, and nothing can change); and once it has stopped or
        finished, for a Retry of its failed and skipped runs. Never a Check servers job, nor one whose file no longer
        reads."""
        if j.get("kind") == "check" or j.get("broken") or j.get("removed"):
            return False
        if self.editable(j):
            return True
        if j["state"] in ("running", "paused"):
            return any(r["state"] == "queued" for r in j["runs"])
        if j["state"] in ("done", "cancelled"):
            return self.retry_count(j) > 0 and not any(r["state"] == "running" for r in j["runs"])
        return False

    def locked_words(self, j):
        """Why a job's servers cannot change now, for the card and the API's answer."""
        if j.get("kind") == "check":
            return "Check servers' job checks the servers it found"
        if j.get("broken"):
            return "its jobpack no longer reads: drop the file again"
        if j["state"] in ("running", "paused"):
            return "its last runs are under way: nothing is left to route"
        if any(r["state"] == "running" for r in j["runs"]):
            return "its last run is ending: a moment"
        return "it is done, with nothing to retry: its servers are set"

    def retry_count(self, j):
        return sum(1 for r in j["runs"] if r["state"] in ("failed", "skipped"))

    def _plan_targets(self, j):
        """A job's kept "*" servers, each taking the kind its server is known to have now."""
        tg = []
        for t in j.get("targets") or []:
            if isinstance(t, dict):
                t = dict(t)
                if t.get("key") in self.srv and self.kind_known(t["key"]):
                    t["kind"] = self.kind_of(t["key"])[0]
                tg.append(t)
        return tg

    def _plan(self, j, picks):
        """A started or finished job's runs as its file and its plan make them now (its "*" servers by their kinds now,
        each kind the owner picked to those servers), nothing sent: -> (fresh runs, the "*" servers), for _merge."""
        try:
            with open(os.path.join(j["dir"], "jobpack.json"), "rb") as fh:
                raw = fh.read()
        except OSError as e:
            raise Bad("its jobpack.json is not in its folder any more (%s): drop the file again to run it" % said(e, 80))
        with self.lock:
            tg = self._plan_targets(j)
            nk = self.name_keys()                         # a picked server no longer set: out of the pick
            picks = {k: [p for p in v if isinstance(p, dict) and p.get("key") in self.srv] for k, v in picks.items()}
        lenient = dict(self.cfg, caps=dict(self.cfg["caps"], file_mb=64, items=100000, runs=1000000, max_tokens=32768))
        try:
            _h, runs, _w = parse_jobpack(raw, j["file"], lenient, lambda name: (self.lookup(nk, name), None), lambda: _targets(tg),
                                         self.body_of, {k: _targets(v) for k, v in picks.items()})
        except Bad as e:
            raise Bad("its jobpack no longer reads (%s): drop the file again" % e)
        return runs, tg

    @staticmethod
    def _same_slot(o, n):
        """Whether a job's run and a run of its plan are one: the same task and run, on the same server (by its key
        when both have one, else by its name)."""
        if (o["item"], o["id"], o["run"]) != (n["item"], n["id"], n["run"]):
            return False
        if o.get("key") and n.get("key"):
            return o["key"] == n["key"]
        return o["server"] == n["server"]

    def _merge(self, j, fresh, retry):
        """The runs a job keeps under its plan now (fresh, from _plan), changing nothing: -> (actions, runs that leave).
        Each run of the plan is the job's own run of that task on that server when it has one: kept (a done one is
        never sent again), or with retry, a failed or skipped one goes again there. Else a run of the same task that
        the plan has no place for moves there: a queued one, or with retry a failed or skipped one (sent elsewhere);
        else the run is new - but only for a task none of whose runs was sent yet (a change applies to runs not yet
        sent), and never with retry, which puts back exactly the failed and skipped runs. The job's other runs: a queued one leaves the job, never sent; one done or under way stays, out of
        the plan; a failed or skipped one stays out of the plan, or with retry leaves the job."""
        by, used = {}, set()
        for o in j["runs"]:
            by.setdefault((o["item"], o["id"], o["run"]), []).append(o)
        acts, pending = [], []
        for n in fresh:
            slot = by.get((n["item"], n["id"], n["run"]), [])
            o = next((c for c in slot if id(c) not in used and self._same_slot(c, n)), None)
            if o is None:
                pending.append(len(acts))
                acts.append(["new", None, n])
                continue
            used.add(id(o))
            if retry and n["state"] == "failed":            # an item its file refuses: refused again, as it reads now
                acts.append(["take", o, n])
            elif retry and o["state"] in ("failed", "skipped"):
                acts.append(["again", o, n])
            else:
                acts.append(["keep", o, n])
        movable = ("queued", "failed", "skipped") if retry else ("queued",)
        for i in pending:
            n = acts[i][2]
            slot = by.get((n["item"], n["id"], n["run"]), [])
            o = next((c for c in slot if id(c) not in used and c["state"] in movable), None)
            if o is not None:
                used.add(id(o))
                acts[i] = ["move" if o["state"] != "queued" else "take", o, n]
            elif n["state"] != "failed" and (retry or any(c["state"] != "queued" for c in slot)):
                acts[i] = None              # a task sent already gets no new run; Retry makes none of its own
        acts = [a for a in acts if a is not None]
        leave = []
        for o in j["runs"]:
            if id(o) in used:
                continue
            if o["state"] == "queued" or (retry and o["state"] in ("failed", "skipped")):
                leave.append(o)
            else:
                acts.append(["off", o, None])
        return acts, leave

    def _apply(self, j, acts, leave):
        """_merge's actions made: a run that goes again (or moves) takes its place in the plan, queued, its attempts
        counted afresh. -> the results lines that go (a failed run's, whether it goes again, moves or leaves: a run's
        new result replaces it), and the refused runs whose lines are written again."""
        runs, gone, refused = [], [], []
        for a, o, n in acts:
            if a == "new":
                runs.append(n)
                if n["state"] == "failed":
                    refused.append(n)
                continue
            if a in ("keep", "off"):
                if a == "off":
                    o["off"] = True
                else:
                    o.pop("off", None)
                runs.append(o)
                continue
            if o["state"] == "failed":
                gone.append((o["item"], o["id"], o["server"], o["run"]))
            for k in ("server", "key", "body", "params", "messages", "so", "images", "star", "picked", "want", "hold",
                      "state", "error"):
                if k in n:
                    o[k] = n[k]
                else:
                    o.pop(k, None)
            o["res"], o["attempts"] = None, 0
            for k in ("not_before", "note", "abort", "started", "off", "logn"):
                o.pop(k, None)
            if o["state"] == "failed":
                refused.append(o)
            runs.append(o)
        for o in leave:
            if o["state"] == "failed":
                gone.append((o["item"], o["id"], o["server"], o["run"]))
        runs.sort(key=lambda x: x["item"])
        self._set_runs(j, runs)
        for r in refused:
            r["res"] = {"total_s": 0, "model": ""}
        return gone, refused

    def _drop_lines(self, j, gone):
        """results.jsonl without the lines of the runs that go again, move or leave the job, so it holds one result a
        run (a run's new line is written when it ends). payloads.jsonl, the log of what was sent, keeps every line."""
        if not gone:
            return
        drop, old = set(gone), {(g[1], g[3]) for g in gone}           # a 1.2 line has no item: its id and run
        path = os.path.join(j["dir"], "results.jsonl")
        try:
            with open(path, "rb") as fh:
                data = fh.read()
        except FileNotFoundError:
            return
        except OSError as e:
            j["warnings"].append("results.jsonl did not read: %s" % said(e, 120))
            return
        keep = []
        for line in data.split(b"\n"):
            if not line.strip():
                continue
            try:
                o = json.loads(line)
            except (ValueError, RecursionError):
                o = None
            if isinstance(o, dict) and ((o.get("item"), o.get("id"), o.get("server"), o.get("run")) in drop if "item" in o
                                        else (o.get("id"), o.get("run")) in old):
                continue
            keep.append(line)
        try:
            write_atomic(path, b"".join(x + b"\n" for x in keep))
        except OSError as e:
            j["warnings"].append("results.jsonl did not write: %s" % said(e, 120))

    def drop_wrong(self, key):
        """1.5.1: a server's kind known, or changed (Check servers, a look at it, or a request's answer): every started
        job's "*" tasks of the other kind (neither the owner's picks nor a server its file names) leave that server's
        share of its plan. Its runs not yet sent there leave the job, never sent and never counted (a task's last run
        waits for a server of its kind instead); those already sent stay as they are, out of the plan, for a Retry to
        send elsewhere. The job's kept "*" servers take the kind, so neither a restart nor a Retry routes them there
        again. A job not started yet is made again from its file (refresh_jobs)."""
        if key not in self.srv or not self.kind_known(key):
            return
        kd = self.kind_of(key)[0]
        for j in list(self.jobs.values()):
            if j.get("kind") == "check" or j.get("broken") or self.editable(j):
                continue
            kept = False
            for t in j.get("targets") or []:
                if isinstance(t, dict) and t.get("key") == key and t.get("kind") != kd:
                    t["kind"], kept = kd, True
            wrong = [r for r in j["runs"] if r.get("key") == key and r.get("star") and not r.get("picked")
                     and KIND_OF_TASK[r["kind"]] != kd and not r.get("off")]
            if not wrong and not kept:
                continue
            leave = set()
            for r in wrong:
                if r["state"] != "queued":
                    r["off"] = True                        # sent already (or under way): it stays as it is
                    continue
                others = [x for x in j["runs"] if x is not r and id(x) not in leave and x.get("key") != key
                          and not x.get("off") and (x["item"], x["id"], x["run"]) == (r["item"], r["id"], r["run"])]
                if others:
                    leave.add(id(r))
                else:                                     # its task's last run: it waits for a server of its kind
                    r.update(key=None, server="", want=r["kind"], body=None,
                             hold="no %s server is up" % KIND_OF_TASK[r["kind"]])
                    r.pop("not_before", None)
                    r.pop("note", None)
            if leave:
                self._set_runs(j, [r for r in j["runs"] if id(r) not in leave])
                task = TASK_WORD[wrong[0]["kind"]]
                self.log(j, "%d %s task%s left the job, never sent: %s is a %s model" % (
                    len(leave), task, "" if len(leave) == 1 else "s", self.title_of(key, "a server"), kd))
            self.touch(j)
            self.save_state(j)
            self.finish_check(j)
        self.wake.notify_all()

    def route(self, jid, task, keys, back=False):
        """The owner's choice on a job's card, for one kind of its tasks (1.5.1: at any time but its last moments):
        every task of that kind goes to these servers, one run each; none ticked, and they wait for a pick; back, the
        file's own servers again. A server of the other kind may be picked; its line says so. Before Start the job is
        made again from its file; while it runs or is paused, its runs not yet sent follow the change and the rest stay
        as they are; once it has stopped or finished, the choice is kept for a Retry."""
        if task not in TASKS:
            raise Bad("a task's kind is chat or systemone")
        if not back and (not isinstance(keys, list) or len(keys) > 64 or not all(isinstance(k, str) for k in keys)):
            raise Bad("the servers picked are a list of up to 64")
        with self.lock:
            j = self.jobs.get(jid)
            if not j:
                raise Bad("no such job")
            if not self.pickable(j):
                raise Bad(self.locked_words(j))
            if not any(r["kind"] == task for r in j["runs"]):
                raise Bad("it holds no %s tasks" % TASK_WORD[task])
            off, used, picks = self.folded(), set(), []
            for k in ([] if back else dict.fromkeys(keys)):
                sv = self.srv.get(k)
                if sv is None or k in off:
                    raise Bad("no such server")
                picks.append({"server": self.run_name(k, used), "key": k,
                              "vision": sv.get("vision") if sv.get("model") else None, "kind": self.kind_of(k)[0]})
            new = dict(j.get("picks") or {})
            if back:
                new.pop(task, None)
            else:
                new[task] = picks
            unstarted, ended = self.editable(j), j["state"] in ("done", "cancelled")
        why = "%s tasks: %s" % (TASK_WORD[task].capitalize(), "the file's own servers again" if back else
                                ", ".join(x["server"] for x in picks) if picks else "no server: they wait for one")
        if unstarted:
            if not self._reroute(j, new, None, why):
                raise Bad("it started meanwhile: change it again")
        elif ended:                                       # kept for a Retry: nothing is sent now
            with self.lock:
                j["picks"] = new
                self.touch(j)
                self.save_state(j)
                self.log(j, "its servers, for a Retry: " + why)
        else:
            self.replan(j, new, why)
        return {"ok": True}

    def replan(self, j, picks, why):
        """A running or paused job's plan changed: its runs not yet sent follow it (_merge), those done or under way
        stay as they are."""
        fresh, tg = self._plan(j, picks)
        with self.lock:
            if j["state"] not in ("running", "paused") or not self.pickable(j):
                raise Bad(self.locked_words(j))
            acts, leave = self._merge(j, fresh, False)
            self._apply(j, acts, leave)
            j["picks"], j["targets"] = picks, tg if j.get("targets") is not None else None
            n = sum(1 for a in acts if a[0] in ("new", "take", "move") and a[2]["state"] == "queued")
            self.log(j, "its servers: %s (%d run%s to send, %d left the job)" % (why, n, "" if n == 1 else "s", len(leave)))
            self.save_state(j)
            self.finish_check(j)
            self.wake.notify_all()

    def retry(self, jid, allow=0):
        """Retry failed and skipped (1.5.1): a stopped or finished job's failed and skipped runs back in the same job,
        routed by its plan now (its picks, which may change first; its "*" servers by their kinds now), and started.
        Each goes again on its own server, or moves to a server of the plan that has not done its task; one the plan
        has no place for leaves the job (its task is done on every server of the plan, or its line said so). A run's
        new result replaces its old one in results.jsonl and the zip; a done run is never sent again. Cloud requests
        go only as the page's guard let them (allow)."""
        with self.lock:
            j = self.jobs.get(jid)
            if not j:
                raise Bad("no such job")
            if j.get("kind") == "check":
                raise Bad("press Check servers again: its job checks the servers up now")
            if j.get("broken"):
                raise Bad("its jobpack no longer reads: drop the file again")
            if j["state"] not in ("done", "cancelled"):
                raise Bad("it is %s: Retry is for a job that has stopped or finished" % j["state"])
            if any(r["state"] == "running" for r in j["runs"]):
                raise Bad("its last run is ending: a moment")
            if not self.retry_count(j):
                raise Bad("it has no failed or skipped runs")
            picks = dict(j.get("picks") or {})
        fresh, tg = self._plan(j, picks)
        with self.lock:
            if j["state"] not in ("done", "cancelled") or any(r["state"] == "running" for r in j["runs"]):
                raise Bad("it changed meanwhile: press Retry again")
            acts, leave = self._merge(j, fresh, True)
            send = [a[2] for a in acts if a[0] in ("again", "move", "take", "new") and a[2]["state"] == "queued"]
            cq = [n for n in send if self.is_cloud(n["key"])]
            if cq and len(cq) > allow:
                raise Guard(self.guard_info(cq))
            again = sum(1 for a in acts if a[0] == "again" and a[2]["state"] == "queued")
            moved = sum(1 for a in acts if a[0] == "move" and a[2]["state"] == "queued")
            new = len(send) - again - moved
            gone, refused = self._apply(j, acts, leave)
            self._drop_lines(j, gone)
            for r in refused:
                self.write_result(j, r)
            if j.get("targets") is not None:
                j["targets"] = tg
            now = time.time()
            j["retried"] = (j.get("retried") or [])[-(RETRIED_MAX - 1):] + [now]
            parts = (["%d sent again" % again] if again or not (moved or leave) else []) \
                + (["%d moved to another server" % moved] if moved else []) + (["%d more" % new] if new else []) \
                + (["%d left the job: its plan has no place for them now" % len(leave)] if leave else [])
            j["retry_words"] = ", ".join(parts)
            j["state"], j["ended"], j["started"] = "paused", 0, j["started"] or now
            self.log(j, "retried: " + j["retry_words"])
            self.go(j)                                    # now, or in its turn while another job runs
            self.touch(j)
            self.save_state(j)
            self.finish_check(j)
            self.wake.notify_all()
        return {"ok": True, "sent": len(send), "again": again, "moved": moved, "new": new, "left": len(leave)}

    def _carry(self, picks):
        """A job's picks for Run again: each server that is still set, under its name and kind now; a kind whose
        servers are all gone takes the file's own servers again, and one picked to none stays so."""
        out, off = {}, self.folded()
        for task, lst in (picks or {}).items():
            if task not in TASKS or not isinstance(lst, list):
                continue
            used, keep = set(), []
            for p in lst:
                k = p.get("key") if isinstance(p, dict) else None
                sv = self.srv.get(k) if isinstance(k, str) else None
                if sv is None or k in off:
                    continue
                keep.append({"server": self.run_name(k, used), "key": k,
                             "vision": sv.get("vision") if sv.get("model") else None, "kind": self.kind_of(k)[0]})
            if keep or not lst:
                out[task] = keep
        return out

    def run_again(self, jid, allow=0):
        """Run again (1.5.1): a new job from the same file, as dropping it again makes one (its "*" on the servers up
        now, each kind's picks carried over), started at once; the old job and its results stay as they are."""
        with self.lock:
            j = self.jobs.get(jid)
            if not j:
                raise Bad("no such job")
            if j.get("kind") == "check":
                raise Bad("press Check servers again: its job checks the servers up now")
            if j["state"] not in ("done", "cancelled") or any(r["state"] == "running" for r in j["runs"]):
                raise Bad("it is %s: Run again is for a job that has stopped or finished" % j["state"])
            fname, d, picks = j["file"], j["dir"], dict(j.get("picks") or {})
        try:
            with open(os.path.join(d, "jobpack.json"), "rb") as fh:
                raw = fh.read()
        except OSError as e:
            raise Bad("its jobpack.json is not in its folder any more (%s): drop the file again" % said(e, 80))
        n, _ = self.add(fname, raw, start=True, allow=allow, again=picks)
        self.log(n, "a new run of the file of %s" % j["title"])
        return {"ok": True, "id": n["id"]}

    def detect_unknown(self):
        """1.5.1: a jobpack is routed on kinds that are known. Each server on show whose kind has not been looked for,
        for the model it has now (or not looked at yet at all), is looked at first, its kind with it, so a decision
        server is found before a chat run reaches it; a server that does not answer in time stays out of "*"."""
        with self.lock:
            off = self.folded()
            keys = [k for k, s in self.srv.items() if not s.get("cloud") and k not in off
                    and (s.get("up") is None or (s.get("up") is True and not self.kind_looked(k)))]
        if keys:
            self._look(keys)

    def _free_id(self, sha):
        """A new job's id: its file's sha256's first 12 digits, then -2, -3... for another job of the same file."""
        base = sha[:12]
        if base not in self.jobs:
            return base
        for n in range(2, 10000):
            if "%s-%d" % (base, n) not in self.jobs:
                return "%s-%d" % (base, n)
        raise Bad("too many jobs of this file: remove some")

    def guard_info(self, runs):
        """What the spending guard shows for these cloud runs: the requests to each provider and, where its list
        gives every price needed, an estimate (prompts at about 4 characters a token, replies at their max tokens);
        the caps, and this session's requests and reported costs so far."""
        by = {}
        with self.lock:
            for r in runs:
                s = self.srv.get(r["key"]) or {}
                p = by.setdefault(s.get("provider") or "", {"provider": s.get("pname") or "a provider", "requests": 0,
                                                            "priced": 0, "usd": 0.0, "models": []})
                p["requests"] += 1
                t = self.title_of(r["key"], "")
                if t and t not in p["models"]:
                    p["models"].append(t)
                if s.get("prices"):
                    p["priced"] += 1
                    p["usd"] += estimate_usd(r, s["prices"])
            out = [dict(v, usd=round(v["usd"], 9) if v["priced"] else None) for v in by.values()]
            return {"requests": len(runs), "providers": out, "caps": dict(self.cfg["spend"]), "retries": CLOUD_TRIES - 1,
                    "session": {"requests": self.spend["requests"], "usd": round(self.spend["usd"], 6),
                                "costed": self.spend["costed"]}}

    def load_folder(self):
        """The output folder's jobs, as they were left: a stopped one paused, to resume when asked. Each is read with
        the caps that let it in and the server names it had; a folder that does not load is said in the start log,
        and one whose jobpack no longer reads stays on the page with its results and the reason."""
        try:
            names = sorted(os.listdir(self.cfg["output_dir"]))
        except OSError:
            return
        for n in names:
            d = os.path.join(self.cfg["output_dir"], n)
            if not os.path.isdir(d):
                continue
            try:
                self._load_one(d)
            except Exception as e:
                start_log("a job folder did not load (%s): %s" % (said(n, 80), said(e, 120)))
        with self.lock:                                   # 1.9.1: as they were added, not by their folders' names
            self.order.sort(key=lambda x: self.jobs[x]["created"] or 0)

    def _load_one(self, d):
        try:
            with open(os.path.join(d, "state.json"), encoding="utf-8") as fh:
                st = json.load(fh)
            if not isinstance(st, dict):
                raise ValueError("state.json is not an object")
            with open(os.path.join(d, "jobpack.json"), "rb") as fh:
                raw = fh.read()
        except FileNotFoundError:
            start_log("a job folder holds no state.json or jobpack.json, so it was skipped: %s" % said(os.path.basename(d), 80))
            return
        sha = hashlib.sha256(raw).hexdigest()
        lenient = dict(self.cfg, caps=dict(self.cfg["caps"], file_mb=64, items=100000, runs=1000000, max_tokens=32768))
        nk = self.name_keys()
        kept = _targets(st.get("targets"))              # "*": the servers then, each with its kind as it was then
        pk = st.get("picks") if isinstance(st.get("picks"), dict) else {}
        picks = {k: [dict(zip(("key", "vision", "server", "kind"), t)) for t in _targets(v)]   # none: they wait (1.5.1)
                 for k, v in pk.items() if k in TASKS and isinstance(v, list) and (_targets(v) or not v)}

        def where(name):                  # vision is read again before each run: never a reason to refuse one here
            return self.lookup(nk, name), None
        broken = ""
        try:
            head, runs, warn = parse_jobpack(raw, st.get("file") or "jobpack.json", lenient, where, lambda: kept,
                                             self.body_of, {k: _targets(v) for k, v in picks.items()})
        except Bad as e:
            head, runs, warn, broken = {"name": str(st.get("name") or "jobpack"), "description": ""}, [], [], str(e)
        got = {}
        try:
            with open(os.path.join(d, "results.jsonl"), encoding="utf-8", errors="replace") as fh:
                for line in fh:
                    try:
                        o = json.loads(line)
                        if isinstance(o, dict) and isinstance(o.get("id"), str) and isinstance(o.get("run"), int):
                            got[(o.get("item"), o["id"], o.get("server"), o["run"])] = o      # the newest line wins
                            old = got.get((None, o["id"], None, o["run"]))         # a 1.2 line has no item
                            if old is None or (o.get("ok") and not old.get("ok")):
                                got[(None, o["id"], None, o["run"])] = o
                    except (ValueError, RecursionError):
                        pass
        except OSError:
            pass
        v13 = any(k[0] is not None for k in got)
        base = {}
        for r in runs:
            base.setdefault((r["item"], r["id"]), r)
        offs = []                         # 1.5.1: runs out of their job's plan, kept as they were (save_state's "off")
        for x in (st.get("off") if isinstance(st.get("off"), list) else [])[:1000000]:
            if (isinstance(x, list) and len(x) == 8 and all(isinstance(v, int) and not isinstance(v, bool) for v in (x[0], x[2]))
                    and isinstance(x[1], str) and isinstance(x[3], str) and (x[4] is None or isinstance(x[4], str))
                    and x[5] in TASKS and x[6] in ("done", "failed", "skipped") and isinstance(x[7], str)
                    and (x[0], x[1]) in base and not any((r["item"], r["id"], r["run"], r["server"]) == (x[0], x[1], x[2], x[3])
                                                        for r in runs if r["item"] == x[0])):
                b = base[(x[0], x[1])]
                offs.append(dict(b, run=x[2], server=x[3][:200], key=x[4], state=x[6], error=x[7][:400], res=None, off=True,
                                 star=True, picked=False, hold="", attempts=0, body=None))
                offs[-1].pop("want", None)
        runs = sorted(runs + offs, key=lambda r: r["item"])
        moved = _own_lines(runs, got, st.get("names"))
        for r in runs:
            r["server"] = moved.get((r["item"], r["id"], r["run"], r["key"]), r["server"]) if r.get("star") else r["server"]
            o = got.get((r["item"], r["id"], r["server"], r["run"]))
            if o is None and not v13:
                o = got.get((None, r["id"], None, r["run"]))
            if o is None and r.get("off") and r["state"] in ("done", "failed"):
                r["state"] = "skipped"                    # its line is gone: nothing of it is kept
            if o:
                r["state"] = "done" if o.get("ok") else "failed"
                r["error"] = str(o.get("error", ""))
                r["hold"] = ""
                r["res"] = {k: o.get(k) for k in ("reply", "reasoning", "finish_reason", "usage", "timings",
                                                  "first_token_s", "total_s", "model")}
                if isinstance(o.get("answers"), dict):     # a System One run's answers, as they came
                    r["res"]["answers"] = o["answers"]
                r["res"].update({k: o[k] for k in ("provider", "tokens_per_s", "cost_usd") if k in o})
                if isinstance(o.get("params"), dict):
                    r["params"] = o["params"]               # what was sent, not the re-parse with today's defaults
        state = st.get("state") if st.get("state") in ("done", "cancelled") else "paused"
        if state == "paused" and runs and not any(r["state"] == "queued" for r in runs):
            state = "done"
        if broken:
            warn = ["its jobpack no longer reads (%s): drop the file again to resume it" % broken]
        sc = st.get("cloud") if isinstance(st.get("cloud"), dict) else {}      # none in a 1.3 folder
        cloud = {"requests": sc["requests"] if _int(sc.get("requests"), 0, 1 << 40) else 0,
                 "usd": float(sc["usd"]) if _money(sc.get("usd")) else 0.0,
                 "costed": sc["costed"] if _int(sc.get("costed"), 0, 1 << 40) else 0, "allowed": False}
        jid = st.get("id") if isinstance(st.get("id"), str) and JOB_ID_RX.fullmatch(st["id"]) and \
            st["id"].startswith(sha[:12]) else sha[:12]
        with self.lock:
            if jid in self.jobs and self.jobs[jid]["dir"] != d:      # another folder of the same file: an id of its own
                jid = self._free_id(sha)
        rt = st.get("retried") if isinstance(st.get("retried"), list) else []
        j = {"id": jid, "name": head["name"], "file": str(st.get("file") or "jobpack.json")[:200], "sha": sha,
             "dir": d, "title": clean_name(st.get("title") or os.path.basename(d), 140) or "jobpack",
             "state": state, "removed": bool(st.get("removed")), "created": _f(st.get("created")),
             "started": _f(st.get("started")), "ended": _f(st.get("ended")), "runs": runs, "warnings": warn,
             "ver": 1, "description": head.get("description") or "", "broken": bool(broken),
             "kind": "check" if st.get("kind") == "check" else "", "targets": st.get("targets"),
             "checked": st.get("checked") if isinstance(st.get("checked"), list) else None, "cloud": cloud,
             "picks": picks, "retried": [_f(t) for t in rt if _f(t)][-RETRIED_MAX:],
             "retry_words": said(st.get("retry_words"), 300) if isinstance(st.get("retry_words"), str) else "",
             "zipped": _f(st.get("zipped"))}
        if state in ("cancelled", "done"):                # a run it skipped writes no line: skipped still
            for r in runs:
                if r["state"] == "queued":
                    r["state"] = "skipped"
        with self.lock:
            self.jobs[j["id"]] = j
            if not j["removed"] and j["id"] not in self.order:
                self.order.append(j["id"])

    def act(self, jid, what, allow=0):
        """A job's button. Start and Resume (and Allow, for a running job's cloud runs) let its cloud runs go only as
        many as the page's guard showed and the owner agreed to (allow); otherwise Guard, and nothing changes. Retry and
        Run again (1.5.1), for a job that has stopped or finished, ask the guard the same way. Any of them pressed while
        another job runs puts its job in the queue (1.9.2), and "unqueue" takes it out; Resume of a job paused on its
        turn goes on with it (1.13)."""
        if what == "retry":
            return self.retry(jid, allow)
        if what == "again":
            return self.run_again(jid, allow)
        with self.lock:
            j = self.jobs.get(jid)
            if not j:
                raise Bad("no such job")
            if what in ("start", "resume", "allow"):
                cq = self.cloud_queued(j)
                if cq and not j["cloud"]["allowed"] and len(cq) > allow:
                    raise Guard(self.guard_info(cq))
            if what == "allow":                           # a running job whose runs now go to a cloud model
                if j["state"] != "running":
                    raise Bad("it is not running: press Start or Resume")
                j["cloud"]["allowed"] = True
                self.log(j, "its cloud requests let go")
            elif what in ("start", "resume"):
                if j.get("broken"):
                    raise Bad("its jobpack no longer reads: drop the file again")
                if j["state"] not in ("ready", "paused"):
                    raise Bad("it is %s" % j["state"])
                if self.go(j):
                    self.log(j, what)
            elif what == "unqueue":
                if not j.get("queue"):
                    raise Bad("it is not in the queue")
                j["queue"] = 0
                self.log(j, "left the queue")
            elif what == "pause":                         # the run in flight finishes; the rest waits
                if j["state"] != "running":
                    raise Bad("it is not running")
                j["state"] = "paused"
                if j.get("kind") != "check":              # the queue waits with it, till it goes on or is stopped
                    j["held"] = True
                self.log(j, "paused")
            elif what == "cancel":                        # Stop, on the page: asked first there
                if j["state"] not in ("ready", "running", "paused"):
                    raise Bad("it is %s" % j["state"])
                j["state"], j["ended"] = "cancelled", time.time()
                for r in j["runs"]:
                    if r["state"] == "queued":
                        r["state"] = "skipped"
                    elif r["state"] == "running":
                        r["abort"] = True
                        if r.get("upstream"):
                            r["upstream"].cut("cancel")
                self.log(j, "stopped")
                self.leaves(j)
            elif what == "remove":
                if j["state"] == "running" or any(r["state"] == "running" for r in j["runs"]):
                    raise Bad("pause or stop it first")
                j["removed"] = True
                if jid in self.order:
                    self.order.remove(jid)
                self.leaves(j)
            else:
                raise Bad("unknown action")
            self.touch(j)
            self.save_state(j)
            self.finish_check(j)
            self.wake.notify_all()
        return {"ok": True}

    def set_play(self, on):
        """Pause while I play: nothing new starts, cloud work included, and whatever runs on a server of the game's
        now is cut and waits - a job's run back in the queue (its attempt not counted), a chat reply back to waiting -
        so the game has its server at once. A cloud request under way finishes: it holds none of the game's servers,
        and cutting it would pay for it twice."""
        with self.lock:
            self.play_pause = bool(on)
            if on:
                for s in self.srv.values():
                    if s.get("up_req"):
                        s["up_req"].cut("pause")
                for c in self.chats.values():
                    if c.get("up") and not c["up"].cloud:
                        c["up"].cut("pause")
            self.wake.notify_all()
            self.chat_cv.notify_all()

    def quit(self):
        with self.lock:
            self.stop = True
            for s in self.srv.values():
                if s.get("up_req"):
                    s["up_req"].cut("quit")
            for c in self.chats.values():
                if c.get("up"):
                    c["up"].cut("quit")
            for up in list(self.flying):
                up.cut("quit")
            self.wake.notify_all()
            self.chat_cv.notify_all()

    # -- what the page reads
    def counts(self, j):
        c = {"queued": 0, "running": 0, "done": 0, "failed": 0, "skipped": 0}
        for r in j["runs"]:
            c[r["state"]] += 1
        return c

    def check_rows(self, j):
        """Check servers' result card: one row per server - up, each check passed or failed and why, the timings."""
        rows, by = [], {}
        for r in j["runs"]:
            by.setdefault(r["server"], {})[r["id"]] = r
        checked = j.get("checked") or [{"server": n, "up": True, "vision": None, "model": ""} for n in by]
        decide = any(c.get("kind") == "decision" for c in checked) or any(r["id"] == "decision" for r in j["runs"])
        for c in checked:
            runs, row = by.get(c.get("server"), {}), {"server": c.get("server"), "up": bool(c.get("up")),
                                                       "model": c.get("model") or "", "checks": {}}
            if c.get("provider"):
                row["provider"] = c["provider"]
            if c.get("kind") in SRV_KINDS:
                row["kind"] = c["kind"]
            for cid, _label in CHECKS:
                if cid == "decision" and not decide:          # a column only where a decision server was checked
                    continue
                r = runs.get(cid)
                if r is None:
                    if c.get("kind") == "decision" and cid != "decision":
                        why = "a decision model"
                    elif cid == "decision":
                        why = "a text model" if c.get("up") else "down when checked"
                    else:
                        why = "no vision" if cid == "vision" else ("down when checked" if not c.get("up") else "not run")
                    row["checks"][cid] = ["na", why]
                elif r["state"] in ("queued", "running"):
                    row["checks"][cid] = ["wait" if r["state"] == "queued" else "run", r["hold"] or ""]
                elif r["state"] == "skipped":
                    row["checks"][cid] = ["na", "stopped"]
                else:
                    row["checks"][cid] = list(judge(cid, r))
                if r is not None and r["res"]:          # the model its checks were sent to (1.7)
                    row["model"] = r["res"].get("model") or row["model"]
            rows.append(row)
        return rows

    def state(self):
        now = time.time()
        with self.lock:
            sv, by_title, off = [], {}, self.folded()
            for key, s in sorted(self.srv.items(), key=lambda x: x[1].get("order", 0)):
                title = self.title_of(key)
                by_title.setdefault(_same(title), []).append(key)
                sv.append({"key": key, "host": s["host"], "port": s["port"], "label": title, "slot": s.get("slot"),
                           "reported": self.other_name(key), "fold": key in off,
                           "names": list(s.get("names") or []) if s.get("cloud") else self.tags_of(key)[:1],
                           "up": s.get("up"), "model": s.get("model"),
                           "n_ctx": s.get("n_ctx"), "slots": s.get("slots"), "vision": s.get("vision"),
                           "busy": s.get("busy"), "inflight": s.get("inflight"), "error": s.get("error"),
                           "gate": self.gate(key), "game_until": self.game_until(key) if self.game_until(key) > now else 0,
                           "live": bool(s.get("live")), "chatting": bool((self.chats.get(key) or {}).get("up")),
                           "log": bool(srv_log(self.panel["logdir"], s.get("slot")))})
                sv[-1].update(self.fleet_view(s))           # PandorumLLM's word on it (1.9), when its list is read
                kd, by = self.kind_of(key)                   # Text or Decision, the signal, and the owner's switch
                sv[-1].update(mkind=kd, mkind_by=KIND_WORDS[by], mkind_set=self.switch_of(key))
                if s.get("cloud"):        # a cloud card: its provider by the owner's name, its model, its list's facts
                    sv[-1].update(cloud=True, provider=s.get("pname"), mid=s.get("mid"), prices=s.get("prices"),
                                  check=bool(s.get("check")), live=sum(1 for L in self.lives.values() if L.get("key") == key))
            for x in sv:          # two cards of one title both say so: the page names those on show by port or PC
                x["same"] = [k for k in by_title[_same(x["label"])] if k != x["key"]]
            panel = {"use": self.cfg["panel_servers"], "read": bool(self.panel["dir"]), "folded": len(off),
                     "looking": sum(1 for k in off if self.srv[k].get("up") is None)}
            jobs, cur, waits = [], self.current(), self.waiting_jobs()
            for j in (self.jobs[x] for x in reversed(self.order)):      # the page's list, newest first (1.9.1)
                cq = self.cloud_queued(j)
                jc = j["cloud"]
                cloud = None
                if cq or jc["requests"]:  # its cloud requests: sent, reported costs, and why the rest wait
                    cloud = {"requests": jc["requests"], "usd": round(jc["usd"], 6), "costed": jc["costed"],
                             "queued": len(cq), "allowed": jc["allowed"],
                             "wait": (self.cap_wait(j) or ("paused while you play" if self.play_pause else ""))
                             if cq and jc["allowed"] and j["state"] == "running" else ""}
                jobs.append({"id": j["id"], "name": j["name"], "title": j["title"], "file": j["file"], "cloud": cloud,
                             "description": j.get("description") or "", "state": j["state"], "ver": j["ver"],
                             "queue": self.queue_view(j, cur, waits), "held": bool(j.get("held")) and j["state"] == "paused",
                             "counts": self.counts(j), "total": len(j["runs"]), "warnings": j["warnings"][:50],
                             "servers": sorted(set(r["server"] for r in j["runs"] if r["server"])),
                             "holds": sum(1 for r in j["runs"] if r["state"] == "queued" and r["hold"] and not r.get("want")),
                             "created": j["created"], "started": j["started"], "ended": j["ended"],
                             "fresh": bool(j["ended"] and j["ended"] >= App.started), "kind": j.get("kind") or "",
                             "check": self.check_rows(j) if j.get("kind") == "check" else None,
                             "routes": self.routes_view(j), "editable": self.pickable(j),
                             "unstarted": self.editable(j), "lock": "" if self.pickable(j) else self.locked_words(j),
                             "retry": self.retry_count(j) if j["state"] in ("done", "cancelled") and j.get("kind") != "check"
                             and not j.get("broken") else 0, "again": j["state"] in ("done", "cancelled")
                             and j.get("kind") != "check", "retried": (j.get("retried") or [0])[-1],
                             "retries": len(j.get("retried") or []), "retryWords": j.get("retry_words") or "",
                             "zipped": self.saved(j),
                             "off": sum(1 for r in j["runs"] if r.get("off"))})
            chats = {k: {"n": len(c["msgs"]), "state": c["msgs"][-1]["state"] if c["msgs"] else ""}
                     for k, c in self.chats.items() if c["msgs"] or c["pending"]}
            cloud = {"session": {"requests": self.spend["requests"], "usd": round(self.spend["usd"], 6),
                                 "costed": self.spend["costed"]}, "caps": dict(self.cfg["spend"]),
                     "wait": self.cap_wait(), "providers": len(self.providers)}
        return {"servers": sv, "jobs": jobs, "playPause": self.play_pause, "version": VERSION,
                "panel": panel, "feedVer": self.feed_ver, "chats": chats, "boot": App.boot,
                "scanHost": self.scan_host(), "cloud": cloud}

    def routes_view(self, j):
        """Where each kind of a job's tasks runs, for its card, from the moment it is dropped: "Chat tasks", "Decision
        tasks" (only the kinds it has), each server with its kind now (one of the other kind is flagged), whether the
        owner picked them, and why its tasks wait when no server of that kind is up."""
        out, picks = [], j.get("picks") or {}
        for task in TASKS:
            rs = [r for r in j["runs"] if (r.get("kind") or "chat") == task]
            if not rs:
                continue
            seen, servers, plan = set(), [], []      # 1.5.1: the plan - the owner's picks, else the runs in it
            if isinstance(picks.get(task), list):
                plan = [(p["key"], p.get("server") or "") for p in picks[task] if isinstance(p, dict) and isinstance(p.get("key"), str)]
            else:
                plan = [(r["key"], r["server"]) for r in rs if not r.get("off")]
            for k, name in plan:
                if not k or k in seen:
                    continue
                seen.add(k)
                sv = self.srv.get(k)
                kd = self.kind_of(k)[0] if sv else None
                servers.append({"key": k, "name": self.title_of(k, name) if sv else name, "kind": kd,
                                "up": bool(sv and sv.get("up") is True), "warn": kd is not None and kd != KIND_OF_TASK[task],
                                "runs": sum(1 for r in rs if r["key"] == k and not r.get("off"))})
            wait = next((r["hold"] for r in rs if r["state"] == "queued" and r.get("want")), "")
            if not wait and servers and not any(x["up"] for x in servers) and any(r["state"] == "queued" for r in rs):
                wait = "none of its servers is up: its tasks wait"
            out.append({"task": task, "label": TASK_WORD[task].capitalize() + " tasks", "servers": servers,
                        "picked": task in picks, "wait": wait, "items": len({r["item"] for r in rs}), "runs": len(rs),
                        "want": KIND_OF_TASK[task], "off": sorted({r["server"] for r in rs if r.get("off") and r["server"]
                                                                   and r["key"] not in seen})})
        return out

    def scan_host(self):
        sc = self.cfg["scan"]["host"]
        if sc:
            return sc
        for e in reversed(self.cfg["servers"]):
            return server_url(e["url"])[1]
        return "127.0.0.1"

    def live(self):
        out = {}
        with self.lock:
            for key, s in self.srv.items():
                L = s.get("live")
                if not L:
                    continue
                if L.get("chat"):
                    out[key] = {"label": self.title_of(key), "chat": True, "elapsed": round(time.time() - L["t0"], 1)}
                    continue
                el = max(time.time() - (L["first"] or time.time()), 1e-6)
                out[key] = {"label": self.title_of(key), "job": L["job"], "id": L["id"], "run": L["run"],
                            "text": L["text"], "reasoning": L["reasoning"], "tokens": L["tokens"],
                            "tps": round(L["tokens"] / el, 1) if L["first"] and L["tokens"] > 1 else None,
                            "elapsed": round(time.time() - L["t0"], 1), "so": L.get("so")}
            for lane, L in self.lives.items():           # the cloud lanes, each a request of its own
                k = L.get("key")
                if L.get("chat"):
                    out["cloud " + lane] = {"label": self.title_of(k), "chat": True, "cloud": True,
                                            "elapsed": round(time.time() - L["t0"], 1)}
                    continue
                el = max(time.time() - (L["first"] or time.time()), 1e-6)
                out["cloud " + lane] = {"label": self.title_of(k), "job": L["job"], "id": L["id"], "run": L["run"],
                                        "text": L["text"], "reasoning": L["reasoning"], "tokens": L["tokens"],
                                        "tps": round(L["tokens"] / el, 1) if L["first"] and L["tokens"] > 1 else None,
                                        "elapsed": round(time.time() - L["t0"], 1), "cloud": True, "so": L.get("so")}
        return out

    def detail(self, jid, ver):
        with self.lock:
            j = self.jobs.get(jid)
            if not j:
                raise Bad("no such job")
            if ver == j["ver"]:
                return {"same": True}
            rows = []
            for n, r in enumerate(j["runs"]):
                res = r["res"] or {}
                t = res.get("timings") or {}
                so = r.get("kind") == "systemone"
                rows.append([n, r["id"], r["run"], r["server"], r["state"], res.get("first_token_s"), res.get("total_s"),
                             (res.get("usage") or {}).get("completion_tokens"),
                             t.get("predicted_per_second", res.get("tokens_per_s")),
                             (so_words(res.get("answers")) if so else res.get("reply") or "")[:140],
                             (r["error"] or r["hold"] or r.get("note") or "")[:200], r["item"],
                             res.get("cost_usd") if _money(res.get("cost_usd")) else None, r.get("kind") or "chat",
                             bool(r.get("off"))])
            return {"ver": j["ver"], "rows": rows, "last": self.newest_done(j)}

    @staticmethod
    def newest_done(j):
        """The row a running job's tables follow (1.12): of the runs its servers ended last, the one furthest down.
        Two servers work through the list at their own pace, so following whichever ended a run last would throw the
        table up and down; a server that has ended nothing for a while no longer counts. None: nothing to follow."""
        fins = (j.get("fins") or {}).values() if j["state"] == "running" else ()
        late = max((t for t, _ in fins), default=0) - NEWEST_S
        runs = [r for t, r in fins if t >= late]
        return max((n for n, r in enumerate(j["runs"]) if any(r is x for x in runs)), default=None) if runs else None

    def feed_rows(self, ver):
        """The Payloads tab: every job request this session sent, newest first - its server, its jobpack and item,
        its outcome and figures. Chat is never in it."""
        with self.lock:
            if ver == self.feed_ver:
                return {"same": True}
            rows = []
            for jid, n in reversed(self.feed):
                j = self.jobs.get(jid)
                if not j or n >= len(j["runs"]):
                    continue
                r, res = j["runs"][n], j["runs"][n]["res"] or {}
                u, t = res.get("usage") or {}, res.get("timings") or {}
                rows.append({"at": r.get("started"), "key": r["key"], "label": self.title_of(r["key"]),
                             "server": r["server"], "job": jid, "jobName": j["title"], "n": n, "id": r["id"],
                             "run": r["run"], "state": r["state"], "pt": u.get("prompt_tokens", u.get("input_tokens")),
                             "ct": u.get("completion_tokens"), "tps": t.get("predicted_per_second", res.get("tokens_per_s")),
                             "first": res.get("first_token_s"), "total": res.get("total_s"), "error": r["error"][:160],
                             "cost": res.get("cost_usd") if _money(res.get("cost_usd")) else None,
                             "provider": res.get("provider") or (self.srv.get(r["key"]) or {}).get("pname") or ""})
            return {"ver": self.feed_ver, "rows": rows}

    def log_tail(self, key, fname, off):
        """A server's log for the Terminal tab: its newest srv_<slot>_*.log in PandorumLLM's log folder - from where the
        page stopped reading, or its last 256 KB when the file is new to the page or was started again."""
        with self.lock:
            s = self.srv.get(key)
            slot, ld = (s or {}).get("slot"), self.panel["logdir"]
            host = (s or {}).get("host")
        if (s or {}).get("cloud"):
            return {"file": "", "off": 0, "text": "", "reset": True, "why": "A cloud model keeps no log on this PC."}
        if not slot and host not in (None, "127.0.0.1", "localhost", "::1"):
            return {"file": "", "off": 0, "text": "", "reset": True,
                    "why": "This server runs on another PC, and its log stays there: open PandorumLLM on that PC to read it."}
        path = srv_log(ld, slot)
        if not path:
            return {"file": "", "off": 0, "text": "", "reset": True,
                    "why": "no log: this server is not one of PandorumLLM's" if not slot else "no srv_%s_*.log yet" % slot}
        name = os.path.basename(path)
        try:
            size = os.path.getsize(path)
            reset = name != fname or off > size or off < 0
            start = max(0, size - LOG_FIRST) if reset else off
            with open(path, "rb") as fh:
                fh.seek(start)
                data = fh.read(min(size - start, 4 << 20))
        except OSError as e:
            return {"file": name, "off": 0, "text": "", "reset": True, "why": "the log did not read: " + said(e, 120)}
        if reset and start > 0:                   # begin on a whole line
            nl = data.find(b"\n")
            data, start = (data[nl + 1:], start + nl + 1) if nl >= 0 else (data, start)
        end = data.rfind(b"\n")                   # stop on a whole line: the rest is read next time
        if end < 0 and len(data) < (1 << 20):
            return {"file": name, "off": start, "text": "", "reset": reset}
        data = data[:end + 1] if end >= 0 else data
        return {"file": name, "off": start + len(data), "text": data.decode("utf-8", "replace"), "reset": reset}

    def payload(self, jid, n):
        with self.lock:
            j = self.jobs.get(jid)
            if not j or not 0 <= n < len(j["runs"]):
                raise Bad("no such run")
            r = j["runs"][n]
            s = self.srv.get(r["key"]) or {}
            out = {"id": r["id"], "run": r["run"], "server": r["server"], "label": self.title_of(r["key"]),
                   "state": r["state"], "error": r["error"] or r["hold"], "job": j["title"],
                   "request": _short_images(r["body"]) if r["body"] else None, "response": r["res"]}
            if s.get("cloud"):
                out["provider"] = s.get("pname") or ""
            if r["state"] == "running":
                L = r.get("live") if s.get("cloud") else s.get("live")
                if L and L.get("id") == r["id"] and L.get("run") == r["run"]:
                    out["response"] = {"reply": L["text"], "reasoning": L["reasoning"], "streaming": True}
            return out

    @staticmethod
    def saved(j):
        """Whether a done job's zip was downloaded since its last run ended. One done before 1.11, which first noted
        the downloads, counts as downloaded (owner, 2026-12-25): nothing says which of those were."""
        ended = j["ended"] or 0
        return j["state"] == "done" and (ended < ZIPS_NOTED or bool(j.get("zipped") and j["zipped"] >= ended))

    def zipped(self, jid):
        """The page's Download zip was pressed (1.11): the card says so by its colour, also after a restart, until a
        retry gives the job results that zip has not."""
        with self.lock:
            j = self.jobs.get(jid)
            if j:
                j["zipped"] = time.time()
                self.touch(j)
                self.save_state(j)

    def zip_bytes(self, jid):
        """The result zip: results.jsonl and summary.json, nothing local in either. Built from a copy taken under the
        lock, so the workers and the page never wait for it."""
        with self.lock:
            j = self.jobs.get(jid)
            if not j:
                raise Bad("no such job")
            runs = [dict(r) for r in j["runs"] if r["state"] in ("done", "failed")]
            head = {k: j.get(k) for k in ("title", "name", "sha", "started", "ended", "description", "kind")}
            counts, total, inc = self.counts(j), len(j["runs"]), self.cfg["include_messages"]
            check = self.check_rows(j) if j.get("kind") == "check" else None
            jc, retries = dict(j["cloud"]), len(j.get("retried") or [])
            kinds = {}
            for r in j["runs"]:
                k = kinds.setdefault(r.get("kind") or "chat", {"runs": 0, "done": 0, "servers": set()})
                k["runs"] += 1
                k["done"] += r["state"] == "done"
                if r["server"]:
                    k["servers"].add(r["server"])
        cache = {}
        lines = [jbytes(self.result_line(r, inc, cache)) for r in runs]
        per = {}
        for r in runs:
            res = r["res"] or {}
            p = per.setdefault(r["server"], {"model": "", "models": {}, "runs": 0, "ok": 0, "first": [], "total": [],
                                             "tps": [], "provider": "", "usd": 0.0, "costed": 0})
            p["runs"] += 1
            p["model"] = p["model"] or res.get("model") or ""
            if res.get("model"):                         # each model its runs were sent to, with how many (1.7)
                p["models"][res["model"]] = p["models"].get(res["model"], 0) + 1
            p["provider"] = p["provider"] or res.get("provider") or ""
            if _money(res.get("cost_usd")):
                p["usd"] += res["cost_usd"]
                p["costed"] += 1
            if r["state"] == "done":
                p["ok"] += 1
                for k, v in (("first", res.get("first_token_s")), ("total", res.get("total_s")),
                             ("tps", (res.get("timings") or {}).get("predicted_per_second", res.get("tokens_per_s")))):
                    if isinstance(v, (int, float)) and not isinstance(v, bool):
                        p[k].append(v)
        servers = {}
        for k, v in sorted(per.items()):
            servers[k] = {"model": v["model"], "runs": v["runs"], "ok": v["ok"], "first_token_s": _stats(v["first"]),
                          "total_s": _stats(v["total"]), "tokens_per_s": _stats(v["tps"])}
            if len(v["models"]) > 1:      # a name whose runs went to more than one model: each, never the first alone
                servers[k]["models"] = v["models"]
            if v["provider"]:         # a cloud model: its provider by the owner's name, and the costs it reported
                servers[k].update(provider=v["provider"], cost_usd=round(v["usd"], 6), runs_with_cost=v["costed"])
        summary = {"tool": TOOL, "version": VERSION, "title": head["title"], "jobpack": head["name"],
                   "file_sha256": head["sha"][:64], "counts": counts, "runs": total, "servers": servers,
                   "started_utc": _utc(head["started"]), "ended_utc": _utc(head["ended"])}
        if retries:                                      # 1.5.1: how many times it was retried; never when
            summary["retries"] = retries
        if kinds.get("systemone"):                       # chat and decision tasks: runs, done, and the servers of each
            summary["tasks"] = {TASK_WORD[k]: dict(v, servers=sorted(v["servers"])) for k, v in kinds.items()}
        if jc["requests"]:
            summary["cloud"] = {"requests": jc["requests"], "cost_usd": round(jc["usd"], 6), "requests_with_cost": jc["costed"]}
        if head["description"]:
            summary["description"] = head["description"]
        if check is not None:
            summary["checks"] = check
        buf = io.BytesIO()
        with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as z:
            for name, data in (("results.jsonl", b"\n".join(lines) + (b"\n" if lines else b"")),
                               ("summary.json", jbytes(summary, indent=1) + b"\n")):
                zi = zipfile.ZipInfo(name, date_time=time.gmtime(head["ended"] or time.time())[:6])
                zi.compress_type = zipfile.ZIP_DEFLATED
                z.writestr(zi, data)
        return buf.getvalue(), safe_name(head["title"])

    # -- chat: one conversation per server, in memory only; never in a log, a payload or a file
    def conv(self, key, make=True):
        if key not in self.srv:
            raise Bad("no such server")
        c = self.chats.get(key)
        if c is None and make:
            d = self.cfg["defaults"]
            self.chat_seq += 1                            # one counter for every version: a message is never missed
            c = self.chats[key] = {"key": key, "ver": self.chat_seq, "msgs": [], "pending": [], "up": None,
                                   "system": "", "temperature": d["temperature"], "max_tokens": d["max_tokens"],
                                   "thinking": d["thinking"]}
        return c

    def _bump(self, c, m=None):
        self.chat_seq += 1
        c["ver"] = self.chat_seq
        if m is not None:
            m["ver"] = self.chat_seq
        self.chat_cv.notify_all()

    def chat_attach(self, key, name, data):
        with self.lock:
            c = self.conv(key)
            s = self.srv[key]
            a = attachment(name, data, s.get("vision") if s.get("model") else None)
            imgs = sum(1 for x in c["pending"] if x["kind"] == "image")
            if a["kind"] == "image" and imgs >= ATT_IMAGES:
                raise Bad("4 images a message at most")
            if len(c["pending"]) >= ATT_FILES:
                raise Bad("8 files a message at most")
            held = sum(x["size"] for m in c["msgs"] for x in m.get("atts", [])) + sum(x["size"] for x in c["pending"])
            if held + a["size"] > CHAT_HOLD_MAX:
                raise Bad("this conversation holds %d MB of files already: Clear it to add more" % (held >> 20))
            a["id"] = secrets.token_hex(6)
            c["pending"].append(a)
            self._bump(c)
            return _att_view(a)

    def chat_unattach(self, key, aid):
        with self.lock:
            c = self.conv(key)
            n = len(c["pending"])
            c["pending"] = [a for a in c["pending"] if a["id"] != aid]
            if len(c["pending"]) == n:
                raise Bad("no such attachment")
            self._bump(c)
        return {"ok": True}

    def chat_file(self, key, aid):
        """An image's own bytes, as attached, for the page to show again after a reload: never anything else."""
        with self.lock:
            c = self.conv(key, make=False) or {"msgs": [], "pending": []}
            for a in list(c["pending"]) + [a for m in c["msgs"] for a in m.get("atts", [])]:
                if a["id"] == aid and a["kind"] == "image" and image_kind(a["data"][:16]):
                    return a["mime"], a["data"]
        raise Bad("no such image")

    def chat_set(self, key, b):
        with self.lock:
            c = self.conv(key)
            if "system" in b:
                if not isinstance(b["system"], str) or len(b["system"]) > 16384:
                    raise Bad("the system prompt is text of 16 KB at most")
                c["system"] = clean(b["system"])
            if "temperature" in b:
                c["temperature"] = _num(b["temperature"], "temperature", float, 0.0, 2.0)
            if "max_tokens" in b:
                c["max_tokens"] = _num(b["max_tokens"], "max tokens", int, 1, self.cfg["caps"]["max_tokens"])
            if "thinking" in b:
                if not isinstance(b["thinking"], bool):
                    raise Bad("thinking is on or off")
                c["thinking"] = b["thinking"]
            self._bump(c)
        return {"ok": True}

    def chat_send(self, key, text):
        if not isinstance(text, str):
            raise Bad("a message is text")
        text = clean(text)
        if len(text) > CHAT_TEXT_MAX:
            raise Bad("a message is 64 KB of text at most: attach a longer text as a file")
        with self.lock:
            c = self.conv(key)
            s = self.srv[key]
            if self.play_pause:
                raise Bad("paused while you play: nothing is sent")
            if s.get("cloud") and s.get("up") is not True:
                raise Bad(self.gate(key) or "its provider has no key")
            if s.get("up") is not True:
                raise Bad("this server is not up")
            if self.kind_of(key)[0] == "decision":
                raise Bad("this is a decision model: it answers a jobpack's System One questions and writes no text. "
                          "If it is a text model, set its card's switch to Text")
            if c["msgs"] and c["msgs"][-1]["state"] in ("waiting", "streaming"):
                raise Bad("a reply is on its way: wait for it, or Stop it")
            if not text.strip() and not c["pending"]:
                raise Bad("type a message or attach a file")
            if any(a["kind"] == "image" for a in c["pending"]) and s.get("vision") is not True:
                raise Bad("this server's model takes no images: remove them first")
            now = time.time()
            u = {"id": secrets.token_hex(6), "role": "user", "text": text, "atts": c["pending"], "state": "done",
                 "at": now, "ver": 0}
            a = {"id": secrets.token_hex(6), "role": "assistant", "text": "", "reasoning": "", "atts": [],
                 "state": "waiting", "at": now, "queued": now, "ver": 0, "error": "", "stats": None,
                 "model": s.get("model") or "", "name": self.title_of(key)}
            c["pending"] = []
            c["msgs"] += [u, a]
            self._bump(c, u)
            self._bump(c, a)
            self.wake.notify_all()
        return {"ok": True}

    def chat_begin(self, key, c, m, lane=None):
        """A waiting chat message goes now: checked against its server once more (a cloud one on one of its
        provider's lanes)."""
        if m["state"] != "waiting":
            return False
        s = self.srv[key]
        u = c["msgs"][-2] if len(c["msgs"]) >= 2 else None
        if u and any(a["kind"] == "image" for a in u["atts"]) and s.get("vision") is False:
            self._chat_end(c, m, "failed", "this server's model takes no images")
            return False
        m.update(state="streaming", started=time.time(), model=s.get("model") or m["model"], name=self.title_of(key))
        m.pop("not_before", None)
        m.pop("note", None)
        LOG("chat", "a message goes to %s" % m["name"])
        live = {"chat": True, "t0": time.time(), "key": key}
        if lane:
            m["tries"] = m.get("tries", 0) + 1
            self.lives[lane] = live
        else:
            s["live"] = live
        self._bump(c, m)
        return True

    def chat_body(self, c):
        """The request: the system prompt, every exchange that got a reply, and the message being answered; a text
        file inlined as a fenced block under its name, an image as an image_url part with a data URL."""
        msgs = [{"role": "system", "content": c["system"]}] if c["system"].strip() else []
        ms = c["msgs"]
        for i in range(0, len(ms) - 1, 2):
            u, a = ms[i], ms[i + 1]
            last = i + 1 == len(ms) - 1
            if not last and not (a["state"] in ("done", "stopped") and a["text"].strip()):
                continue                                  # a turn with no reply: left out, so roles alternate
            text = u["text"]
            files = [fenced(x["name"], x["text"], x["lang"]) for x in u["atts"] if x["kind"] == "text"]
            if files:
                text = (text.rstrip() + "\n\n" if text.strip() else "") + "\n\n".join(files)
            imgs = [x for x in u["atts"] if x["kind"] == "image"]
            if imgs:
                content = ([{"type": "text", "text": text}] if text.strip() else []) + [
                    {"type": "image_url", "image_url": {"url": "data:%s;base64,%s" % (x["mime"], base64.b64encode(x["data"]).decode("ascii"))}}
                    for x in imgs]
            else:
                content = text
            msgs.append({"role": "user", "content": content})
            if not last:
                msgs.append({"role": "assistant", "content": a["text"]})
        p = {"max_tokens": c["max_tokens"], "temperature": c["temperature"], "thinking": c["thinking"]}
        s = self.srv.get(c["key"]) or {}
        if s.get("cloud"):
            return self.body_of(c["key"], msgs, p)
        return body_for(msgs, p, cache=True)

    def chat_execute(self, key, c, m, lane=None):
        s = self.srv[key]
        timeout = self.cfg["caps"]["timeout_s"]
        cloud, p, k = bool(s.get("cloud")), None, None
        if cloud:                                         # its provider's key, read for this one request
            with self.lock:
                p = self.providers.get(s.get("provider"))
            try:
                if p is None:
                    raise Bad("its provider is no longer set")
                k = KEYS.get(p["id"], p["host"])
            except Bad as e:
                with self.lock:
                    self.count_cloud(s.get("provider") or "", None, -1)
                    if p is not None:
                        self.key_bad.add(p["id"])
                        s.update(up=False, error="%s: %s" % (p["name"], e))
                    self._chat_end(c, m, "failed", "%s: %s" % (p["name"] if p else "its provider", e))
                return
        with self.lock:
            body = self.chat_body(c)
            up = CloudUpstream(p, k, body, timeout) if cloud else Upstream(s["host"], s["port"], body, timeout)
            c["up"] = up
            if cloud:
                self.flying.add(up)
            else:
                s["up_req"] = up
                if self.play_pause:
                    up.cut("pause")
            if m.get("stop"):
                up.cut("stop")
            if self.stop:
                up.cut("quit")
        t0 = time.time()

        def on_delta(t, rt):
            with self.lock:
                if t:
                    m["text"] += t
                if rt:
                    m["reasoning"] += rt
                self._bump(c, m)
        try:
            kind, x = up.run(on_delta)
        except Exception:
            kind, x = "broke", None
        with self.lock:
            c["up"] = None
            if cloud:
                self.flying.discard(up)
            else:
                s.pop("up_req", None)
            if m not in c["msgs"]:                        # cleared meanwhile
                return
            t1 = time.time()
            if kind == "ok":
                u = x["usage"]
                tps = x["timings"].get("predicted_per_second")
                if not isinstance(tps, (int, float)) and isinstance(u.get("completion_tokens"), int) and up.first:
                    tps = u["completion_tokens"] / max(t1 - up.first, 1e-6)
                m["stats"] = {"first_token_s": round(up.first - t0, 3) if up.first else None,
                              "tokens_per_s": round(tps, 1) if isinstance(tps, (int, float)) else None,
                              "prompt_tokens": u.get("prompt_tokens"), "completion_tokens": u.get("completion_tokens"),
                              "total_s": round(t1 - t0, 2), "finish_reason": x["finish_reason"]}
                if cloud:
                    s["error"] = ""
                    if "cost_usd" in x:                   # a cost the provider reported: counted, and shown
                        m["stats"]["cost_usd"] = x["cost_usd"]
                        self.count_cost(p["id"], x["cost_usd"])
                return self._chat_end(c, m, "done", "")
            if kind == "cut" and x == "pause":            # held: it goes again once the game is done
                m.update(text="", reasoning="", state="waiting", queued=time.time(), held=True)
                self._bump(c, m)
                return
            if kind == "cut" and x in ("stop", "quit"):
                return self._chat_end(c, m, "stopped", "stopped")
            if kind == "cut" and x == "deadline":
                return self._chat_end(c, m, "stopped", "stopped at %d s" % timeout)
            if kind in ("http", "error") and decision_error(x[1] if kind == "http" else x):
                self.mark(key, "decision")                # it is a decision model: marked so, at once
                return self._chat_end(c, m, "failed", "this is a decision model, which writes no text: it answers a "
                                                      "jobpack's System One questions")
            if cloud:
                return self._chat_cloud_end(c, m, s, p, kind, x, up, timeout)
            if kind == "http":
                return self._chat_end(c, m, "failed", "the server said %d%s" % (x[0], ": " + x[1] if x[1] else ""))
            if kind == "error":
                return self._chat_end(c, m, "failed", "the server said: " + x)
            return self._chat_end(c, m, "failed", "the server did not answer: " + outcome_words(kind, x, timeout))

    def _chat_cloud_end(self, c, m, s, p, kind, x, up, timeout):
        """A cloud chat reply that did not come: a 429 or 5xx answer, or a network fault, sends it again after
        Retry-After or a short wait (three sends at most, the message waiting in its place meanwhile); a redirect,
        a refused key or a name that leads home fails it, saying so."""
        name = p["name"]
        again = None
        if kind == "http":
            code, msg = x
            words = "%s said %d%s" % (name, code, ": " + msg if msg else "")
            if 300 <= code < 400:
                return self._chat_end(c, m, "failed", "%s answered %d, a redirect, and LLM Jobrunner follows none"
                                      % (name, code))
            if code in (401, 403):
                s["error"] = "%s refused its key (%d)%s" % (name, code, ": " + msg if msg else "")
            if code == 429 or code >= 500:
                again = (words, up.retry_after)
            else:
                return self._chat_end(c, m, "failed", words)
        elif kind == "error":
            return self._chat_end(c, m, "failed", "%s said: %s" % (name, x))
        elif kind in ("blocked", "tls"):
            self.count_cloud(p["id"], None, -1)
            s["error"] = "%s: %s" % (name, outcome_words(kind, x, timeout))
            return self._chat_end(c, m, "failed", s["error"])
        else:
            if kind in ("refused", "noanswer"):
                self.count_cloud(p["id"], None, -1)
            again = (outcome_words(kind, x, timeout), None)
        if m.get("tries", 1) >= CLOUD_TRIES:
            return self._chat_end(c, m, "failed", "it was sent %d times: %s" % (m.get("tries", 1), again[0]))
        w = retry_wait(again[1], m.get("tries", 1))
        if w is None:
            return self._chat_end(c, m, "failed", "%s, and asks to wait more than %d s" % (again[0], RETRY_AFTER_MAX))
        m.update(text="", reasoning="", state="waiting", not_before=time.time() + w,
                 note="%s: sent again in %d s" % (again[0], math.ceil(w)))
        self._bump(c, m)
        self.wake.notify_all()

    def _chat_end(self, c, m, state, err):
        m.update(state=state, error=err)
        m.pop("held", None)
        self._bump(c, m)
        if state not in ("waiting", "streaming"):
            LOG("chat", "a reply from %s: %s%s%s" % (
                m.get("name") or "a server", state, " after %.1f s" % (time.time() - m["started"]) if m.get("started") else "",
                ": " + said(err, 200) if err else ""), "warn" if state == "failed" else "info")

    def chat_stop(self, key):
        """Stop: a reply on its way is cut upstream (the server stops generating; what came is kept); a message still
        waiting is taken back."""
        with self.lock:
            c = self.conv(key)
            m = c["msgs"][-1] if c["msgs"] else None
            if not m or m["state"] not in ("waiting", "streaming"):
                return {"ok": True}
            if m["state"] == "waiting":
                self._chat_end(c, m, "cancelled", "cancelled before it was sent")
            else:
                m["stop"] = True
                if c.get("up"):
                    c["up"].cut("stop")
        return {"ok": True}

    def chat_clear(self, key):
        with self.lock:
            c = self.conv(key)
            if c.get("up"):
                c["up"].cut("clear")
            c["msgs"], c["pending"] = [], []
            self._bump(c)
        return {"ok": True}

    def chat_wait(self, c, s):
        """Why a waiting message waits, in words the composer shows."""
        key = c["key"]
        if s.get("cloud"):
            g = self.gate(key)
            m = c["msgs"][-1] if c["msgs"] else {}
            if g:
                return "waits: " + g
            if m.get("not_before", 0) > time.time():
                return "waits: " + (m.get("note") or "it goes again in a moment")
            p = self.providers.get(s.get("provider")) or {}
            busy = sum(1 for ln in self.lives if ln.startswith(str(p.get("id")) + "#"))
            if p and busy >= p["concurrency"]:
                return "waits for one of %s's %d lanes, each a request at a time" % (p["name"], p["concurrency"])
            return "sending..."
        g = self.gate(key) if key in self.srv else "its server is gone"
        if g == "down":
            return "waits: the server does not answer"
        if g == "no /slots":
            return "waits: its use by the game cannot be seen (no /slots)"
        if g:
            return "waits: " + g
        if s.get("inflight") and not c.get("up"):
            return "waits for the job item running on this server, then goes first"
        if s.get("busy"):
            return "waits: the server is busy with a request this tool did not send"
        return "sending..."

    def chat_view(self, key, ver):
        with self.lock:
            c = self.conv(key)
            if ver == c["ver"]:
                return {"same": True}
            s = self.srv[key]
            out = []
            for m in c["msgs"]:
                if m["ver"] > ver or ver == 0:
                    out.append({k: m.get(k) for k in ("id", "role", "text", "reasoning", "state", "at", "error",
                                                      "stats", "model", "name", "held", "ver")}
                               | {"atts": [_att_view(a) for a in m["atts"]]})
            last = c["msgs"][-1] if c["msgs"] else None
            return {"ver": c["ver"], "ids": [m["id"] for m in c["msgs"]], "msgs": out,
                    "pending": [_att_view(a) for a in c["pending"]], "system": c["system"],
                    "temperature": c["temperature"], "max_tokens": c["max_tokens"], "thinking": c["thinking"],
                    "wait": self.chat_wait(c, s) if last and last["state"] == "waiting" else "",
                    "name": self.title_of(key), "model": s.get("model") or "", "vision": s.get("vision") is True,
                    "up": s.get("up") is True, "cloud": bool(s.get("cloud")), "provider": s.get("pname") or ""}

    def chat_export(self, key):
        """The conversation as Markdown: the server's name and model, never its address or port; attachments listed by
        name."""
        with self.lock:
            c = self.conv(key)
            s = self.srv[key]
            name = self.title_of(key, "a llama-server")
            model = next((m["model"] for m in reversed(c["msgs"]) if m.get("model")), "") or s.get("model") or ""
            lines = ["# Chat with %s" % name, ""]
            if s.get("cloud"):                            # its provider by the owner's name: never its address or key
                lines.append("- Provider: %s (cloud)" % (s.get("pname") or "a cloud provider"))
            if model:
                lines.append("- Model: %s" % model)
            lines.append("- Exported: %s" % time.strftime("%Y-%m-%d %H:%M"))
            lines.append("- Temperature %s, max tokens %d, thinking %s" % (c["temperature"], c["max_tokens"],
                                                                          "on" if c["thinking"] else "off"))
            if c["system"].strip():
                lines += ["", "System prompt:", ""] + ["> " + x for x in c["system"].splitlines()]
            for m in c["msgs"]:
                who = "You" if m["role"] == "user" else name
                lines += ["", "## %s (%s)" % (who, time.strftime("%H:%M", time.localtime(m["at"]))), ""]
                if m.get("reasoning"):
                    lines += ["> Thinking:", ">"] + ["> " + x for x in m["reasoning"].splitlines()] + [""]
                if m["text"]:
                    lines.append(m["text"])
                elif m["role"] == "user":
                    lines.append("*(files only)*")
                else:
                    lines.append("*(%s)*" % (m.get("error") or m["state"]))
                if m["atts"]:
                    lines += ["", "Attached: " + ", ".join("%s (%s, %s)" % (a["name"], a["kind"], _kb(a["size"]))
                                                          for a in m["atts"])]
                st = m.get("stats") or {}
                bits = []
                if isinstance(st.get("first_token_s"), (int, float)):
                    bits.append("first token %.2f s" % st["first_token_s"])
                if isinstance(st.get("tokens_per_s"), (int, float)):
                    bits.append("%.1f tokens/s" % st["tokens_per_s"])
                if isinstance(st.get("completion_tokens"), int):
                    bits.append("%s + %d tokens" % (st.get("prompt_tokens") if isinstance(st.get("prompt_tokens"), int) else "?",
                                                    st["completion_tokens"]))
                if _money(st.get("cost_usd")):
                    bits.append("%s, as reported" % usd(st["cost_usd"]))
                if m["state"] in ("stopped", "failed", "cancelled"):
                    bits.append(m.get("error") or m["state"])
                if bits and m["role"] == "assistant":
                    lines += ["", "*" + " \u00b7 ".join(bits) + "*"]
            fname = "chat-%s-%s.md" % (re.sub(r"[^A-Za-z0-9_-]+", "-", name).strip("-")[:40] or "server",
                                       time.strftime("%Y-%m-%d"))
            return fname, "\n".join(lines).rstrip() + "\n"


def _att_view(a):
    return {k: a.get(k) for k in ("id", "kind", "name", "mime", "size", "w", "h", "lang")}


def _same(t):
    """A name as two servers' are compared: case and runs of spaces aside."""
    return " ".join(str(t).split()).casefold()


def _kb(n):
    return "%.1f MB" % (n / 1048576) if n >= 1 << 20 else "%d KB" % max(1, round(n / 1024))


def _f(v):
    return float(v) if isinstance(v, (int, float)) and not isinstance(v, bool) else 0.0


def job_title(fname, t):
    """A jobpack's name on the page, its folder and its zip: the request file's title and the day it was dropped."""
    return "%s %s" % (_stem(fname)[:100], time.strftime("%Y-%m-%d", time.localtime(t or time.time())))


RESERVED_RX = re.compile(r"(?i)(CON|PRN|AUX|NUL|COM[0-9\u00b9\u00b2\u00b3]|LPT[0-9\u00b9\u00b2\u00b3]|CONIN\$|CONOUT\$)")


def safe_name(title):
    """A title as a Windows file name, the same on the card, the folder and the zip: what a file name cannot hold
    made a dash; no control, format or line-separator character; no dot or space at either end; and never a device
    name (NUL, CON, AUX, PRN, COMn, LPTn), which gets a _ before it."""
    t = "".join(c for c in clean(str(title)) if unicodedata.category(c) not in ("Cc", "Cf", "Zl", "Zp"))
    t = re.sub(r'[<>:"/\\|?*]+', "-", t).strip(" .-")[:120].strip(" .-") or "jobpack"
    if RESERVED_RX.fullmatch(t.split(".")[0].rstrip(" ")):
        t = "_" + t
    return t


def _short_images(body):
    """A request for the payload log: an image's base64 said by its size, so the log stays readable."""
    def cut(o):
        if isinstance(o, dict):
            return {k: (("%s\u2026 (%d KB)" % (v[:40], len(v) // 1365)) if k == "url" and isinstance(v, str) and len(v) > 200 else cut(v))
                    for k, v in o.items()}
        if isinstance(o, list):
            return [cut(x) for x in o]
        return o
    return cut(body)


def _stats(v):
    if not v:
        return None
    s = sorted(v)
    return {"median": round(statistics.median(s), 3), "p90": round(s[max(0, -(-len(s) * 9 // 10) - 1)], 3),
            "max": round(s[-1], 3)}


def _utc(t):
    return time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime(t)) if t else None


# ---------------------------------------------------------------------------------------------------------- Find servers
class Scan:
    """Find servers: a host's ports, 4 at a time, each asked for /props, else /v1/models, 1 s a request; what answers
    is listed with its model and context. 200 ports a scan at most; Cancel stops it within a second."""

    def __init__(self, runner):
        self.runner = runner
        self.lock = threading.Lock()
        self.v = {"state": "idle", "host": "", "from": 0, "to": 0, "done": 0, "total": 0, "found": [], "id": 0}
        self.cancelled = False

    def start(self, host, a, b):
        host = host_check(host)
        if not (_int(a, 1, 65535) and _int(b, 1, 65535) and a <= b):
            raise Bad("the ports are 1 to 65535, the first not above the last")
        if b - a + 1 > 200:
            raise Bad("200 ports a scan at most (%d asked)" % (b - a + 1))
        with self.lock:
            if self.v["state"] == "running":
                raise Bad("a scan is running: cancel it first")
            self.cancelled = False
            self.v = {"state": "running", "host": host, "from": a, "to": b, "done": 0, "total": b - a + 1,
                      "found": [], "id": self.v["id"] + 1}
        threading.Thread(target=self._run, args=(host, a, b, self.v["id"]), daemon=True).start()
        return self.view()

    def cancel(self):
        with self.lock:
            self.cancelled = True
        return self.view()

    def _run(self, host, a, b, sid):
        ports = list(range(a, b + 1))
        lock = threading.Lock()

        def one():
            while True:
                with lock:
                    if not ports or self.cancelled or self.runner.stop:
                        return
                    port = ports.pop(0)
                try:
                    info = read_info(host, port, SCAN_S)
                    found = {"port": port, "url": "http://" + host_key(host, port), "model": info["model"],
                             "alias": info["alias"], "n_ctx": info["n_ctx"], "vision": info["vision"],
                             "kind": info["kind"]}
                except Exception:
                    found = None
                with self.lock:
                    if self.v["id"] != sid:
                        return
                    self.v["done"] += 1
                    if found:
                        self.v["found"].append(found)
                        self.v["found"].sort(key=lambda x: x["port"])
        ts = [threading.Thread(target=one, daemon=True) for _ in range(4)]
        for t in ts:
            t.start()
        for t in ts:
            t.join()
        with self.lock:
            if self.v["id"] == sid:
                self.v["state"] = "cancelled" if self.cancelled else "done"

    def view(self):
        with self.lock:
            v = json.loads(json.dumps(self.v))
        listed = {server_url(e["url"])[0] for e in self.runner.cfg["servers"]}
        for f in v["found"]:
            f["listed"] = server_url(f["url"])[0] in listed
        return v


# ---------------------------------------------------------------------------------------------------------- update
UPDATE_MAX = 32 << 20                                         # a release zip
UNPACKED_MAX = 96 << 20
MEMBERS_MAX = 500
NEVER = ("llm_jobrunner.config.json", "llm_jobrunner.keys.json", "llm_jobrunner.port", "llm_jobrunner-start.log",
         "update", "jobrunner-out", "logs")
TOOL_RX = re.compile(r'^TOOL = "([A-Za-z0-9_]+)"[ \t]*$', re.M)
VERSION_RX = re.compile(r'^VERSION = "(\d{1,4}(?:\.\d{1,4}){1,3})"[ \t]*$', re.M)
LINE_RX = re.compile(r"([0-9a-f]{64})  (.+)")
BAD_CHAR_RX = re.compile(r'[\x00-\x1f\x7f<>:"\\|?*]')


def safe_rel(path):
    """A path inside the tool's folder: relative, '/' only, no '..' or '.', no drive, no refused character, no part
    ending in a dot or a space, no device name, no 8.3 short name."""
    if not isinstance(path, str) or not path or len(path) > 300 or path.startswith("/") or BAD_CHAR_RX.search(path):
        return False
    for part in path.split("/"):
        if part in ("", ".", "..") or part.endswith((".", " ")) or re.search(r"~[0-9]", part):
            return False
        if RESERVED_RX.fullmatch(part.split(".", 1)[0]):
            return False
    return True


def never_touched(rel):
    """A file an update never writes: the settings, the port file, the logs, the update folder, the default
    output folder, and the output folder Settings names when it lies inside the tool's folder."""
    low = rel.casefold()
    keep = list(NEVER)
    out = (App.cfg or {}).get("output_dir") if App.cfg else None
    if out:
        try:
            r = os.path.relpath(out, HERE)
            if not r.startswith("..") and not os.path.isabs(r) and r != ".":
                keep.append(r.replace(os.sep, "/"))
        except ValueError:
            pass
    return any(low == k.casefold() or low.startswith(k.casefold().rstrip("/") + "/") for k in keep)


def parse_manifest(data):
    """manifest.sha256.txt: '<sha256>  <path>' lines, UTF-8, LF; each path safe and listed once; never itself."""
    try:
        text = data.decode("utf-8")
    except UnicodeDecodeError:
        raise Bad("its manifest is not UTF-8 text")
    if text.startswith("\ufeff") or "\r" in text or (text and not text.endswith("\n")):
        raise Bad("its manifest's lines are '<sha256>  <path>', each ending in LF")
    out, seen = {}, set()
    for i, line in enumerate(text.split("\n")[:-1] if text else [], 1):
        m = LINE_RX.fullmatch(line)
        if not m:
            raise Bad("line %d of its manifest is not '<sha256>  <path>'" % i)
        h, rel = m.group(1), m.group(2)
        if not safe_rel(rel) or rel == MANIFEST:
            raise Bad("line %d of its manifest names a path LLM Jobrunner does not write" % i)
        if rel.casefold() in seen:
            raise Bad("its manifest lists one file twice (line %d)" % i)
        seen.add(rel.casefold())
        out[rel] = h
    return out


def manifest_text(entries):
    return "".join("%s  %s\n" % (entries[p], p) for p in sorted(entries, key=lambda p: p.encode("utf-8"))).encode("utf-8")


def _is_link(zi):
    return stat.S_ISLNK((zi.external_attr >> 16) & 0xFFFF) or bool(zi.external_attr & 0x400)


def check_update_zip(data, this=None):
    """An update zip, checked whole before anything is written: one LLMJobrunner/ folder; every name a safe path
    inside it, once; no link, no encrypted or oddly packed entry; sizes capped; manifest.sha256.txt listing every
    file and each file matching its SHA-256; llm_jobrunner.py naming this tool and a version newer than this one;
    and no file the tool never replaces. Nothing in it is run. -> what it holds; raises Bad with the reason."""
    this = this or VERSION
    if len(data) > UPDATE_MAX:
        raise Bad("the file is over %d MB: no release of LLM Jobrunner is that large" % (UPDATE_MAX >> 20))
    try:
        zf = zipfile.ZipFile(io.BytesIO(data))
    except (zipfile.BadZipFile, zipfile.LargeZipFile, OSError, ValueError):
        raise Bad("it is not a zip")
    with zf:
        infos = zf.infolist()
        if len(infos) > MEMBERS_MAX:
            raise Bad("it holds more than %d entries" % MEMBERS_MAX)
        files, seen, declared = {}, set(), 0
        for zi in infos:
            name = zi.orig_filename
            if not name.startswith(TOP + "/"):
                raise Bad("its files are not all inside one %s folder" % TOP)
            rel = name[len(TOP) + 1:]
            is_dir = name.endswith("/")
            rel = rel.rstrip("/") if is_dir else rel
            if rel and not safe_rel(rel):
                raise Bad("it names a path outside the folder, or one Windows refuses: %s" % said(rel, 80))
            if _is_link(zi):
                raise Bad("it holds a link: %s" % said(rel, 80))
            if zi.flag_bits & 0x1:
                raise Bad("it holds an encrypted entry")
            if not is_dir and zi.compress_type not in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED):
                raise Bad("it holds an entry packed in a way LLM Jobrunner does not read")
            k = rel.casefold() + ("/" if is_dir else "")
            if k in seen:
                raise Bad("it names one path twice: %s" % said(rel, 80))
            seen.add(k)
            if is_dir or not rel:
                continue
            if zi.file_size > UPDATE_MAX:
                raise Bad("%s is larger than any file of a release" % said(rel, 80))
            declared += zi.file_size
            files[rel] = zi
        if declared > UNPACKED_MAX:
            raise Bad("it unpacks to more than %d MB" % (UNPACKED_MAX >> 20))
        mzi = files.pop(MANIFEST, None)
        if mzi is None:
            raise Bad("it holds no %s/%s" % (TOP, MANIFEST))
        budget = [UNPACKED_MAX]

        def read(zi, keep):
            h, kept = hashlib.sha256(), []
            with zf.open(zi) as f:
                while True:
                    b = f.read(1 << 16)
                    if not b:
                        break
                    budget[0] -= len(b)
                    if budget[0] < 0:
                        raise Bad("it unpacks to more than %d MB" % (UNPACKED_MAX >> 20))
                    h.update(b)
                    if keep:
                        kept.append(b)
            return h.hexdigest(), b"".join(kept)
        try:
            _, raw = read(mzi, True)
            manifest = parse_manifest(raw)
            unlisted = sorted(set(files) - set(manifest))
            if unlisted:
                raise Bad("its manifest does not list %s" % said(unlisted[0], 80))
            missing = sorted(set(manifest) - set(files))
            if missing:
                raise Bad("its manifest lists %s, which it does not hold" % said(missing[0], 80))
            if SCRIPT not in manifest:
                raise Bad("it holds no %s" % SCRIPT)
            for rel in manifest:
                if never_touched(rel):
                    raise Bad("it would write %s, which an update never touches" % said(rel, 80))
            script = b""
            for rel in sorted(files):
                got, body = read(files[rel], rel == SCRIPT)
                if got != manifest[rel]:
                    raise Bad("%s does not match its SHA-256 in the manifest" % said(rel, 80))
                if rel == SCRIPT:
                    script = body
        except (zipfile.BadZipFile, EOFError, NotImplementedError, RuntimeError, zlib.error, OSError):
            raise Bad("a file in it does not read back as stored")
    src = script.decode("utf-8", "replace")
    tm, vm = TOOL_RX.search(src), VERSION_RX.search(src)
    if not tm or tm.group(1) != TOOL:
        raise Bad("it is not LLM Jobrunner: its %s does not say TOOL = \"%s\"" % (SCRIPT, TOOL))
    if not vm:
        raise Bad("its version does not read")
    if _ver(vm.group(1)) <= _ver(this):
        raise Bad("it is version %s, not newer than this one (%s)" % (vm.group(1), this))
    return {"version": vm.group(1), "sha256": hashlib.sha256(data).hexdigest(), "size": len(data),
            "files": manifest, "exe": "LLMJobrunner.exe" in manifest, "manifest": raw}


def file_sha(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while True:
            b = f.read(1 << 16)
            if not b:
                return h.hexdigest()
            h.update(b)


def read_manifest_here():
    try:
        with open(os.path.join(HERE, MANIFEST), "rb") as fh:
            return parse_manifest(fh.read(1 << 20))
    except (OSError, Bad):
        return None


def install_check():
    """This copy's files against its own manifest, read at each start: a statement, never a repair."""
    m = read_manifest_here()
    if m is None:
        return {"manifest": False, "files": 0, "differ": [], "missing": []}
    differ, missing = [], []
    for rel, h in sorted(m.items()):
        p = os.path.join(HERE, *rel.split("/"))
        try:
            if file_sha(p) != h:
                differ.append(rel)
        except FileNotFoundError:
            missing.append(rel)
        except OSError:
            differ.append(rel)
    return {"manifest": True, "files": len(m), "differ": differ[:20], "missing": missing[:20]}


def update_plan(files):
    """What Install does to each file: replaced, added, unchanged; removed (in this copy's manifest, not the new
    one's); and edited here (differs from this copy's manifest: its copy goes into the backup all the same)."""
    old = read_manifest_here() or {}
    p = {"write": [], "add": [], "same": [], "remove": [], "edited": []}
    for rel, h in sorted(files.items()):
        path = os.path.join(HERE, *rel.split("/"))
        if os.path.isfile(path):
            got = file_sha(path)
            p["same" if got == h else "write"].append(rel)
            if rel in old and got != old[rel]:
                p["edited"].append(rel)
        else:
            p["add"].append(rel)
    for rel in sorted(old):
        if rel not in files and not never_touched(rel) and os.path.isfile(os.path.join(HERE, *rel.split("/"))):
            p["remove"].append(rel)
    return p


def stage_update(data, info, port, sessions):
    """Install's first half, in the running version: the checked zip's files written to update/new/ and each read
    back against its SHA-256, then update/pending.json for the helper. -> the pending file's path."""
    new = os.path.join(UPDATES, "new")
    shutil.rmtree(new, ignore_errors=True)
    os.makedirs(new, exist_ok=True)
    with zipfile.ZipFile(io.BytesIO(data)) as zf:
        for rel, h in info["files"].items():
            dst = os.path.join(new, *rel.split("/"))
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            with zf.open(TOP + "/" + rel) as src, open(dst, "wb") as out:
                shutil.copyfileobj(src, out, 1 << 16)
            if file_sha(dst) != h:
                raise Bad("%s did not write back as checked" % rel)
    with open(os.path.join(new, MANIFEST), "wb") as fh:
        fh.write(info["manifest"])                        # the release's own, byte for byte
    p = {"format": "llm_jobrunner-update/1", "from": VERSION, "to": info["version"], "files": info["files"],
         "old": read_manifest_here(), "port": port, "pid": os.getpid(), "at": time.time(),
         "nonce": secrets.token_hex(16), "sessions": sorted(sessions), "sha256": info["sha256"]}
    path = os.path.join(UPDATES, "pending.json")
    write_atomic(path, jbytes(p))
    return path


def _detach():
    if sys.platform == "win32":
        return {"creationflags": 0x00000200 | 0x08000000, "close_fds": True}   # a new process group, no window
    return {"start_new_session": True, "close_fds": True}


def start_self(args):
    """This folder's llm_jobrunner.py started by the same Python, isolated (-I), with nothing inherited."""
    return subprocess.Popen([sys.executable, "-I", os.path.join(HERE, SCRIPT)] + args, cwd=HERE,
                            stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, **_detach())


def _ulog(text):
    LOG("update", text)
    try:
        os.makedirs(UPDATES, exist_ok=True)
        with open(os.path.join(UPDATES, "update.log"), "a", encoding="utf-8", errors="replace") as fh:
            fh.write("%s %s\n" % (time.strftime("%Y-%m-%d %H:%M:%S"), text))
    except OSError:
        pass


def _copy_over(src, dst, expect=None):
    """src written beside dst, checked, then put in dst's place (a few tries: Windows may hold a file a moment)."""
    os.makedirs(os.path.dirname(dst) or ".", exist_ok=True)
    tmp = dst + ".jrnew"
    shutil.copyfile(src, tmp)
    if expect and file_sha(tmp) != expect:
        os.remove(tmp)
        raise OSError("%s did not write as it should" % os.path.basename(dst))
    for k in range(20):
        try:
            os.replace(tmp, dst)
            return
        except PermissionError:
            if k == 19:
                try:
                    os.remove(tmp)
                except OSError:
                    pass
                raise
            time.sleep(0.25)


def helper_main(pending_path):
    """The swap, run by the version installed now, from its own code - never the new one's: it waits for that
    version's app to stop, backs up every file the update writes or removes, puts the new files in place (this
    script last, so a swap cut off leaves the old one to put things back), starts the new version on the same port
    and waits for it to answer. If a step fails, or the new version does not come up, every file is put back and
    the version before is started again, saying why."""
    try:
        with open(pending_path, "rb") as fh:
            p = json.loads(fh.read(4 << 20))
        if p.get("format") != "llm_jobrunner-update/1" or not isinstance(p.get("files"), dict) \
                or abs(time.time() - float(p.get("at", 0))) > 600:
            raise ValueError("not a fresh update")
        for rel in p["files"]:
            if not safe_rel(rel):
                raise ValueError("a path it does not write")
    except Exception as e:
        _ulog("the update did not start: %s" % type(e).__name__)
        return 1
    stopped = os.path.join(UPDATES, "stopped-" + p["nonce"])
    end = time.time() + 30
    while time.time() < end and not os.path.exists(stopped):
        time.sleep(0.1)
    if not os.path.exists(stopped):                       # it may still run: nothing is changed, nothing started
        _ulog("the running version did not stop within 30 s: nothing was changed")
        _result({"state": "failed", "from": p["from"], "to": p["to"], "nonce": p["nonce"],
                 "text": "the running version did not stop, so nothing was changed"})
        return 1
    _ulog("installing %s over %s" % (p["to"], p["from"]))
    new, backup = os.path.join(UPDATES, "new"), os.path.join(UPDATES, "backup")
    journal = {"from": p["from"], "to": p["to"], "nonce": p["nonce"], "saved": [], "added": [], "done": False}
    proc = None
    try:
        shutil.rmtree(backup, ignore_errors=True)
        os.makedirs(backup)
        old = p.get("old") if isinstance(p.get("old"), dict) else {}
        order = sorted(p["files"], key=lambda r: (r == SCRIPT, r))
        remove = [r for r in sorted(old) if r not in p["files"] and safe_rel(r)]
        for rel in order + remove + [MANIFEST]:            # the backup first, whole, the manifest too
            src = os.path.join(HERE, *rel.split("/"))
            if os.path.isfile(src):
                dst = os.path.join(backup, *rel.split("/"))
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                shutil.copyfile(src, dst)
                journal["saved"].append(rel)
            elif rel in p["files"] or rel == MANIFEST:
                journal["added"].append(rel)
        write_atomic(os.path.join(backup, "backup.json"), jbytes(journal))
        for rel in order:
            _copy_over(os.path.join(new, *rel.split("/")), os.path.join(HERE, *rel.split("/")), p["files"][rel])
        _copy_over(os.path.join(new, MANIFEST), os.path.join(HERE, MANIFEST))
        for rel in remove:
            try:
                os.remove(os.path.join(HERE, *rel.split("/")))
            except FileNotFoundError:
                pass
        journal["done"] = True
        write_atomic(os.path.join(backup, "backup.json"), jbytes(journal))
        _ulog("files in place: %d written, %d removed" % (len(order), len(remove)))
        proc = start_self(["--no-browser", "--port", str(p["port"]), "--after-update", pending_path])
        end = time.time() + UP_WAIT_S
        while time.time() < end:
            r = _read_result()
            if r and r.get("nonce") == p["nonce"] and r.get("state") == "updated":
                _ulog("%s is up" % p["to"])
                clear_update()
                return 0
            if proc.poll() is not None:
                raise RuntimeError("%s stopped as it started (exit code %s)" % (p["to"], proc.returncode))
            time.sleep(0.2)
        raise RuntimeError("%s did not come up within %d s" % (p["to"], UP_WAIT_S))
    except Exception as e:
        why = said(e, 200) if isinstance(e, RuntimeError) else "%s while installing" % type(e).__name__
        _ulog("putting %s back: %s" % (p["from"], why))
        if proc is not None and proc.poll() is None:
            proc.kill()
            try:
                proc.wait(10)
            except Exception:
                pass
        restored = put_back(journal, backup)
        _result({"state": "rolled_back", "from": p["to"], "to": p["from"], "nonce": p["nonce"], "text": why,
                 "restored": restored})
        start_self(["--no-browser", "--port", str(p["port"]), "--update-failed", pending_path])
        return 1


def put_back(journal, backup):
    """Every file the backup holds written back, and every file the update added removed. -> all put back."""
    ok = True
    for rel in journal.get("saved", []):
        try:
            _copy_over(os.path.join(backup, *rel.split("/")), os.path.join(HERE, *rel.split("/")))
        except OSError:
            ok = False
    for rel in journal.get("added", []):
        try:
            os.remove(os.path.join(HERE, *rel.split("/")))
        except FileNotFoundError:
            pass
        except OSError:
            ok = False
    _ulog("put back: %s" % ("every file" if ok else "not every file - their copies are in update/backup"))
    return ok


def _result(doc):
    try:
        write_atomic(os.path.join(UPDATES, "result.json"), jbytes(dict(doc, at=time.time())))
    except OSError:
        pass


def _read_result():
    try:
        with open(os.path.join(UPDATES, "result.json"), "rb") as fh:
            r = json.loads(fh.read(64 << 10))
        return r if isinstance(r, dict) else None
    except (OSError, ValueError):
        return None


def update_at_start(mode, pending_path):
    """What an update left, read once at start: after an update, this version confirms it is up (the helper waits
    for that) and takes the page's cookie, so the page that asked reloads into it; after a rollback, the version put
    back says why. A swap cut off part way (no result, an unfinished backup) is put back here. -> the result."""
    p = None
    if pending_path:
        try:
            with open(pending_path, "rb") as fh:
                p = json.loads(fh.read(4 << 20))
        except (OSError, ValueError):
            p = None
    if isinstance(p, dict):
        for s in p.get("sessions") or []:
            if isinstance(s, str) and re.fullmatch(r"[A-Za-z0-9_-]{20,80}", s):
                App.sessions.add(s)
    res = None
    pend = os.path.join(UPDATES, "pending.json")
    if mode == "after" and isinstance(p, dict):
        res = {"state": "updated", "from": p.get("from"), "to": VERSION, "nonce": p.get("nonce"),
               "count": len(p.get("files") or {})}
        _result(res)                                      # the helper waits for this, then clears the update folder
        _ulog("%s confirmed it is up" % VERSION)
        return res
    if not mode and os.path.isfile(pend):
        try:
            age = time.time() - os.path.getmtime(pend)
        except OSError:
            age = 0
        if age < UP_WAIT_S + 90:                          # an update is under way: its helper has the folder
            return None
    r = _read_result()
    if r and abs(time.time() - float(r.get("at", 0) or 0)) < 900:
        res = r
    elif os.path.isfile(pend):
        try:
            with open(os.path.join(UPDATES, "backup", "backup.json"), "rb") as fh:
                j = json.loads(fh.read(4 << 20))
            if isinstance(j, dict) and not j.get("done") and j.get("saved") is not None:
                ok = put_back(j, os.path.join(UPDATES, "backup"))
                res = {"state": "rolled_back", "from": j.get("to"), "to": VERSION, "restored": ok,
                       "text": "the update was cut off part way, so its files were put back"}
        except (OSError, ValueError):
            pass
    clear_update()
    return res


def clear_update():
    """The update folder's working files removed; its backup and log stay until the next update."""
    for n in ("pending.json", "result.json"):
        try:
            os.remove(os.path.join(UPDATES, n))
        except OSError:
            pass
    shutil.rmtree(os.path.join(UPDATES, "new"), ignore_errors=True)
    for n in glob.glob(os.path.join(UPDATES, "stopped-*")):
        try:
            os.remove(n)
        except OSError:
            pass


# ---------------------------------------------------------------------------------------------------------- the page
class App:
    httpd = None
    port = 0
    token = ""                  # the page's request header, per start: only the page holds it
    session = ""                # the page's cookie, per start, given for the one-time ticket
    sessions = set()            # the cookies taken: this start's, and the page's from before an update
    ticket = ""                 # in the port file: LLMJobrunner.exe opens the page with it, once
    ticket_lock = threading.Lock()
    nonce = ""
    hosts = set()
    origins = set()
    runner = None
    cfg = None
    cfg_lock = threading.Lock()
    edit_lock = threading.RLock()  # a change to the providers: one at a time, each read, checked and saved whole
    boot = ""
    started = 0.0
    page = b""
    upd = None                  # a checked update zip waiting for Install: {"data", "info", "name"}
    upd_lock = threading.Lock()
    install = None
    update_result = None
    stopping = None             # the nonce of an update this start hands over to


def write_portfile():
    write_atomic(PORTFILE, ("%d\n%s\n" % (App.port, App.ticket)).encode("ascii"))


def take_ticket(t):
    """The ticket from the port file, used once: the next one is written in its place."""
    with App.ticket_lock:
        if App.ticket and hmac.compare_digest(t.encode("utf-8", "replace"), App.ticket.encode("ascii")):
            App.ticket = secrets.token_urlsafe(24)
            try:
                write_portfile()
            except OSError:
                pass
            return True
    return False


def save_settings(s):
    """New settings, checked already: written, then in use by every thread at once (a new dict swapped in). The keys
    of providers no longer set are removed with them."""
    with App.cfg_lock:
        os.makedirs(s["output_dir"], exist_ok=True)
        write_atomic(CONFIG, jbytes(s, indent=1))
        new = sorted(k for k in s if s[k] != (App.cfg or {}).get(k))
        LOG("tool", "settings saved: %s" % (", ".join(new) or "nothing changed"))
        R = App.runner
        with R.lock:
            R.cfg = App.cfg = s
        KEYS.prune({p["id"] for p in s["providers"]})
        R.panel["mtime"] = None                # read PandorumLLM's servers again now
        R.sync_servers()


# ---------------------------------------------------------------------------------------------------------- providers, from Settings
def providers_view():
    """The providers as Settings shows them: their name, host, concurrency and cloud models, whether a key is set,
    and this session's requests and reported costs - never a key."""
    R, out = App.runner, []
    for p in App.cfg["providers"]:
        u = provider_url(p["url"])
        out.append(dict(p, host=u["host"], kind=u["kind"], has_key=KEYS.has(p["id"]), key_reads=p["id"] not in R.key_bad,
                        models=[dict(m) for m in App.cfg["cloud_models"] if m["provider"] == p["id"]],
                        spent=dict(R.spend["by"].get(p["id"]) or {"requests": 0, "usd": 0.0, "costed": 0})))
    return out


def _edit(fn):
    """A change to the providers or their cloud models, saved at once: fn edits a copy of the settings, which are
    then checked whole (one at a time: two edits at once never lose one)."""
    with App.edit_lock:
        s = json.loads(json.dumps(App.cfg))
        fn(s)
        s = settings_check(s)
        save_settings(s)
        return s


def _provider(pid):
    p = next((x for x in App.cfg["providers"] if x["id"] == pid), None) if isinstance(pid, str) else None
    if p is None:
        raise Bad("no such provider")
    return p


def provider_add(b):
    """A provider added by hand: its name, base URL, concurrency and (optional here) key, checked whole before
    anything is written; the key protected and kept, never sent back."""
    name, key, conc = b.get("name"), b.get("key") or "", b.get("concurrency", 2)
    if not isinstance(name, str) or not clean_name(name, 40):
        raise Bad("give the provider a name", "name")
    try:
        u = provider_url(b.get("url"))
    except Bad as e:
        raise Bad(str(e), "url")
    if not isinstance(key, str) or (key and not KEY_RX.fullmatch(key)):
        raise Bad("a key is 8 to 512 visible characters, with no space", "key")
    if key and KEYS.why_not():
        raise Bad(KEYS.why_not(), "key")
    pid = secrets.token_hex(4)
    with App.edit_lock:
        s = settings_check(dict(App.cfg, providers=App.cfg["providers"] + [
            {"id": pid, "name": name, "url": u["url"], "concurrency": conc}]))
        if key:
            KEYS.put(pid, u["host"], key)
        try:
            save_settings(s)
        except BaseException:
            KEYS.drop(pid)
            raise
    return pid


def provider_set(b):
    """A provider's name or concurrency changed (its address never: a new address is a new provider, with its key)."""
    pid = b.get("id")
    _provider(pid)

    def fn(s):
        p = next(x for x in s["providers"] if x["id"] == pid)
        for k in ("name", "concurrency"):
            if k in b:
                p[k] = b[k]
    _edit(fn)


def provider_key(b):
    """A provider's key set or replaced: protected for its host and kept; the page is told only that it is set."""
    p = _provider(b.get("id"))
    KEYS.put(p["id"], provider_url(p["url"])["host"], b.get("key"))
    R = App.runner
    with R.lock:
        R.key_bad.discard(p["id"])
        for s in R.srv.values():
            if s.get("provider") == p["id"]:
                s["error"] = ""
    R.sync_servers()


def provider_unkey(b):
    p = _provider(b.get("id"))
    KEYS.drop(p["id"])
    App.runner.key_bad.discard(p["id"])
    App.runner.sync_servers()


def provider_remove(b):
    """A provider removed, with its cloud models and its key."""
    pid = _provider(b.get("id"))["id"]

    def fn(s):
        s["providers"] = [x for x in s["providers"] if x["id"] != pid]
        s["cloud_models"] = [m for m in s["cloud_models"] if m["provider"] != pid]
    _edit(fn)
    KEYS.drop(pid)
    App.runner.model_lists.pop(pid, None)


def provider_models(b):
    """A provider's /models list, read now from its own host (NanoGPT's with its prices: ?detailed=true), with its
    key when it has one; its cards take the list's prices, vision and context again. -> the list, for Settings."""
    p, R = _provider(b.get("id")), App.runner
    u = dict(provider_url(p["url"]), id=p["id"])
    key = None
    if KEYS.has(p["id"]):
        try:
            key = KEYS.get(p["id"], u["host"])
        except Bad:
            key = None                                    # its list is read without it: most lists are open to all
    try:
        j = provider_get(u, "/models?detailed=true" if u["kind"] == "nanogpt" else "/models", key, 20)
        models = parse_models(j, u["kind"])
    except HTTPStatus as e:
        raise Bad("%s answered %d to a look at its models" % (p["name"], e.code))
    except Bad as e:
        raise Bad("%s: %s" % (p["name"], e))
    except NET_ERRORS as e:
        raise Bad("%s did not answer: %s" % (p["name"], said(e, 120) or type(e).__name__))
    R.model_lists[p["id"]] = (time.time(), models)
    by = {m["id"]: m for m in models}
    facts = ("vision", "ctx", "prices", "decision")
    if any(m["provider"] == p["id"] and m["model"] in by and
           tuple(m.get(k) for k in facts) != tuple(by[m["model"]][k] for k in facts) for m in App.cfg["cloud_models"]):
        def fn(s):
            for m in s["cloud_models"]:
                x = by.get(m["model"]) if m["provider"] == p["id"] else None
                if x:
                    m.update({k: x[k] for k in facts})
        _edit(fn)
    on = {m["model"]: m["id"] for m in App.cfg["cloud_models"] if m["provider"] == p["id"]}
    return {"provider": p["id"], "models": [dict(m, on=on.get(m["id"], "")) for m in models], "count": len(models)}


def cloud_add(b):
    """A model from a provider's list, added with an optional name: a card, usable by that name in jobpacks, in
    Chat and in Check servers. Only a model the list read this hour names, with the list's own facts."""
    p, R = _provider(b.get("provider")), App.runner
    got = R.model_lists.get(p["id"])
    if not got or time.time() - got[0] > 3600:
        raise Bad("open its list of models first: a model is added from it")
    x = next((m for m in got[1] if m["id"] == b.get("model")), None)
    if x is None:
        raise Bad("that model is not in %s's list" % p["name"])
    cid = secrets.token_hex(4)
    nm = b.get("name") if b.get("name") is not None else ""
    _edit(lambda s: s["cloud_models"].append({"id": cid, "provider": p["id"], "model": x["id"], "name": nm,
                                              "vision": x["vision"], "ctx": x["ctx"], "prices": x["prices"],
                                              "check": False, "decision": x.get("decision") is True}))
    return "cloud:" + cid


def cloud_set(b):
    """A cloud card's name, or its tick for Check servers (and a jobpack's "*"), changed."""
    cid = str(b.get("id", ""))[len("cloud:"):] if str(b.get("id", "")).startswith("cloud:") else str(b.get("id", ""))
    if not any(m["id"] == cid for m in App.cfg["cloud_models"]):
        raise Bad("no such cloud model")

    def fn(s):
        m = next(x for x in s["cloud_models"] if x["id"] == cid)
        if "name" in b:
            m["name"] = b["name"]
        if "check" in b:
            if not isinstance(b["check"], bool):
                raise Bad("ticked or not")
            m["check"] = b["check"]
    _edit(fn)


def set_kind(key, kind):
    """A card's switch: Auto, Text or Decision, saved at once for the server's address (or its cloud card) and the
    model it has loaded now, as the owner's word over every signal. Jobs not started yet route their "*" tasks by it
    at once."""
    R = App.runner
    if kind not in KIND_SET:
        raise Bad("a server's kind is auto, text or decision")
    with R.lock:
        s = R.srv.get(key)
        if s is None:
            raise Bad("no such server")
        model = s.get("mid") if s.get("cloud") else s.get("model") or ""
        if not model:
            raise Bad("its model is not read yet: its switch is kept with the model it has, so wait a moment")

    def fn(c):
        c["kinds"] = [e for e in c["kinds"] if not (e["server"] == key and e["model"] == model)]
        if kind != "auto":
            c["kinds"].append({"server": key, "model": model, "kind": kind})
    _edit(fn)
    with R.lock:
        R.kind_note(key)
        R.wake.notify_all()
    threading.Thread(target=R.refresh_jobs, daemon=True).start()
    return {"ok": True, "kind": R.kind_of(key)[0]}


def cloud_remove(b):
    cid = str(b.get("id", ""))[len("cloud:"):] if str(b.get("id", "")).startswith("cloud:") else str(b.get("id", ""))
    if not any(m["id"] == cid for m in App.cfg["cloud_models"]):
        raise Bad("no such cloud model")
    _edit(lambda s: s.__setitem__("cloud_models", [m for m in s["cloud_models"] if m["id"] != cid]))


CSP = ("default-src 'none'; script-src 'nonce-%s'; style-src 'nonce-%s'; connect-src 'self'; img-src 'self' data: blob:; "
       "base-uri 'none'; form-action 'none'; frame-ancestors 'none'")
POST_MAX = 256 << 10
RAW_PATHS = {"/api/chat/attach": IMG_MAX + (64 << 10), "/api/update/check": UPDATE_MAX, "/api/drop/archive": ARC_MAX}
LOCKED = b"""<!doctype html><html lang="en"><head><meta charset="utf-8"><title>LLM Jobrunner</title>
<style nonce="__NONCE__">body{background:#111317;color:#e6e8ec;font:15px/1.5 "Segoe UI",system-ui,sans-serif;margin:18vh auto;
max-width:560px;padding:0 20px}b{color:#b5f320}</style></head><body><p><b>LLM Jobrunner</b> is running.</p>
<p>__WHY__</p></body></html>"""


class Handler(http.server.BaseHTTPRequestHandler):
    server_version = "%s/%s" % (TOOL, VERSION)
    sys_version = ""
    protocol_version = "HTTP/1.1"
    timeout = 30                         # an idle connection never holds a thread for long

    def setup(self):
        super().setup()
        self._unread = 0

    def log_message(self, *a):
        pass

    def version_string(self):
        return self.server_version

    def _will_not_read(self):
        """This request's body is not read: the connection closes after the answer, and what is still arriving is read
        and dropped (8 MB or 3 s at most), so the answer arrives and the body is never taken as the next request."""
        self.close_connection = True
        h = getattr(self, "headers", None)
        try:
            n = int(h.get("Content-Length") or 0) if h is not None else 0
        except ValueError:
            n = 8 << 20
        if h is not None and h.get("Transfer-Encoding"):
            n = 8 << 20
        self._unread = max(0, min(n, 8 << 20))

    def finish(self):
        try:
            super().finish()
        finally:
            if self._unread:
                self._drain()

    def _drain(self):
        sock, left, end = self.connection, self._unread, time.monotonic() + 3
        try:
            sock.shutdown(socket.SHUT_WR)
            while left > 0 and time.monotonic() < end:
                sock.settimeout(max(0.05, min(end - time.monotonic(), 0.5)))
                b = sock.recv(min(65536, left))
                if not b:
                    break
                left -= len(b)
        except OSError:
            pass

    def send(self, code, body, ctype="application/json", extra=None):
        if not isinstance(body, (bytes, bytearray)):
            body = jbytes(body)
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Referrer-Policy", "no-referrer")
        self.send_header("X-Frame-Options", "DENY")
        self.send_header("Cross-Origin-Resource-Policy", "same-origin")
        self.send_header("Cross-Origin-Opener-Policy", "same-origin")
        self.send_header("Content-Security-Policy", CSP % (App.nonce, App.nonce))
        for k, v in (extra or {}).items():
            self.send_header(k, v)
        if self.close_connection:
            self.send_header("Connection", "close")
        self.end_headers()
        if self.command != "HEAD":
            self.wfile.write(body)

    def send_error(self, code, message=None, explain=None):
        """The standard library's own refusals (a bad request line, an unknown method), with this page's headers."""
        try:
            self._will_not_read()
            self.send(code, {"error": "not understood" if code < 500 else "failed"})
        except OSError:
            pass

    def cookie_ok(self):
        name = "jobrunner_%d" % App.port
        for part in self.headers.get("Cookie", "").split(";"):
            k, _, v = part.strip().partition("=")
            if k == name:
                vb = v.encode("latin-1", "replace")
                if any(hmac.compare_digest(vb, s.encode("ascii")) for s in list(App.sessions)):
                    return True
        return False

    def guard(self, post):
        """Only this page: the Host it was opened at; a browser's word that the request comes from this page itself or
        from the address bar (Fetch Metadata); its own Origin on a write; the cookie its ticket was swapped for; and
        on /api/, this start's token."""
        if self.headers.get("Host", "") not in App.hosts:
            return "not this page's host"
        site = self.headers.get("Sec-Fetch-Site")
        if site is not None and site not in ("same-origin", "none"):
            return "not from this page"
        if post and self.headers.get("Origin", "") not in App.origins:
            return "not this page's origin"
        path = self.path.split("?")[0]
        if path == "/" and not post:
            return ""                     # the page itself: its ticket or cookie is checked in do_GET
        if not self.cookie_ok():
            return "no cookie: open LLM Jobrunner with LLMJobrunner.exe"
        if path.startswith("/api/") and not hmac.compare_digest(
                self.headers.get("X-Jobrunner-Token", "").encode("latin-1", "replace"), App.token.encode("ascii")):
            return "no token"
        return ""

    def refuse(self, why, code=403):
        LOG.once("page", "refused %s %s: %s" % (self.command, self.path.split("?")[0][:80], why))
        self._will_not_read()
        self.send(code, {"error": why})

    def locked(self, why):
        self.send(403, LOCKED.replace(b"__NONCE__", App.nonce.encode()).replace(b"__WHY__", why.encode()),
                  "text/html; charset=utf-8")

    def do_HEAD(self):
        self.do_GET()

    def do_GET(self):
        why = self.guard(False)
        if why:
            return self.refuse(why)
        path, _, q = self.path.partition("?")
        try:
            args = {k: v[0] for k, v in urllib.parse.parse_qs(q, keep_blank_values=True).items()}
        except ValueError:
            args = {}
        R = App.runner
        try:
            if path == "/":
                if "ticket" in args:
                    if take_ticket(args["ticket"]):
                        App.sessions.add(App.session)
                        return self.send(303, b"", "text/plain", {
                            "Location": "/", "Set-Cookie": "jobrunner_%d=%s; Path=/; HttpOnly; SameSite=Strict"
                                                            % (App.port, App.session)})
                    if self.cookie_ok():
                        return self.send(303, b"", "text/plain", {"Location": "/"})
                    return self.locked("That link was used already. Start LLMJobrunner.exe again: it opens this page.")
                if not self.cookie_ok():
                    return self.locked("Open it with LLMJobrunner.exe, or start llm_jobrunner.py again: this address "
                                       "alone does not open it, so that no other program on this PC can.")
                return self.send(200, App.page, "text/html; charset=utf-8")
            if path == "/alive":                          # a page waiting for a restart asks this, with its cookie
                return self.send(200, {"boot": App.boot, "version": VERSION})
            if path == "/api/state":
                return self.send(200, R.state())
            if path == "/api/live":                       # what streams now, and Running now's lines since
                with R.lock:
                    log = R.runlog_view(int(args.get("since", "0") or 0))
                return self.send(200, dict(log, live=R.live()))
            if path == "/api/line":                       # a line of Running now: its run's place in its jobpack
                return self.send(200, R.runlog_run(int(args.get("n", "0") or 0)))
            if path == "/api/job":
                return self.send(200, R.detail(args.get("id", ""), int(args.get("ver", "0") or 0)))
            if path == "/api/payload":
                return self.send(200, R.payload(args.get("id", ""), int(args.get("n", "-1"))))
            if path == "/api/feed":
                return self.send(200, R.feed_rows(int(args.get("ver", "-1") or -1)))
            if path == "/api/log":
                return self.send(200, R.log_tail(args.get("key", ""), args.get("file", ""), int(args.get("off", "0") or 0)))
            if path == "/api/settings":                    # found: the folder read; with Never, the one left alone
                found = R.panel["dir"] or (panel_find(App.cfg) if App.cfg["panel_servers"] == "never" else "")
                fl = {k: R.fleet[k] for k in ("url", "auto", "said")}
                return self.send(200, dict(App.cfg, panel_found=found, fleet_read=fl, providers=providers_view(),
                                           keys_why=KEYS.why_not(), picks=[{"name": n, "url": u} for n, u in PICKS],
                                           session={"requests": R.spend["requests"], "usd": round(R.spend["usd"], 6),
                                                    "costed": R.spend["costed"]}))
            if path == "/api/scan":
                return self.send(200, R.scan.view())
            if path == "/api/chat":
                key, ver = args.get("key", ""), int(args.get("ver", "0") or 0)
                v = R.chat_view(key, ver)
                if v.get("same") and args.get("wait"):     # held up to 2 s for something new: replies stream at once
                    with R.lock:
                        moved = R.chat_cv.wait_for(lambda: R.stop or (R.chats.get(key) or {}).get("ver") != ver, 2.0)
                    if moved:
                        time.sleep(0.04)                   # the next few tokens in the same answer
                    v = R.chat_view(key, ver)
                return self.send(200, v)
            if path == "/api/chat/file":
                mime, data = R.chat_file(args.get("key", ""), args.get("id", ""))
                return self.send(200, data, mime)
            if path == "/api/chat/export":
                name, text = R.chat_export(args.get("key", ""))
                return self.send(200, text.encode("utf-8", "replace"), "text/markdown; charset=utf-8",
                                 {"Content-Disposition": 'attachment; filename="%s"' % name})
            if path == "/api/update":
                return self.send(200, update_view())
            if path == "/api/update/result":
                r, App.update_result = App.update_result, None
                return self.send(200, r or {})
        except (Bad, ValueError, TypeError) as e:
            return self.send(400, {"error": str(e) if isinstance(e, Bad) else "the request was not understood"})
        except OSError as e:
            return self.send(500, {"error": said(e, 200)})
        return self.send(404, {"error": "not found"})

    def do_POST(self):
        why = self.guard(True)
        if why:
            return self.refuse(why)
        path, _, q = self.path.partition("?")
        if self.headers.get("Transfer-Encoding"):
            return self.refuse("a request needs its length", 400)
        try:
            n = int(self.headers.get("Content-Length"))
        except (TypeError, ValueError):
            return self.refuse("no length", 411)
        if path == "/api/drop":
            cap = (App.cfg["caps"]["file_mb"] << 20) * 4 // 3 + (64 << 10)
        else:
            cap = RAW_PATHS.get(path, POST_MAX)
        if n < 0:
            return self.refuse("no length", 400)
        if n > cap:                                       # checked before a byte of the body is read
            return self.refuse("too large: %d MB at most" % max(1, cap >> 20) if cap >= 1 << 20 else "too large", 413)
        R = App.runner
        try:
            args = {k: v[0] for k, v in urllib.parse.parse_qs(q, keep_blank_values=True).items()}
            raw = self.rfile.read(n) if n else b""
            if path in RAW_PATHS:
                fname = urllib.parse.unquote(self.headers.get("X-Jobrunner-Name", ""), errors="replace")
                if path == "/api/chat/attach":
                    return self.send(200, R.chat_attach(args.get("key", ""), fname, raw))
                if path == "/api/drop/archive":        # 1.6: an archive's job files, each as a dropped file is
                    LOG("page", "drop: an archive, %s" % clean_name(fname or "archive", 120))
                    room = args.get("room", "")
                    room = int(room) if re.fullmatch(r"[0-9]{1,4}", room) else ARC_JOBS
                    return self.send(200, dict(R.add_archive(fname or "archive", raw, room), ok=True))
                LOG("page", "update: a file, %s" % clean_name(fname, 120))
                return self.send(200, update_take(fname, raw))
            try:
                body = json.loads(raw.decode("utf-8") or "{}")
            except (UnicodeDecodeError, ValueError, RecursionError):
                raise Bad("a request is a JSON object")
            if not isinstance(body, dict):
                raise Bad("a request is a JSON object")
            self.pressed(R, path, body)
            return self.post(R, path, body)
        except Guard as e:                                # the page shows this, asks, and sends allow_cloud
            return self.send(409, {"error": str(e), "guard": e.info})
        except (Bad, ValueError, TypeError, binascii.Error, RecursionError, KeyError) as e:
            LOG.warn("page", "%s was refused: %s" % (path, said(e, 300) if isinstance(e, Bad) else type(e).__name__))
            return self.send(400, {"error": str(e) if isinstance(e, Bad) else "the request was not understood",
                                   "field": getattr(e, "field", "")})
        except OSError as e:
            return self.send(500, {"error": said(e, 200)})

    def pressed(self, R, path, body):
        """What was pressed on the page, in the running log: the button, and the job or the server it was for. Never
        what was typed (a prompt, a message, an address, a key)."""
        if path.startswith("/api/chat/") and path != "/api/chat/send":
            return                                            # a word typed in a box saves itself: not worth a line
        j = R.jobs.get(str(body.get("id", ""))) if path in ("/api/act", "/api/route", "/api/zip", "/api/open") else None
        what = str(body.get("what", "")) if path == "/api/act" else ""
        bits = [x for x in (re.sub(r"[^a-z]", "", what)[:20], j["title"] if j else "") if x]
        if path == "/api/drop":
            bits.append(clean_name(body.get("name") or "a file", 120))
        elif path == "/api/play":
            bits.append("on" if body.get("on") is True else "off")
        elif path in ("/api/kind", "/api/nowait") and str(body.get("key", "")) in R.srv:
            bits.append(R.nth(str(body.get("key", ""))) + (" " + re.sub(r"[^a-z]", "", str(body.get("kind", "")))[:20]
                                                           if path == "/api/kind" else ""))
        LOG("page", "%s%s" % (path[5:], ": " + ", ".join(bits) if bits else ""))

    def post(self, R, path, body):
        allow = body.get("allow_cloud", 0)                # how many cloud requests the owner let go, in the guard
        if not _int(allow, 0, 10 ** 7):
            raise Bad("allow_cloud is a count of requests")
        if path == "/api/drop":
            raw = base64.b64decode(str(body.get("data", "")), validate=True)
            j, again = R.add(str(body.get("name") or "jobpack.json"), raw)
            return self.send(200, {"ok": True, "id": j["id"], "again": again, "ask": R.asks(j) and j["state"] != "running"})
        if path == "/api/check":
            j = R.check_servers(allow)
            return self.send(200, {"ok": True, "id": j["id"]})
        if path == "/api/act":
            return self.send(200, R.act(str(body.get("id", "")), str(body.get("what", "")), allow))
        if path.startswith("/api/providers/") or path.startswith("/api/cloud/"):
            return self.providers(path, body)
        if path == "/api/play":
            R.set_play(body.get("on") is True)
            return self.send(200, {"ok": True})
        if path == "/api/quit":                          # the page's Quit: the server stops after this answer
            self.send(200, {"ok": True})
            self.wfile.flush()
            R.quit()
            threading.Thread(target=App.httpd.shutdown, daemon=True).start()
            return None
        if path == "/api/kind":                          # a card's switch: Auto, Text or Decision, kept at once
            return self.send(200, set_kind(str(body.get("key", "")), body.get("kind")))
        if path == "/api/route":                         # a job's Tasks: the servers for a kind of its tasks
            return self.send(200, R.route(str(body.get("id", "")), str(body.get("task", "")), body.get("keys"),
                                          body.get("back") is True))
        if path == "/api/nowait":                        # the owner's word that a server's auto-pause may end
            with R.lock:
                s = R.srv.get(str(body.get("key", "")))
                if not s:
                    raise Bad("no such server")
                s["game_seen"] = 0
                R.wake.notify_all()
            return self.send(200, {"ok": True})
        if path == "/api/logs":                          # 1.10: every log in one archive
            data = log_pack(R)
            LOG("page", "the logs were packed: %d KB" % (len(data) >> 10))
            return self.send(200, data, "application/x-7z-compressed", {
                "Content-Disposition": 'attachment; filename="jobrunner-logs_%s.7z"' % time.strftime("%Y-%m-%d_%H%M")})
        if path == "/api/zip":
            data, name = R.zip_bytes(str(body.get("id", "")))
            R.zipped(str(body.get("id", "")))
            ascii_name = re.sub(r"[^A-Za-z0-9._ ()-]+", "-", name) or "results"
            return self.send(200, data, "application/zip",
                             {"Content-Disposition": "attachment; filename=\"%s.zip\"; filename*=UTF-8''%s.zip"
                              % (ascii_name, urllib.parse.quote(name))})
        if path == "/api/open":
            d = App.cfg["output_dir"]
            j = R.jobs.get(str(body.get("id", "")))
            d = j["dir"] if j else d
            os.makedirs(d, exist_ok=True)
            if hasattr(os, "startfile"):
                os.startfile(d)                    # noqa - Windows: the folder in Explorer
                return self.send(200, {"ok": True})
            return self.send(200, {"ok": False, "error": "opening a folder is for Windows: it is " + d})
        if path == "/api/settings":     # the providers and their models are saved by their own buttons, as they change
            for k in ("panel_found", "fleet_read", "keys_why", "picks", "session"):
                body.pop(k, None)
            with App.edit_lock:
                body = dict(body, providers=App.cfg["providers"], cloud_models=App.cfg["cloud_models"],
                            kinds=App.cfg["kinds"])          # the cards' switches are saved by the switches
                body.setdefault("spend", App.cfg["spend"])
                s = settings_check(body)
                if s["panel_dir"] and not _is_panel(s["panel_dir"]):
                    raise Bad("no fleet-panel.py in that folder: it is not PandorumLLM's", "panel_dir")
                save_settings(s)
            return self.send(200, {"ok": True, "port_next_start": s["port"]})
        if path == "/api/servers/add":                   # Find servers' Add: one click, saved at once
            key = server_url(body.get("url"))[0]             # 1.8: an address alone, named by its model
            with App.edit_lock:
                s = dict(App.cfg, servers=App.cfg["servers"] + [{"url": "http://" + key}])
                save_settings(settings_check(s))
            return self.send(200, {"ok": True, "servers": App.cfg["servers"]})
        if path == "/api/scan/start":
            v = R.scan.start(body.get("host"), body.get("from"), body.get("to"))
            with App.edit_lock:
                s = dict(App.cfg, scan={"host": v["host"], "from": v["from"], "to": v["to"]})
                try:
                    save_settings(settings_check(s))
                except (Bad, OSError):
                    pass
            return self.send(200, v)
        if path == "/api/scan/cancel":
            return self.send(200, R.scan.cancel())
        if path.startswith("/api/chat/"):
            key, what = str(body.get("key", "")), path[len("/api/chat/"):]
            if what == "send":
                return self.send(200, R.chat_send(key, body.get("text", "")))
            if what == "stop":
                return self.send(200, R.chat_stop(key))
            if what == "clear":
                return self.send(200, R.chat_clear(key))
            if what == "set":
                return self.send(200, R.chat_set(key, body))
            if what == "unattach":
                return self.send(200, R.chat_unattach(key, str(body.get("id", ""))))
        if path == "/api/update/discard":
            with App.upd_lock:
                App.upd = None
            return self.send(200, update_view())
        if path == "/api/update/install":
            return self.update_install()
        return self.send(404, {"error": "not found"})

    def providers(self, path, b):
        """Settings' Cloud providers: each change saved at once. No answer ever holds a key: only whether one is
        set (providers_view)."""
        what = path.split("/", 3)[3] if path.startswith("/api/providers/") else "cloud/" + path.split("/", 3)[3]
        if what == "models":                              # a provider's list, read now
            return self.send(200, provider_models(b))
        if what == "cloud/add":
            key = cloud_add(b)
            return self.send(200, {"ok": True, "key": key, "providers": providers_view()})
        acts = {"add": provider_add, "set": provider_set, "key": provider_key, "unkey": provider_unkey,
                "remove": provider_remove, "cloud/set": cloud_set, "cloud/remove": cloud_remove}
        if what not in acts:
            return self.send(404, {"error": "not found"})
        got = acts[what](b)
        return self.send(200, {"ok": True, "id": got if what == "add" else b.get("id"), "providers": providers_view()})

    def update_install(self):
        with App.upd_lock:
            u = App.upd
            if not u:
                raise Bad("no update is checked: drop its zip first")
            if App.stopping:
                raise Bad("an update is under way")
            info = check_update_zip(u["data"])            # checked again, as it is about to be written
            pending = stage_update(u["data"], info, App.port, App.sessions)
            with open(pending, "rb") as fh:
                App.stopping = json.loads(fh.read())["nonce"]
            try:
                subprocess.Popen([sys.executable, "-I", os.path.join(HERE, SCRIPT), "--update-helper", pending],
                                 cwd=HERE, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                                 stderr=subprocess.DEVNULL, **_detach())
            except OSError as e:
                App.stopping = None
                raise Bad("the update's helper did not start: %s" % said(e, 120))
        self.send(200, {"ok": True, "state": "restarting", "to": info["version"], "from": VERSION, "boot": App.boot})
        self.wfile.flush()
        App.runner.quit()
        threading.Thread(target=App.httpd.shutdown, daemon=True).start()
        return None

    def _no(self):
        why = self.guard(False)
        if why:
            return self.refuse(why)
        self.refuse("not allowed", 405)

    do_PUT = do_DELETE = do_PATCH = do_OPTIONS = _no


def update_take(fname, raw):
    """An update zip given on the page: checked whole, kept in memory until Install, never written before."""
    name = clean_name(fname, 120) or "update.zip"
    if not name.lower().endswith(".zip"):
        raise Bad("an update is a .zip: an LLM Jobrunner release")
    info = check_update_zip(raw)
    with App.upd_lock:
        App.upd = {"data": raw, "info": info, "name": name}
    return update_view()


def update_view():
    with App.upd_lock:
        u = App.upd
    v = {"this": VERSION, "install": App.install, "file": None, "plan": None}
    if u:
        p = update_plan(u["info"]["files"])
        v["file"] = {"name": u["name"], "version": u["info"]["version"], "sha256": u["info"]["sha256"],
                     "size": u["info"]["size"], "files": len(u["info"]["files"]), "exe": u["info"]["exe"]}
        v["plan"] = {k: len(x) for k, x in p.items()} | {"edited_names": p["edited"][:10]}
    return v


def settings_words(cfg):
    """The settings the running log and the packed logs name: switches and numbers, and how many of the rest. No
    address, folder, provider's name or key."""
    out = []
    for k, v in sorted(cfg.items()):
        if isinstance(v, bool) or (isinstance(v, (int, float)) and k != "version"):
            out.append("%s %s" % (k, str(v).lower() if isinstance(v, bool) else v))
        elif isinstance(v, (list, dict)) and k in ("servers", "providers", "cloud_models", "kinds"):
            out.append("%d %s" % (len(v), k))
        elif isinstance(v, dict) and all(isinstance(x, (int, float)) for x in v.values()):
            out += ["%s.%s %s" % (k, n, x) for n, x in sorted(v.items())]
    return out


def log_faults():
    """A fault no part of the tool caught, in any thread: into the running log with where it came from."""
    old = threading.excepthook

    def met(a):
        if a.exc_value is not None and not issubclass(a.exc_type, SystemExit):
            LOG.fault("tool", "the thread %s ended" % (a.thread.name if a.thread else "of the tool"), a.exc_value)
        old(a)
    threading.excepthook = met


def _7n(n):
    """A number as a 7z header writes it: the first byte says how many follow, the low bytes first."""
    for k in range(8):
        if n < 1 << (7 * (k + 1)):
            return bytes([(0xFF00 >> k) & 0xFF | n >> (8 * k)]) + (n & ((1 << 8 * k) - 1)).to_bytes(k, "little")
    return b"\xff" + n.to_bytes(8, "little")


def make_7z(files, at=None):
    """A 7z archive of files [(name, bytes)], made here with the standard library alone: one LZMA2 stream, a plain
    list of files. Empty files are left out."""
    files = [(n, d) for n, d in files if d]
    if not files:
        raise Bad("there is nothing to pack")
    data = b"".join(d for _, d in files)
    packed, coder = data, b"\x01\x00"                             # as they are, where this Python has no lzma
    if lzma is not None:
        packed = lzma.compress(data, format=lzma.FORMAT_RAW, filters=[
            {"id": lzma.FILTER_LZMA2, "preset": 6, "dict_size": 1 << 24}])
        coder = b"\x21\x21" + _7n(1) + b"\x18"                       # LZMA2, 16 MB
    names = b"".join(n.encode("utf-16-le") + b"\0\0" for n, _ in files)
    when = struct.pack("<Q", int((time.time() if at is None else at) * 10 ** 7) + 116444736000000000)
    h = b"\x01\x04\x06" + _7n(0) + _7n(1) + b"\x09" + _7n(len(packed)) + b"\x00"               # one packed stream
    h += b"\x07\x0b" + _7n(1) + b"\x00" + _7n(1) + coder
    h += b"\x0c" + _7n(len(data)) + b"\x00"
    h += b"\x08\x0d" + _7n(len(files))
    if len(files) > 1:
        h += b"\x09" + b"".join(_7n(len(d)) for _, d in files[:-1])
    h += b"\x0a\x01" + b"".join(struct.pack("<I", zlib.crc32(d)) for _, d in files) + b"\x00\x00"
    h += b"\x05" + _7n(len(files)) + b"\x11" + _7n(len(names) + 1) + b"\x00" + names
    h += b"\x14" + _7n(2 + 8 * len(files)) + b"\x01\x00" + when * len(files) + b"\x00\x00"
    first = struct.pack("<QQI", len(packed), len(h), zlib.crc32(h))
    return b"7z\xbc\xaf\x27\x1c\x00\x04" + struct.pack("<I", zlib.crc32(first)) + first + packed + h


LOG_JOBS, LOG_JOB = 60, 2 << 20                               # the packed logs: the newest jobs, a run.log's last part


def _tail(path, n):
    """A text file's last n bytes, from a whole line on, or b""."""
    try:
        with open(path, "rb") as fh:
            size = fh.seek(0, os.SEEK_END)
            fh.seek(max(0, size - n))
            b = fh.read(n)
        return b if size <= n else b[b.find(b"\n") + 1:]
    except OSError:
        return b""


def log_pack(R):
    """Download logs (1.10): the running log, the start log, the update's log, each of the newest jobs' run.log with
    what the job is and how far, and how the tool stands now, in one .7z. No prompt, no reply, no chat, no key, and
    every line through said() again: no address and no path."""
    with R.lock:
        cards = []
        for key, s in sorted(R.srv.items(), key=lambda x: x[1].get("order", 0)):
            cards.append({"server": R.nth(key), "name": R.title_of(key), "cloud": bool(s.get("cloud")), "up": s.get("up"),
                          "model": s.get("model") or s.get("mid") or "", "kind": R.kind_of(key)[0],
                          "vision": s.get("vision"), "busy": s.get("busy"), "waits": said(R.gate(key), 160),
                          "said": said(s.get("error") or "", 200)})
        jobs = sorted(R.jobs.values(), key=lambda j: j.get("created") or 0)[-LOG_JOBS:]
        heads = []
        for j in jobs:
            per = {}
            for r in j["runs"]:
                p = per.setdefault(r["server"] or "no server yet", {})
                p[r["state"]] = p.get(r["state"], 0) + 1
            heads.append({"title": j["title"], "file": said(j["file"], 200), "state": j["state"],
                          "queued": bool(j.get("queue")), "runs": len(j["runs"]), "by_server": per,
                          "added": stamp(j["created"]) if j.get("created") else "",
                          "started": stamp(j["started"]) if j.get("started") else "",
                          "ended": stamp(j["ended"]) if j.get("ended") else "",
                          "warnings": [said(w, 300) for w in j.get("warnings") or []][:20], "dir": j["dir"]})
        now = {"tool": NAME, "version": VERSION, "at": stamp(), "started": stamp(App.started), "python": sys.version.split()[0],
               "system": sys.platform, "install": App.install, "pause_while_i_play": bool(R.play_pause),
               "settings": settings_words(R.cfg), "servers": cards}

    def lines(b):
        return "".join(said(x, 700) + "\n" for x in b.decode("utf-8", "replace").splitlines()).encode("utf-8")
    out = [("README.txt", ("%s %s: its logs, packed %s.\n\nnow.json holds how the tool stood as they were packed; "
                           "logs/ what it did, a line each with its time; jobs/ each job's own lines and how far it was."
                           "\nNo prompt, reply, chat, key, address or folder is in here. The names of your models and of "
                           "your jobs are.\n" % (NAME, VERSION, stamp())).encode("utf-8")),
           ("now.json", jbytes(now, indent=1))]
    out += [("logs/" + n, b) for n, b in LOG.files()]
    out.append(("logs/start.log", lines(_tail(STARTLOG, LOG_JOB))))
    out.append(("logs/update.log", lines(_tail(os.path.join(UPDATES, "update.log"), LOG_JOB))))
    used = set()
    for h in reversed(heads):
        d, name, k = h.pop("dir"), re.sub(r"[^A-Za-z0-9._ -]+", "-", h["title"]).strip(". ")[:80] or "job", 1
        base = name
        while name.casefold() in used:
            k += 1
            name = "%s (%d)" % (base, k)
        used.add(name.casefold())
        out.append(("jobs/%s/job.json" % name, jbytes(h, indent=1)))
        out.append(("jobs/%s/run.log" % name, lines(_tail(os.path.join(d, "run.log"), LOG_JOB))))
    return make_7z(out)


class Server(socketserver.ThreadingMixIn, http.server.HTTPServer):
    daemon_threads = True
    # Never SO_REUSEADDR on Windows, where it would let another program bind the page's port beside this one.
    # Elsewhere it only lets the port be taken again while the last run's connections wait out TIME_WAIT, as Windows
    # allows without it: the port of the page that asked for an update.
    allow_reuse_address = sys.platform != "win32"

    def handle_error(self, request, client_address):
        """Replaces socketserver's, which prints a traceback (folders and the user's name in it) to the console."""
        e = sys.exc_info()[1]
        if e is None or isinstance(e, (ConnectionError, TimeoutError, socket.timeout, BrokenPipeError)):
            return
        start_log("a request failed: %s" % type(e).__name__)
        LOG.fault("page", "a request", e)


def running_port():
    """The port of a Jobrunner already running from this folder, or 0: its port file, and its page answering as
    this tool's (a refusal counts: it names itself in its Server header)."""
    try:
        with open(PORTFILE, encoding="ascii") as fh:
            port = int(fh.read().split()[0])
        if not 1 <= port <= 65535:
            return 0
        c = http.client.HTTPConnection("127.0.0.1", port, timeout=1.5)
        c.request("GET", "/alive", headers={"Host": "127.0.0.1:%d" % port})
        r = c.getresponse()
        r.read()
        return port if (r.getheader("Server") or "").startswith(TOOL + "/") else 0
    except (OSError, ValueError, IndexError, http.client.HTTPException):
        return 0


def page_url(port, ticket):
    return "http://127.0.0.1:%d/?ticket=%s" % (port, ticket)


def pack_release(out):
    """The release zip of the folder this script sits in: LLMJobrunner/ holding the bundle's files and a fresh
    manifest.sha256.txt (written beside them too), and checked as the Update pop-up checks one."""
    keep = ["LLMJobrunner.exe", SCRIPT, "README.md", "CHANGELOG.md", "BUILD.md"]
    for sub in ("launcher-src", "samples", "tests"):
        for dp, dn, fn in os.walk(os.path.join(HERE, sub)):
            dn[:] = sorted(d for d in dn if d != "__pycache__")
            keep += [os.path.relpath(os.path.join(dp, f), HERE).replace(os.sep, "/") for f in sorted(fn)
                     if not f.endswith((".pyc", ".tmp"))]
    entries = {}
    for rel in keep:
        p = os.path.join(HERE, *rel.split("/"))
        if not os.path.isfile(p):
            if rel == "LLMJobrunner.exe":
                raise SystemExit("build LLMJobrunner.exe first (BUILD.md)")
            continue
        if not safe_rel(rel):
            raise SystemExit("not a path a release holds: %s" % rel)
        entries[rel] = file_sha(p)
    man = manifest_text(entries)
    write_atomic(os.path.join(HERE, MANIFEST), man)
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        z.writestr(zipfile.ZipInfo(TOP + "/", (2026, 1, 1, 0, 0, 0)), b"")
        for rel in [MANIFEST] + sorted(entries):
            zi = zipfile.ZipInfo(TOP + "/" + rel, (2026, 1, 1, 0, 0, 0))
            zi.compress_type = zipfile.ZIP_DEFLATED
            zi.external_attr = (0o100644 << 16)
            with open(os.path.join(HERE, *rel.split("/")), "rb") as fh:
                z.writestr(zi, fh.read())
    with open(out, "rb") as fh:
        data = fh.read()
    print("%s: %d files, %d bytes, sha256 %s" % (os.path.basename(out), len(entries) + 1, len(data),
                                                hashlib.sha256(data).hexdigest()))
    return data


def bind(port, tries):
    for k in range(tries):
        try:
            return Server(("127.0.0.1", port), Handler)
        except OSError:
            if k == tries - 1:
                raise
            time.sleep(0.25)
    return None


def main(argv=None):
    ap = argparse.ArgumentParser(description="Run jobpacks on your llama-servers, and chat with them, from a page in "
                                             "your browser.")
    ap.add_argument("--port", type=int, help="the page's port (else Settings', else any free one)")
    ap.add_argument("--no-browser", action="store_true", help="do not open the page (LLMJobrunner.exe opens it)")
    ap.add_argument("--pack-release", metavar="ZIP", help="pack this folder as a release zip (BUILD.md)")
    ap.add_argument("--check-zip", metavar="ZIP", help="check an update zip as the Update pop-up does")
    ap.add_argument("--update-helper", metavar="PENDING", help=argparse.SUPPRESS)
    ap.add_argument("--after-update", metavar="PENDING", help=argparse.SUPPRESS)
    ap.add_argument("--update-failed", metavar="PENDING", help=argparse.SUPPRESS)
    a = ap.parse_args(argv)
    if a.update_helper:
        return helper_main(a.update_helper)
    if a.pack_release:
        pack_release(os.path.abspath(a.pack_release))
        return 0
    if a.check_zip:
        with open(a.check_zip, "rb") as fh:
            data = fh.read(UPDATE_MAX + 1)
        try:
            info = check_update_zip(data, "0.0")
        except Bad as e:
            print("refused: %s" % e)
            return 1
        print("LLM Jobrunner %s: %d files, sha256 %s" % (info["version"], len(info["files"]), info["sha256"]))
        return 0
    old = running_port()
    if old and not (a.after_update or a.update_failed):  # one Jobrunner a folder: the second start shows the first
        try:
            with open(PORTFILE, encoding="ascii") as fh:
                parts = fh.read().split()
            write_atomic(PORTFILE, ("%s\n" % "\n".join(parts)).encode("ascii"))   # fresh, for the exe to read
            url = page_url(old, parts[1]) if len(parts) > 1 else "http://127.0.0.1:%d/" % old
        except (OSError, IndexError):
            url = "http://127.0.0.1:%d/" % old
        print("%s is running already: http://127.0.0.1:%d/" % (TOOL, old))
        if not a.no_browser:
            webbrowser.open(url)
        return 0
    cfg = settings_load()
    os.makedirs(cfg["output_dir"], exist_ok=True)
    port = a.port if a.port is not None else cfg["port"]
    try:
        httpd = bind(port, 40 if (a.after_update or a.update_failed) and port else 1)
    except OSError as e:
        if a.after_update or a.update_failed:
            httpd = bind(0, 1)                  # the old page's port is taken: a new tab opens instead
        else:
            start_log("the page's port %d did not open: %s" % (port, e.strerror or type(e).__name__))
            sys.exit("the page's port %d did not open (%s): another program has it - set another in Settings or use "
                     "--port" % (port, e.strerror or e))
    port = httpd.server_address[1]
    App.httpd, App.cfg, App.port = httpd, cfg, port
    App.nonce, App.token = secrets.token_urlsafe(16), secrets.token_urlsafe(24)
    App.session, App.ticket, App.boot = secrets.token_urlsafe(32), secrets.token_urlsafe(24), secrets.token_hex(8)
    App.started = time.time()
    App.hosts = {"127.0.0.1:%d" % port, "localhost:%d" % port}
    App.origins = {"http://127.0.0.1:%d" % port, "http://localhost:%d" % port}
    App.page = PAGE.replace("__NONCE__", App.nonce).replace("__TOKEN__", App.token).encode("utf-8")
    App.update_result = update_at_start("after" if a.after_update else "failed" if a.update_failed else "",
                                        a.after_update or a.update_failed)
    App.install = install_check()
    LOG("tool", "%s %s started: Python %s, %s, page's port %d%s" % (
        NAME, VERSION, sys.version.split()[0], sys.platform, port,
        ", after an update" if a.after_update else ", after an update that did not come up" if a.update_failed else ""))
    LOG("tool", "settings: " + ", ".join(settings_words(cfg)))
    log_faults()
    App.runner = R = Runner(cfg)
    R.load_folder()
    LOG("tool", "%d jobs read from their folders" % len(R.jobs))
    threading.Thread(target=R.monitor, daemon=True, name="monitor").start()
    write_portfile()
    url = "http://127.0.0.1:%d/" % port
    print("%s %s - %s (Quit on the page, or Ctrl+C here, stops it)" % (TOOL, VERSION, url))
    if not a.no_browser or ((a.after_update or a.update_failed) and port != (a.port or 0)):
        threading.Timer(0.5, webbrowser.open, args=(page_url(port, App.ticket),)).start()
    try:
        httpd.serve_forever(poll_interval=0.5)
    except KeyboardInterrupt:
        pass
    finally:
        R.quit()
        httpd.server_close()
        try:
            with open(PORTFILE, encoding="ascii") as fh:
                mine = fh.read().split()[:1] == [str(port)]
            if mine:
                os.remove(PORTFILE)
        except (OSError, IndexError):
            pass
        if App.stopping:                          # the helper waits for this before it touches a file
            try:
                os.makedirs(UPDATES, exist_ok=True)
                with open(os.path.join(UPDATES, "stopped-" + App.stopping), "w") as fh:
                    fh.write("stopped\n")
            except OSError:
                pass
        LOG("tool", "stopped%s" % (" for an update" if App.stopping else ""))
        print("stopped")
    return 0


PAGE = r'''<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>LLM Jobrunner</title>
<style nonce="__NONCE__">
:root {
  --bg: #111317; --card: #181b21; --card2: #1e222a; --edge: #2a2f39; --text: #e6e8ec; --mute: #8d94a3;
  --acc: #b5f320; --acc-ink: #1a2200; --ok: #4fd18b; --warn: #f2b84b; --err: #ff6b6b; --run: #59a8ff; --skip: #6b7280;
  --mono: ui-monospace, "Cascadia Mono", Consolas, monospace;
}
* { box-sizing: border-box; }
html, body { margin: 0; background: var(--bg); color: var(--text);
  font: 14px/1.45 "Segoe UI", system-ui, -apple-system, Roboto, Arial, sans-serif; }
button { font: inherit; color: var(--text); background: var(--card2); border: 1px solid var(--edge); border-radius: 8px;
  padding: 6px 12px; cursor: pointer; }
button:hover:not(:disabled) { border-color: #49505e; background: #252a34; }
button:disabled { opacity: .45; cursor: default; }
button.pri { background: var(--acc); color: var(--acc-ink); border-color: var(--acc); font-weight: 600; }
button.pri:hover:not(:disabled) { background: #c6ff3d; border-color: #c6ff3d; }
button.dng:hover:not(:disabled) { border-color: var(--err); color: var(--err); }
button.sm { padding: 3px 9px; font-size: 12.5px; }
input, select, textarea { font: inherit; color: var(--text); background: #0d0f12; border: 1px solid var(--edge); border-radius: 7px;
  padding: 6px 9px; }
input:focus, textarea:focus { outline: none; border-color: var(--acc); }
.wrap { max-width: 1320px; margin: 0 auto; padding: 18px 22px 60px; }
header.top { display: flex; align-items: center; gap: 14px; flex-wrap: wrap; margin-bottom: 14px; }
.brand { font-size: 20px; font-weight: 700; letter-spacing: .2px; }
.brand span { color: var(--acc); }
.ver { color: var(--mute); font-size: 12px; margin-left: 6px; font-weight: 500; }
.grow { flex: 1; }
.switch { display: inline-flex; align-items: center; gap: 10px; padding: 6px 12px 6px 8px; border: 1px solid var(--edge);
  border-radius: 999px; background: var(--card); cursor: pointer; user-select: none; }
.switch i { width: 38px; height: 22px; border-radius: 999px; background: #323844; position: relative; transition: .15s; }
.switch i::after { content: ""; position: absolute; left: 3px; top: 3px; width: 16px; height: 16px; border-radius: 50%;
  background: #cfd3da; transition: .15s; }
.switch.on { border-color: var(--warn); }
.switch.on i { background: var(--warn); }
.switch.on i::after { left: 19px; background: #1d1600; }
.switch.sm { padding: 3px 10px 3px 5px; gap: 7px; font-size: 13px; }
.switch.sm i { width: 30px; height: 18px; } .switch.sm i::after { width: 12px; height: 12px; }
.switch.sm.on i::after { left: 15px; }
.tabs { display: flex; gap: 4px; border-bottom: 1px solid var(--edge); margin-bottom: 6px; }
.tabs button { background: none; border: none; border-bottom: 2px solid transparent; border-radius: 0; padding: 8px 16px;
  color: var(--mute); font-weight: 600; }
.tabs button:hover:not(:disabled) { background: none; color: var(--text); }
.tabs button.on { color: var(--text); border-bottom-color: var(--acc); }
.tabs .cnt { color: var(--mute); font-weight: 500; margin-left: 6px; font-size: 12px; }
.pane { display: none; }
.pane.on { display: block; }
h2 { font-size: 13px; letter-spacing: .9px; text-transform: uppercase; color: var(--mute); margin: 22px 0 10px; font-weight: 600;
  display: flex; align-items: center; gap: 10px; }
h2 .hint { text-transform: none; letter-spacing: 0; font-weight: 500; }
h2 .h2acts { margin-left: auto; display: inline-flex; gap: 6px; text-transform: none; letter-spacing: 0; font-weight: 500; }
.servers { display: grid; grid-template-columns: repeat(auto-fill, minmax(300px, 1fr)); gap: 12px; }
.card { background: var(--card); border: 1px solid var(--edge); border-radius: 12px; padding: 12px 14px; }
.srv .nm { font-weight: 650; font-size: 15px; display: flex; align-items: center; gap: 8px; }
/* as wide idle as at work, or a long name would take one line more with every request and move the page (1.12.1) */
.srv .nm .st { flex: none; min-width: 7em; text-align: right; }
.dot { width: 9px; height: 9px; border-radius: 50%; background: var(--skip); flex: none; }
.dot.ok { background: var(--ok); } .dot.busy { background: var(--warn); } .dot.run { background: var(--run); }
.dot.err { background: var(--err); } .dot.game { background: var(--warn); box-shadow: 0 0 0 3px rgba(242,184,75,.18); }
.srv .st { margin-left: auto; font-size: 12.5px; color: var(--mute); font-weight: 500; white-space: nowrap; }
.srv .rep { font-size: 12.5px; color: var(--mute); margin: 1px 0 0 17px; overflow-wrap: anywhere; }
.foldline { grid-column: 1 / -1; display: flex; align-items: center; gap: 8px; text-align: left; background: none;
  border: 1px dashed var(--edge); border-radius: 10px; padding: 6px 12px; color: var(--mute); font-size: 13px; }
.foldline:hover:not(:disabled) { background: var(--card); border-color: #49505e; color: var(--text); }
.foldline .hint { margin-left: auto; }
.srv .model { font-family: var(--mono); font-size: 12.5px; margin: 6px 0 6px; overflow-wrap: anywhere; color: #d9dde4; }
.srv .model.off { color: var(--mute); font-family: inherit; }
.facts { display: flex; gap: 6px; flex-wrap: wrap; font-size: 12px; color: var(--mute); align-items: center; }
.chip { display: inline-block; padding: 1px 8px; border-radius: 999px; border: 1px solid var(--edge); font-size: 12px;
  color: var(--mute); white-space: nowrap; }
.chip.acc { color: var(--acc); border-color: rgba(181,243,32,.35); }
.chip.name { color: #cfe7ff; border-color: rgba(89,168,255,.35); font-family: var(--mono); }
.chip.queued { color: #b9c0cc; } .chip.running, .chip.streaming { color: var(--run); border-color: rgba(89,168,255,.4); }
.chip.done { color: var(--ok); border-color: rgba(79,209,139,.4); } .chip.failed { color: var(--err); border-color: rgba(255,107,107,.4); }
.chip.skipped { color: var(--skip); } .chip.paused, .chip.ready, .chip.waiting { color: var(--warn); border-color: rgba(242,184,75,.4); }
.chip.cancelled, .chip.stopped { color: var(--skip); }
.turn { font-size: 13px; color: #b9c0cc; margin: 6px 0; }
.srv .note { font-size: 12px; color: var(--warn); margin-top: 8px; }
.chip.kind { color: #c9d1dc; } .chip.kind.dec { color: #dcb6ff; border-color: rgba(200,150,255,.45); }
.chip.warnc { color: var(--warn); border-color: rgba(242,184,75,.45); } .chip.pickd { color: var(--run); border-color: rgba(89,168,255,.4); }
.seg { display: inline-flex; border: 1px solid var(--edge); border-radius: 999px; overflow: hidden; }
.seg button.sm { border: none; border-radius: 0; padding: 1px 8px; font-size: 11.5px; background: none; color: var(--mute); }
.seg button.sm:hover:not(:disabled) { color: var(--text); }
.seg button.sm.on { background: #2b313c; color: var(--text); }
.routes { margin-top: 10px; display: grid; gap: 6px; }
.route { display: flex; align-items: center; gap: 6px; flex-wrap: wrap; font-size: 13px; }
.route .k { color: var(--mute); font-weight: 600; margin-right: 2px; white-space: nowrap; }
.route .hint, .routes .warn { font-size: 12.5px; }
.picker { position: relative; }
.picker summary { cursor: pointer; list-style: none; padding: 1px 9px; border: 1px solid var(--edge); border-radius: 8px;
  font-size: 12.5px; color: var(--text); background: var(--card2); }
.picker summary::-webkit-details-marker { display: none; }
.picker[open] summary { border-color: var(--acc); }
.picker .opts { position: absolute; z-index: 5; top: 26px; left: 0; background: var(--card2); border: 1px solid var(--edge);
  border-radius: 10px; padding: 8px 10px; min-width: 300px; display: grid; gap: 5px; box-shadow: 0 8px 24px rgba(0,0,0,.45); }
.picker .opts label { display: flex; gap: 7px; align-items: center; font-size: 13px; cursor: pointer; }
.picker .opts .w { color: var(--warn); font-size: 12px; } .picker .opts .d { color: var(--mute); font-size: 12px; }
.picker .opts .hint { font-size: 12px; }
.srv .note.err { color: var(--err); }
.drop { border: 2px dashed #3a414e; border-radius: 14px; padding: 26px 20px; text-align: center; background: var(--card);
  transition: .12s; cursor: pointer; }
.drop.over { border-color: var(--acc); background: #1a2012; }
.drop .big { font-size: 17px; font-weight: 600; }
.drop .sub { color: var(--mute); margin-top: 6px; font-size: 13px; }
.drop .picks { display: flex; gap: 8px; justify-content: center; margin-top: 10px; }
.drop svg { width: 34px; height: 34px; stroke: var(--acc); fill: none; stroke-width: 1.6; margin-bottom: 6px; }
.msgs .msg { margin-top: 10px; padding: 9px 12px; border-radius: 10px; border: 1px solid rgba(255,107,107,.4);
  background: #23171a; color: #ffc9c9; display: flex; gap: 10px; align-items: flex-start; }
.msgs .msg.ok { border-color: rgba(79,209,139,.35); background: #15211b; color: #c6f2d9; }
.msgs .msg b { color: var(--text); }
.msgs .msg button { margin-left: auto; }
.job { margin-bottom: 12px; border-width: 2px; }
.job.todo { border-color: var(--warn); } .job.fin { border-color: var(--ok); } .job.saved { border-color: var(--run); }   /* 1.11 */
.keys { display: flex; gap: 16px; flex-wrap: wrap; margin: 0 0 10px; font-size: 12.5px; color: var(--mute); }
.keys span::before { content: ""; display: inline-block; width: 11px; height: 11px; border-radius: 3px; border: 2px solid; margin-right: 6px; vertical-align: -1px; }
.keys .todo::before { border-color: var(--warn); } .keys .fin::before { border-color: var(--ok); } .keys .saved::before { border-color: var(--run); }
.job .hd { display: flex; align-items: center; gap: 10px; flex-wrap: wrap; }
.job .nm { font-weight: 650; font-size: 15px; }
.job .file { color: var(--mute); font-size: 12.5px; font-family: var(--mono); }
.job .acts { margin-left: auto; display: flex; gap: 6px; flex-wrap: wrap; }
.job button.fold { background: none; border: none; padding: 0 2px; color: var(--mute); font-size: 13px; width: 18px; }
.about { margin-top: 10px; padding: 8px 12px; border: 1px solid var(--edge); border-radius: 10px; background: var(--card2); font-size: 13px; }
.about .k { font-size: 11.5px; text-transform: uppercase; letter-spacing: .8px; color: var(--mute); margin-right: 8px; }
.about .d { white-space: pre-wrap; color: #d3d8e0; margin-top: 3px; }
.bar { display: flex; height: 8px; border-radius: 999px; overflow: hidden; background: #262b34; margin: 10px 0 6px; }
.bar span { height: 100%; }
.bar .b-done { background: var(--ok); } .bar .b-failed { background: var(--err); } .bar .b-running { background: var(--run); }
.bar .b-skipped { background: var(--skip); }
.counts { display: flex; gap: 14px; flex-wrap: wrap; font-size: 12.5px; color: var(--mute); }
.counts b { color: var(--text); font-weight: 600; }
.warn { margin-top: 8px; font-size: 12.5px; color: var(--warn); }
.warn summary { cursor: pointer; }
.warn ul { margin: 6px 0 0; padding-left: 18px; color: #e7cf9f; }
.tblwrap { margin-top: 10px; max-height: 460px; overflow: auto; border: 1px solid var(--edge); border-radius: 10px; }
table { width: 100%; border-collapse: collapse; font-size: 12.5px; }
th { position: sticky; top: 0; background: var(--card2); text-align: left; font-weight: 600; color: var(--mute);
  padding: 7px 9px; border-bottom: 1px solid var(--edge); white-space: nowrap; }
td { padding: 6px 9px; border-bottom: 1px solid #22262e; vertical-align: top; }
tr.row { cursor: pointer; }
tr.newest td { background: rgba(79,209,139,.09); }          /* a running job's newest done task: its tables follow it (1.12) */
.logbar.tf { margin-top: 4px; }
tr.row:hover td { background: #1c2028; }
td.num { text-align: right; font-variant-numeric: tabular-nums; white-space: nowrap; }
td.mono, .mono { font-family: var(--mono); white-space: nowrap; }
td.prev { color: #c3c8d1; max-width: 520px; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
td.prev.err { color: #ff9d9d; }
.checks td { min-width: 120px; }
.checks td .h { display: block; color: var(--mute); font-size: 11.5px; margin-top: 2px; white-space: normal; max-width: 220px; }
.ck { font-weight: 700; margin-right: 4px; } .ck.pass { color: var(--ok); } .ck.fail { color: var(--err); }
.ck.wait, .ck.run { color: var(--run); } .ck.na { color: var(--skip); }
.empty { color: var(--mute); padding: 14px 4px; }
.card.empty { padding: 14px; }
/* Running now (1.5.1): one box of fixed height, a terminal's log of recent runs; it never moves the page. Each run is a
   small box of its own (1.12): its figures on the first line, its reply under them. The browser keeps a page in place
   by a thing in sight; .hold leaves the log's boxes out of that, or the page went up by as much as the log dropped of
   its oldest (1.12.1). The log still keeps its own place by them. */
.hold { overflow-anchor: none; }
.runlog { background: #1f2024; border: 1px solid #343a46; border-radius: 10px; height: 460px; min-height: 120px;
  max-height: 85vh; resize: vertical; overflow: auto; padding: 8px; font: 12.5px/1.6 var(--mono); color: #e6e8ec; }
.runlog .en { width: fit-content; max-width: 100%; margin: 0 0 9px; padding: 4px 10px; border: 1px solid #a9afba;
  border-radius: 8px; background: #2a2b30; contain: content; }
.runlog .en:last-child { margin-bottom: 0; }
.runlog .en.o-running { border-color: var(--run); } .runlog .en.o-failed { border-color: var(--err); }
.runlog .en.o-again, .runlog .en.o-skipped { border-color: #565d69; }
.runlog .ln { display: flex; gap: 9px; align-items: baseline; white-space: pre; }
.runlog .ln > * { flex: none; }
.runlog .t { color: #62d3e8; } .runlog .ln.re .t { color: #cfd5de; }
.runlog .sv { min-width: var(--svw, 0); } .runlog .f { color: #cfd5de; } .runlog .f b { color: var(--ok); font-weight: 400; }
.runlog .jb { color: var(--mute); } .runlog .jb button { background: none; border: none; padding: 0; font: inherit;
  color: #8fb4dd; cursor: pointer; } .runlog .jb button:hover { text-decoration: underline; }
.runlog .st-failed { color: var(--err); } .runlog .st-skipped { color: #9aa1ad; } .runlog .st-running { color: var(--run); }
.runlog .st-again { color: var(--warn); }
.runlog .el { color: #a9d84f; padding-left: 9px; }
.runlog .ln > .tx { flex: 0 1 auto; min-width: 0; white-space: pre-wrap; overflow-wrap: anywhere; }
.runlog .tx.off { color: var(--mute); } .runlog .tx.bad { color: #ff9d9d; }
.runlog .none { color: var(--mute); white-space: normal; }
.logbar { display: flex; gap: 12px; align-items: center; margin-top: 6px; font-size: 12.5px; color: var(--mute); height: 26px; }
.logbar .grow { flex: 1; } .logbar .nf { color: var(--warn); }
/* a job's Tasks (1.5.1): folded and unfolded as a card is; its servers for each kind, and each task's runs */
.tasks { margin-top: 10px; border: 1px solid var(--edge); border-radius: 10px; background: #15181e; }
.tasks .ttog { display: flex; gap: 9px; align-items: center; width: 100%; text-align: left; background: none; border: none;
  border-radius: 10px; padding: 7px 12px; font-size: 13px; }
.tasks .ttog .k { font-weight: 650; } .tasks .ttog .ar { color: var(--mute); width: 12px; }
.tasks .ttog .sum { color: var(--mute); font-family: var(--mono); font-size: 12.5px; min-width: 0; overflow: hidden;
  text-overflow: ellipsis; white-space: nowrap; }
.tasks .tbody { padding: 0 12px 10px; }
.tasks .routes { margin-top: 2px; }
.grid { max-height: 340px; } .grid td.st { white-space: nowrap; } .grid td.off { opacity: .5; }
.grid .chip { margin: 0 3px 1px 0; }
.retried { margin-top: 8px; font-size: 12.5px; color: var(--run); }
.modal pre { white-space: pre-wrap; word-break: break-word; font: 12.5px/1.5 var(--mono); margin: 8px 0 0;
  background: #0d0f12; border: 1px solid var(--edge); border-radius: 8px; padding: 10px 12px; max-height: 300px; overflow: auto; }
/* the Chat tab: a conversation a server, kept in the tool's memory only */
.chat { display: grid; grid-template-columns: 270px minmax(0, 1fr); gap: 14px; margin-top: 14px; }
@media (max-width: 860px) { .chat { grid-template-columns: 1fr; } }
.clist { display: flex; flex-direction: column; gap: 8px; }
.clist button { text-align: left; display: grid; gap: 3px; padding: 9px 11px; border-radius: 10px; background: var(--card); }
.clist button.on { border-color: var(--acc); background: #1a2012; }
.clist .t { display: flex; align-items: center; gap: 7px; font-weight: 600; }
.clist .t .n { margin-left: auto; color: var(--mute); font-weight: 500; font-size: 12px; }
.clist .m { font-family: var(--mono); font-size: 11.5px; color: var(--mute); overflow-wrap: anywhere; }
.cmain { display: flex; flex-direction: column; min-width: 0; background: var(--card); border: 1px solid var(--edge); border-radius: 12px; }
.chead { display: flex; gap: 8px; align-items: center; flex-wrap: wrap; padding: 10px 14px; border-bottom: 1px solid var(--edge); }
.chead .nm { font-weight: 650; font-size: 15px; }
.chead .acts { margin-left: auto; display: flex; gap: 6px; }
.cset { padding: 8px 14px; border-bottom: 1px solid var(--edge); font-size: 13px; }
.cset summary { cursor: pointer; color: var(--mute); }
.cset .row { display: flex; gap: 16px; flex-wrap: wrap; align-items: center; margin-top: 8px; color: var(--mute); }
.cset .row input[type=number] { width: 90px; margin-left: 6px; }
.cset textarea { width: 100%; min-height: 56px; margin-top: 8px; resize: vertical; }
.clog { overflow: auto; padding: 14px; display: flex; flex-direction: column; gap: 12px; min-height: 320px;
  height: calc(100vh - 400px); }
.cm { max-width: 88%; padding: 9px 13px; border-radius: 12px; border: 1px solid var(--edge); background: var(--card2); }
.cm.user { align-self: flex-end; background: #1b2516; border-color: rgba(181,243,32,.22); }
.cm .cmh { font-size: 12px; color: var(--mute); display: flex; gap: 8px; align-items: center; margin-bottom: 4px; flex-wrap: wrap; }
.cm .cmh b { color: var(--text); font-weight: 600; }
.cm .cmt { overflow-wrap: anywhere; }
.cm .cmt p { margin: 0 0 8px; } .cm .cmt p:last-child { margin-bottom: 0; }
.cm .cmt pre { background: #0d0f12; border: 1px solid var(--edge); border-radius: 8px; padding: 9px 11px; overflow: auto;
  font: 12.5px/1.45 var(--mono); margin: 6px 0; white-space: pre; }
.cm .cmt code { font-family: var(--mono); font-size: 12.5px; background: #0d0f12; padding: 0 4px; border-radius: 4px; }
.cm .cmt pre code { background: none; padding: 0; }
.cm .cmt ul, .cm .cmt ol { margin: 4px 0 8px; padding-left: 22px; }
.cm .plain { white-space: pre-wrap; }
.cm details.think { margin-bottom: 6px; color: var(--mute); font-size: 12.5px; }
.cm details.think summary { cursor: pointer; }
.cm details.think pre { white-space: pre-wrap; font: 12px/1.45 var(--mono); max-height: 220px; overflow: auto; margin: 6px 0 0; }
.cm .cstat { margin-top: 6px; font-size: 12px; color: var(--mute); font-variant-numeric: tabular-nums; }
.cm .cstat.err { color: var(--err); } .cm .cstat.warn { color: var(--warn); }
.cm .cursor::after { content: "\258d"; color: var(--acc); }
.thumbs { display: flex; gap: 8px; flex-wrap: wrap; margin-top: 8px; }
.thumbs:empty { display: none; }
.thumb { display: flex; align-items: center; gap: 7px; border: 1px solid var(--edge); border-radius: 9px; padding: 4px 8px 4px 4px;
  background: #0d0f12; font-size: 12px; max-width: 260px; }
.thumb img { width: 48px; height: 48px; object-fit: cover; border-radius: 6px; display: block; background: #fff; }
.thumb .fi { width: 48px; height: 48px; border-radius: 6px; display: flex; align-items: center; justify-content: center;
  background: #1c2028; color: var(--mute); font-family: var(--mono); font-size: 11px; flex: none; }
.thumb .tn { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.thumb .ts { color: var(--mute); display: block; }
.thumb button { padding: 0 7px; margin-left: 2px; }
.ccomp { border-top: 1px solid var(--edge); padding: 10px 14px 12px; border-radius: 0 0 12px 12px; }
.ccomp.over { background: #1a2012; }
.crow { display: flex; gap: 10px; align-items: flex-end; }
.crow textarea { flex: 1; min-height: 66px; max-height: 260px; resize: vertical; border-radius: 9px; padding: 8px 10px; }
.cbtns { display: flex; flex-direction: column; gap: 6px; }
.chold { font-size: 12.5px; color: var(--warn); margin-bottom: 8px; display: flex; gap: 10px; align-items: center; }
.chold:empty { display: none; }
.catthint { font-size: 12.5px; color: var(--mute); margin-top: 6px; min-height: 18px; }
.catthint.err { color: var(--err); }
.cempty { color: var(--mute); padding: 40px 20px; text-align: center; }
/* the Terminal tab: one tab a running server, as Windows Terminal stacks its tabs */
.ttabs { display: flex; gap: 2px; flex-wrap: wrap; margin-top: 14px; }
.ttabs button { border-radius: 9px 9px 0 0; border-bottom: none; background: #15181d; color: var(--mute); padding: 7px 14px;
  display: flex; gap: 8px; align-items: center; font-size: 13px; }
.ttabs button.on { background: #0b0d10; color: var(--text); border-color: #343a46; }
.term { background: #0b0d10; border: 1px solid #343a46; border-radius: 0 10px 10px 10px; height: calc(100vh - 230px);
  min-height: 320px; overflow: auto; padding: 10px 12px; font: 12.5px/1.45 var(--mono); white-space: pre-wrap;
  word-break: break-word; color: #cfd5de; }
.term .w { color: var(--warn); } .term .e { color: var(--err); } .term .h { color: var(--acc); }
.termbar { display: flex; gap: 12px; align-items: center; margin-top: 8px; font-size: 12.5px; color: var(--mute); }
/* the Payloads tab: a row a request, as PandorumLLM's proxy terminal lists its providers' */
.filt { display: flex; gap: 6px; flex-wrap: wrap; margin: 14px 0 10px; }
.filt button { border-radius: 999px; padding: 3px 12px; font-size: 12.5px; }
.filt button.on { border-color: var(--acc); color: var(--acc); }
.feed { max-height: calc(100vh - 230px); }
.shade { position: fixed; inset: 0; background: rgba(5,6,8,.72); display: none; align-items: flex-start; justify-content: center;
  padding: 5vh 16px; z-index: 10; overflow: auto; }
.shade.on { display: flex; }
.modal { background: var(--card); border: 1px solid var(--edge); border-radius: 14px; width: min(1100px, 100%); padding: 18px 20px; }
.modal .mh { display: flex; align-items: center; gap: 10px; margin-bottom: 8px; flex-wrap: wrap; }
.modal .mh b { font-size: 16px; }
.modal .mh button.x { margin-left: auto; }
.cols { display: grid; grid-template-columns: 1fr 1fr; gap: 14px; }
.cols pre { max-height: 62vh; }
@media (max-width: 860px) { .cols { grid-template-columns: 1fr; } }
.form { display: grid; grid-template-columns: 200px 1fr; gap: 12px 14px; align-items: start; }
.form > label { color: var(--mute); font-size: 13px; padding-top: 7px; }
.form input[type=number] { width: 120px; }
.form input.path { width: 100%; }
.facts .full { flex-basis: 100%; }
.srvrow { display: grid; grid-template-columns: minmax(0, 1fr) 34px; gap: 8px; align-items: center; margin-bottom: 6px; }
.srvrow input { width: 100%; font-family: var(--mono); font-size: 13px; }
.srvrow.bad input { border-color: var(--err); }
.find { margin-top: 10px; border: 1px solid var(--edge); border-radius: 10px; padding: 10px 12px; background: var(--card2); }
.find .row { display: flex; gap: 8px; align-items: center; flex-wrap: wrap; }
.find .row.top { margin-top: 8px; }
.find .row input { font-family: var(--mono); font-size: 13px; }
.find #fHost { width: 230px; } .find input[type=number] { width: 90px; }
.find .res { margin-top: 8px; display: grid; gap: 6px; }
.find .res > div { display: flex; gap: 8px; align-items: center; flex-wrap: wrap; font-size: 13px; padding: 6px 8px;
  border: 1px solid var(--edge); border-radius: 8px; background: var(--card); }
.find .res .mono { font-size: 12.5px; }
.find .res .grow { flex: 1; }
.find .said { margin-top: 6px; font-size: 12.5px; color: var(--mute); }
.find .said.err { color: var(--err); }
.hint { color: var(--mute); font-size: 12.5px; }
.mfoot { display: flex; gap: 8px; justify-content: flex-end; margin-top: 16px; align-items: center; }
.mfoot .errline { color: var(--err); margin-right: auto; font-size: 13px; }
.gonebox { width: min(560px, 100%); margin-top: 18vh; display: grid; gap: 8px; }
/* the Update pop-up */
.upd { width: min(780px, 100%); }
.updrop { margin-top: 14px; border: 2px dashed #3a414e; border-radius: 12px; padding: 18px; text-align: center; background: var(--card2); }
.updrop.over { border-color: var(--acc); background: #1a2012; }
.updrop .t { font-weight: 600; font-size: 15px; margin-bottom: 4px; }
.updrop .s { color: var(--mute); font-size: 12.5px; margin-bottom: 10px; }
.box { margin-top: 10px; padding: 9px 12px; border-radius: 10px; border: 1px solid var(--edge); background: var(--card2); font-size: 13px; }
.box.ok { border-color: rgba(79,209,139,.4); color: #c6f2d9; } .box.err { border-color: rgba(255,107,107,.45); color: #ffc9c9; }
.box.warn { border-color: rgba(242,184,75,.45); color: #f1dcae; }
.kv { display: grid; grid-template-columns: 150px 1fr; gap: 4px 12px; font-size: 13px; margin-top: 10px; }
.kv .k { color: var(--mute); }
.sha { font-family: var(--mono); font-size: 12px; overflow-wrap: anywhere; }
.steps { margin: 10px 0 0; padding-left: 20px; }
.steps li { margin: 4px 0; }
/* cloud models: cards of their own kind, their providers in Settings, and the spending guard */
.chip.cloud { color: #cfe3ff; border-color: rgba(89,168,255,.5); background: rgba(89,168,255,.1); }
.chip.pname { color: #d9dde4; }
.chip.price { font-variant-numeric: tabular-nums; }
.srv.cloud { border-color: #2d3a4f; }
.tick { display: inline-flex; align-items: center; gap: 5px; font-size: 12px; color: var(--mute); cursor: pointer;
  margin-left: auto; white-space: nowrap; }
.tick input { margin: 0; accent-color: var(--acc); }
.cloudline { margin-top: 8px; font-size: 12.5px; color: var(--mute); display: flex; gap: 10px; flex-wrap: wrap; align-items: center; }
.cloudline b { color: var(--text); font-weight: 600; }
.spend { font-size: 12.5px; color: var(--mute); margin: 10px 0 0; display: flex; gap: 8px; align-items: center; flex-wrap: wrap; }
.spend:empty { display: none; }
.spend b { color: var(--text); font-weight: 600; }
.provs { display: grid; gap: 8px; }
.prov { border: 1px solid var(--edge); border-radius: 10px; padding: 9px 11px; background: var(--card2); }
.prov .row { display: flex; gap: 8px; align-items: center; flex-wrap: wrap; }
.prov .row + .row { margin-top: 7px; }
.prov .pName { width: 170px; font-weight: 600; }
.prov input[type=number] { width: 64px; }
.prov .host { font-family: var(--mono); font-size: 12.5px; color: var(--mute); }
.prov .keyset { display: none; gap: 6px; align-items: center; }
.prov.keying .keyset { display: inline-flex; }
.prov .cms { display: flex; gap: 6px; flex-wrap: wrap; align-items: center; font-size: 12.5px; }
.prov .cm1 { display: inline-flex; gap: 4px; align-items: center; border: 1px solid var(--edge); border-radius: 999px;
  padding: 1px 4px 1px 9px; background: #14171c; }
.prov .cm1 button { padding: 0 6px; border-radius: 999px; }
.picks { display: inline-flex; gap: 6px; flex-wrap: wrap; }
.picks button { border-radius: 999px; padding: 3px 12px; font-size: 12.5px; }
#pName { width: 150px; font-family: inherit; } #pUrl { width: 330px; font-family: var(--mono); font-size: 13px; } #pKey { width: 210px; }
.mlist { margin-top: 8px; max-height: 340px; overflow: auto; display: grid; gap: 5px; }
.mlist > div { display: flex; gap: 8px; align-items: center; flex-wrap: wrap; font-size: 13px; padding: 5px 8px;
  border: 1px solid var(--edge); border-radius: 8px; background: var(--card); }
.mlist .mid { font-family: var(--mono); font-size: 12.5px; }
.mlist input { width: 150px; font-size: 12.5px; padding: 3px 7px; }
.guard { width: min(680px, 100%); }
.gt { width: 100%; border-collapse: collapse; margin-top: 10px; font-size: 13px; }
.gt td, .gt th { padding: 6px 8px; border-bottom: 1px solid var(--edge); text-align: left; position: static; background: none; }
.gt td.num, .gt th.num { text-align: right; }
.form .facts input[type=number].money { width: 96px; }
</style>
</head>
<body>
<div class="wrap">
  <header class="top">
    <div class="brand">LLM <span>Jobrunner</span><span class="ver" id="ver"></span></div>
    <div class="grow"></div>
    <div class="switch" id="play" role="switch" aria-checked="false" tabindex="0" title="Holds jobs and chat; whatever runs now is cut and waits, so the game has its servers"><i></i><span>Pause while I play</span></div>
    <button id="openUpd">Update</button>
    <button id="openOut">Open output folder</button>
    <button id="getLogs" title="Every log in one .7z: what the tool, its servers and its jobs did, with times. No prompt, reply, key or address is in it">Download logs</button>
    <button id="openSet">Settings</button>
    <button id="quit" class="dng">Quit</button>
  </header>
  <nav class="tabs" id="tabs">
    <button data-tab="jobs" class="on">Jobs</button>
    <button data-tab="chat">Chat<span class="cnt" id="chatCnt"></span></button>
    <button data-tab="term">Terminal<span class="cnt" id="termCnt"></span></button>
    <button data-tab="feed">Payloads<span class="cnt" id="feedCnt"></span></button>
  </nav>

  <section class="pane on" id="pane-jobs">
    <h2>Servers <span class="hint" id="where"></span><span class="h2acts"><button class="sm" id="checkBtn" title="A test job on every server that is up: a greeting, a JSON answer, a reasoning question, a longer answer and, with vision, a picture">Check servers</button></span></h2>
    <div class="servers" id="servers"></div>
    <div class="spend" id="spend"></div>

    <h2>Add jobpacks</h2>
    <div class="drop" id="drop" tabindex="0">
      <svg viewBox="0 0 24 24"><path d="M12 15V4M7.5 8.5 12 4l4.5 4.5M5 14v4.5A1.5 1.5 0 0 0 6.5 20h11a1.5 1.5 0 0 0 1.5-1.5V14"/></svg>
      <div class="big">Drop jobpack files, a folder or an archive here</div>
      <div class="sub">.json or .jsonl files, a folder, or a zip, 7z or tar archive holding them &middot; each is checked
        first; nothing runs until you press Start</div>
      <div class="picks"><button class="sm" id="pick">Choose files</button><button class="sm" id="pickDir">Choose folder</button></div>
      <input type="file" id="file" multiple accept=".json,.jsonl,.zip,.7z,.tar,.tgz,.tbz2,.txz,.gz,.bz2,.xz,application/json,application/zip" hidden>
      <input type="file" id="dir" webkitdirectory multiple hidden>
    </div>
    <div class="msgs" id="msgs"></div>

    <h2>Running now</h2>
    <div class="hold"><div class="runlog" id="live" tabindex="0" aria-label="Running now: the last runs and their replies, newest at the bottom"></div></div>
    <div class="logbar"><span id="liveCount"></span><span class="grow"></span><span id="liveFollow"></span></div>

    <h2>Queue and results <span class="hint">newest at the top; each server takes them in the order you press Start</span><span class="h2acts"><button class="sm" id="foldAll">Fold all</button><button class="sm" id="unfoldAll">Unfold all</button></span></h2>
    <div class="keys" id="jobKeys" hidden><span class="todo">not done yet</span><span class="fin">done</span><span class="saved">done and downloaded</span></div>
    <div id="jobs"></div>
  </section>

  <section class="pane" id="pane-chat">
    <div class="chat">
      <aside class="clist" id="clist"></aside>
      <div class="cmain" id="cmain">
        <div class="chead" id="chead"></div>
        <details class="cset" id="cset"><summary>System prompt and parameters, for this conversation</summary>
          <textarea id="cSys" spellcheck="false" placeholder="System prompt (optional)"></textarea>
          <div class="row"><label>Temperature<input id="cTemp" type="number" min="0" max="2" step="0.05"></label>
            <label>Max tokens<input id="cMax" type="number" min="1"></label>
            <div class="switch sm" id="cThink" role="switch" aria-checked="false" tabindex="0"><i></i><span>Thinking</span></div></div>
        </details>
        <div class="clog" id="clog"></div>
        <div class="ccomp" id="ccomp">
          <div class="chold" id="chold"></div>
          <div class="thumbs" id="catts"></div>
          <div class="crow"><textarea id="cText" spellcheck="true" placeholder="Message (Enter sends, Shift+Enter starts a new line). Drop images or text files here."></textarea>
            <div class="cbtns"><button id="cAttach" title="Images (PNG, JPEG, WebP, GIF, 8 MB each, 4 a message) for a server with vision; text files (512 KB each)">Attach</button><button class="pri" id="cSend">Send</button></div></div>
          <div class="catthint" id="cHint"></div>
          <input type="file" id="cFile" multiple hidden>
        </div>
      </div>
    </div>
  </section>

  <section class="pane" id="pane-term">
    <div class="ttabs" id="ttabs"></div>
    <div class="term" id="term"></div>
    <div class="termbar"><span id="termFile"></span><span class="grow"></span><span id="termFollow"></span></div>
  </section>

  <section class="pane" id="pane-feed">
    <div class="filt" id="filt"></div>
    <div class="tblwrap feed" id="feed"></div>
  </section>
</div>

<div class="shade" id="gone"><div class="modal gonebox"><b id="goneTitle">LLM Jobrunner has stopped.</b>
  <div class="hint" id="goneText">Finished results are kept in the output folder; what was left resumes when you start it again with LLMJobrunner.exe. You can close this tab.</div></div></div>

<div class="shade" id="payShade"><div class="modal">
  <div class="mh"><b id="payTitle">Payload</b><span class="chip" id="payState"></span><span class="hint" id="payWhere"></span><button class="x" data-close="payShade">Close</button></div>
  <div class="cols">
    <div><div class="hint">Request, as sent</div><pre id="payReq"></pre></div>
    <div><div class="hint">Response, as received</div><pre id="payRes"></pre></div>
  </div>
</div></div>

<div class="shade" id="setShade"><div class="modal">
  <div class="mh"><b>Settings</b><button class="x" data-close="setShade">Close</button></div>
  <div class="form">
    <label>Servers</label>
    <div><div id="sServers"></div><button class="sm" id="sAddSrv">Add a server</button>
      <div class="hint">Each as http://HOST:PORT, on this PC or your home network (127/8, 10/8, 172.16/12, 192.168/16, 169.254/16, ::1, fc00::/7, fe80::/10, or localhost), any number of PCs. Each is named by the model it has loaded, read again at every look: its card&#39;s tag is what a jobpack&#39;s "server" says. On the PC where PandorumLLM runs, its own servers are read from its folder every 10 s and need no line here.</div>
      <div class="find" id="find"><b>Find servers</b>
        <div class="row top"><span class="hint">host</span><input id="fHost" type="text" spellcheck="false" placeholder="this PC or the AI PC, as an IP address">
          <span class="hint">ports</span><input id="fFrom" type="number" min="1" max="65535"><span class="hint">to</span><input id="fTo" type="number" min="1" max="65535">
          <button class="sm pri" id="fScan">Scan</button><button class="sm" id="fCancel" disabled>Cancel</button></div>
        <div class="said" id="fSaid">Asks each port for a llama-server (/props, else /v1/models): 200 ports a scan at most, 4 at a time, 1 s each.</div>
        <div class="res" id="fRes"></div></div></div>
    <label>Cloud providers</label>
    <div id="sCloud"><div class="provs" id="sProvs"></div>
      <div class="find" id="pAdd"><b>Add a provider</b> <span class="hint">by hand: its name, its base URL and its key</span>
        <div class="row top"><span class="hint">quick pick</span><span class="picks" id="pPicks"></span></div>
        <div class="row top"><input id="pName" type="text" spellcheck="false" placeholder="its name"><input id="pUrl" type="text" spellcheck="false" placeholder="https://HOST/api/v1"><input id="pKey" type="password" autocomplete="new-password" spellcheck="false" placeholder="its key"><button class="sm pri" id="pAddBtn">Add</button></div>
        <div class="said" id="pSaid">An OpenAI-style API, such as NanoGPT&#39;s or OpenRouter&#39;s: https and a public host name, never an address on this PC or your home network.</div></div>
      <div class="find" id="pList" hidden><b id="pListTitle">Models</b>
        <div class="row top"><input id="pSearch" type="text" spellcheck="false" placeholder="search its list: a name, an id, vision"><span class="grow"></span><button class="sm" id="pListClose">Close</button></div>
        <div class="said" id="pListSaid"></div><div class="mlist" id="pListRes"></div></div>
      <div class="hint">A key is typed once and never shown again: it is kept with Windows&#39; DPAPI for your Windows account, in a file of its own beside the settings, and sent only to its own provider. A model added from a provider&#39;s list becomes a card, usable by its name in jobpacks, in Chat and in Check servers. Changes here are saved at once.</div></div>
    <label for="sPanel">PandorumLLM folder</label>
    <div><input class="path" id="sPanel" type="text" spellcheck="false" placeholder="blank: found by itself, on the PC where PandorumLLM runs">
      <div class="hint" id="sPanelSaid"></div></div>
    <label for="sPanelUse">This PC&#39;s PandorumLLM servers</label>
    <div><select id="sPanelUse"><option value="auto">Auto</option><option value="always">Always</option><option value="never">Never</option></select>
      <div class="hint">Auto: shown while at least one of them answers on this PC; otherwise they fold into one line, which opens to show them, and a jobpack naming one of them is refused. Always: shown, running or not. Never: the folder is not read, for a PC whose servers run on another PC.</div></div>
    <label for="sFleet">PandorumLLM&#39;s server list</label>
    <div><input class="path" id="sFleet" type="text" spellcheck="false" placeholder="blank: its panel&#39;s port 50607, on the PC where PandorumLLM runs">
      <div class="hint">From PandorumLLM 3.98 patch60: http://HOST:PORT/fleet.json, on its panel&#39;s port. Its Settings, Permissions, Remote Access, Server list must be on, and for another PC Remote Access too. Read only, every 10 s: each server&#39;s label, state and engine, and its model&#39;s own name, family and size. Cards are still named by the model each server has loaded.</div>
      <div class="hint" id="sFleetSaid"></div></div>
    <label for="sOut">Output folder</label>
    <div><input class="path" id="sOut" type="text" spellcheck="false"><div class="hint">Each jobpack gets a folder here:
      its file, results.jsonl, the payload log and a run log. New jobpacks go to a new folder at once. Chat is never written anywhere.</div></div>
    <label for="sMax">Default max_tokens</label><div><input id="sMax" type="number" min="1"></div>
    <label for="sTemp">Default temperature</label><div><input id="sTemp" type="number" min="0" max="2" step="0.05"></div>
    <label for="sThink">Default thinking</label><div><input id="sThink" type="checkbox"></div>
    <label for="sAuto">Auto-pause (minutes)</label><div><input id="sAuto" type="number" min="0" max="240">
      <span class="hint">a server the game used waits this long after it was last seen busy; 0 turns it off</span></div>
    <label for="sMsg">Messages in results</label><div><input id="sMsg" type="checkbox">
      <span class="hint">each result line carries its prompt (images described by size and SHA-256), so the zip reads on its own</span></div>
    <label>Caps</label>
    <div class="facts">
      <span>file MB <input id="cFileMb" type="number" min="1" max="64"></span>
      <span>items <input id="cItems" type="number" min="1"></span>
      <span>runs <input id="cRuns" type="number" min="1"></span>
      <span>max_tokens <input id="cCapMax" type="number" min="1"></span>
      <span>seconds a request <input id="cTime" type="number" min="10"></span>
    </div>
    <label>Cloud caps</label>
    <div><div class="facts">
      <span>a jobpack or Check servers: requests <input id="kJobReq" type="number" min="0"> US$ <input id="kJobUsd" class="money" type="number" min="0" step="0.01"></span>
      <span>this session: requests <input id="kSesReq" type="number" min="0"> US$ <input id="kSesUsd" class="money" type="number" min="0" step="0.01"></span></div>
      <div class="hint">Money counts only the costs a provider reports (OpenRouter&#39;s usage accounting, NanoGPT&#39;s pricing); 0 turns a cap off. At a cap, cloud items wait and say why. <span id="kSoFar"></span></div></div>
    <label for="sPort">Page port</label><div><input id="sPort" type="number" min="0" max="65535">
      <span class="hint">0 picks a free one; used at the next start</span></div>
  </div>
  <div class="mfoot"><span class="errline" id="sErr"></span><button data-close="setShade">Cancel</button><button class="pri" id="sSave">Save</button></div>
</div></div>

<div class="shade" id="updShade"><div class="modal upd" id="updModal">
  <div class="mh"><b>Update LLM Jobrunner</b><button class="x" data-close="updShade">Close</button></div>
  <div id="updBody"></div>
  <div class="updrop" id="updDrop"><div class="t">Drop an LLM Jobrunner update here</div>
    <div class="s">An LLM Jobrunner release zip, such as one sent to you. It is checked whole first: its manifest, every file&#39;s SHA-256, its name and a version newer than this one. Nothing changes until you press Install and restart.</div>
    <button id="updAdd">Add file</button><input type="file" id="updFile" accept=".zip" hidden></div>
  <div class="mfoot" id="updFoot"></div>
</div></div>

<div class="shade" id="guardShade"><div class="modal guard">
  <div class="mh"><b>Send requests to cloud providers?</b><button class="x" data-guard="no">Cancel</button></div>
  <div id="guardBody"></div>
  <div class="mfoot"><button data-guard="no">Cancel</button><button class="pri" data-guard="yes" id="guardGo">Go on</button></div>
</div></div>

<script nonce="__NONCE__">
"use strict";
const TOKEN = "__TOKEN__";
const $ = (id) => document.getElementById(id);
const esc = (s) => String(s == null ? "" : s).replace(/[&<>"']/g, (c) => ({"&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;"}[c]));
const isNum = (v) => typeof v === "number" && isFinite(v);
const num = (v, d) => (isNum(v) ? v.toFixed(d) : "");
const int = (v) => (isNum(v) ? String(Math.round(v)) : "");
const hm = (t) => new Date(t * 1000).toLocaleTimeString([], { hour: "2-digit", minute: "2-digit" });
const kb = (n) => (n >= 1048576 ? (n / 1048576).toFixed(1) + " MB" : Math.max(1, Math.round(n / 1024)) + " KB");
let ST = null, LAST = "", OPEN = {}, DETAIL = {}, PAY = null, GONE = false, TAB = "jobs", LEAVING = false, MISSES = 0, DOWN = false;
const store = { get(k) { try { return localStorage.getItem(k); } catch (e) { return null; } }, set(k, v) { try { localStorage.setItem(k, v); } catch (e) {} } };
function el(tag, cls, text) { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; }

function api(path, body, opts) {
  const o = { headers: { "X-Jobrunner-Token": TOKEN }, credentials: "same-origin", cache: "no-store" };
  if (opts && opts.raw) { o.method = "POST"; o.body = body; o.headers["Content-Type"] = "application/octet-stream"; o.headers["X-Jobrunner-Name"] = encodeURIComponent(opts.name || ""); }
  else if (body !== undefined) { o.method = "POST"; o.headers["Content-Type"] = "application/json"; o.body = JSON.stringify(body); }
  return fetch(path, o).then((r) => {
    const ct = r.headers.get("Content-Type") || "";
    if (r.ok && !/^application\/json/.test(ct)) return r.blob().then((b) => ({ blob: b, name: fileName(r.headers.get("Content-Disposition") || "") }));
    return r.json().then((j) => { if (!r.ok) { const e = new Error(j.error || r.statusText); e.field = j.field || ""; e.guard = j.guard || null; throw e; } return j; });
  });
}
// money as the page says it, and a cloud model's list prices (US dollars a million tokens, as its provider gives them)
const usd = (v) => (isNum(v) ? "US$" + (v >= 1 || v === 0 ? v.toFixed(2) : v >= 0.0001 ? v.toFixed(4) : v.toFixed(6)) : "");
const p1m = (v) => (v >= 100 ? v.toFixed(0) : v >= 1 ? v.toFixed(2) : String(+v.toPrecision(3)));
function priceShort(p) { return p && isNum(p.in) && isNum(p.out) ? "$" + p1m(p.in) + " in, $" + p1m(p.out) + " out a 1M tokens" + (isNum(p.req) && p.req ? ", $" + p1m(p.req) + " a request" : "") : ""; }
function fileName(cd) {
  // the server's own name, as the card and the folder have it: filename* decoded, else the plain filename
  const m = cd.match(/filename\*=UTF-8''([^;]+)/i);
  if (m) { try { return decodeURIComponent(m[1]); } catch (e) { /* the plain one below */ } }
  const n = cd.match(/filename="([^"]+)"/);
  return n ? n[1] : "";
}
function getLogs() {
  const b = $("getLogs");
  b.disabled = true; b.textContent = "Packing...";
  api("/api/logs", {}).then((r) => download(r, "jobrunner-logs.7z")).catch((e) => note("The logs did not pack: " + esc(e.message)))
    .then(() => { b.disabled = false; b.textContent = "Download logs"; });
}
function download(r, fallback) {
  const a = document.createElement("a");
  a.href = URL.createObjectURL(r.blob); a.download = r.name || fallback;
  document.body.appendChild(a); a.click(); setTimeout(() => { URL.revokeObjectURL(a.href); a.remove(); }, 1500);
}
function note(html, ok) {
  // html is built here from esc()'d parts only
  const d = el("div", "msg" + (ok ? " ok" : ""));
  d.innerHTML = "<div>" + html + "</div><button class='sm'>Dismiss</button>";
  d.querySelector("button").addEventListener("click", () => d.remove());
  $("msgs").prepend(d);
  if (ok) setTimeout(() => d.remove(), 6000);
}

// ---- tabs
function showTab(t) {
  TAB = t; store.set("jr.tab", t);
  document.querySelectorAll("#tabs button").forEach((b) => b.classList.toggle("on", b.getAttribute("data-tab") === t));
  document.querySelectorAll(".pane").forEach((p) => p.classList.toggle("on", p.id === "pane-" + t));
  if (t === "term") { paintTermTabs(); pollTerm(); }
  if (t === "feed") pollFeed(true);
  if (t === "chat") { paintChatList(); chatLoop(); }
}

// ---- servers
function srvState(s) {
  if (s.cloud) {            // a cloud card: Pause while I play, its key and the caps, never a busy or auto-pause check
    if (s.chatting) return ["run", "answering in Chat"];
    if (s.live) return ["run", s.live > 1 ? s.live + " requests" : "a request"];
    if (s.up !== true) return ["err", s.gate || "no key"];
    if (s.gate) return ["busy", s.gate === "paused while you play" ? s.gate : "at a cap"];
    return ["ok", "ready"];
  }
  if (s.chatting) return ["run", "answering in Chat"];
  if (s.live) return ["run", "running a job"];
  if (s.up !== true && s.pstate === "starting") return ["busy", "starting, says PandorumLLM"];   // 1.9: its list's word
  if (s.up === false) return ["err", s.pstate === "error" ? "failed, says PandorumLLM" : s.pstate === "stopped" ? "stopped in PandorumLLM" : "not running"];
  if (s.up == null) return ["", "looking..."];
  if (s.gate === "paused while you play") return ["busy", "paused while you play"];
  if (s.game_until) return ["game", "the game used it"];
  if (s.error) return ["err", "cannot see its slot"];
  if (s.busy) return ["busy", "busy"];
  return ["ok", "idle"];
}
function hostWord(h) { return h === "127.0.0.1" || h === "localhost" || h === "::1" ? "this PC" : h; }
function wherePlain(list) {
  // where the servers on show are, each place named once: "on this PC and on 192.168.x.y"
  const w = [];
  list.forEach((s) => { const h = hostWord(s.host); if (w.indexOf(h) < 0) w.push(h); });
  w.sort((a, b) => (b === "this PC") - (a === "this PC"));
  const on = w.map((h) => "on " + h);
  return on.length > 1 ? on.slice(0, -1).join(", ") + " and " + on[on.length - 1] : on.join("");
}
const KWORD = { text: "Text", decision: "Decision" };
function kindChip(s) {
  // Text or Decision, and the signal that said so (its title)
  const d = s.mkind === "decision";
  return '<span class="chip kind' + (d ? " dec" : "") + '" title="' + esc((d ? "A decision model: it answers System One questions, and writes no text" : "A text model: it answers chat") + " (" + (s.mkind_by || "") + ")") + '">' + esc(KWORD[s.mkind] || "Text") + "</span>";
}
function kindSwitch(s) {
  // Auto follows what the server says; Text or Decision is your word, kept for this server and the model it has
  return '<span class="seg" title="Its kind: Auto follows what the server says; Text or Decision is your word, kept for this server and the model it has loaded">'
    + [["auto", "Auto"], ["text", "Text"], ["decision", "Decision"]].map((k) => '<button class="sm' + (s.mkind_set === k[0] ? " on" : "") + '" data-act="kind" data-id="' + esc(s.key) + '" data-kind="' + k[0] + '" aria-pressed="' + (s.mkind_set === k[0]) + '">' + k[1] + "</button>").join("") + "</span>";
}
function paintServers() {
  // this PC's PandorumLLM servers folded away (Auto, none of them answering) show as one quiet line that opens
  const open = store.get("jr.panelOpen") === "1", main = ST.servers.filter((s) => !s.fold), off = ST.servers.filter((s) => s.fold);
  const shown = open ? ST.servers : main, vis = new Set(shown.map((s) => s.key)), port = {}, by = {};
  ST.servers.forEach((s) => { port[s.key] = s.port; by[s.key] = s; });
  const local = shown.filter((s) => !s.cloud), provs = [];
  shown.forEach((s) => { if (s.cloud && provs.indexOf(s.provider) < 0) provs.push(s.provider); });
  const w = wherePlain(local);
  $("where").textContent = w + (provs.length ? (w ? ", and " : "") + "at " + provs.join(" and ") + " in the cloud" : "");
  const many = new Set(local.map((s) => s.host)).size > 1;
  $("checkBtn").disabled = !ST.servers.some((s) => s.up === true && (!s.cloud || s.check));
  const twin = (k) => (by[k] && by[k].cloud ? "the cloud model at " + by[k].provider : "the server at " + (many ? k : ":" + int(port[k])));
  const C = ST.cloud || {}, sess = C.session || {};
  $("spend").innerHTML = sess.requests || C.wait ? '<span class="chip cloud">&#9729; cloud</span> this session: <b>' + esc(int(sess.requests)) + "</b> request" + (sess.requests === 1 ? "" : "s")
    + (sess.costed ? ", <b>" + esc(usd(sess.usd)) + "</b> in reported costs" : "") + (C.wait ? ' &middot; <span class="ck fail">' + esc(C.wait) + "</span>: cloud items wait (Settings, Cloud caps)" : "") : "";
  const card = (s) => {
    const [cls, word] = srvState(s), slots = isNum(s.slots) ? Math.round(s.slots) : null;
    if (s.cloud) return '<div class="card srv cloud"><div class="nm"><span class="dot ' + cls + '"></span>' + esc(s.label) + '<span class="st">' + esc(word) + "</span></div>"
      + '<div class="model">' + esc(s.mid) + "</div>"
      + '<div class="facts"><span class="chip cloud" title="a cloud model, at a provider you added">&#9729; cloud</span><span class="chip pname" title="its provider">' + esc(s.provider) + "</span>"
      + (isNum(s.n_ctx) ? '<span class="chip">ctx ' + esc(Math.round(s.n_ctx).toLocaleString()) + "</span>" : "") + (s.vision === true ? '<span class="chip acc">vision</span>' : "")
      + (s.prices ? '<span class="chip price" title="its provider&#39;s list prices">' + esc(priceShort(s.prices)) + "</span>" : "")
      + s.names.map((n) => '<span class="chip name" title="the name jobpacks use">' + esc(n) + "</span>").join("")
      + '<label class="tick" title="Check servers, and a jobpack&#39;s server *, take this cloud model only when it is ticked: each check is a request its provider may charge for"><input type="checkbox" data-ctick="' + esc(s.key) + '"' + (s.check ? " checked" : "") + "> Check servers</label>"
      + kindChip(s) + kindSwitch(s) + "</div>"
      + s.same.filter((k) => vis.has(k)).map((k) => '<div class="note">same name as ' + esc(twin(k)) + "</div>").join("")
      + (s.error ? '<div class="note err">' + esc(s.error) + "</div>" : "") + "</div>";
    return '<div class="card srv"><div class="nm"' + (s.heading && s.heading !== s.label ? ' title="the model&#39;s own name, as PandorumLLM read it from its file. Jobpacks, results, Chat and Payloads name it by its file: ' + esc(s.label) + '"' : "") + '><span class="dot ' + cls + '"></span>' + esc(s.heading || s.label) + '<span class="st">' + esc(word) + "</span></div>"
      + (s.reported ? '<div class="rep" title="its other name: the --alias it was started with, or PandorumLLM&#39;s label, which may name a model it had before. The title is the model it has loaded now.">' + esc(s.reported) + "</div>" : "")
      + (s.model ? '<div class="model">' + esc(s.model) + "</div>" : '<div class="model off">' + (s.starting ? "starting " + esc(s.starting) + "..." : s.up === false ? "no model loaded" : "reading its model...") + "</div>")
      + '<div class="facts"><span class="chip" title="its port">:' + esc(int(s.port)) + "</span>" + (many ? '<span class="chip" title="its PC">' + esc(hostWord(s.host)) + "</span>" : "")
      + (isNum(s.n_ctx) ? '<span class="chip">ctx ' + esc(Math.round(s.n_ctx).toLocaleString()) + "</span>" : "")
      + (slots != null ? '<span class="chip">' + slots + " slot" + (slots === 1 ? "" : "s") + "</span>" : "")
      + (s.vision === true ? '<span class="chip acc">vision</span>' : "")
      + (s.engine ? '<span class="chip" title="its engine, as PandorumLLM&#39;s server list says">' + esc(s.engine) + "</span>" : "")
      + (s.family ? '<span class="chip" title="its model&#39;s family and size, as PandorumLLM read them from its file">' + esc(s.family) + "</span>" : "")
      + (s.pkind ? '<span class="chip" title="what PandorumLLM&#39;s model read calls it. Its kind for jobs is the Text or Decision chip">' + esc(s.pkind.indexOf("draft") === 0 ? "drafter" : s.pkind === "decision" ? "decision model" : s.pkind) + "</span>" : "")
      + s.names.map((n) => '<span class="chip name" title="its tag, the name jobpacks use: the model it has loaded now, without its quantisation, read again at every look">' + esc(n) + "</span>").join("")
      + (s.slot ? '<span class="chip name" title="PandorumLLM&#39;s id for it, which jobpacks may use too">' + esc(s.slot) + "</span>" : "")
      + (s.model ? kindChip(s) + kindSwitch(s) : "") + "</div>"
      + s.same.filter((k) => vis.has(k)).map((k) => '<div class="note">same name as ' + esc(twin(k)) + "</div>").join("")
      + (s.error ? '<div class="note err">' + esc(s.error) + "</div>" : "")
      + (s.game_until && !s.live ? '<div class="note">Auto-paused until ' + esc(hm(s.game_until)) + ': it was busy with a request this page did not send. <button class="sm" data-act="nowait" data-id="' + esc(s.key) + '">Don&#39;t wait</button></div>' : "") + "</div>";
  };
  const n = off.length, P = ST.panel || {};
  $("servers").innerHTML = (main.length ? main.map(card).join("") : '<div class="card empty">No ' + (n ? "other " : "") + 'servers yet. List them in Settings as http://HOST:PORT, or let LLM Jobrunner look for them on a PC: <button class="sm pri" data-act="find">Find servers</button></div>')
    + (n ? '<button class="foldline" data-act="panelfold" title="This PC&#39;s PandorumLLM servers: Auto, in Settings. They are shown while one of them answers on this PC.">' + (open ? "\u25be" : "\u25b8")
      + " PandorumLLM on this PC: " + n + " server" + (n === 1 ? "" : "s") + ", " + (P.looking ? "looking..." : "none running") + '<span class="hint">' + (open ? "hide" : "show") + "</span></button>"
      + (open ? off.map(card).join("") : "") : "");
}

// ---- jobs
function folded(j) {
  const v = store.get("jr.fold." + j.id);
  if (v === "1") return true;
  if (v === "0") return false;
  return (j.state === "done" || j.state === "cancelled") && !j.fresh;   // finished before this start: folded
}
function jobActs(j) {
  // the buttons a jobpack's state has a use for, none greyed out
  const b = (act, label, cls, title) => '<button class="sm ' + (cls || "") + '" data-act="' + act + '" data-id="' + esc(j.id) + '"' + (title ? ' title="' + esc(title) + '"' : "") + ">" + label + "</button>";
  const st = j.state, fin = j.counts.done + j.counts.failed > 0, busy = st === "running" || j.counts.running > 0;
  const ended = (st === "done" || st === "cancelled") && !j.counts.running;    // 1.5.1: Retry and Run again
  const q = j.queue, cur = ST.jobs.some((x) => x.state === "running" && x.kind !== "check" && x.id !== j.id);     // 1.9.2: the queue
  const turn = cur && !j.held ? "it waits in the queue: a server starts on it once it has finished its part of the jobs before it" : "";
  return (ended && j.retry ? b("retry", "Retry failed and skipped (" + int(j.retry) + ")", "pri", "Sends its failed and skipped runs again, in this job, to the servers its Tasks name now (change them there first); done runs are never sent again, and each new result replaces the old one") : "")
    + (ended && j.again ? b("again", "Run again", "", "A new job from the same file, as dropping it again makes, with this job's picks; this job and its results stay as they are") : "")
    + (q ? (q.now ? b(st === "ready" ? "start" : "resume", "Start now", "pri") : "") + b("unqueue", "Leave the queue") : "")
    + (st === "ready" && !q ? b("start", "Start", "pri", turn) : "") + (st === "running" ? b("pause", "Pause", "", "the item in flight finishes; the rest waits") : "")
    + (st === "running" && j.cloud && j.cloud.queued && !j.cloud.allowed ? b("allow", "Allow cloud", "pri", "asks first: how many requests go to which provider") : "")
    + (st === "paused" && !q ? b("resume", "Resume", "pri", turn) : "")
    + (st === "ready" || st === "running" || st === "paused" ? b("cancel", "Stop", "dng", "asks first") : "") + (fin ? b("zip", "Download zip") : "")
    + b("folder", "Open folder") + (folded(j) ? "" : b("items", OPEN[j.id] ? "Hide items" : "Items")) + (busy ? "" : b("remove", "Remove", "dng"));
}
function cloudLine(j) {
  // a jobpack's cloud requests: those sent, the costs reported, and why the rest wait
  const c = j.cloud;
  if (!c) return "";
  let h = '<div class="cloudline"><span class="chip cloud">&#9729; cloud</span><span><b>' + esc(int(c.requests)) + "</b> request" + (c.requests === 1 ? "" : "s") + " sent</span>"
    + (c.costed ? "<span><b>" + esc(usd(c.usd)) + "</b> in reported costs</span>" : "")
    + (c.queued && !c.allowed ? '<span class="hint">' + esc(int(c.queued)) + " " + (j.queue ? "go when its turn comes" : "wait for your go-ahead: " + (j.state === "running" ? "press Allow cloud" : "Start or Resume asks first")) + "</span>" : "") + "</div>";
  if (c.wait) h += '<div class="warn">Cloud requests wait: ' + esc(c.wait) + (/cap/.test(c.wait) ? ". Raise it in Settings, Cloud caps, or Stop the job." : ".") + "</div>";
  return h;
}
function queueHtml(j) {
  // a queued job's place, and what the queue waits for (1.9.2)
  const q = j.queue;
  if (!q) return "";
  const of = q.of ? "\u201c" + esc(q.of) + "\u201d" : "the jobs before it";
  return '<div class="turn">' + (q.paused ? "Number " + int(q.n) + " in the queue, which waits: " + of + " is paused. Resume or Stop that one" + (q.now ? ", or press Start now here." : ".")
    : q.n === 1 ? "Next: each server starts on it as soon as its part of " + of + " is done."
    : "Number " + int(q.n) + " in the queue: each server starts on it as soon as its part of the jobs before it is done.") + "</div>";
}
const CHECKS = [["greeting", "Greeting"], ["json", "JSON answer"], ["reasoning", "Reasoning"], ["long", "Longer answer"], ["vision", "Image"], ["decision", "Decision"]];
const MARK = { pass: "\u2713", fail: "\u2717", wait: "\u2026", run: "\u21bb", na: "\u2014" };
function checkHtml(j) {
  if (!j.check || !j.check.length) return "";
  const cols = CHECKS.filter((c) => j.check.some((r) => r.checks[c[0]]));     // Decision only where one was checked
  return '<div class="tblwrap checks"><table><thead><tr><th>Server</th><th>Up</th>' + cols.map((c) => "<th>" + esc(c[1]) + "</th>").join("") + "</tr></thead><tbody>"
    + j.check.map((r) => "<tr><td><b>" + esc(r.server) + '</b><span class="h mono">' + esc(r.model) + "</span>" + (r.provider ? '<span class="h">&#9729; ' + esc(r.provider) + "</span>" : "") + "</td><td>" + (r.up ? '<span class="ck pass">' + MARK.pass + "</span>up" : '<span class="ck fail">' + MARK.fail + "</span>down")
      + "</td>" + cols.map((c) => { const x = r.checks[c[0]] || ["na", ""]; return '<td><span class="ck ' + esc(x[0]) + '">' + (MARK[x[0]] || "") + "</span>"
        + esc({ pass: "passed", fail: "failed", wait: "waits", run: "running", na: "" }[x[0]] || "") + (x[1] ? '<span class="h">' + esc(x[1]) + "</span>" : "") + "</td>"; }).join("") + "</tr>").join("")
    + "</tbody></table></div>";
}
const PICK = {};         // a job's picker open: "id:task" -> true, kept across repaints
function routesHtml(j) {
  // where each kind of its tasks runs, from the moment it is dropped; a picker for each at any time but its last moments
  if (!j.routes || !j.routes.length) return "";
  const word = (k) => (k === "decision" ? "a decision model" : "a text model");
  const how = j.unstarted ? "One run of each task on each server ticked; none ticked, and they wait for one."
    : (j.state === "running" || j.state === "paused") ? "A change applies to its runs not yet sent: one run of each task on each server ticked. Runs done or under way stay as they are."
      : "Kept for Retry: its failed and skipped runs go to the servers ticked; a run with no place there leaves the job.";
  return '<div class="routes">' + j.routes.map((x) => {
    const warn = x.servers.filter((v) => v.warn);
    const names = x.servers.map((v) => '<span class="chip name' + (v.warn ? " warnc" : "") + '" title="' + esc((v.kind ? word(v.kind) : "not set now") + (v.up ? "" : ", not up now")) + '">' + esc(v.name) + (v.warn ? " \u26a0" : "") + (v.up ? "" : " (down)") + "</span>").join("");
    const ids = new Set(x.servers.map((v) => v.key)), pk = j.id + ":" + x.task;
    const opts = j.editable ? ST.servers.filter((v) => !v.fold).map((v) => '<label><input type="checkbox" data-route="' + esc(j.id) + '" data-task="' + esc(x.task) + '" value="' + esc(v.key) + '"' + (ids.has(v.key) ? " checked" : "") + ">"
      + esc(v.label) + (v.mkind !== x.want ? ' <span class="w">\u26a0 ' + esc(word(v.mkind)) + "</span>" : "") + (v.up !== true ? ' <span class="d">down</span>' : "") + "</label>").join("") : "";
    const picker = j.editable ? '<details class="picker" data-pk="' + esc(pk) + '"' + (PICK[pk] ? " open" : "") + "><summary>Change</summary><div class=\"opts\">" + opts
      + (x.picked ? '<button class="sm" data-act="unroute" data-id="' + esc(j.id) + '" data-task="' + esc(x.task) + '">Back to the file&#39;s own servers</button>' : "")
      + '<span class="hint">' + esc(how) + " A server of the other kind can be picked: its tasks may fail there.</span></div></details>" : "";
    return '<div class="route" data-task="' + esc(x.task) + '"><span class="k">' + esc(x.label) + " \u2192</span>" + (names || '<span class="hint">no server</span>')
      + (x.picked ? '<span class="chip pickd" title="your choice for this jobpack">picked</span>' : "") + picker
      + (x.wait ? '<span class="hint">' + esc(x.wait) + (j.editable && !x.servers.length ? (x.picked ? ": tick one in Change, or they wait" : ": pick one, or they wait until one is up") : "") + "</span>" : "")
      + (x.off && x.off.length ? '<span class="hint" title="its runs there stay as they were; Retry can send them elsewhere">out of the plan: ' + esc(x.off.join(", ")) + "</span>" : "") + "</div>"
      + (warn.length ? '<div class="warn">\u26a0 ' + esc(warn.map((v) => v.name).join(", ")) + (warn.length === 1 ? " is " : " are ") + esc(word(warn[0].kind)) + ": " + esc(x.label.toLowerCase()) + " may fail there.</div>" : "");
  }).join("") + "</div>";
}
function tasksOpen(j) {
  // a job's Tasks: unfolded until it has stopped or finished, as DataPiler's cards; your own fold or unfold wins
  const v = store.get("jr.tasks." + j.id);
  if (v === "1") return false;
  if (v === "0") return true;
  return !(j.state === "done" || j.state === "cancelled");
}
function tasksSummary(j) {
  return (j.routes || []).map((x) => (x.task === "systemone" ? "Decision" : "Chat") + ": "
    + (x.servers.length ? x.servers.map((v) => v.name + (v.warn ? " \u26a0" : "")).join(", ") : (x.wait || "no server"))).join(" \u00b7 ");
}
function tasksHtml(j) {
  if (!j.routes || !j.routes.length) return "";
  const open = tasksOpen(j);
  return '<div class="tasks"><button class="ttog" data-act="tasks" data-id="' + esc(j.id) + '" aria-expanded="' + open + '" title="' + (open ? "fold" : "unfold") + ' its tasks"><span class="ar">' + (open ? "\u25be" : "\u25b8")
    + '</span><span class="k">Tasks</span><span class="sum">' + esc(tasksSummary(j)) + "</span></button>"
    + (open ? '<div class="tbody">' + routesHtml(j) + (j.lock && j.kind !== "check" ? '<div class="hint">' + esc(j.lock.charAt(0).toUpperCase() + j.lock.slice(1)) + ".</div>" : "")
      + '<div class="tblwrap grid" id="grid-' + esc(j.id) + '">' + gridHtml(j.id) + "</div>" + followHtml("grid-" + j.id) + "</div>" : "") + "</div>";
}
function gridHtml(id) {
  // each task, its kind and, for each server, its runs' states there (a run with no server yet: waits)
  const d = DETAIL[id];
  if (!d) return '<div class="empty">reading...</div>';
  const cols = [], items = {}, order = [];
  d.rows.forEach((r) => {
    const sv = r[3] || "(waits)";
    if (cols.indexOf(sv) < 0) cols.push(sv);
    if (!items[r[11]]) { items[r[11]] = { id: r[1], kind: r[13], by: {} }; order.push(r[11]); }
    (items[r[11]].by[sv] = items[r[11]].by[sv] || []).push(r);
  });
  order.sort((a, b) => a - b);
  const newest = d.rows[d.last] ? d.rows[d.last][11] : null;
  const cell = (rs) => {
    if (!rs) return '<td class="st"></td>';
    const n = {}, off = rs.every((r) => r[14]);
    rs.forEach((r) => { n[r[4]] = (n[r[4]] || 0) + 1; });
    return '<td class="st' + (off ? " off" : "") + '"' + (off ? ' title="out of the plan: its runs there stay as they were"' : "") + ">"
      + ["done", "failed", "running", "queued", "skipped"].filter((k) => n[k]).map((k) => '<span class="chip ' + k + '">' + k + (n[k] > 1 ? " \u00d7" + int(n[k]) : "") + "</span>").join("") + "</td>";
  };
  return "<table><thead><tr><th>#</th><th>task</th><th>kind</th>" + cols.map((c) => "<th>" + esc(c) + "</th>").join("") + "</tr></thead><tbody>"
    + order.map((k) => { const it = items[k]; return "<tr" + (k === newest ? ' class="newest"' : "") + '><td class="num">' + int(k) + '</td><td class="mono">' + esc(it.id) + "</td><td>" + (it.kind === "systemone" ? "decision" : "chat") + "</td>" + cols.map((c) => cell(it.by[c])).join("") + "</tr>"; }).join("")
    + "</tbody></table>";
}
function retriedHtml(j) {
  if (!j.retries) return "";
  return '<div class="retried">Retried ' + (j.retries > 1 ? int(j.retries) + " times, last " : "") + "at " + esc(new Date(j.retried * 1000).toLocaleTimeString()) + (j.retryWords ? ": " + esc(j.retryWords) : "") + ".</div>";
}
function paintJobs() {
  const el2 = $("jobs");
  const tops = {};                                       // the tables keep their scroll as the cards repaint
  el2.querySelectorAll(".tblwrap[id]").forEach((t) => { tops[t.id] = t.scrollTop; });
  $("jobKeys").hidden = !ST.jobs.length;
  if (!ST.jobs.length) { el2.innerHTML = '<div class="card empty">No jobpacks yet. Drop one above, or press Check servers.</div>'; return; }
  el2.innerHTML = ST.jobs.map((j) => {
    const c = j.counts, f = folded(j), seg = ["done", "failed", "running", "skipped"].map((k) => '<span class="b-' + k + '" data-w="' + (j.total ? 100 * c[k] / j.total : 0) + '"></span>').join("");
    return '<div class="card job ' + (j.state !== "done" ? "todo" : j.zipped ? "saved" : "fin") + '"><div class="hd"><button class="fold" data-act="fold" data-id="' + esc(j.id) + '" title="' + (f ? "unfold" : "fold") + '">' + (f ? "\u25b8" : "\u25be") + '</button><span class="nm">' + esc(j.title) + '</span><span class="file" title="the file dropped">' + esc(j.file) + "</span>"
      + (j.queue ? '<span class="chip queued">queued ' + int(j.queue.n) + "</span>" : '<span class="chip ' + esc(j.state) + '">' + esc(j.state === "cancelled" ? "stopped" : j.state) + "</span>") + (j.zipped ? '<span class="chip">downloaded</span>' : "") + j.servers.map((s) => '<span class="chip name">' + esc(s) + "</span>").join("")
      + (f ? '<span class="hint">' + c.done + " done" + (c.failed ? ", " + c.failed + " failed" : "") + "</span>" : "")
      + '<div class="acts">' + jobActs(j) + "</div></div>"
      + (f ? "" : '<div class="about"><span class="k">About</span><b>' + esc(j.name) + "</b>" + (j.description ? '<div class="d">' + esc(j.description) + "</div>" : "") + "</div>"
        + queueHtml(j) + tasksHtml(j)
        + '<div class="bar">' + seg + "</div>"
        + '<div class="counts"><span><b>' + j.total + "</b> runs</span>" + ["queued", "running", "done", "failed", "skipped"].map((k) => "<span>" + k + " <b>" + c[k] + "</b></span>").join("")
        + (j.ended && j.started ? "<span>took <b>" + Math.max(0, Math.round(j.ended - j.started)) + " s</b></span>" : "") + "</div>"
        + cloudLine(j) + retriedHtml(j)
        + (j.holds ? '<div class="warn">' + j.holds + " run" + (j.holds === 1 ? " waits" : "s wait") + ": their server is no longer set. Set it again in Settings, or Stop the job.</div>" : "")
        + (j.warnings.length ? '<details class="warn"><summary>' + j.warnings.length + " note" + (j.warnings.length === 1 ? "" : "s") + " on the file</summary><ul>"
          + j.warnings.map((w) => "<li>" + esc(w) + "</li>").join("") + "</ul></details>" : "")
        + checkHtml(j)
        + (OPEN[j.id] ? '<div class="tblwrap" id="tbl-' + esc(j.id) + '">' + tableHtml(j.id) + "</div>" + followHtml("tbl-" + j.id) : "")) + "</div>";
  }).join("");
  el2.querySelectorAll(".bar span").forEach((s) => { s.style.width = s.getAttribute("data-w") + "%"; });
  el2.querySelectorAll(".tblwrap[id]").forEach((t) => placeTable(t, tops[t.id] || 0));
}
// ---- a running job's tables follow its newest done task (1.12), until you scroll one yourself; the button under it, or
// the job's next start, makes it follow again
const TFOL = {}, TSET = {};             // a table's id -> false once you scrolled it; where this page itself last put it
function tableJob(tid) { return tid.slice(tid.indexOf("-") + 1); }
function jobRuns(id) { const j = ST && ST.jobs.find((x) => x.id === id); return !!j && j.state === "running"; }
function followHtml(tid) { return '<div class="logbar tf" id="f-' + esc(tid) + '" hidden></div>'; }
function placeTable(t, top) {
  // after its rows were drawn again: where it stood, or, while it follows, its newest done row with three more under it
  const row = t.querySelector("tr.newest"), on = jobRuns(tableJob(t.id));
  if (!on) delete TFOL[t.id];
  t.scrollTop = on && row && TFOL[t.id] !== false
    ? Math.max(0, t.scrollTop + row.getBoundingClientRect().bottom - t.getBoundingClientRect().top + 3 * row.offsetHeight - t.clientHeight) : top;
  TSET[t.id] = t.scrollTop;
  paintTableFollow(t);
}
function paintTableFollow(t) {
  const f = $("f-" + t.id);
  if (!f) return;
  f.hidden = !jobRuns(tableJob(t.id)) || !t.querySelector("tr.newest") || (TFOL[t.id] !== false && t.scrollHeight <= t.clientHeight);
  f.innerHTML = TFOL[t.id] !== false ? "following the newest done task" : '<span class="nf">not following: you scrolled</span> <button class="sm" data-act="tfollow" data-id="' + esc(t.id) + '">Follow the newest done</button>';
}
function byHand(t) { if (jobRuns(tableJob(t.id)) && TFOL[t.id] !== false) { TFOL[t.id] = false; paintTableFollow(t); } }
$("jobs").addEventListener("scroll", (e) => {                 // scroll events don't bubble: caught on their way down
  const t = e.target;
  if (!t.classList || !t.classList.contains("tblwrap") || !t.id || Math.abs(t.scrollTop - (TSET[t.id] || 0)) < 2) return;
  TSET[t.id] = t.scrollTop;
  byHand(t);
}, true);
$("jobs").addEventListener("wheel", (e) => {                  // at once: its rows may be drawn again before it has moved
  const t = e.target.closest(".tblwrap[id]");
  if (t && e.deltaY && t.scrollHeight > t.clientHeight) byHand(t);
}, { passive: true });
function tableHtml(id) {
  const d = DETAIL[id];
  if (!d) return '<div class="empty">reading...</div>';
  const cost = d.rows.some((r) => isNum(r[12]));        // a column for costs, when a provider reported any
  const kinds = d.rows.some((r) => r[13] === "systemone");   // and for the kind, when it has decision tasks
  return "<table><thead><tr><th>#</th><th>id</th>" + (kinds ? "<th>kind</th>" : "") + "<th>run</th><th>server</th><th>status</th><th>first token s</th><th>total s</th><th>tokens</th><th>t/s</th>" + (cost ? '<th title="as its provider reported it">US$</th>' : "") + "<th>" + (kinds ? "reply or answers" : "reply") + "</th></tr></thead><tbody>"
    + d.rows.map((r) => '<tr class="row' + (r[0] === d.last ? " newest" : "") + '" data-pay="' + esc(id) + '" data-n="' + int(r[0]) + '"><td class="num">' + int(r[11]) + '</td><td class="mono">' + esc(r[1]) + (kinds ? "</td><td>" + (r[13] === "systemone" ? "decision" : "chat") : "") + '</td><td class="num">' + int(r[2])
      + "</td><td>" + esc(r[3]) + '</td><td><span class="chip ' + esc(r[4]) + '">' + esc(r[4]) + '</span></td><td class="num">' + num(r[5], 2) + '</td><td class="num">' + num(r[6], 2)
      + '</td><td class="num">' + int(r[7]) + '</td><td class="num">' + num(r[8], 1) + (cost ? '</td><td class="num">' + num(r[12], 6) : "") + '</td><td class="prev' + (r[10] ? " err" : "") + '">' + esc(r[10] || r[9]) + "</td></tr>").join("")
    + "</tbody></table>";
}
function loadDetail(id) {
  const ver = DETAIL[id] ? DETAIL[id].ver : 0;
  return api("/api/job?id=" + encodeURIComponent(id) + "&ver=" + ver).then((d) => {
    if (d.same || pressed()) return;
    DETAIL[id] = d;
    const t = $("tbl-" + id), g = $("grid-" + id);
    if (t) { const top = t.scrollTop; t.innerHTML = tableHtml(id); placeTable(t, top); }
    if (g) { const top = g.scrollTop; g.innerHTML = gridHtml(id); placeTable(g, top); }
  }).catch(() => {});
}

// ---- Running now (1.5.1): a terminal's log of recent runs in a box of fixed height, newest at the bottom; it follows
// the newest one unless you scroll up. Each run keeps a box of its own (1.12): when it was sent, its server, the tokens
// read anew and written, how fast each went, how long it took and what the server had kept of its prompt; under it when
// the answer was there, and the answer. They come from the tool's memory (the last 2,000) and are never written. Only a
// box that changed is drawn again, so that a full log costs the page no more than a short one. While you read further up,
// the page holds on to up to 2,000 older ones too, so that nothing slides away under your eyes (1.12.1).
let RLOG = { v: 0, by: {}, box: {}, chat: null, svw: 0 }, RFOLLOW = true;
const RWORD = { running: "running", done: "done", failed: "failed", skipped: "skipped", again: "again" };
function tail(t, n) { const x = String(t || "").replace(/\s+/g, " "); return x.length > n ? "\u2026" + x.slice(-n) : x; }
function stamp(at) {
  const d = new Date(at * 1000), two = (x) => String(x).padStart(2, "0");
  return "[" + two(d.getHours()) + ":" + two(d.getMinutes()) + ":" + two(d.getSeconds()) + "." + two(Math.floor(d.getMilliseconds() / 10)) + "]";
}
function wide(x, n) { return (isNum(x) ? String(Math.round(x)) : "-").padStart(n); }
function logLine(e, x) {
  // the run e; x: what streams of it now, while it runs
  const run = e.state === "running", live = x || {}, fig = [], secs = run ? live.elapsed : e.total;
  let text = "", cls = "";
  if (e.state === "done" || (e.state === "failed" && isNum(e.wrote)))
    fig.push("<b>" + wide(e.read, 5) + "</b> / <b>" + wide(e.wrote, 4) + "</b> tok", "<b>" + wide(e.ptps, 5) + "</b> / <b>" + wide(e.tps, 4) + "</b> tps");
  else if (run)
    fig.push("<b>" + wide(null, 5) + "</b> / <b>" + wide(live.tokens, 4) + "</b> tok", "<b>" + wide(null, 5) + "</b> / <b>" + wide(live.tps, 4) + "</b> tps");
  if (isNum(secs)) fig.push("<b>" + secs.toFixed(run ? 1 : 3).padStart(7) + "</b> sec");
  if (isNum(e.cached)) fig.push("cache <b>" + int(e.cached) + "</b>/<b>" + int(e.of) + "</b> <b>" + Math.round(100 * e.cached / e.of) + "</b>%");
  if (run) {
    text = live.text ? tail(live.text, 400) : live.reasoning ? tail(live.reasoning, 400) : isNum(live.so) ? "a decision task: " + int(live.so) + " question" + (live.so === 1 ? "" : "s") + ", answered whole" : "waiting for the first token...";
    cls = live.text ? "" : " off";
  } else if (e.state === "done") { text = e.text ? e.text + (e.cut ? " \u2026 (the whole reply is in its payloads)" : "") : "(an empty reply)"; cls = e.text ? "" : " off"; }
  else { text = e.why + (e.text ? " \u00b7 " + e.text : ""); cls = e.state === "failed" ? " bad" : " off"; }
  return '<div class="ln"><span class="t">' + stamp(e.at) + "</span><span>\u21c4</span>"
    + '<span class="sv">' + (e.cloud ? "&#9729; " : "") + esc(e.server) + "</span>" + (e.state === "done" ? "" : '<span class="st-' + esc(e.state) + '">' + esc(RWORD[e.state] || e.state) + "</span>")
    + fig.map((f) => '<span class="f">' + f + "</span>").join("")
    + '<span class="jb"><button data-act="logpay" data-id="' + int(e.n) + '" title="' + esc(e.jname) + ": what was sent and what came back" + '">' + esc(e.id) + (e.run > 1 ? " #" + int(e.run) : "") + "</button>" + (e.kind === "systemone" ? " decision" : "") + "</span></div>"
    + '<div class="ln re"><span class="t">' + stamp(run ? Date.now() / 1000 : e.end || e.at) + '</span><span class="el">\u2514</span><span class="tx' + cls + '">' + esc(text) + "</span></div>";
}
function logBox(e, x) {
  // a run's box, made once and drawn again only when what it says has changed
  let b = RLOG.box[e.n];
  if (!b) { b = RLOG.box[e.n] = el("div", "en"); $("live").insertBefore(b, RLOG.chat); }
  const html = logLine(e, x);
  if (b.__h !== html) { b.__h = html; b.className = "en o-" + e.state; b.innerHTML = html; }
}
function paintLive(d) {
  if (!d || !Array.isArray(d.log)) return;
  const box = $("live");
  if (d.v < RLOG.v || !RLOG.chat) {                       // the tool started again: its log starts again
    box.textContent = "";
    RLOG = { v: 0, by: {}, box: {}, chat: el("div"), svw: 0 };
    box.appendChild(RLOG.chat);
  }
  const L = d.live || {}, run = {}, chats = [];
  Object.keys(L).forEach((k) => { const x = L[k]; if (x.chat) chats.push(x); else run[x.job + "|" + x.id + "|" + x.run] = x; });
  const from = RFOLLOW ? d.first : d.first - 2000;
  Object.keys(RLOG.box).forEach((n) => {
    if (+n < from || (+n < d.first && RLOG.by[n].state === "running")) { RLOG.box[n].remove(); delete RLOG.box[n]; delete RLOG.by[n]; }
  });
  d.log.forEach((e) => { if (e && e.n >= d.first) { RLOG.by[e.n] = e; if (e.state !== "running") logBox(e, null); } });
  const under = Object.keys(RLOG.by).filter((n) => RLOG.by[n].state === "running");
  under.forEach((n) => { const e = RLOG.by[n]; logBox(e, run[e.job + "|" + e.id + "|" + e.run]); });
  RLOG.v = d.v;
  const count = Object.keys(RLOG.box).length, svw = d.log.reduce((w, e) => Math.max(w, Math.min(60, String(e.server).length + (e.cloud ? 3 : 0))), RLOG.svw);
  if (svw !== RLOG.svw) { RLOG.svw = svw; box.style.setProperty("--svw", svw + "ch"); }
  const said = chats.map((x) => '<div class="en o-running"><div class="ln"><span class="t">' + stamp(Date.now() / 1000) + "</span><span>\u21c4</span><span>" + (x.cloud ? "&#9729; " : "") + esc(x.label)
    + '</span><span class="st-running">answering in Chat</span><span class="f"><b>' + num(x.elapsed, 1) + "</b> sec</span></div></div>").join("")
    || (count ? "" : '<div class="none">Nothing has run yet. Each run gets a box here as it starts, and keeps it with its figures and its reply, or why it failed or was skipped.</div>');
  if (RLOG.chat.__h !== said) { RLOG.chat.__h = said; RLOG.chat.innerHTML = said; }
  if (RFOLLOW) box.scrollTop = box.scrollHeight;
  $("liveCount").textContent = count ? count.toLocaleString("en-GB") + " run" + (count === 1 ? "" : "s") + " (the last 2,000 are kept, in this tool's memory only" + (count > 2000 ? "; the older ones stay here until you jump to the newest" : "") + ")" : "";
  paintFollow();
}
function paintFollow() {
  const f = $("liveFollow"), want = RFOLLOW ? "f" : "n";
  if (f.__f === want) return;
  f.__f = want;
  f.innerHTML = RFOLLOW ? "following the newest" : '<span class="nf">not following: you scrolled up</span> <button class="sm" data-act="livejump">Jump to newest</button>';
}
$("live").addEventListener("scroll", () => {
  const e = $("live"), atEnd = e.scrollHeight - e.scrollTop - e.clientHeight < 24;
  if (atEnd !== RFOLLOW) { RFOLLOW = atEnd; paintFollow(); }
});

// ---- the Chat tab: one conversation a server, in the tool's memory only
const CH = {};          // key -> the conversation as last read
const IMGS = {};        // attachment id -> an object URL of the bytes attached
let CKEY = store.get("jr.chat") || "", CBUSY = false, CGEN = 0;
const IMG_EXT = ["png", "jpg", "jpeg", "jfif", "webp", "gif"];
function conv(key) {
  // a conversation as last read; a new one starts from its card, so Send is right before its first answer comes
  if (CH[key]) return CH[key];
  const s = ((ST && ST.servers) || []).find((x) => x.key === key) || {};
  return (CH[key] = { ver: 0, ids: [], by: {}, nodes: {}, pending: [], up: s.up === true, vision: s.vision === true, name: s.label || "", model: s.model || "", wait: "" });
}
function chatServers() { return ST ? ST.servers.filter((s) => (s.up === true && s.mkind !== "decision") || (s.key === CKEY && CH[s.key] && CH[s.key].ids.length)) : []; }   // a decision model writes no text
function paintChatList() {
  if (!ST) return;
  const list = chatServers();
  $("chatCnt").textContent = Object.keys(ST.chats || {}).length ? String(Object.keys(ST.chats).length) : "";
  if (!list.some((s) => s.key === CKEY)) { const k = list.length ? list[0].key : ""; if (k !== CKEY) selectChat(k); }
  const key = list.map((s) => s.key + srvState(s)[0] + s.label + s.model + ((ST.chats || {})[s.key] || {}).n).join("|") + "@" + CKEY;
  if ($("clist").__key === key) return;
  $("clist").__key = key;
  $("clist").innerHTML = list.length ? list.map((s) => {
    const n = ((ST.chats || {})[s.key] || {}).n;
    const where = s.cloud ? '<span class="chip cloud">&#9729; ' + esc(s.provider) + "</span>" : '<span class="chip">:' + int(s.port) + "</span>";
    return '<button data-ckey="' + esc(s.key) + '"' + (s.key === CKEY ? ' class="on"' : "") + '><span class="t"><span class="dot ' + srvState(s)[0] + '"></span>' + esc(s.label)
      + '<span class="n">' + (n ? int(n) + " msg" : s.cloud ? "cloud" : ":" + int(s.port)) + "</span></span>" + '<span class="m">' + esc(s.model || "") + "</span>"
      + '<span class="facts">' + (n || s.cloud ? where : "") + (s.vision === true ? '<span class="chip acc">vision</span>' : "") + s.names.map((x) => '<span class="chip name">' + esc(x) + "</span>").join("") + "</span></button>";
  }).join("") : '<div class="card empty">No server is up. Servers appear here as soon as they answer.</div>';
}
function selectChat(key) {
  CKEY = key; store.set("jr.chat", key || ""); CGEN++;
  $("clist").__key = "";
  $("clog").innerHTML = ""; $("cHint").textContent = "";
  if (key) { const c = conv(key); c.nodes = {}; c.ver = 0; }
  paintChat(); chatLoop();
}
function chatLoop() {
  if (GONE || LEAVING || TAB !== "chat" || !CKEY || CBUSY) return;
  CBUSY = true;
  const key = CKEY, gen = CGEN, c = conv(key);
  api("/api/chat?key=" + encodeURIComponent(key) + "&ver=" + c.ver + "&wait=1").then((v) => {
    CBUSY = false;
    if (gen !== CGEN) { chatLoop(); return; }
    if (!v.same) { merge(c, v); paintChat(); }
    chatLoop();
  }).catch((e) => {
    CBUSY = false;
    if (/no such server/.test(e.message)) { selectChat(""); return; }
    setTimeout(chatLoop, 1000);
  });
}
function merge(c, v) {
  c.ver = v.ver; c.ids = v.ids;
  v.msgs.forEach((m) => { c.by[m.id] = m; });
  Object.keys(c.by).forEach((id) => { if (v.ids.indexOf(id) < 0) delete c.by[id]; });
  ["pending", "system", "temperature", "max_tokens", "thinking", "wait", "name", "model", "vision", "up"].forEach((k) => { c[k] = v[k]; });
}
// light Markdown, made from the reply's own text as text nodes: paragraphs, lists, emphasis and code - never HTML
function inline(text, parent) {
  const rx = /(`+)([\s\S]+?)\1(?!`)|\*\*([^*\n]+?)\*\*|\*([^*\s][^*\n]*?)\*|(?<![A-Za-z0-9_])_([^_\n]+?)_(?![A-Za-z0-9_])/g;
  let last = 0, m;
  while ((m = rx.exec(text))) {
    if (m.index > last) parent.appendChild(document.createTextNode(text.slice(last, m.index)));
    parent.appendChild(m[1] ? el("code", null, m[2]) : m[3] ? el("b", null, m[3]) : el("i", null, m[4] || m[5]));
    last = rx.lastIndex;
  }
  if (last < text.length) parent.appendChild(document.createTextNode(text.slice(last)));
}
function md(text) {
  const out = document.createDocumentFragment(), lines = String(text).replace(/\r/g, "").split("\n"), ITEM = /^\s*([-*+]|\d{1,3}[.)])\s+/;
  let i = 0;
  while (i < lines.length) {
    const f = lines[i].match(/^\s*(`{3,}|~{3,})\s*([A-Za-z0-9_+.-]*)\s*$/);
    if (f) {
      const end = new RegExp("^\\s*" + (f[1][0] === "`" ? "`" : "~") + "{" + f[1].length + ",}\\s*$"), code = [];
      i++;
      while (i < lines.length && !end.test(lines[i])) { code.push(lines[i]); i++; }
      i++;
      const pre = el("pre"); pre.appendChild(el("code", null, code.join("\n"))); out.appendChild(pre);
      continue;
    }
    if (!lines[i].trim()) { i++; continue; }
    if (ITEM.test(lines[i])) {
      const list = el(/^\s*\d/.test(lines[i]) ? "ol" : "ul");
      while (i < lines.length && ITEM.test(lines[i])) {
        const li = el("li"); inline(lines[i].replace(ITEM, ""), li); i++;
        while (i < lines.length && lines[i].trim() && /^\s{2,}/.test(lines[i]) && !ITEM.test(lines[i])) { li.appendChild(el("br")); inline(lines[i].trim(), li); i++; }
        list.appendChild(li);
      }
      out.appendChild(list);
      continue;
    }
    const p = el("p");
    let first = true;
    while (i < lines.length && lines[i].trim() && !/^\s*(`{3,}|~{3,})/.test(lines[i]) && !ITEM.test(lines[i])) {
      if (!first) p.appendChild(el("br"));
      inline(lines[i], p); first = false; i++;
    }
    out.appendChild(p);
  }
  return out;
}
function thumb(key, a, removable) {
  const t = el("div", "thumb");
  if (a.kind === "image") {
    const img = el("img"); img.alt = a.name;
    if (IMGS[a.id]) img.src = IMGS[a.id];
    else api("/api/chat/file?key=" + encodeURIComponent(key) + "&id=" + encodeURIComponent(a.id)).then((r) => { if (r.blob && /^image\//.test(r.blob.type)) { IMGS[a.id] = URL.createObjectURL(r.blob); img.src = IMGS[a.id]; } }).catch(() => {});
    t.appendChild(img);
  } else t.appendChild(el("div", "fi", (a.lang || "txt").slice(0, 5)));
  const n = el("div"); n.appendChild(el("span", "tn", a.name));
  n.appendChild(el("span", "ts", (a.kind === "image" ? "image" + (a.w ? ", " + int(a.w) + " x " + int(a.h) : "") : "text") + ", " + kb(a.size)));
  t.appendChild(n);
  if (removable) { const x = el("button", "sm", "\u00d7"); x.title = "remove"; x.setAttribute("data-unatt", a.id); t.appendChild(x); }
  return t;
}
function msgNode(key, m) {
  const d = el("div", "cm " + (m.role === "user" ? "user" : "bot"));
  const h = el("div", "cmh");
  h.appendChild(el("b", null, m.role === "user" ? "You" : (m.name || "server")));
  h.appendChild(el("span", null, m.at ? hm(m.at) : ""));
  if (m.role !== "user" && m.state !== "done") h.appendChild(el("span", "chip " + m.state, m.held ? "held" : m.state));
  d.appendChild(h);
  const body = el("div", "cmt");
  if (m.reasoning) {
    const t = el("details", "think"); t.appendChild(el("summary", null, "Thinking" + (m.state === "streaming" && !m.text ? "..." : "")));
    t.appendChild(el("pre", null, m.reasoning)); body.appendChild(t);
  }
  if (m.role === "user") { if (m.text) body.appendChild(el("div", "plain", m.text)); }
  else if (m.text) body.appendChild(md(m.text));
  else if (m.state === "waiting") body.appendChild(el("span", "hint", m.held ? "held until Pause while I play is off" : "waiting to be sent..."));
  else if (m.state === "streaming" && !m.reasoning) body.appendChild(el("span", "hint", "waiting for the first token..."));
  if (m.state === "streaming") body.classList.add("cursor");
  d.appendChild(body);
  if (m.atts && m.atts.length) { const th = el("div", "thumbs"); m.atts.forEach((a) => th.appendChild(thumb(key, a, false))); d.appendChild(th); }
  if (m.role !== "user") {
    const s = m.stats || {}, bits = [];
    if (isNum(s.first_token_s)) bits.push("first token " + num(s.first_token_s, 2) + " s");
    if (isNum(s.tokens_per_s)) bits.push(num(s.tokens_per_s, 1) + " tokens/s");
    if (isNum(s.completion_tokens)) bits.push((isNum(s.prompt_tokens) ? int(s.prompt_tokens) + " + " : "") + int(s.completion_tokens) + " tokens");
    if (isNum(s.total_s)) bits.push(num(s.total_s, 1) + " s");
    if (isNum(s.cost_usd)) bits.push(usd(s.cost_usd) + ", as reported");
    const bad = m.state === "failed" || m.state === "cancelled" || m.state === "stopped";
    if (bits.length || bad) d.appendChild(el("div", "cstat" + (m.state === "failed" ? " err" : bad ? " warn" : ""), bits.concat(bad && m.error ? [m.error] : []).join(" \u00b7 ")));
  }
  d.__ver = m.ver;
  return d;
}
function paintChat() {
  const key = CKEY, has = !!key && !!ST;
  $("cmain").style.display = has ? "" : "none";
  if (!has) return;
  const c = conv(key), s = (ST.servers || []).find((x) => x.key === key) || {};
  $("chead").innerHTML = '<span class="nm">' + esc(c.name || s.label || "") + "</span>" + (s.cloud ? '<span class="chip cloud">&#9729; cloud</span><span class="chip pname">' + esc(s.provider) + "</span>" : '<span class="chip">:' + esc(int(s.port)) + "</span>")
    + (c.model ? '<span class="chip mono">' + esc(c.model) + "</span>" : "")
    + (c.vision ? '<span class="chip acc">vision</span>' : "") + '<span class="hint">kept while LLM Jobrunner runs; Quit forgets it</span>'
    + '<span class="acts"><button class="sm" data-act="cexport"' + (c.ids.length ? "" : " disabled") + '>Export</button><button class="sm dng" data-act="cclear"' + (c.ids.length || (c.pending || []).length ? "" : " disabled") + ">Clear</button></span>";
  const act = document.activeElement;
  if (act !== $("cSys")) $("cSys").value = c.system || "";
  if (act !== $("cTemp") && isNum(c.temperature)) $("cTemp").value = c.temperature;
  if (act !== $("cMax") && isNum(c.max_tokens)) $("cMax").value = c.max_tokens;
  $("cThink").classList.toggle("on", !!c.thinking); $("cThink").setAttribute("aria-checked", String(!!c.thinking));
  const log = $("clog"), atEnd = log.scrollHeight - log.scrollTop - log.clientHeight < 60;
  if (!c.ids.length) log.innerHTML = '<div class="cempty">Nothing said yet. Type below; replies stream here as the server writes them.</div>';
  else {
    const e0 = log.querySelector(".cempty"); if (e0) e0.remove();
    Object.keys(c.nodes).forEach((id) => { if (c.ids.indexOf(id) < 0) { c.nodes[id].remove(); delete c.nodes[id]; } });
    c.ids.forEach((id) => {
      const m = c.by[id]; if (!m) return;
      const old = c.nodes[id];
      if (old && old.__ver === m.ver) return;
      const n = msgNode(key, m);
      if (old) old.replaceWith(n); else log.appendChild(n);
      c.nodes[id] = n;
    });
    if (atEnd) log.scrollTop = log.scrollHeight;
  }
  const pend = $("catts"); pend.innerHTML = "";
  (c.pending || []).forEach((a) => pend.appendChild(thumb(key, a, true)));
  const last = c.ids.length ? c.by[c.ids[c.ids.length - 1]] : null, busy = last && (last.state === "waiting" || last.state === "streaming");
  const hold = $("chold"); hold.innerHTML = "";
  if (ST.playPause) hold.appendChild(el("span", null, "Paused while you play: chat sends nothing" + (busy ? ", and the message on its way waits." : ".")));
  else if (!c.up && !busy) hold.appendChild(el("span", null, "This server is not up: nothing can be sent to it now."));
  if (last && last.state === "waiting" && c.wait && !ST.playPause) hold.appendChild(el("span", null, c.wait.charAt(0).toUpperCase() + c.wait.slice(1)));
  if (last && last.state === "waiting") { const b = el("button", "sm dng", "Cancel"); b.setAttribute("data-act", "cstop"); hold.appendChild(b); }
  $("cSend").textContent = busy && last.state === "streaming" ? "Stop" : "Send";
  $("cSend").className = busy && last.state === "streaming" ? "dng" : "pri";
  $("cSend").disabled = !busy && (ST.playPause || !c.up);
  if (busy && last.state === "waiting") $("cSend").disabled = true;
  $("cAttach").title = c.vision ? "Images (PNG, JPEG, WebP, GIF; 8 MB each, 4 a message) and text files (512 KB each)" : "Text files (512 KB each). Images: this server's model has no vision (its card has no vision chip), so none are taken.";
}
function cHint(text, bad) { $("cHint").textContent = text || ""; $("cHint").className = "catthint" + (bad ? " err" : ""); }
function chatAttach(files) {
  if (!CKEY) return;
  const key = CKEY, s = ((ST && ST.servers) || []).find((x) => x.key === key) || {};
  Array.prototype.forEach.call(files || [], (f) => {
    const ext = (f.name.indexOf(".") >= 0 ? f.name.split(".").pop() : f.name).toLowerCase();
    const img = IMG_EXT.indexOf(ext) >= 0 || /^image\//.test(f.type || "");
    if (img && s.vision !== true) { cHint(f.name + " is an image, and this server's model takes none (its card has no vision chip).", true); return; }
    if (f.size > 8 * 1048576) { cHint(f.name + " is " + kb(f.size) + (img ? ": an image is 8 MB at most." : ": too large for the chat."), true); return; }
    cHint("Adding " + f.name + "...");
    api("/api/chat/attach?key=" + encodeURIComponent(key), f, { raw: true, name: f.name }).then(() => cHint("")).catch((e) => cHint(e.message, true));
  });
}
function chatSend() {
  if (!CKEY) return;
  const c = conv(CKEY), last = c.ids.length ? c.by[c.ids[c.ids.length - 1]] : null;
  if (last && last.state === "streaming") { api("/api/chat/stop", { key: CKEY }).catch((e) => cHint(e.message, true)); return; }
  const text = $("cText").value;
  api("/api/chat/send", { key: CKEY, text: text }).then(() => { $("cText").value = ""; cHint(""); }).catch((e) => cHint(e.message, true));
}
function chatSet(body) { if (CKEY) api("/api/chat/set", Object.assign({ key: CKEY }, body)).catch((e) => cHint(e.message, true)); }

// ---- the Terminal tab: each running server's log, as PandorumLLM writes it
const TERM = {};   // key -> { file, off, lines: [] }
let TKEY = null;
function termServers() { return ST ? ST.servers.filter((s) => s.up && !s.cloud) : []; }   // a cloud model keeps no log here
function paintTermTabs() {
  const list = termServers();
  $("termCnt").textContent = list.length ? String(list.length) : "";
  if (!list.some((s) => s.key === TKEY)) TKEY = list.length ? list[0].key : null;
  const key = list.map((s) => s.key + ":" + s.label).join("|") + "@" + TKEY;
  if ($("ttabs").__key === key) return;
  $("ttabs").__key = key;
  $("ttabs").innerHTML = list.map((s) => '<button data-tkey="' + esc(s.key) + '"' + (s.key === TKEY ? ' class="on"' : "") + '><span class="dot ' + srvState(s)[0] + '"></span>'
    + esc(s.label) + ' <span class="hint">:' + int(s.port) + "</span></button>").join("");
  if (!list.length) { $("term").textContent = "No server is running."; $("termFile").textContent = ""; }
  else paintTerm(true);
}
function lineCls(l) {
  if (/^\s*[\d.]+\s+E\s/.test(l) || /\b(error|failed|fatal)\b/i.test(l)) return "e";
  if (/^\s*[\d.]+\s+W\s/.test(l)) return "w";
  if (/^=== .* ===$/.test(l)) return "h";
  return "";
}
function linesHtml(lines) { return lines.map((l) => { const c = lineCls(l); return c ? '<span class="' + c + '">' + esc(l) + "</span>\n" : esc(l) + "\n"; }).join(""); }
function paintTerm(full) {
  const t = TERM[TKEY], e = $("term");
  if (!t) { e.textContent = "reading..."; return; }
  if (t.why) { e.textContent = t.why; $("termFile").textContent = ""; return; }
  $("termFile").textContent = t.file ? t.file + " - " + t.lines.length.toLocaleString() + " lines" : "";
  if (full) { e.innerHTML = linesHtml(t.lines); e.scrollTop = e.scrollHeight; }
}
function pollTerm() {
  if (GONE || LEAVING || TAB !== "term" || TKEY == null) return;
  const key = TKEY, t = TERM[key] || (TERM[key] = { file: "", off: 0, lines: [], why: "" });
  api("/api/log?key=" + encodeURIComponent(key) + "&file=" + encodeURIComponent(t.file) + "&off=" + t.off).then((r) => {
    t.why = r.why || "";
    if (r.reset) { t.lines = []; }
    t.file = r.file; t.off = r.off;
    const add = r.text ? r.text.replace(/\r/g, "").split("\n") : [];
    if (add.length && add[add.length - 1] === "") add.pop();
    if (key !== TKEY) return;
    const e = $("term"), atEnd = e.scrollHeight - e.scrollTop - e.clientHeight < 40;
    if (r.reset || t.why) { t.lines = t.lines.concat(add); paintTerm(true); return; }
    if (!add.length) { paintTerm(false); return; }
    t.lines = t.lines.concat(add);
    if (t.lines.length > 20000) { t.lines = t.lines.slice(-15000); paintTerm(true); return; }
    e.insertAdjacentHTML("beforeend", linesHtml(add));
    paintTerm(false);
    if (atEnd) e.scrollTop = e.scrollHeight;
  }).catch(() => {});
}

// ---- the Payloads tab: every job request this session sent, a row each (chat is never in it)
let FEED = { ver: -1, rows: [] }, FILT = store.get("jr.filt") || "";
function pollFeed(force) {
  if (GONE || LEAVING) return;
  if (!force && ST && ST.feedVer === FEED.ver) return;
  api("/api/feed?ver=" + (force ? -1 : FEED.ver)).then((d) => { if (!d.same) { FEED = d; paintFeed(); } }).catch(() => {});
}
function paintFeed() {
  $("feedCnt").textContent = FEED.rows.length ? String(FEED.rows.length) : "";
  if (TAB !== "feed") return;
  const keys = [], lab = {};
  FEED.rows.forEach((r) => { if (keys.indexOf(r.key) < 0) keys.push(r.key); lab[r.key] = r.label; });
  $("filt").innerHTML = '<button data-filt=""' + (FILT === "" ? ' class="on"' : "") + ">All servers</button>"
    + keys.map((k) => '<button data-filt="' + esc(k) + '"' + (FILT === k ? ' class="on"' : "") + ">" + esc(lab[k]) + "</button>").join("");
  const rows = FEED.rows.filter((r) => FILT === "" || r.key === FILT);
  const e = $("feed"), top = e.scrollTop;
  const cost = rows.some((r) => isNum(r.cost));
  e.innerHTML = rows.length ? "<table><thead><tr><th>time</th><th>server</th><th>name</th><th>jobpack</th><th>item</th><th>status</th><th>prompt</th><th>reply</th><th>t/s</th><th>first token s</th><th>total s</th>" + (cost ? '<th title="as its provider reported it">US$</th>' : "") + "<th></th></tr></thead><tbody>"
    + rows.map((r) => '<tr class="row" data-pay="' + esc(r.job) + '" data-n="' + int(r.n) + '"><td class="mono">' + (isNum(r.at) ? esc(new Date(r.at * 1000).toLocaleTimeString()) : "") + "</td><td>" + esc(r.label) + (r.provider ? ' <span class="hint">&#9729; ' + esc(r.provider) + "</span>" : "")
      + '</td><td><span class="chip name">' + esc(r.server) + "</span></td><td>" + esc(r.jobName) + '</td><td class="mono">' + esc(r.id) + (r.run > 1 ? " #" + int(r.run) : "")
      + '</td><td><span class="chip ' + esc(r.state) + '">' + esc(r.state) + '</span></td><td class="num">' + int(r.pt) + '</td><td class="num">' + int(r.ct)
      + '</td><td class="num">' + num(r.tps, 1) + '</td><td class="num">' + num(r.first, 2) + '</td><td class="num">' + num(r.total, 2) + (cost ? '</td><td class="num">' + num(r.cost, 6) : "") + '</td><td class="prev err">' + esc(r.error) + "</td></tr>").join("")
    + "</tbody></table>" : '<div class="empty">No request sent yet this session. Start a jobpack on the Jobs tab.</div>';
  e.scrollTop = top;
}

// ---- payloads, over the page
function openPay(id, n) { PAY = { id: id, n: n }; $("payShade").classList.add("on"); refreshPay(); }
function refreshPay() {
  if (!PAY) return;
  api("/api/payload?id=" + encodeURIComponent(PAY.id) + "&n=" + PAY.n).then((p) => {
    $("payTitle").textContent = p.id + (p.run > 1 ? " #" + p.run : "");
    $("payState").textContent = p.state;
    $("payState").className = "chip " + p.state;
    $("payWhere").textContent = (p.label ? p.label + " - " : "") + p.server + " - " + p.job;
    $("payReq").textContent = p.request ? JSON.stringify(p.request, null, 2) : "never sent: " + (p.error || "");
    $("payRes").textContent = p.response ? JSON.stringify(p.response, null, 2) : (p.error || "(nothing yet)");
  }).catch((e) => { $("payRes").textContent = String(e.message || e); });
}

// ---- settings, with Find servers
function srvRow(url) {
  const d = el("div", "srvrow");
  d.innerHTML = '<input type="text" class="sUrl" spellcheck="false" placeholder="http://192.168.x.y:1236">'
    + '<button class="sm dng" title="remove">&times;</button>';
  d.querySelector(".sUrl").value = url || "";
  d.querySelector("button").addEventListener("click", () => d.remove());
  $("sServers").appendChild(d);
  return d;
}
function srvRows() { return Array.prototype.filter.call(document.querySelectorAll("#sServers .srvrow"), (r) => r.querySelector(".sUrl").value.trim()); }
function openSettings(find) {
  api("/api/settings").then((s) => {
    $("sPanel").value = s.panel_dir; $("sPanelUse").value = s.panel_servers;
    $("sPanelSaid").textContent = s.panel_servers === "never" ? (s.panel_found ? "Found: " + s.panel_found + ", and left alone: this PC's PandorumLLM servers are set to Never." : "Not read: this PC's PandorumLLM servers are set to Never.")
      : s.panel_found ? "Reading: " + s.panel_found + " (fleet-config.json and its logs, read only, every 10 s)" : "Not found on this PC. On another PC than PandorumLLM's, the server list above is all it needs.";
    $("sFleet").value = s.fleet_url || "";
    $("sFleetSaid").textContent = s.fleet_read && s.fleet_read.url ? (s.fleet_read.auto ? "Looked at by itself: " : "Read: ") + s.fleet_read.url + " - " + s.fleet_read.said : "";
    $("sServers").innerHTML = "";
    s.servers.forEach((e) => srvRow(e.url));
    if (!s.servers.length) srvRow("");
    $("fHost").value = (ST && ST.scanHost) || s.scan.host || "127.0.0.1"; $("fFrom").value = s.scan.from; $("fTo").value = s.scan.to;
    $("sOut").value = s.output_dir;
    $("sMax").value = s.defaults.max_tokens; $("sTemp").value = s.defaults.temperature; $("sThink").checked = !!s.defaults.thinking;
    $("sAuto").value = s.autopause_min; $("sMsg").checked = !!s.include_messages; $("sPort").value = s.port;
    $("cFileMb").value = s.caps.file_mb; $("cItems").value = s.caps.items; $("cRuns").value = s.caps.runs; $("cCapMax").value = s.caps.max_tokens; $("cTime").value = s.caps.timeout_s;
    $("kJobReq").value = s.spend.job_requests; $("kJobUsd").value = s.spend.job_usd; $("kSesReq").value = s.spend.session_requests; $("kSesUsd").value = s.spend.session_usd;
    const so = s.session || {};
    $("kSoFar").textContent = "This session so far: " + int(so.requests) + " cloud request" + (so.requests === 1 ? "" : "s") + (so.costed ? ", " + usd(so.usd) + " in reported costs." : ".");
    PROVS = s.providers || []; PICKS = s.picks || []; KEYSWHY = s.keys_why || "";
    $("pList").hidden = true; PLIST = null; pSay("");
    paintProviders();
    $("sErr").textContent = ""; $("setShade").classList.add("on");
    scanPoll();
    if (find) { $("find").scrollIntoView({ block: "center" }); $("fHost").focus(); }
  }).catch((e) => note("Settings did not read: " + esc(e.message)));
}
function saveSettings() {
  const rows = srvRows();
  rows.forEach((r) => r.classList.remove("bad"));
  const servers = rows.map((r) => ({ url: r.querySelector(".sUrl").value.trim() }));
  const I = (id) => parseInt($(id).value, 10), F = (id) => parseFloat($(id).value);
  api("/api/settings", { servers: servers, panel_dir: $("sPanel").value, panel_servers: $("sPanelUse").value, fleet_url: $("sFleet").value, output_dir: $("sOut").value, port: I("sPort"), autopause_min: I("sAuto"), include_messages: $("sMsg").checked,
    scan: { host: $("fHost").value.trim(), from: I("fFrom"), to: I("fTo") },
    defaults: { max_tokens: I("sMax"), temperature: F("sTemp"), thinking: $("sThink").checked },
    caps: { file_mb: I("cFileMb"), items: I("cItems"), runs: I("cRuns"), max_tokens: I("cCapMax"), timeout_s: I("cTime") },
    spend: { job_requests: I("kJobReq"), job_usd: F("kJobUsd"), session_requests: I("kSesReq"), session_usd: F("kSesUsd") } })
    .then(() => { $("setShade").classList.remove("on"); note("Settings saved.", true); poll(); })
    .catch((e) => {
      $("sErr").textContent = e.message;
      const m = /^servers\.(\d+)$/.exec(e.field || "");
      if (m && rows[parseInt(m[1], 10)]) rows[parseInt(m[1], 10)].classList.add("bad");
    });
}
let SCANT = null;
function paintScan(v) {
  const run = v.state === "running";
  $("fScan").disabled = run; $("fCancel").disabled = !run;
  const said = $("fSaid");
  said.className = "said";
  if (run) said.textContent = "Looking at " + v.host + ": " + int(v.done) + " of " + int(v.total) + " ports...";
  else if (v.state === "done" || v.state === "cancelled") said.textContent = (v.state === "cancelled" ? "Cancelled after " : "Looked at ") + int(v.done) + " port" + (v.done === 1 ? "" : "s") + " of " + v.host + ": " + (v.found.length ? v.found.length + " answered." : "none answered.");
  $("fRes").innerHTML = v.found.map((f) => "<div><span class=\"chip\">:" + int(f.port) + '</span><span class="mono">' + esc(f.model || f.alias || "a server") + "</span>"
    + (isNum(f.n_ctx) ? '<span class="chip">ctx ' + esc(Math.round(f.n_ctx).toLocaleString()) + "</span>" : "") + (f.vision === true ? '<span class="chip acc">vision</span>' : "")
    + (f.kind === "openai" ? '<span class="hint">not a llama-server (no /props)</span>' : "") + '<span class="grow"></span>'
    + (f.listed ? '<span class="hint">listed</span>' : '<button class="sm pri" data-act="fadd" data-id="' + esc(f.url) + '">Add</button>') + "</div>").join("");
}
function scanPoll() { clearTimeout(SCANT); api("/api/scan").then((v) => { paintScan(v); if (v.state === "running") SCANT = setTimeout(scanPoll, 400); }).catch(() => {}); }
function scanStart() {
  api("/api/scan/start", { host: $("fHost").value.trim(), from: parseInt($("fFrom").value, 10), to: parseInt($("fTo").value, 10) })
    .then((v) => { paintScan(v); scanPoll(); }).catch((e) => { $("fSaid").textContent = e.message; $("fSaid").className = "said err"; });
}
function scanAdd(url) {
  api("/api/servers/add", { url: url }).then(() => {
    const have = srvRows().some((r) => r.querySelector(".sUrl").value.trim() === url);
    if (!have) { srvRows().filter((r) => !r.querySelector(".sUrl").value.trim()).forEach((r) => r.remove()); srvRow(url); }
    note("Added " + esc(url) + " to the servers.", true); scanPoll(); poll();
  }).catch((e) => { $("fSaid").textContent = e.message; $("fSaid").className = "said err"; });
}

// ---- Settings' Cloud providers: each change saved at once; a key typed here goes once and never comes back
let PROVS = [], PICKS = [], KEYSWHY = "", PLIST = null;    // the providers as last read (never a key); the list on show
function pSay(text, bad, ok) { $("pSaid").textContent = text || "An OpenAI-style API, such as NanoGPT's or OpenRouter's: https and a public host name, never an address on this PC or your home network."; $("pSaid").className = "said" + (bad ? " err" : ""); if (ok) $("pSaid").className = "said"; }
function paintProviders() {
  const box = $("sProvs");
  box.innerHTML = "";
  if (!PROVS.length) box.appendChild(el("div", "hint", "No cloud provider yet. Add one below: a quick pick fills its name and address, and its key is yours to type."));
  PROVS.forEach((p) => {
    const d = el("div", "prov");
    d.setAttribute("data-pid", p.id);
    d.innerHTML = '<div class="row"><input class="pName" type="text" spellcheck="false" title="its name, as results and the guard say it"><span class="host"></span>'
      + (p.has_key ? (p.key_reads ? '<span class="chip done">a key is set</span>' : '<span class="chip failed">its key does not read here</span>')
        + '<button class="sm" data-pact="replace">Replace</button><button class="sm dng" data-pact="unkey">Remove key</button>'
        : '<span class="chip waiting">no key</span><button class="sm pri" data-pact="replace">Set key</button>')
      + '<span class="keyset"><input type="password" class="pKeyNew" autocomplete="new-password" spellcheck="false" placeholder="its new key"><button class="sm pri" data-pact="savekey">Save key</button><button class="sm" data-pact="nokey">Cancel</button></span>'
      + '<span class="grow"></span><span class="hint">at a time</span><input class="pConc" type="number" min="1" max="8" title="requests it takes at once">'
      + '<button class="sm" data-pact="models">Models</button><button class="sm dng" data-pact="remove">Remove</button></div><div class="row cms"></div>';
    d.querySelector(".pName").value = p.name;
    d.querySelector(".host").textContent = p.host;
    d.querySelector(".pConc").value = p.concurrency;
    const cms = d.querySelector(".cms");
    if (p.models.length) {
      cms.appendChild(el("span", "hint", "on the page:"));
      p.models.forEach((m) => {
        const c = el("span", "cm1");
        c.appendChild(el("span", null, (m.name ? m.name + " \u00b7 " : "") + m.model));
        const x = el("button", "sm dng", "\u00d7");
        x.title = "remove this card"; x.setAttribute("data-mdel", "cloud:" + m.id);
        c.appendChild(x); cms.appendChild(c);
      });
    } else cms.appendChild(el("span", "hint", "no model on the page yet: press Models"));
    const sp = p.spent || {};
    if (sp.requests) cms.appendChild(el("span", "hint", "this session: " + sp.requests + " request" + (sp.requests === 1 ? "" : "s") + (sp.costed ? ", " + usd(sp.usd) + " reported" : "")));
    box.appendChild(d);
  });
  const pk = $("pPicks");
  pk.innerHTML = "";
  PICKS.concat([{ name: "Other", url: "" }]).forEach((k) => { const b = el("button", "sm", k.name); b.setAttribute("data-pick", k.url); b.setAttribute("data-pickname", k.url ? k.name : ""); pk.appendChild(b); });
  if (KEYSWHY) pSay(KEYSWHY, true);
}
function provApi(path, body) {
  return api(path, body).then((r) => { if (r.providers) { PROVS = r.providers; paintProviders(); } pSay(""); poll(); return r; })
    .catch((e) => { pSay(e.message, true); return null; });
}
function provAdd() {
  const key = $("pKey").value;
  api("/api/providers/add", { name: $("pName").value.trim(), url: $("pUrl").value.trim(), key: key }).then((r) => {
    $("pKey").value = ""; $("pName").value = ""; $("pUrl").value = "";   // gone from the page: it is never shown again
    PROVS = r.providers; paintProviders();
    pSay("Added. Press Models beside it to put its models on the page.", false, true); poll();
  }).catch((e) => { pSay(e.message, true); (e.field === "key" ? $("pKey") : e.field === "url" ? $("pUrl") : $("pName")).focus(); });
}
function openModels(pid) {
  const p = PROVS.find((x) => x.id === pid) || {};
  PLIST = { pid: pid, models: [] };
  $("pList").hidden = false; $("pListTitle").textContent = "Models at " + (p.name || "the provider");
  $("pListSaid").textContent = "Reading its list of models..."; $("pListSaid").className = "said"; $("pListRes").innerHTML = "";
  $("pList").scrollIntoView({ block: "nearest" });
  api("/api/providers/models", { id: pid }).then((r) => { if (PLIST && PLIST.pid === pid) { PLIST.models = r.models; paintModels(); } })
    .catch((e) => { $("pListSaid").textContent = e.message; $("pListSaid").className = "said err"; });
}
function paintModels() {
  const q = $("pSearch").value.trim().toLowerCase(), all = PLIST.models;
  const hit = all.filter((m) => !q || (m.id + " " + m.name + (m.vision ? " vision" : "")).toLowerCase().indexOf(q) >= 0), shown = hit.slice(0, 150);
  $("pListSaid").className = "said";
  $("pListSaid").textContent = all.length + " model" + (all.length === 1 ? "" : "s") + " in its list" + (q ? ", " + hit.length + " found" : "") + (hit.length > shown.length ? "; the first " + shown.length + " shown: narrow the search" : "")
    + ". Prices are its list's, in US dollars a million tokens, and none is shown where it gives none.";
  const box = $("pListRes");
  box.innerHTML = "";
  shown.forEach((m) => {
    const d = el("div");
    d.appendChild(el("span", "mid", m.id));
    if (m.name && m.name !== m.id) d.appendChild(el("span", "hint", m.name));
    if (isNum(m.ctx)) d.appendChild(el("span", "chip", "ctx " + Math.round(m.ctx).toLocaleString()));
    if (m.vision) d.appendChild(el("span", "chip acc", "vision"));
    d.appendChild(el("span", "chip price", m.prices ? priceShort(m.prices) : "price not given"));
    d.appendChild(el("span", "grow"));
    if (m.on) d.appendChild(el("span", "hint", "on the page"));
    else {
      const i = el("input"); i.type = "text"; i.spellcheck = false; i.className = "mName"; i.placeholder = "name (optional)"; i.title = "the name jobpacks use for it";
      const b = el("button", "sm pri", "Add"); b.setAttribute("data-madd", m.id);
      d.appendChild(i); d.appendChild(b);
    }
    box.appendChild(d);
  });
}
function modelAdd(b) {
  if (!PLIST) return;
  const nm = b.parentNode.querySelector(".mName").value.trim(), mid = b.getAttribute("data-madd"), pid = PLIST.pid;
  api("/api/cloud/add", { provider: pid, model: mid, name: nm }).then((r) => {
    PROVS = r.providers; paintProviders();
    const m = PLIST && PLIST.models.find((x) => x.id === mid);
    if (m) m.on = r.key;
    if (PLIST) paintModels();
    note("Added <b>" + esc(nm || mid) + "</b>: its card is on the Jobs tab.", true); poll();
  }).catch((e) => { $("pListSaid").textContent = e.message; $("pListSaid").className = "said err"; });
}

// ---- the spending guard: what goes to which provider, an estimate where prices are known, and the caps; then ask
let GUARD = null;
function capWords(n, m) { return (n ? n + " requests" : "no cap on requests") + " and " + (m ? usd(m) : "no cap on money"); }
function askGuard(g) {
  return new Promise((resolve, reject) => {
    if (GUARD) GUARD.reject(new Error("cancelled"));
    GUARD = { resolve: resolve, reject: reject };
    const b = $("guardBody");
    b.innerHTML = "";
    b.appendChild(el("div", null, "This sends " + g.requests + " request" + (g.requests === 1 ? "" : "s") + " to cloud providers you added, which may charge for them:"));
    const t = el("table", "gt");
    t.innerHTML = '<thead><tr><th>Provider</th><th>Models</th><th class="num">Requests</th><th class="num">Estimate</th></tr></thead>';
    const tb = el("tbody");
    g.providers.forEach((p) => {
      const tr = el("tr");
      tr.appendChild(el("td", null, p.provider));
      tr.appendChild(el("td", "mono", (p.models || []).join(", ")));
      tr.appendChild(el("td", "num", String(p.requests)));
      tr.appendChild(el("td", "num", p.usd == null ? "prices not given" : "up to about " + usd(p.usd) + (p.priced < p.requests ? ", for " + p.priced + " of them" : "")));
      tb.appendChild(tr);
    });
    t.appendChild(tb);
    b.appendChild(t);
    b.appendChild(el("div", "hint", "The estimate is at the providers' list prices, each prompt at about 4 characters a token and each reply at its max tokens; costs are recorded only as a provider reports them. A request that meets a 429 or 5xx answer is sent again, " + (g.retries === 2 ? "twice" : g.retries + " times") + " at most."));
    const c = g.caps || {}, s = g.session || {};
    b.appendChild(el("div", "hint", "Caps: " + capWords(c.job_requests, c.job_usd) + " a jobpack or Check servers; " + capWords(c.session_requests, c.session_usd) + " this session, which has sent " + int(s.requests) + (s.costed ? " (" + usd(s.usd) + " reported)" : "") + " so far. At a cap, cloud items wait and say why."));
    $("guardShade").classList.add("on");
    $("guardGo").focus();
  });
}
function guardAnswer(yes) { const g = GUARD; GUARD = null; $("guardShade").classList.remove("on"); if (g) { if (yes) g.resolve(); else g.reject(new Error("cancelled")); } }
function guarded(path, body) {
  // a request the server answers with its guard first: shown, and sent again with the count the owner let go
  return api(path, body).catch((e) => {
    if (!e.guard) throw e;
    const g = e.guard;
    return askGuard(g).then(() => api(path, Object.assign({}, body, { allow_cloud: g.requests })));
  });
}

// ---- paste (Ctrl+V) in the Chat tab: an image on the clipboard - a screenshot, a snip (Win+Shift+S) - is attached as
// one dropped is; a copied file of a kind the chat takes too; text goes in the composer as the browser pastes it
const PASTED = {};
const PASTE_EXT = { "image/png": "png", "image/jpeg": "jpg", "image/webp": "webp", "image/gif": "gif" };
function pastedNumber(key) {
  const c = conv(key), names = (c.pending || []).map((a) => a.name);
  c.ids.forEach((id) => { const m = c.by[id]; ((m && m.atts) || []).forEach((a) => names.push(a.name)); });
  let n = PASTED[key] || 0;
  names.forEach((x) => { const m = /^pasted image (\d+)\./.exec(x || ""); if (m) n = Math.max(n, parseInt(m[1], 10)); });
  PASTED[key] = n + 1;
  return n + 1;
}
function pasted(e) {
  if (TAB !== "chat" || !CKEY || document.querySelector(".shade.on")) return;
  const dt = e.clipboardData;
  if (!dt) return;
  let files = Array.prototype.slice.call(dt.files || []);
  if (!files.length) files = Array.prototype.filter.call(dt.items || [], (i) => i.kind === "file").map((i) => i.getAsFile()).filter((f) => f);
  if (!files.length) return;                         // text alone: the browser's own paste
  if (Array.prototype.indexOf.call(dt.types || [], "text/plain") < 0) e.preventDefault();
  chatAttach(files.map((f) => {
    const generic = !f.name || f.name.indexOf(".") < 0 || /^image\.(png|jpe?g|gif|webp|bmp|tiff?)$/i.test(f.name);
    if (!/^image\//.test(f.type || "") || !generic) return f;          // a copied file keeps its own name
    const ext = PASTE_EXT[f.type] || (f.type.split("/")[1] || "png").replace(/[^a-z0-9]/g, "").slice(0, 5) || "png";
    return new File([f], "pasted image " + pastedNumber(CKEY) + "." + ext, { type: f.type });
  }));
}

// ---- the Update pop-up: a release zip given by hand, checked whole before anything is written
let UPD = null, UPBUSY = false, UPSEQ = 0;     // UPSEQ: the latest request's answer alone repaints the pop-up
function box(cls, text) { return el("div", "box " + cls, text); }
function kv(rows) { const d = el("div", "kv"); rows.forEach((r) => { d.appendChild(el("div", "k", r[0])); const v = el("div", r[2] || ""); if (r[1] instanceof Node) v.appendChild(r[1]); else v.textContent = r[1]; d.appendChild(v); }); return d; }
function openUpdate() {
  $("updShade").classList.add("on");
  const n = ++UPSEQ;
  if (!LEAVING) api("/api/update").then((v) => { if (n === UPSEQ) paintUpd(v); }).catch((e) => updSay("err", e.message));
}
function updSay(cls, text) { const b = $("updBody"); b.querySelectorAll(".box.say").forEach((x) => x.remove()); const x = box(cls + " say", text); b.appendChild(x); }
function installLine(v) {
  const i = v.install || {};
  if (!i.manifest) return "This copy: " + v.this + ". It has no manifest.sha256.txt, so its files cannot be checked.";
  const bad = (i.differ || []).length + (i.missing || []).length;
  return "This copy: " + v.this + ". " + (bad ? bad + " of its " + i.files + " files differ from its manifest" + ((i.differ || []).length ? " (" + i.differ.slice(0, 3).join(", ") + ")" : "") + "." : "All " + i.files + " of its files match its manifest.");
}
function paintUpd(v) {
  UPD = v;
  const b = $("updBody"), f = $("updFoot");
  b.innerHTML = ""; f.innerHTML = "";
  b.appendChild(el("div", "hint", installLine(v)));
  if (v.file) {
    const p = v.plan || {};
    b.appendChild(kv([["From a file", v.file.name, "mono"], ["Version", v.this + " \u2192 " + v.file.version], ["Size", kb(v.file.size)], ["SHA-256", v.file.sha256, "sha"]]));
    b.appendChild(box("ok", "\u2713 Checked: one LLMJobrunner folder, " + v.file.files + " files, each matching its SHA-256 in the zip's manifest, and a version newer than this one."));
    b.appendChild(box("warn", "Given by hand: compare its SHA-256 above with the one sent with the file before you install it. LLMJobrunner.exe is not code-signed."));
    b.appendChild(box("", "Install and restart stops LLM Jobrunner, backs up its own files, replaces " + int(p.write) + ", adds " + int(p.add) + " and removes " + int(p.remove)
      + " (" + int(p.same) + " unchanged), and starts " + v.file.version + " on this page's address. Your settings, output folder and results stay as they are. If " + v.file.version + " does not come up, the backup is put back and " + v.this + " starts again."));
    if (p.edited) b.appendChild(box("warn", int(p.edited) + " of this copy's own files were edited since its release (" + (p.edited_names || []).join(", ") + "): the edited copies go into the backup."));
    const d = el("button", null, "Discard"); d.addEventListener("click", () => { const n = ++UPSEQ; api("/api/update/discard", {}).then((w) => { if (n === UPSEQ) paintUpd(w); }); });
    const i = el("button", "pri", "Install and restart"); i.addEventListener("click", updInstall);
    f.appendChild(d); f.appendChild(i);
  }
}
function updGive(file) {
  if (!file || UPBUSY || LEAVING) return;
  if (!/\.zip$/i.test(file.name)) { updSay("err", "Give a .zip: an LLM Jobrunner release."); return; }
  if (file.size > 32 * 1048576) { updSay("err", "That file is larger than a release zip can be (32 MB)."); return; }
  UPBUSY = true; updSay("", "Checking " + file.name + "...");
  const n = ++UPSEQ;
  api("/api/update/check", file, { raw: true, name: file.name }).then((v) => { UPBUSY = false; if (n === UPSEQ) paintUpd(v); })
    .catch((e) => { UPBUSY = false; paintUpd(UPD || { this: ST ? ST.version : "" }); updSay("err", "Refused, nothing was written: " + e.message); });
}
function updInstall() {
  if (UPBUSY || LEAVING) return;
  UPBUSY = true;
  api("/api/update/install", {}).then((v) => { UPBUSY = false; restarting(v); }).catch((e) => { UPBUSY = false; updSay("err", e.message); });
}
function restarting(v) {
  LEAVING = true;
  const b = $("updBody"), f = $("updFoot");
  b.innerHTML = ""; f.innerHTML = "";
  $("updDrop").style.display = "none";
  const ul = el("ul", "steps");
  ["LLM Jobrunner " + v.from + " stopped", "Its files are backed up and " + v.to + "'s put in place", "Waiting for " + v.to + " to answer on this address"].forEach((t) => ul.appendChild(el("li", null, t)));
  b.appendChild(ul); b.appendChild(el("div", "hint", "This page reloads by itself when LLM Jobrunner is back."));
  const t0 = Date.now(); let said = false;
  const wait = setInterval(() => {
    if (!said && Date.now() - t0 > 75000) { said = true; b.appendChild(box("warn", "LLM Jobrunner did not come back on this address. Start LLMJobrunner.exe again: it opens the page, and the Update pop-up says what happened.")); }
    fetch("/alive", { cache: "no-store", credentials: "same-origin" }).then((r) => (r.ok ? r.json() : null)).then((a) => { if (a && a.boot && a.boot !== v.boot) { clearInterval(wait); location.reload(); } }).catch(() => {});
  }, 1500);
}
function updResult(r) {
  if (!r || !r.state) return;
  $("updShade").classList.add("on");
  api("/api/update").then((v) => {
    paintUpd(v);
    const b = $("updBody");
    if (r.state === "updated") b.prepend(box("ok", "\u2713 Updated from " + r.from + " to " + r.to + ". The files of " + r.from + " are kept in the update folder's backup until the next update."));
    else if (r.state === "rolled_back") b.prepend(box("err", "The update to " + r.from + " did not come up, so " + r.to + " was put back" + (r.restored === false ? " - not every file: their copies are in the update folder's backup" : "") + ". Why: " + (r.text || "not known") + "."));
    else b.prepend(box("err", "The update did not run: " + (r.text || "not known") + ". Nothing was changed."));
  }).catch(() => {});
}

// ---- files: job files one by one (as 1.5.1), and since 1.6 folders and archives, one notice for each drop
const JOB_RX = /\.jsonl?$/i, ARC_RX = /\.(zip|7z|tar|tgz|tbz2?|txz|gz|bz2|xz|rar)$/i, SYS_RX = /^(__macosx|thumbs\.db|desktop\.ini)$/i;
const DROP_JOBS = 200, DROP_LOOK = 500, DROP_DEPTH = 8, ARC_MB = 128;
// an archive's first bytes: zip, 7z, gzip, bzip2, xz, RAR and a tar's "ustar"; the server opens it by its bytes alone
const MAGIC = [[0, [0x50, 0x4b, 3, 4]], [0, [0x50, 0x4b, 5, 6]], [0, [0x37, 0x7a, 0xbc, 0xaf, 0x27, 0x1c]], [0, [0x1f, 0x8b]],
  [0, [0x42, 0x5a, 0x68]], [0, [0xfd, 0x37, 0x7a, 0x58, 0x5a, 0]], [0, [0x52, 0x61, 0x72, 0x21]], [257, [0x75, 0x73, 0x74, 0x61, 0x72]]];
function hiddenName(n) { return (n.charAt(0) === "." && n !== "." && n !== "..") || SYS_RX.test(n); }
function kindOf(f) {
  // "job" by its name; "archive" by its name or its first bytes; else "other"
  if (JOB_RX.test(f.name)) return Promise.resolve("job");
  if (ARC_RX.test(f.name)) return Promise.resolve("archive");
  return f.slice(0, 512).arrayBuffer().then((b) => {
    const u = new Uint8Array(b);
    return MAGIC.some(([at, m]) => m.every((x, i) => u[at + i] === x)) ? "archive" : "other";
  }).catch(() => "other");
}
function walkDirs(dirs, d) {
  // folders dropped: walked as the browser gives them (readEntries answers in batches: read until it answers none),
  // subfolders to a depth of 8, at most 500 files looked at; hidden and system entries skipped
  const files = [];
  const visit = (en, depth) => {
    if (d.looked >= DROP_LOOK) { d.cut = true; return Promise.resolve(); }
    if (depth > 0 && hiddenName(en.name)) { if (en.isFile) { d.looked++; d.skipped++; } return Promise.resolve(); }
    if (en.isFile) { d.looked++; return new Promise((ok) => en.file((f) => { files.push(f); ok(); }, () => { d.skipped++; ok(); })); }
    if (!en.isDirectory) return Promise.resolve();
    if (depth > DROP_DEPTH) { d.deep = true; return Promise.resolve(); }
    const rd = en.createReader();
    const more = () => new Promise((ok) => rd.readEntries(ok, () => ok([]))).then((batch) => {
      if (!batch.length) return undefined;
      return batch.reduce((p, x) => p.then(() => visit(x, depth + 1)), Promise.resolve()).then(() => (d.looked >= DROP_LOOK ? undefined : more()));
    });
    return more();
  };
  return dirs.reduce((p, en) => p.then(() => visit(en, 0)), Promise.resolve()).then(() => files);
}
function pickedFiles(list, d) {
  // Choose folder's files, by their path below the folder chosen: the same depth, cap and skips as a folder dropped
  const out = [];
  for (const f of list) {
    const parts = (f.webkitRelativePath || f.name).split("/");
    if (parts.slice(1, -1).some(hiddenName)) continue;
    if (parts.length - 2 > DROP_DEPTH) { d.deep = true; continue; }
    if (d.looked >= DROP_LOOK) { d.cut = true; break; }
    d.looked++;
    if (hiddenName(parts[parts.length - 1])) { d.skipped++; continue; }
    out.push(f);
  }
  return out;
}
function postJob(f) {
  // one file, as 1.5.1 sends it: read here, sent whole, checked by the tool and queued
  if (f.size > 64 * 1048576) return Promise.resolve({ name: f.name, error: "too large to read here." });
  return f.arrayBuffer().then((buf) => {
    const bytes = new Uint8Array(buf);
    let bin = "";
    for (let i = 0; i < bytes.length; i += 32768) bin += String.fromCharCode.apply(null, bytes.subarray(i, i + 32768));
    return api("/api/drop", { name: f.name, data: btoa(bin) });
  }).then((r) => ({ name: f.name, again: r.again, ask: r.ask }), (e) => ({ name: f.name, error: e.message }));
}
function postArchive(f, room) {
  // an archive, sent whole as it is: the tool opens it in memory and queues each job file in it as one dropped
  if (f.size > ARC_MB * 1048576) return Promise.resolve({ name: f.name, error: "larger than an archive can be here (" + ARC_MB + " MB)." });
  return api("/api/drop/archive?room=" + room, f, { raw: true, name: f.name }).then((r) => ({ name: f.name, arc: r }), (e) => ({ name: f.name, error: e.message }));
}
function addFiles(files) { addDrop(Array.from(files), [], []); }
function dropped(e) {
  // a drop: its folders as entries (taken now: the browser forgets them after this event), its files as files
  const items = e.dataTransfer ? e.dataTransfer.items : null, dirs = [], loose = [];
  if (items && items.length && typeof items[0].webkitGetAsEntry === "function") {
    for (let i = 0; i < items.length; i++) {
      if (items[i].kind !== "file") continue;
      const en = items[i].webkitGetAsEntry();
      if (en && en.isDirectory) dirs.push(en);
      else { const f = items[i].getAsFile(); if (f) loose.push(f); }
    }
  } else if (e.dataTransfer) loose.push(...Array.from(e.dataTransfer.files));
  addDrop(loose, dirs, []);
}
function addDrop(loose, dirs, picked) {
  // one drop (files, folders, or a folder chosen): job files go one by one as 1.5.1 sent them, archives whole; at
  // most 200 job files are taken from it; then one notice says what came of it
  if (!loose.length && !dirs.length && !picked.length) return;
  const d = { looked: 0, cut: false, deep: false, skipped: 0 };
  const top = loose.map((f) => f.name).concat(dirs.map((x) => x.name));
  if (picked.length) top.push((picked[0].webkitRelativePath || "").split("/")[0] || "the folder");
  const R = { queued: [], again: [], ask: [], refused: [], nested: [], nestedN: 0, skipped: 0, over: 0 };
  let taken = 0, alone = false, last = null;
  walkDirs(dirs, d).then((walked) => {
    const all = loose.map((f) => ({ f, loose: true })).concat(walked.concat(pickedFiles(picked, d)).map((f) => ({ f, loose: false })));
    return Promise.all(all.map((x) => kindOf(x.f))).then((kinds) => {
      const one = [], arcs = [];
      all.forEach((x, i) => {
        if (kinds[i] === "archive") arcs.push(x.f);
        else if (kinds[i] === "job" || x.loose) one.push(x.f);    // a file dropped alone goes as 1.5.1 sent it
        else d.skipped++;
      });
      alone = loose.length === 1 && !dirs.length && !picked.length && one.length === 1;
      const job = (f) => {
        if (taken >= DROP_JOBS) { R.over++; return Promise.resolve(); }
        taken++;
        return postJob(f).then((r) => {
          if (r.error) R.refused.push(r);
          else (r.ask ? R.ask : r.again ? R.again : R.queued).push(r);
          last = r;
        });
      };
      const arc = (f) => postArchive(f, DROP_JOBS - taken).then((r) => {
        if (r.error) { R.refused.push(r); return; }
        const a = r.arc || {};
        (a.jobs || []).forEach((j) => (j.ask ? R.ask : j.again ? R.again : R.queued).push(j));
        (a.refused || []).forEach((x) => R.refused.push({ name: x.name, error: x.error }));
        (a.archives || []).forEach((n) => R.nested.push(n));
        R.nestedN += a.nested || 0; R.skipped += a.skipped || 0; R.over += a.over || 0;
        taken += (a.jobs || []).length + (a.refused || []).length;
      });
      return one.reduce((p, f) => p.then(() => job(f)), Promise.resolve()).then(() => arcs.reduce((p, f) => p.then(() => arc(f)), Promise.resolve()));
    });
  }).then(() => {
    if (alone && last) dropNote1(last);
    else dropNote(top, R, d);
    poll();
  }).catch((e) => note(esc(e.message || String(e))));
}
function dropNote1(r) {
  // one job file dropped alone: its note, as 1.5.1 said it
  if (r.error) { note("<b>" + esc(r.name) + "</b>: " + esc(r.error)); return; }
  note("<b>" + esc(r.name) + "</b>: " + (r.ask ? "seen before: press Resume to carry on - it sends requests to cloud providers, and the page asks you first."
    : r.again ? "seen before - it carries on where it left off." : "checked and added. Press Start to run it."), true);
}
function dropNote(top, R, d) {
  // one notice for a drop: how many jobpacks were queued (or seen before), each refused file and why, what was skipped
  const pl = (n, one, many) => (n === 1 ? one : many), b = (n) => "<b>" + esc(n) + "</b>", out = [];
  const q = R.queued.length, a = R.again.length, k = R.ask.length;
  if (top.length === 1 && R.refused.length === 1 && R.refused[0].name === top[0] && !q && !a && !k && !R.skipped && !d.skipped) {
    note(b(top[0]) + ": " + esc(R.refused[0].error)); return;           // an archive refused whole: its reason
  }
  if (q) out.push(q + " " + pl(q, "jobpack", "jobpacks") + " checked and added. Press Start to run " + pl(q, "it", "them") + ".");
  if (a) out.push(a + " seen before: " + pl(a, "it carries", "they carry") + " on where " + pl(a, "it", "they") + " left off.");
  if (k) out.push(k + " seen before: press Resume to carry on - " + pl(k, "it sends", "they send") + " requests to cloud providers, and the page asks you first.");
  if (R.refused.length) {
    const by = [];                           // the same reason once, with every file it refused
    R.refused.forEach((r) => { const g = by.find((x) => x.error === r.error); if (g) g.names.push(r.name); else by.push({ error: r.error, names: [r.name] }); });
    out.push("Refused: " + by.slice(0, 12).map((g) => g.names.slice(0, 8).map(b).join(", ") + (g.names.length > 8 ? " and " + (g.names.length - 8) + " more" : "") + ": " + esc(g.error)).join("; ")
      + (by.length > 12 ? "; and " + (by.length - 12) + " more reasons" : "") + ".");
  }
  if (R.nestedN) out.push("Not opened, being an archive inside an archive: " + R.nested.map(b).join(", ") + (R.nestedN > R.nested.length ? " and " + (R.nestedN - R.nested.length) + " more" : "") + ".");
  const sk = R.skipped + d.skipped;
  if (sk) out.push(sk + " other " + pl(sk, "file", "files") + " skipped.");
  if (R.over) out.push(R.over + " more job " + pl(R.over, "file was", "files were") + " not taken: " + DROP_JOBS + " at most from one drop.");
  if (d.cut) out.push("Only the first " + DROP_LOOK + " files were looked at.");
  if (d.deep) out.push("Folders more than " + DROP_DEPTH + " levels down were not looked in.");
  if (!q && !a && !k && !R.refused.length) out.unshift("no job files in it.");
  const ok = (q + a + k) > 0 && !R.refused.length && !R.over && !R.nestedN && !d.cut && !d.deep;
  note(top.slice(0, 3).map(b).join(", ") + (top.length > 3 ? " and " + (top.length - 3) + " more" : "") + ": " + out.join(" "), ok);
}

// ---- polling
function poll() {
  if (GONE || LEAVING) return Promise.resolve();
  return api("/api/state").then((s) => {
    MISSES = 0;
    if (DOWN) { DOWN = false; $("gone").classList.remove("on"); }
    if (ST && ST.boot && s.boot !== ST.boot) { location.reload(); return; }
    ST = s;
    $("ver").textContent = s.version;
    $("play").classList.toggle("on", s.playPause);
    $("play").setAttribute("aria-checked", String(s.playPause));
    paintServers();
    paintTermTabs();
    paintChatList();
    if (TAB === "chat") paintChat();
    const key = JSON.stringify(s.jobs) + JSON.stringify(OPEN) + ST.jobs.map((j) => store.get("jr.fold." + j.id) + "/" + store.get("jr.tasks." + j.id)).join()
      + (s.jobs.some((j) => j.editable) ? s.servers.map((v) => [v.key, v.label, v.mkind, v.up, v.fold].join("|")).join() : "");   // the pickers' lists
    if (key !== LAST && !pressed()) { LAST = key; paintJobs(); }
    s.jobs.forEach((j) => { if ((OPEN[j.id] || tasksOpen(j)) && !folded(j)) loadDetail(j.id); });
    pollFeed(false);
  }).catch(() => {
    MISSES++;
    if (MISSES >= 4 && !DOWN && !GONE && !LEAVING) {
      DOWN = true;
      $("goneTitle").textContent = "LLM Jobrunner is not answering.";
      $("goneText").textContent = "It may have stopped, or be busy for a moment. This page carries on by itself if it comes back; otherwise start it again with LLMJobrunner.exe.";
      $("gone").classList.add("on");
    }
  });
}
function pollLive() {
  if (GONE || LEAVING) return Promise.resolve();
  return api("/api/live?since=" + RLOG.v).then(paintLive).then(() => { if (PAY) refreshPay(); }).catch(() => {});
}
function closeTab() { setTimeout(() => { try { window.close(); } catch (e) { /* the browser refused */ } }, 400); }

// ---- events
// 1.12: while a mouse button is down no card is drawn again, so a press on a running job's button is never lost, nor its
// table's scrollbar let go. A release on a scrollbar may not be told: the next move without a button ends it too.
let PRESS = 0;
function pressed() { return Date.now() < PRESS; }
document.addEventListener("pointerdown", () => { PRESS = Date.now() + 15000; }, true);
["pointerup", "pointercancel"].forEach((n) => document.addEventListener(n, () => { setTimeout(() => { PRESS = 0; }, 0); }, true));
document.addEventListener("pointermove", (e) => { if (PRESS && !e.buttons) PRESS = 0; }, true);
document.addEventListener("click", (e) => {
  const gq = e.target.closest("[data-guard]");
  if (gq) { guardAnswer(gq.getAttribute("data-guard") === "yes"); return; }
  if (e.target.id === "guardShade") { guardAnswer(false); return; }
  const c = e.target.closest("[data-close]");
  if (c) { $(c.getAttribute("data-close")).classList.remove("on"); if (c.getAttribute("data-close") === "payShade") PAY = null; return; }
  if (e.target.classList.contains("shade") && e.target.id !== "gone" && !LEAVING) { e.target.classList.remove("on"); if (e.target.id === "payShade") PAY = null; return; }
  const tb = e.target.closest("#tabs button[data-tab]");
  if (tb) { showTab(tb.getAttribute("data-tab")); return; }
  const tt = e.target.closest("button[data-tkey]");
  if (tt) { TKEY = tt.getAttribute("data-tkey"); $("ttabs").__key = ""; paintTermTabs(); pollTerm(); return; }
  const ck = e.target.closest("button[data-ckey]");
  if (ck) { selectChat(ck.getAttribute("data-ckey")); paintChatList(); return; }
  const ua = e.target.closest("button[data-unatt]");
  if (ua) { api("/api/chat/unattach", { key: CKEY, id: ua.getAttribute("data-unatt") }).catch((e2) => cHint(e2.message, true)); return; }
  const fb = e.target.closest("button[data-filt]");
  if (fb) { FILT = fb.getAttribute("data-filt"); store.set("jr.filt", FILT); paintFeed(); return; }
  const row = e.target.closest("tr[data-pay]");
  if (row) { openPay(row.getAttribute("data-pay"), parseInt(row.getAttribute("data-n"), 10)); return; }
  const b = e.target.closest("button[data-act]");
  if (!b) return;
  const id = b.getAttribute("data-id"), act = b.getAttribute("data-act");
  if (act === "items") { OPEN[id] = !OPEN[id]; LAST = ""; poll(); return; }
  if (act === "tasks") { const j = ST.jobs.find((x) => x.id === id); if (j) store.set("jr.tasks." + id, tasksOpen(j) ? "1" : "0"); LAST = ""; poll(); return; }
  if (act === "tfollow") { const t = $(id); delete TFOL[id]; if (t) placeTable(t, t.scrollTop); return; }
  if (act === "logpay") { api("/api/line?n=" + parseInt(id, 10)).then((x) => openPay(x.id, x.n)).catch((e2) => note(esc(e2.message))); return; }
  if (act === "livejump") { RFOLLOW = true; const lv = $("live"); lv.scrollTop = lv.scrollHeight; paintFollow(); return; }
  if (act === "fold") { const j = ST.jobs.find((x) => x.id === id); if (j) store.set("jr.fold." + id, folded(j) ? "0" : "1"); LAST = ""; poll(); return; }
  if (act === "nowait") { api("/api/nowait", { key: id }).then(poll).catch((e2) => note(esc(e2.message))); return; }
  if (act === "kind") { api("/api/kind", { key: id, kind: b.getAttribute("data-kind") }).then(() => { LAST = ""; return poll(); }).catch((e2) => note(esc(e2.message))); return; }
  if (act === "unroute") { api("/api/route", { id: id, task: b.getAttribute("data-task"), back: true }).then(() => { LAST = ""; return poll(); }).catch((e2) => note(esc(e2.message))); return; }
  if (act === "find") { openSettings(true); return; }
  if (act === "panelfold") { store.set("jr.panelOpen", store.get("jr.panelOpen") === "1" ? "0" : "1"); paintServers(); return; }
  if (act === "fadd") { scanAdd(id); return; }
  if (act === "cstop") { api("/api/chat/stop", { key: CKEY }).catch((e2) => cHint(e2.message, true)); return; }
  if (act === "cexport") { api("/api/chat/export?key=" + encodeURIComponent(CKEY)).then((r) => download(r, "chat.md")).catch((e2) => cHint(e2.message, true)); return; }
  if (act === "cclear") { if (confirm("Clear this conversation? It is not kept anywhere else.")) api("/api/chat/clear", { key: CKEY }).catch((e2) => cHint(e2.message, true)); return; }
  if (act === "zip") { api("/api/zip", { id: id }).then((r) => { download(r, "results.zip"); LAST = ""; return poll(); }).catch((e2) => note("The zip did not build: " + esc(e2.message))); return; }
  if (act === "folder") { api("/api/open", { id: id }).then((r) => { if (r.error) note(esc(r.error)); }); return; }
  if (act === "cancel" && !confirm("Stop this jobpack? The item running now is cut short, and the rest of its runs are skipped. Its results so far stay.")) return;
  if (act === "remove" && !confirm("Remove this jobpack from the page? Its folder and results stay on disk.")) return;
  const send = act === "start" || act === "resume" || act === "allow" || act === "retry" || act === "again" ? guarded : api;    // cloud requests: the guard asks
  send("/api/act", { id: id, what: act }).then(poll).catch((e2) => { if (e2.message !== "cancelled") note(esc(e2.message)); });
});
document.addEventListener("change", (e) => {
  const t = e.target.closest("input[data-ctick]");      // a cloud card ticked for Check servers (and a jobpack's "*")
  if (t) api("/api/cloud/set", { id: t.getAttribute("data-ctick"), check: t.checked }).then(poll).catch((e2) => note(esc(e2.message)));
  const rt = e.target.closest("input[data-route]");     // a job's picker: the servers ticked take that kind of its tasks
  if (rt) {
    const box = rt.closest(".opts"), keys = Array.prototype.filter.call(box.querySelectorAll("input[data-route]"), (x) => x.checked).map((x) => x.value);
    api("/api/route", { id: rt.getAttribute("data-route"), task: rt.getAttribute("data-task"), keys: keys }).then(() => { LAST = ""; return poll(); }).catch((e2) => { note(esc(e2.message)); LAST = ""; poll(); });
  }
});
document.addEventListener("toggle", (e) => {           // a picker kept open across the card's repaints
  const d = e.target;
  if (d && d.classList && d.classList.contains("picker")) { if (d.open) PICK[d.getAttribute("data-pk")] = true; else delete PICK[d.getAttribute("data-pk")]; }
}, true);
document.addEventListener("paste", pasted);
$("pAddBtn").addEventListener("click", provAdd);
$("pKey").addEventListener("keydown", (e) => { if (e.key === "Enter") { e.preventDefault(); provAdd(); } });
$("pPicks").addEventListener("click", (e) => {
  const b = e.target.closest("button[data-pick]");
  if (!b) return;
  $("pUrl").value = b.getAttribute("data-pick"); $("pName").value = b.getAttribute("data-pickname") || "";
  (b.getAttribute("data-pick") ? $("pKey") : $("pName")).focus();
});
$("sProvs").addEventListener("click", (e) => {
  const b = e.target.closest("button[data-pact], button[data-mdel]");
  if (!b) return;
  const d = b.closest(".prov"), pid = d ? d.getAttribute("data-pid") : "";
  if (b.hasAttribute("data-mdel")) { if (confirm("Remove this card? A jobpack naming it waits until a card has its name again.")) provApi("/api/cloud/remove", { id: b.getAttribute("data-mdel") }); return; }
  const a = b.getAttribute("data-pact");
  if (a === "replace") { d.classList.add("keying"); d.querySelector(".pKeyNew").focus(); return; }
  if (a === "nokey") { d.classList.remove("keying"); d.querySelector(".pKeyNew").value = ""; return; }
  if (a === "savekey") { const k = d.querySelector(".pKeyNew"), v = k.value; k.value = ""; provApi("/api/providers/key", { id: pid, key: v }); return; }
  if (a === "unkey") { if (confirm("Remove this provider's key? Its cards wait until a key is set again.")) provApi("/api/providers/unkey", { id: pid }); return; }
  if (a === "remove") { if (confirm("Remove this provider, its cards and its key?")) provApi("/api/providers/remove", { id: pid }).then(() => { if (PLIST && PLIST.pid === pid) { $("pList").hidden = true; PLIST = null; } }); return; }
  if (a === "models") openModels(pid);
});
$("sProvs").addEventListener("change", (e) => {
  const d = e.target.closest(".prov");
  if (!d) return;
  if (e.target.classList.contains("pName")) provApi("/api/providers/set", { id: d.getAttribute("data-pid"), name: e.target.value });
  if (e.target.classList.contains("pConc")) provApi("/api/providers/set", { id: d.getAttribute("data-pid"), concurrency: parseInt(e.target.value, 10) });
});
$("pSearch").addEventListener("input", () => { if (PLIST) paintModels(); });
$("pListClose").addEventListener("click", () => { $("pList").hidden = true; PLIST = null; });
$("pListRes").addEventListener("click", (e) => { const b = e.target.closest("button[data-madd]"); if (b) modelAdd(b); });
$("play").addEventListener("click", () => api("/api/play", { on: !(ST && ST.playPause) }).then(poll));
$("play").addEventListener("keydown", (e) => { if (e.key === " " || e.key === "Enter") { e.preventDefault(); $("play").click(); } });
$("openOut").addEventListener("click", () => api("/api/open", {}).then((r) => { if (r.error) note(esc(r.error)); }));
$("openSet").addEventListener("click", () => openSettings(false));
$("openUpd").addEventListener("click", openUpdate);
$("checkBtn").addEventListener("click", () => guarded("/api/check", {}).then(() => { note("Check servers: queued and started on every server that is up" + (ST && ST.servers.some((s) => s.cloud && s.check) ? " and every cloud card ticked" : "") + ". Its card below shows each check as it ends.", true); poll(); })
  .catch((e) => { if (e.message !== "cancelled") note(esc(e.message)); }));
$("foldAll").addEventListener("click", () => { (ST ? ST.jobs : []).forEach((j) => { store.set("jr.fold." + j.id, "1"); store.set("jr.tasks." + j.id, "1"); }); LAST = ""; poll(); });
$("unfoldAll").addEventListener("click", () => { (ST ? ST.jobs : []).forEach((j) => { store.set("jr.fold." + j.id, "0"); store.set("jr.tasks." + j.id, "0"); }); LAST = ""; poll(); });
$("quit").addEventListener("click", () => {
  const run = ST && ST.jobs.some((j) => j.counts.running > 0);
  if (!confirm("Quit LLM Jobrunner?" + (run ? " The requests running now are stopped; the rest of their jobpacks resume next time." : "") + " Chat is forgotten.")) return;
  api("/api/quit", {}).then(() => { GONE = true; $("goneTitle").textContent = "LLM Jobrunner has stopped."; $("gone").classList.add("on"); closeTab(); }).catch((e) => note(esc(e.message)));
});
$("sAddSrv").addEventListener("click", () => srvRow("").querySelector(".sUrl").focus());
$("sSave").addEventListener("click", saveSettings);
$("fScan").addEventListener("click", scanStart);
$("fCancel").addEventListener("click", () => api("/api/scan/cancel", {}).then(paintScan).then(scanPoll));
$("pick").addEventListener("click", (e) => { e.stopPropagation(); $("file").click(); });
$("pickDir").addEventListener("click", (e) => { e.stopPropagation(); $("dir").click(); });
$("drop").addEventListener("click", () => $("file").click());
$("file").addEventListener("change", (e) => { addFiles(e.target.files); e.target.value = ""; });
$("dir").addEventListener("change", (e) => { const f = Array.from(e.target.files); e.target.value = ""; addDrop([], [], f); });
["dragenter", "dragover"].forEach((t) => $("drop").addEventListener(t, (e) => { e.preventDefault(); $("drop").classList.add("over"); }));
["dragleave", "drop"].forEach((t) => $("drop").addEventListener(t, (e) => { e.preventDefault(); $("drop").classList.remove("over"); }));
$("drop").addEventListener("drop", dropped);
// the chat: files dropped anywhere on the conversation, or chosen
["dragenter", "dragover"].forEach((t) => $("cmain").addEventListener(t, (e) => { e.preventDefault(); $("ccomp").classList.add("over"); }));
$("cmain").addEventListener("dragleave", (e) => { if (!$("cmain").contains(e.relatedTarget)) $("ccomp").classList.remove("over"); });
$("cmain").addEventListener("drop", (e) => { e.preventDefault(); $("ccomp").classList.remove("over"); chatAttach(e.dataTransfer.files); });
$("cAttach").addEventListener("click", () => $("cFile").click());
$("cFile").addEventListener("change", (e) => { chatAttach(e.target.files); e.target.value = ""; });
$("cSend").addEventListener("click", chatSend);
$("cText").addEventListener("keydown", (e) => { if (e.key === "Enter" && !e.shiftKey && !e.isComposing) { e.preventDefault(); if (!$("cSend").disabled && $("cSend").textContent === "Send") chatSend(); } });
$("cSys").addEventListener("change", () => chatSet({ system: $("cSys").value }));
$("cTemp").addEventListener("change", () => chatSet({ temperature: parseFloat($("cTemp").value) }));
$("cMax").addEventListener("change", () => chatSet({ max_tokens: parseInt($("cMax").value, 10) }));
$("cThink").addEventListener("click", () => chatSet({ thinking: !$("cThink").classList.contains("on") }));
$("cThink").addEventListener("keydown", (e) => { if (e.key === " " || e.key === "Enter") { e.preventDefault(); $("cThink").click(); } });
// the Update pop-up: a file dropped anywhere on it counts
$("getLogs").addEventListener("click", getLogs);
$("updAdd").addEventListener("click", () => $("updFile").click());
$("updFile").addEventListener("change", (e) => { updGive(e.target.files && e.target.files[0]); e.target.value = ""; });
["dragenter", "dragover"].forEach((t) => $("updModal").addEventListener(t, (e) => { e.preventDefault(); e.stopPropagation(); $("updDrop").classList.add("over"); }));
$("updModal").addEventListener("dragleave", (e) => { if (!$("updModal").contains(e.relatedTarget)) $("updDrop").classList.remove("over"); });
$("updModal").addEventListener("drop", (e) => { e.preventDefault(); e.stopPropagation(); $("updDrop").classList.remove("over"); updGive(e.dataTransfer && e.dataTransfer.files && e.dataTransfer.files[0]); });
window.addEventListener("dragover", (e) => e.preventDefault());
window.addEventListener("drop", (e) => e.preventDefault());
document.addEventListener("keydown", (e) => { if (e.key === "Escape" && !LEAVING) { if (GUARD) guardAnswer(false); document.querySelectorAll(".shade.on:not(#gone)").forEach((s) => s.classList.remove("on")); PAY = null; } });
showTab(["jobs", "chat", "term", "feed"].indexOf(store.get("jr.tab")) >= 0 ? store.get("jr.tab") : "jobs");
poll().then(() => api("/api/update/result").then(updResult).catch(() => {}));
pollLive();
setInterval(poll, 1000);
setInterval(pollLive, 600);
setInterval(pollTerm, 1000);
</script>
</body>
</html>
'''

if __name__ == "__main__":
    try:
        sys.exit(main())
    except SystemExit:
        raise
    except BaseException:                       # a crash at start: under pythonw there is no console to show it
        start_log(scrub(traceback.format_exc()))
        raise
