#!/usr/bin/env python3
"""The whole verification of one commit, stage by stage, in the order a package needs it (README.md).

  python3 -I tools/verify/verify.py run --work DIR --label 0.1.0-lodestar.51 [--trial-label 0.1.0-lodestar.52]
  python3 -I tools/verify/verify.py status --work DIR
  python3 -I tools/verify/verify.py list

Each step's result is written down as it ends, by commit: a run that was stopped, or whose machine went away, goes on
where it was, down to the single case of the fake game. Another commit, or other options, begins anew, save where the
commit differs in nothing that is built (UNBUILT). A change in the checkout while it runs is found at the end of the
step it falls in, and that step does not count.
"""
import argparse
import datetime
import hashlib
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import threading
import time
import xml.etree.ElementTree

ROOT = pathlib.Path(__file__).resolve().parents[2]
CORES = os.cpu_count() or 2
LANES = min(CORES, 4)  # as many as the fake game's cases were seen to pass side by side, on four cores
CL = ["-DCMAKE_TOOLCHAIN_FILE=cmake/clang-cl-xwin.cmake", "-DEN_WITH_CURL=OFF"]
CLANG = ["-DCMAKE_CXX_COMPILER={clangxx}", "-DCMAKE_C_COMPILER={clang}"]
# What the two Clang trees build: the units that hold the game's readers, and the tools' (whose command-line test runs
# the two writers besides the engine). en_tools_tests and the writers are in no Windows tree (src/en-tools).
CLANG_TARGETS = ["en_gal_tests", "en_proto_tests", "en_launcher_tests", "en_tools_tests", "eldennet-engine",
                 "en_tools_write_sample", "en_tools_write_recording"]
CLANG_TESTS = ("^(en_gal_tests|en_proto_tests|en_launcher_tests|en_tools_tests\\..*|en_tools_cli|"
               "tools_foes_sheet_check)$")
# The clang-cl trees that precompile the standard headers (EN_PCH): a third to a half off a compile there, a tenth with
# GCC. It hides an include that a file forgot, so gcc and rel, one for each standard library, never do.
PCH = ("dbg", "off")
NOT_ON_LINUX = "^fakegame|_tests$|^en_devkit_"  # what CTest lists in a Windows tree and Linux cannot start: run under Wine below
HAVE = "galtest,gallayout,engine,leads,launcher,eldennet,eldennet_probe,pictures"  # the trees whose suite runs have the probe on
# The trials' tree (O268): its own two DLLs, the devkit's reader that its package carries, what their cases run beside
# them, and all four DLLs for eldennet_dll_checks.
TRIAL_TARGETS = ["eldennet", "eldennet_probe", "eldennet_trial", "eldennet-trial", "eldennet-launcher",
                 "eldennet-engine", "eldennet-devkit-child", "fakegame", "galtest", "vehprobe", "en_trial_tests",
                 "en_trial_alone_tests", "en_ledger_tests"]
TRIAL_HAVE = HAVE + ",eldennet_trial,trial_writer,devkit_child"
# What no build and no unit suite reads: the fake game's harness, and the packages' sheets and packer. A step that
# passed on another commit still counts where the two differ in these alone. The jobs' files are not among them (the
# tests of en-gal and en-launcher compile them in), and neither is this file, which says how each tree is built.
UNBUILT = re.compile(r"tests/fakegame/harness\.py|tools/spikepkg/(README-[A-Z0-9-]+\.txt\.in|(test_)?build\.py)|"
                     r"tools/verify/(README\.md|test_verify\.py)")
BY_CASES = re.compile(r"tests/fakegame/harness\.py|tools/spikepkg/build\.py")  # of those, what the cases run by
ANEW = "gcc"  # the stage whose checks read them all: it runs again on every commit


class Stage:
    """One build tree and what is run from it. `sends`: it bears on the program the owner runs, so a package waits for
    it. `keep`: its tree stays (the package is built from it, and a crash record is read against it). `trial`: the
    package of the trials, which writes (O268): run only when the run is given its label, and only that package waits
    for it."""

    def __init__(self, name, what, options, targets=(), tests=(), wine=False, cases=None, sends=True, keep=False,
                 lint=False, trial=False):
        self.name, self.what, self.options, self.targets = name, what, list(options), list(targets)
        self.tests, self.wine, self.cases = list(tests), wine, cases
        self.sends, self.keep, self.lint, self.trial = sends, keep, lint, trial

    def steps(self):
        out = ["build"]
        if self.wine:
            out.append("wine")
        out.append("tests")
        if self.lint:
            out.append("lint")
        if self.cases:
            out.append("cases")
        return out


# In a package's order: first what bears on the program the owner runs, then the two builds that are never sent.
STAGES = [
    # -O1 (Engine's K336): unoptimised, en_tools_tests alone takes over half an hour. No build type, so asserts stay on.
    Stage("gcc", "GCC, every test, and the lint of gal/", ["-DCMAKE_C_FLAGS=-O1", "-DCMAKE_CXX_FLAGS=-O1"], lint=True),
    Stage("rel", "clang-cl Release with the probe: the package's own build, and the whole fake-game suite",
          CL + ["-DCMAKE_BUILD_TYPE=Release", "-DEN_PROBE=ON", "-DEN_VERSION_LABEL={label}"],
          tests=["-E", NOT_ON_LINUX], wine=True, cases=".", keep=True),
    Stage("clang", "Clang Release with the probe", CLANG + ["-DCMAKE_BUILD_TYPE=Release", "-DEN_PROBE=ON"],
          targets=CLANG_TARGETS, tests=["-R", CLANG_TESTS]),
    Stage("asan", "Clang with ASan and UBSan, with the probe",
          CLANG + ["-DCMAKE_BUILD_TYPE=Debug", "-DCMAKE_CXX_FLAGS=-O1", "-DEN_SANITIZE=address;undefined",
                   "-DEN_PROBE=ON"], targets=CLANG_TARGETS, tests=["-R", CLANG_TESTS]),
    Stage("dbg", "clang-cl Debug with the probe, and the fake game's reading cases",
          CL + ["-DCMAKE_BUILD_TYPE=Debug", "-DEN_PROBE=ON"], tests=["-E", NOT_ON_LINUX], wine=True,
          cases="read|spike|derive|probe-exe"),
    Stage("off", "clang-cl Release without the probe", CL + ["-DCMAKE_BUILD_TYPE=Release", "-DEN_PROBE=OFF"],
          tests=["-E", NOT_ON_LINUX], wine=True, sends=False),
    Stage("mingw", "MinGW-w64 Release",
          ["-DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake", "-DCMAKE_BUILD_TYPE=Release", "-DEN_WITH_CURL=OFF"],
          tests=["-E", NOT_ON_LINUX], wine=True, sends=False),
    Stage("trial", "clang-cl Release with the probe and EN_TRIAL: the trials' own package, and every case of theirs",
          CL + ["-DCMAKE_BUILD_TYPE=Release", "-DEN_PROBE=ON", "-DEN_TRIAL=ON", "-DEN_VERSION_LABEL={trial_label}"],
          targets=TRIAL_TARGETS, tests=["-R", "^eldennet_dll_checks$"], wine=True, cases="^launcher-eldennet-trial-",
          sends=False, keep=True, trial=True),
]


def asked(key):
    """The stages of a run: the trials' one only where the run was given its package's label."""
    return [st for st in STAGES if not st.trial or key.get("trial_label")]


def git(*args, cwd=ROOT):
    return subprocess.run(["git", *args], cwd=cwd, check=True, capture_output=True, text=True).stdout


def head_state(cwd=ROOT):
    """The commit, and a mark of what the checkout holds besides it: empty when it holds nothing besides."""
    changes = git("status", "--porcelain", cwd=cwd)
    if not changes:
        return git("rev-parse", "HEAD", cwd=cwd).strip(), ""
    seen = hashlib.sha256((changes + git("diff", "HEAD", cwd=cwd)).encode("utf-8", "surrogateescape"))
    return git("rev-parse", "HEAD", cwd=cwd).strip(), seen.hexdigest()[:12]


def changed_between(old, new, cwd=ROOT):
    """The files in which two commits differ, or None where git cannot tell."""
    try:
        return git("diff", "--name-only", "--no-renames", old, new, cwd=cwd).splitlines()
    except subprocess.CalledProcessError:
        return None


def warnings_in(text):
    return len(re.findall(r"warning:", text))


# The suites that run in so many parts under Wine: the core's lasts longer than all the others together, and as one
# program it once ran past its time limit with no fault in it.
SPLIT = {"en_core_tests": 4}


def doctest_line(text):
    """(cases, passed, failed) of a doctest program's last lines, or None where it did not get that far."""
    m = None
    for m in re.finditer(r"test cases:\s*(\d+)\s*\|\s*(\d+) passed\s*\|\s*(\d+) failed", text):
        pass
    return tuple(int(x) for x in m.groups()) if m else None


def doctest_total(text):
    """How many cases a doctest program has, by its answer to --count."""
    m = re.search(r"filters:\s*(\d+)", text)
    return int(m.group(1)) if m else 0


def doctest_ran(text):
    """How many cases a doctest program ran, by the time it tells for each (--duration). Its last lines don't say it: of
    a part they tell every case of the suite."""
    return len(re.findall(r"^\d+\.\d+ s: ", text, re.M))


def parts_of(total, parts):
    """The cases 1 to `total` in so many runs of neighbours, as (first, last)."""
    ends = [total * k // parts for k in range(parts + 1)]
    return [(a + 1, b) for a, b in zip(ends, ends[1:]) if b > a]


def junit(path):
    """CTest's own report: (tests, the names of those that failed or did not run, the five longest)."""
    cases = xml.etree.ElementTree.parse(path).getroot().findall("testcase")
    bad = [c.get("name") for c in cases if c.get("status") != "run"]
    longest = sorted(((float(c.get("time") or 0), c.get("name")) for c in cases), reverse=True)[:5]
    return len(cases), bad, longest


class Record:
    """What has passed on this commit with these options, in one file, written anew at each step's end. Each result has
    the commit it was got on: another one's is kept where nothing that bears on it has changed since (`changed`)."""

    def __init__(self, path, key, changed=None):
        self.path, self.key, self.lock = path, key, threading.Lock()
        self.data = {"key": key, "steps": {}, "cases": {}}
        try:
            old = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, ValueError):
            old = None
        self.anew = old is not None and old.get("key") != key
        self.kept = {}  # by commit, the steps kept from it
        if old and old.get("key") == key:
            self.data = old
        elif old and changed and not key["dirty"] and dict(old["key"], commit=key["commit"]) == key:
            self.keep(old, changed)

    def keep(self, old, changed):
        seen = {}

        def holds(r, a_case):
            on = r.setdefault("on", old["key"]["commit"])
            if on not in seen:
                seen[on] = changed(on, self.key["commit"])
            names = seen[on]
            return (r["ok"] and names is not None and all(UNBUILT.fullmatch(n) for n in names) and
                    not (a_case and any(BY_CASES.fullmatch(n) for n in names)))
        for name, r in sorted(old["steps"].items()):
            stage, step = name.split(".")
            if stage != ANEW and holds(r, step == "cases"):
                self.data["steps"][name] = r
                self.kept.setdefault(r["on"], []).append(name)
        for stage, cases in old["cases"].items():
            left = {n: r for n, r in cases.items() if holds(r, True)}
            if left:
                self.data["cases"][stage] = left

    def save(self):
        part = self.path.with_suffix(".part")
        part.write_text(json.dumps(self.data, indent=1, sort_keys=True), encoding="utf-8")
        os.replace(part, self.path)

    def step(self, stage, step):
        return self.data["steps"].get("%s.%s" % (stage, step))

    def set_step(self, stage, step, ok, seconds, note):
        with self.lock:
            self.data["steps"]["%s.%s" % (stage, step)] = {"ok": ok, "s": round(seconds), "note": note,
                                                                 "on": self.key["commit"]}
            self.save()

    def drop_stage(self, stage):
        with self.lock:
            for k in [k for k in self.data["steps"] if k.startswith(stage + ".")]:
                del self.data["steps"][k]
            self.data["cases"].pop(stage, None)
            self.save()

    def case(self, stage, name):
        return self.data["cases"].get(stage, {}).get(name)

    def set_case(self, stage, name, result):
        with self.lock:
            self.data["cases"].setdefault(stage, {})[name] = dict(result, on=self.key["commit"])
            self.save()


def verdict(record):
    """(may a package go, is everything done and passed, what is missing or failed), from the record alone."""
    missing = []
    for st in asked(record.key):
        for step in st.steps():
            r = record.step(st.name, step)
            if r is None or not r["ok"]:
                missing.append(("%s.%s" % (st.name, step), "not run" if r is None else "failed", st.sends))
    return not any(sends for _, _, sends in missing), not missing, missing


def trials_may_go(record):
    """May the package of the trials go: what every package waits for, and the trials' own stage besides."""
    ready, _, missing = verdict(record)
    own = {st.name for st in asked(record.key) if st.trial}
    return bool(own) and ready and not any(name.split(".")[0] in own for name, _, _ in missing)


class Run:
    def __init__(self, args):
        self.args = args
        self.work = pathlib.Path(args.work).resolve()
        if self.work == ROOT or ROOT in self.work.parents:
            sys.exit("verify: --work lies in the checkout; give a folder outside it")
        self.logs = self.work / "logs"
        self.logs.mkdir(parents=True, exist_ok=True)
        self.commit, self.dirty = head_state()
        if self.dirty and not args.dirty:
            sys.exit("verify: the checkout holds changes that are not committed; what passes must be a commit"
                     " (--dirty runs all the same, and says so)")
        key = {"commit": self.commit, "dirty": self.dirty, "label": args.label}
        if args.trial_label:
            key["trial_label"] = args.trial_label
        self.record = Record(self.work / "record.json", key, changed_between)
        self.env = {k: v for k, v in os.environ.items() if k != "TMPDIR"}  # Wine 9.0 aborts with it (WHY 210)
        self.env.setdefault("CCACHE_DIR", str(self.work / "ccache"))  # beside the record, unless one is set
        self.env.setdefault("CCACHE_MAXSIZE", "20G")
        if args.ccache and not shutil.which("ccache"):
            sys.exit("verify: --ccache, and there is no ccache on this machine")

    def say(self, text):
        line = "%s %s" % (datetime.datetime.now(datetime.timezone.utc).strftime("%H:%M"), text)
        print(line, flush=True)
        with (self.work / "verify.log").open("a", encoding="utf-8") as f:
            f.write(line + "\n")

    def tree(self, st):
        return ROOT / ("build-v-" + st.name)

    def call(self, cmd, log, cwd=ROOT, env=None, timeout=None, append=False):
        with open(log, "ab" if append else "wb") as out:
            try:
                return subprocess.run([str(c) for c in cmd], cwd=cwd, env=env or self.env, stdin=subprocess.DEVNULL,
                                      stdout=out, stderr=subprocess.STDOUT, timeout=timeout).returncode
            except subprocess.TimeoutExpired:
                out.write(b"\nverify: stopped at its time limit\n")
                return 124

    def text(self, log):
        return pathlib.Path(log).read_text(encoding="utf-8", errors="replace")

    def stands(self, st):
        """Is the stage's tree there, and the one its build passed with: another run's may have taken its place."""
        on = (self.record.step(st.name, "build") or {}).get("on") or self.commit
        stamp = self.tree(st) / "verify-key.json"
        return stamp.exists() and json.loads(stamp.read_text(encoding="utf-8")) == dict(self.record.key, commit=on)

    # Each step gives (passed, a note of counts).
    def build(self, st):
        log, tree = self.logs / (st.name + "-build.log"), self.tree(st)
        # A tree goes on only where this very run began it: an older one could hide a warning, or a stale object.
        stamp, mark = tree / "verify-key.json", json.dumps(self.record.key, sort_keys=True)
        goes_on = stamp.exists() and stamp.read_text(encoding="utf-8") == mark
        if not goes_on:
            shutil.rmtree(tree, ignore_errors=True)
            tree.mkdir()
            stamp.write_text(mark, encoding="utf-8")
        words = {"label": self.args.label, "trial_label": self.args.trial_label, "clang": self.args.clang,
                 "clangxx": self.args.clangxx}
        options = [o.format(**words) if "{" in o else o for o in st.options]
        # A compiler cache spares the later trees what an earlier verification compiled the same. The package's own
        # tree never uses it: the program the owner runs is compiled whole, from its sources, each time.
        if self.args.ccache and not st.keep:
            options += ["-DCMAKE_C_COMPILER_LAUNCHER=ccache", "-DCMAKE_CXX_COMPILER_LAUNCHER=ccache"]
        elif st.name in PCH:  # not with the cache, which finds nothing again where a precompiled header is new
            options.append("-DEN_PCH=ON")
        code = self.call(["cmake", "-S", ".", "-B", tree, "-G", "Ninja", "-DPython3_EXECUTABLE=" + sys.executable,
                          *options], log, append=goes_on)  # its earlier warnings still count
        if code == 0:
            targets = [x for t in st.targets for x in ("--target", t)]
            code = self.call(["cmake", "--build", tree, "-j", str(self.args.jobs), *targets], log, append=True)
        warned = warnings_in(self.text(log))
        return code == 0 and warned == 0, "exit %d, warnings %d" % (code, warned)

    def prefix(self, name):
        """A Wine prefix of its own for each lane, copied from one the harness set up."""
        base, own = self.work / "prefix-base", self.work / ("prefix-" + name)
        if not (base / "ready").exists():
            shutil.rmtree(base, ignore_errors=True)
            code = self.call([sys.executable, "tests/fakegame/harness.py", "setup", "--wine", self.args.wine,
                              "--xvfb-run", self.args.xvfb, "--prefix", base], self.logs / "prefix.log")
            if code != 0:
                sys.exit("verify: the Wine prefix cannot be set up; see logs/prefix.log")
            (base / "ready").write_text("")
        shutil.rmtree(own, ignore_errors=True)
        shutil.copytree(base, own, symlinks=True)
        return own

    def lanes(self, work, todo, count):
        """`todo` shared out one by one: a lane takes the next when it is free. A lane's error ends the run."""
        lock, queue, errors = threading.Lock(), list(todo), []

        def lane(k):
            try:
                own = self.prefix("lane%d" % k)
                while True:
                    with lock:
                        if not queue or errors:
                            return
                        item = queue.pop(0)
                    work(k, own, item)
            except BaseException as e:  # noqa: B902 (told below, on the main thread)
                errors.append(e)
        self.prefix("lane0")  # the base once, before the lanes ask for it together
        threads = [threading.Thread(target=lane, args=(k,)) for k in range(count)]
        for t in threads:
            t.start()
        for t in threads:
            t.join()
        server = pathlib.Path(self.args.wine).with_name("wineserver")
        for k in range(count):  # a server left behind would hold the prefix the next step makes anew
            subprocess.run([str(server) if server.exists() else "wineserver", "-k"], check=False,
                           env=dict(self.env, WINEPREFIX=str(self.work / ("prefix-lane%d" % k))),
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        if errors:
            raise errors[0]

    def wine(self, st):
        """Every unit suite of a Windows tree, under Wine; the longest in parts, side by side (SPLIT)."""
        exes, results = sorted(p for d in ("src", "devkit") for p in (self.tree(st) / d).rglob("*_tests.exe")), {}

        def ask(prefix, exe, log, *more):
            env = dict(self.env, WINEDEBUG="-all", WINEPREFIX=str(prefix))
            code = self.call([self.args.wine, "./" + exe.name, *more], log, cwd=exe.parent, env=env, timeout=1800)
            return code, self.text(log)

        long, totals = [e for e in exes if e.stem in SPLIT], {}

        def count(_, prefix, exe):
            code, said = ask(prefix, exe, self.logs / ("%s-wine-%s-count.log" % (st.name, exe.stem)), "--count")
            totals[exe] = doctest_total(said) if code == 0 else 0
        if long:
            self.lanes(count, long, 1)
        # (No count, no parts: the suite runs whole.) The parts first: they are the longest.
        todo = [(e, "-part%d" % n, ("--duration=true", "--first=%d" % a, "--last=%d" % b)) for e in long
                for n, (a, b) in enumerate(parts_of(totals[e], SPLIT[e.stem]), 1)]
        todo += [(e, "", ()) for e in exes if not totals.get(e)]

        def one(_, prefix, item):
            exe, part, more = item
            code, said = ask(prefix, exe, self.logs / ("%s-wine-%s%s.log" % (st.name, exe.stem, part)), *more)
            told = doctest_line(said)
            results[exe.stem + part] = (code, (doctest_ran(said), *told[1:]) if part and told else told)
        self.lanes(one, todo, self.args.lanes)
        bad = [n for n, (code, d) in sorted(results.items()) if code != 0 or d is None or d[2] != 0]
        for e, total in totals.items():
            ran = sum(d[0] for n, (_, d) in results.items() if d and n.startswith(e.stem + "-part"))
            if total and ran != total:
                bad.append("%s: %d of %d cases ran" % (e.stem, ran, total))
        cases = sum(d[0] for _, d in results.values() if d)
        return bool(exes) and not bad, "%d suites, %d cases%s" % (
            len(exes), cases, "; failed: " + ", ".join(bad) if bad else "")

    def tests(self, st):
        log, xml = self.logs / (st.name + "-tests.log"), self.logs / (st.name + "-tests.xml")
        xml.unlink(missing_ok=True)
        code = self.call(["ctest", "-j", str(self.args.jobs), "--output-on-failure", "--no-tests=error",
                          "--output-junit", xml, *st.tests], log, cwd=self.tree(st))
        if not xml.exists():
            return False, "exit %d, no report" % code
        count, bad, longest = junit(xml)
        return code == 0 and not bad, "%d tests%s; longest %s" % (
            count, "; failed: " + ", ".join(bad) if bad else "",
            ", ".join("%s %ds" % (n, s) for s, n in longest[:3]))

    def lint(self, st):
        log = self.logs / (st.name + "-lint.log")
        code = self.call([self.tree(st) / "src/en-tools/eldennet-engine", "lint", "--gal", ROOT / "gal"], log)
        return code == 0, (self.text(log).strip().splitlines() or ["no output"])[-1][:140]

    def case_command(self, st, prefix, work, name):
        t = self.tree(st)
        given = {"engine": t / "src/en-tools/eldennet-engine.exe", "leads": ROOT / "tests/fakegame/derive-leads.toml",
                 "galtest": t / "tests/galtest/galtest.dll", "gallayout": ROOT / "tests/fakegame/gal-layout.toml.in",
                 "launcher": t / "src/en-launcher/eldennet-launcher.exe", "eldennet": t / "src/eldennet/eldennet.dll",
                 "eldennet_probe": t / "src/eldennet/probe/eldennet.dll"}
        if st.trial:
            given.update(eldennet_trial=t / "src/eldennet/trial/eldennet.dll",
                         trial_writer=t / "src/en-trial/eldennet-trial.dll",
                         devkit_child=t / "devkit/eldennet-devkit.exe")
        return [sys.executable, ROOT / "tests/fakegame/harness.py", "run", "--toolchain", "clang-cl", "--wine",
                self.args.wine, "--xvfb-run", self.args.xvfb, "--prefix", prefix, "--work", work,
                *[x for k, p in given.items() for x in ("--set", "%s=%s" % (k, p))],
                "--exe", t / "tests/fakegame/fakegame.exe", "--vehprobe", t / "tests/vehprobe/vehprobe.dll", name]

    def keep_round(self, st, work, name, tail=""):
        """What a reading case's round wrote (its report, tape, logs and pictures), passed or failed: the next run of the
        case overwrites it, and a failure that a second run does not show can then be read from its own files."""
        made = work / ("clang-cl-" + name) / "appdata" / "EldenNet" / "probe"
        kept = self.work / "kept" / st.name / (name + tail)
        shutil.rmtree(kept, ignore_errors=True)
        if made.is_dir():
            try:
                shutil.copytree(made, kept)
            except (OSError, shutil.Error) as e:
                self.say("%s.cases: what %s wrote is not kept whole: %s" % (st.name, name + tail, type(e).__name__))

    def cases(self, st):
        """The fake game's cases. One that fails among others is run once more alone, which tells a machine's load from
        a fault; both results are told, and the step does not pass by the second one."""
        listed = subprocess.run([sys.executable, "tests/fakegame/harness.py", "list", "--toolchain", "clang-cl",
                                 "--have", TRIAL_HAVE if st.trial else HAVE], cwd=ROOT, check=True,
                                capture_output=True, text=True).stdout.split()
        names = [n for n in listed if re.search(st.cases, n)]

        def one(k, prefix, name, tail=""):
            work = self.work / ("cases-lane%d" % k)
            work.mkdir(exist_ok=True)
            began = time.monotonic()
            code = self.call(self.case_command(st, prefix, work, name), self.logs / ("%s-case-%s%s.log" % (
                st.name, name, tail)), timeout=1800)
            self.keep_round(st, work, name, tail)
            return {"ok": code == 0, "s": round(time.monotonic() - began)}

        def first(k, prefix, name):
            before = (self.record.case(st.name, name) or {}).get("failed", 0)
            r = one(k, prefix, name)
            self.record.set_case(st.name, name, dict(r, failed=before + (not r["ok"])))
        # A second run of the step runs again what failed, and only that; that it failed before stays in the note.
        todo = [n for n in names if not (self.record.case(st.name, n) or {}).get("ok")]
        if len(todo) < len(names):
            self.say("%s.cases goes on: %d of %d are done" % (st.name, len(names) - len(todo), len(names)))
        self.lanes(first, todo, self.args.lanes)
        bad = [n for n in names if not self.record.case(st.name, n)["ok"]]
        told = []
        for n in bad:
            r = one(0, self.prefix("lane0"), n, "-alone")
            told.append("%s (alone: %s)" % (n, "passed" if r["ok"] else "failed"))
        once = [n for n in names if n not in bad and self.record.case(st.name, n)["failed"]]
        return bool(names) and not bad, "%d of %d passed%s%s" % (
            len(names) - len(bad), len(names), "; failed: " + ", ".join(told) if told else "",
            "; passed after failing: " + ", ".join(once) if once else "")

    def go(self):
        if self.record.anew and not self.record.kept:
            self.say("another commit or label than the last run's: every stage begins anew")
        for on, steps in sorted(self.record.kept.items()):
            self.say("kept from %s, as nothing that bears on them has changed since: %s" % (on[:8], ", ".join(steps)))
        self.say("HEAD %s%s, label %s" % (self.commit[:8], " WITH CHANGES " + self.dirty if self.dirty else "",
                                          self.args.label))
        chosen = [s for s in asked(self.record.key) if not self.args.stages or s.name in self.args.stages.split(",")]
        ready_told = trials_told = False
        for st in chosen:
            self.stage(st)
            ready, _, _ = verdict(self.record)
            if ready and not self.dirty and not ready_told:
                ready_told = True
                self.say("PACKAGE-MAY-GO: every check that bears on the program the owner runs has passed on %s"
                         % self.commit[:8])
            if trials_may_go(self.record) and not self.dirty and not trials_told:
                trials_told = True
                self.say("TRIALS-MAY-GO: the trials' package %s has passed its own stage too on %s"
                         % (self.args.trial_label, self.commit[:8]))
        ready, whole, missing = verdict(self.record)
        if not self.args.trial_label:
            self.say("the trials' package is not checked by this run (--trial-label)")
        for name, why, _ in missing:
            self.say("%s: %s" % (name, why))
        self.say("ALL-PASSED on %s" % self.commit[:8] if whole and not self.dirty else "ENDED, not the whole of it")
        chosen_names = {s.name for s in chosen}
        return 0 if not any(m[0].split(".")[0] in chosen_names for m in missing) else 1

    def stage(self, st):
        steps = st.steps()
        todo = [s for s in steps if not (self.record.step(st.name, s) or {}).get("ok")]
        if not todo:
            self.say("%s: passed before" % st.name)
            return
        # A tree that is gone, or another commit's, is built again. What ran from it before still counts.
        if "build" not in todo and not self.stands(st):
            todo.insert(0, "build")
        for step in todo:
            began = time.monotonic()
            ok, note = getattr(self, step)(st)
            if head_state() != (self.commit, self.dirty):
                self.record.drop_stage(st.name)
                sys.exit("verify: the checkout changed while %s.%s ran; what it gave does not count" % (st.name, step))
            self.record.set_step(st.name, step, ok, time.monotonic() - began, note)
            self.say("%s.%s %s %ds: %s" % (st.name, step, "ok" if ok else "FAILED", time.monotonic() - began, note))
            if not ok and step == "build":
                return  # nothing to run
        if not st.keep and all((self.record.step(st.name, s) or {}).get("ok") for s in steps):
            shutil.rmtree(self.tree(st), ignore_errors=True)


def found(name, *more):
    for n in (name, *more):
        p = shutil.which(n)
        if p:
            return p
    return name


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("list", help="the stages, in order")
    p = sub.add_parser("status", help="what the last run in --work has recorded")
    p.add_argument("--work", required=True)
    p = sub.add_parser("run", help="run what has not passed yet")
    p.add_argument("--work", required=True, help="a folder outside the checkout: the record, the logs, the prefixes")
    p.add_argument("--label", required=True, help="the package's version label (EN_VERSION_LABEL)")
    p.add_argument("--trial-label", default="", help="the label of the trials' package (O268), which adds its stage")
    p.add_argument("--stages", default="", help="only these, comma-separated")
    p.add_argument("--jobs", type=int, default=CORES, help="a build's and CTest's (default %d here)" % CORES)
    p.add_argument("--lanes", type=int, default=LANES, help="Wine programs at once (default %d here)" % LANES)
    p.add_argument("--ccache", action="store_true", help="a compiler cache for every tree but the package's")
    p.add_argument("--dirty", action="store_true", help="run on a checkout with changes; never counts as a commit's")
    p.add_argument("--wine", default=found("wine64", "/usr/lib/wine/wine64"))
    p.add_argument("--xvfb", default=found("xvfb-run"))
    p.add_argument("--clang", default=found("clang-18", "clang"))
    p.add_argument("--clangxx", default=found("clang++-18", "clang++"))
    args = parser.parse_args()
    if args.command == "list":
        for st in STAGES:
            print("%-6s %s: %s%s" % (st.name, st.what, ", ".join(st.steps()), "" if st.sends else
                                     " (with --trial-label alone)" if st.trial else " (never sent)"))
        return 0
    if args.command == "status":
        path = pathlib.Path(args.work) / "record.json"
        if not path.exists():
            sys.exit("verify: no record in --work")
        record = Record(path, json.loads(path.read_text(encoding="utf-8"))["key"])
        ready, whole, missing = verdict(record)
        print("%s%s, label %s" % (record.key["commit"][:8], " WITH CHANGES" if record.key["dirty"] else "",
                                  record.key["label"]))
        for name, r in sorted(record.data["steps"].items()):
            print("  %-12s %s %ds: %s" % (name, "ok" if r["ok"] else "FAILED", r["s"], r["note"]))
        print("a package may go" if ready and not record.key["dirty"] else "no package yet")
        print("the trials' package: " + ("not checked by this run" if not record.key.get("trial_label") else
              "may go" if trials_may_go(record) and not record.key["dirty"] else "not yet"))
        for name, why, _ in missing:
            print("  %s: %s" % (name, why))
        return 0
    unknown = set(filter(None, args.stages.split(","))) - {s.name for s in STAGES}
    if unknown:
        parser.error("no such stage: " + ", ".join(sorted(unknown)))
    if not args.trial_label and "trial" in args.stages.split(","):
        parser.error("the stage trial needs --trial-label")
    return Run(args).go()


if __name__ == "__main__":
    sys.exit(main())
