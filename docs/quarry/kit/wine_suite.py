"""The whole suite of a Windows build tree on Linux, in less time than ctest's one lane.

python3 -I wine_suite.py TREE LOGDIR [--lanes 3] [--skip NAME ...]

- What needs no Wine runs through ctest as it is.
- The unit-test programs run under Wine by hand, three at a time.
- The fake game's cases run in lanes, each lane with a copy of the Wine prefix of its own, the longest first.
- A case that failed runs once more alone when every lane is done, and both results are printed.
Every test of the tree is counted: the last line says how many there are, how many passed and which did not.
"""
import argparse, json, os, queue, re, shutil, subprocess, sys, threading, time

p = argparse.ArgumentParser()
p.add_argument("tree"); p.add_argument("logs"); p.add_argument("--lanes", type=int, default=3)
p.add_argument("--skip", action="append", default=[])
p.add_argument("--only", action="append", default=[], help="these tests alone, by their whole names")
a = p.parse_args()
S = "/tmp/claude-0/s/938000856885/scratchpad"
BASE = S + "/wineprefix"
WINE = "/usr/lib/wine/wine64"
os.makedirs(a.logs, exist_ok=True)
env = {k: v for k, v in os.environ.items() if k != "TMPDIR"}
env["WINEDEBUG"] = "-all"
t0 = time.time()
tests = json.loads(subprocess.run(["ctest", "--show-only=json-v1"], cwd=a.tree, env=env, capture_output=True,
                                  text=True, check=True).stdout)["tests"]
old = json.load(open(S + "/case-times.json")) if os.path.exists(S + "/case-times.json") else {}
units, cases, plain = [], [], []
for t in tests:
    cmd = t.get("command") or []
    if t["name"] == "fakegame.prefix" or t["name"] in a.skip or (a.only and t["name"] not in a.only):
        continue
    if t["name"].startswith("fakegame."):
        cases.append(t)
    elif cmd and cmd[0].endswith(".exe"):
        units.append(t)
    else:
        plain.append(t)
print("%d tests: %d without Wine, %d unit programs, %d cases, %d skipped, and the prefix" % (
    len(tests), len(plain), len(units), len(cases), len(a.skip)), flush=True)
passed, failed = set(), {}

prefixes = []
for i in range(a.lanes):
    d = "%s/lane-%d" % (S, i)
    if not os.path.isdir(d):
        shutil.copytree(BASE, d, symlinks=True)
    prefixes.append(d)


def run(cmd, log, prefix, timeout, cwd):
    e = dict(env, WINEPREFIX=prefix)
    with open(log, "wb") as f:
        try:
            return subprocess.run(cmd, stdout=f, stderr=subprocess.STDOUT, env=e, cwd=cwd, timeout=timeout,
                                  stdin=subprocess.DEVNULL).returncode
        except subprocess.TimeoutExpired:
            return "timeout"


def why(log):
    text = open(log, "rb").read().decode("utf-8", "replace")
    return "; ".join(x[:150] for x in re.findall(r"^FAIL: .*$", text, flags=re.M)[:3])


# 1. What needs no Wine.
if plain:
    out = subprocess.run(["ctest", "-j4", "-E", "^(fakegame\\..*|%s)$" % "|".join(re.escape(u["name"]) for u in units or
                                                                                 [{"name": "-"}])],
                         cwd=a.tree, env=env, capture_output=True, text=True).stdout
    open(a.logs + "/plain.log", "w").write(out)
    for t in plain:
        m = re.search(r"Test +#\d+: %s \.* *(\S.*)" % re.escape(t["name"]), out)
        if m and m.group(1).startswith("Passed"):
            passed.add(t["name"])
        else:
            failed[t["name"]] = m.group(1) if m else "not run"
    print("without Wine: %d of %d in %d s" % (len(passed), len(plain), time.time() - t0), flush=True)


def lanes(items, work, n):
    q = queue.Queue()
    for x in items:
        q.put(x)

    def lane(i):
        time.sleep(4 * i)  # xvfb-run -a and wineserver starts apart
        while True:
            try:
                x = q.get_nowait()
            except queue.Empty:
                return
            work(x, prefixes[i])
    ts = [threading.Thread(target=lane, args=(i,)) for i in range(n)]
    [t.start() for t in ts]
    [t.join() for t in ts]


# 2. The unit programs.
def unit(t, prefix):
    log = "%s/%s.log" % (a.logs, t["name"])
    s = time.time()
    r = run([WINE] + t["command"], log, prefix, 1200, os.path.dirname(t["command"][0]))
    text = open(log, "rb").read().decode("utf-8", "replace")
    m = re.search(r"test cases: +(\d+) \| +(\d+) passed \| +(\d+) failed", text)
    ok = r == 0 and m and m.group(3) == "0" and int(m.group(1)) > 0
    (passed.add(t["name"]) if ok else failed.__setitem__(t["name"], "exit %s, %s" % (r, m.group(0) if m else "no count")))
    print("%s %s: %s in %d s" % ("ok  " if ok else "FAIL", t["name"], m.group(0) if m else "exit %s" % r,
                                 time.time() - s), flush=True)


lanes(sorted(units, key=lambda t: t["name"] != "en_core_tests"), unit, a.lanes)
for d in prefixes:
    subprocess.run(["/usr/lib/wine/wineserver" if os.path.exists("/usr/lib/wine/wineserver") else "wineserver", "-k"],
                   env=dict(env, WINEPREFIX=d), stderr=subprocess.DEVNULL)

# 3. The cases.
times = dict(old)


def case(t, prefix, again=""):
    name = t["name"]
    cmd = list(t["command"])
    cmd[cmd.index("--prefix") + 1] = prefix
    log = "%s/%s%s.log" % (a.logs, name, again)
    s = time.time()
    r = run(cmd, log, prefix, 1000, a.tree)
    d = time.time() - s
    if r == 0:
        passed.add(name)
        failed.pop(name, None)
        times[name] = round(d, 1)
    else:
        failed[name] = "exit %s: %s" % (r, why(log))
    if r != 0 or again:
        print("%s %s%s in %d s %s" % ("ok  " if r == 0 else "FAIL", name, " (alone)" if again else "", d,
                                      why(log)), flush=True)


s = time.time()
lanes(sorted(cases, key=lambda t: -old.get(t["name"], 60)), case, a.lanes)
first = [t for t in cases if t["name"] in failed]
print("cases: %d of %d at the first run, in %d s" % (len(cases) - len(first), len(cases), time.time() - s), flush=True)
for t in first:
    case(t, prefixes[0], again=".alone")
json.dump(times, open(S + "/case-times.json", "w"))
print("total: %d of %d passed (the prefix and %d skipped apart) in %d s%s" % (
    len(passed), len(tests) - 1 - len(a.skip), len(a.skip), time.time() - t0,
    "" if not failed else "; NOT passed: " + ", ".join("%s (%s)" % kv for kv in failed.items())), flush=True)
sys.exit(1 if failed else 0)
