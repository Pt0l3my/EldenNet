#!/usr/bin/env python3
"""The fake game's harness: runs fakegame.exe (and vehprobe.dll in it) under Wine on Xvfb, or directly on Windows,
and checks each behaviour from outside: the exit code, the status lines it prints ("FAKEGAME <event> key=value ..."
and "VEHPROBE ..."), and, for --describe, the executable file itself, read here with our own small PE reader.

CTest runs one case per test (tests/fakegame/CMakeLists.txt):

    harness.py list --toolchain clang-cl
    harness.py setup --wine W --xvfb-run X --prefix P
    harness.py run CASE --toolchain T --exe fakegame.exe --vehprobe vehprobe.dll --work DIR --wine W --xvfb-run X --prefix P

Under Wine the process's exit status keeps only the low 8 bits of the Windows exit code (0xC0000005 arrives as 5).
Every name and number the cases check is the fake game's own, invented (README.md).
"""
import argparse
import hashlib
import importlib.util
import json
import math
import os
import pathlib
import pwd
import re
import shutil
import signal
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import tomllib
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "pages"))
import browser  # noqa: E402  (tests/pages/browser.py: a browser of the tests' own, for GraceUI's server)
import fake_models  # noqa: E402  (tests/pages/fake_models.py: a fake model server of the tests' own, on loopback)

AV = 0xC0000005

# --- Cases ---------------------------------------------------------------------------------------------------------------


class Case:
    """One behaviour: the program and its arguments (`{name}` stands for a path: exe, vehprobe, work, status, or one
    given with --set name=PATH, as Windows sees it), what must come back, and what the case stands for. A case that
    `needs` a path given with --set is listed only when CMake has it (--have), so later parts (the DLL, the launcher)
    add their chain cases here: program="{launcher}", needs=("launcher", "eldennet"). `cwd`, a `{name}` path, is the
    folder the program starts in (relative paths in its arguments are read from there); else the harness's own.
    `during`, a function of the case's paths and a dictionary, runs on a thread of its own while the program runs (a
    browser of the tests' own that joins GraceUI's server, say); what it puts in the dictionary is the result's
    `during` for the check. `again`, a launcher case's later sessions: each a list of arguments for the same program
    in the same case folder (the same %APPDATA%, game and files), run in order once the one before has ended, with
    `between(paths, n)` called before session n (1 for the second); the check gets the last session's result, its
    `runs` every session's in order, each with its own lines of the DLL's log. `exit` is the last session's; an
    earlier one may be killed or crash (`again_exits`, by session, None for any). `places`, a launcher case's own two
    folders: the one that holds the game's, and the one for %APPDATA%, by names a player's PC may have."""

    def __init__(self, name, args, exit=0, expect=(), forbid=(), check=None, env=None, toolchains=("clang-cl", "mingw"),
                 timeout=60, kill_after=None, what="", program="{exe}", needs=(), prepare=None, settle=False, cwd=None,
                 during=None, again=(), between=None, first_exit=0, places=("game", "appdata")):
        self.again = [list(a) for a in again]
        self.between = between
        self.first_exit = first_exit
        self.places = places
        self.name = name
        self.during = during
        self.cwd = cwd
        self.prepare = prepare  # a launcher case's own files, made before it runs (launcher_setup)
        self.settle = settle    # wait for every process the case started (a watcher) before the prefix is stopped
        self.program = program
        self.needs = tuple(needs)
        self.args = list(args)
        self.exit = exit
        self.expect = list(expect)
        self.forbid = list(forbid)
        self.check = check
        self.env = env or {}
        self.toolchains = toolchains
        self.timeout = timeout
        self.kill_after = kill_after
        self.what = what


CASES = []

# A game's folder and a Windows user with letters that no code page of one language holds together, and spaces.
LETTERS = ("Žluté hry 円環/Game", "Users/Þóra Кот 猫/AppData/Roaming")


def case(*a, **k):
    CASES.append(Case(*a, **k))


def end_of(result):
    return result.last("FAKEGAME", "end")


def need(cond, text, failures):
    if not cond:
        failures.append(text)


def check_end(**want):
    """The end line's numbers: each key equal to a number, or within (lo, hi)."""
    def check(result):
        failures = []
        end = end_of(result)
        if end is None:
            return ["no end line"]
        for key, value in want.items():
            got = end.get(key)
            if got is None:
                failures.append("end line has no %s" % key)
                continue
            got = float(got)
            if isinstance(value, tuple):
                need(value[0] <= got <= value[1], "end %s=%s, wanted %s..%s" % (key, got, value[0], value[1]), failures)
            else:
                need(got == value, "end %s=%s, wanted %s" % (key, got, value), failures)
        return failures
    return check


def check_all(*checks):
    def check(result):
        failures = []
        for c in checks:
            failures += c(result)
        return failures
    return check


def check_selftest(**want):
    def check(result):
        failures = []
        st = result.last("FAKEGAME", "selftest", "registered")
        if st is None:
            return ["no selftest summary line"]
        for key, value in want.items():
            got = st.get(key)
            if isinstance(value, tuple):
                need(got is not None and value[0] <= float(got) <= value[1],
                     "selftest %s=%s, wanted %s..%s" % (key, got, value[0], value[1]), failures)
            else:
                need(got == str(value), "selftest %s=%s, wanted %s" % (key, got, value), failures)
        return failures
    return check


def check_moves(result):
    failures = []
    moved = result.events("FAKEGAME", "moved")
    need(len(moved) == 4, "%d moved lines, wanted 4" % len(moved), failures)
    for m in moved:
        for key in ("roster", "player"):
            before, _, after = m.get(key, "").partition("->")
            need(before and after and before != after, "moved %s did not change: %s" % (key, m.get(key)), failures)
    return failures


def check_order(*events):
    """The events appear in this order (each the first line of its kind after the previous one)."""
    def check(result):
        lines = result.lines
        at = 0
        for ev in events:
            found = next((i for i in range(at, len(lines)) if lines[i].startswith(ev)), None)
            if found is None:
                return ["no %r after line %d" % (ev, at)]
            at = found + 1
        return []
    return check


def check_reloads(result):
    """The first load and four more, each followed by the world with the main player at a new address."""
    phases = [e.get("_rest", "").split(" ")[0] for e in result.events("FAKEGAME", "phase")]
    players = [e.get("player") for e in result.events("FAKEGAME", "phase") if "player" in e]
    failures = []
    need(phases == ["title"] + ["loading", "world"] * 5, "phases %s" % phases, failures)
    need(len(players) == 5 and len(set(players)) == 5, "main player addresses %s" % players, failures)
    return failures


# The behaviours, each standing in for what a later part meets in a game (README.md).
case("headless", ["--no-window", "--frames", "120", "--fps", "240", "--verbose"],
     expect=[r"^FAKEGAME window none", r"^FAKEGAME fd4-unset name=Rockbound site=124 path_ok=1",
             r"^FAKEGAME ready standin=5 groups=10", r"^FAKEGAME phase title frame=1",
             r"^FAKEGAME phase loading frame=31", r"^FAKEGAME phase world frame=41"],
     check=check_end(frames=120, builtin_runs=480, foreign_tasks=0, rejected=0, loads=1, fd4_unset=1),
     what="runs with no window: the boot order and the program's own four tasks every frame")
case("window", ["--frames", "60", "--fps", "120"],
     expect=[r"^FAKEGAME window hwnd=[0-9A-Fa-fx]*[1-9A-Fa-f][0-9A-Fa-f]* visible=1"],
     check=check_order("FAKEGAME boot", "FAKEGAME window", "FAKEGAME ready", "FAKEGAME phase title", "FAKEGAME end"),
     what="opens a visible top-level window before global_hinstance and the statics (readiness 1, ARCH §3.2)")
case("rate", ["--no-window", "--frames", "90", "--fps", "60"],
     check=check_end(frames=90, frame_ms_mean=(14.0, 24.0)),
     what="keeps the frame rate it is given")
case("hitches", ["--no-window", "--frames", "100", "--fps", "200", "--hitch-every", "25", "--hitch-ms", "120"],
     check=check_end(hitches=4, frame_ms_max=(120.0, 400.0)),
     what="hitches on request: a frame that takes longer")
case("stall", ["--no-window", "--frames", "40", "--fps", "200", "--stall-at", "20", "--stall-ms", "400"],
     expect=[r"^FAKEGAME stall frame=20 ms=400"], check=check_end(frames=40, frame_ms_max=(400.0, 900.0)),
     what="one long stall of the game thread")
case("hang", ["--no-window", "--frames", "1000", "--fps", "100", "--stall-at", "10", "--stall-ms", "0"],
     exit=None, kill_after=4, expect=[r"^FAKEGAME stall frame=10 ms=0"], forbid=[r"^FAKEGAME end"],
     what="a game thread that never comes back, until it is killed from outside")
case("delays", ["--no-window", "--frames", "10", "--boot-delay-ms", "300", "--statics-delay-ms", "300"],
     check=lambda r: [] if r.time_between("window", "ready") >= 250 and r.time_between("boot", "window") >= 250
     else ["delays too short: %s, %s" % (r.time_between("boot", "window"), r.time_between("window", "ready"))],
     what="a slow start: the window late, then the statics late (WaitWindow, WaitEngine)")
case("title-only", ["--no-window", "--frames", "50", "--stay-title"],
     forbid=[r"^FAKEGAME phase loading"], check=check_end(frames=50, loads=0),
     what="stays at the title: main_player null, as at an injection at the title")
case("reload", ["--no-window", "--frames", "200", "--fps", "0", "--title-frames", "5", "--load-frames", "5",
                "--reload-every", "40"],
     check=check_reloads, what="loading screens: actors and the main player gone, then back at new addresses")
case("moves-poison", ["--no-window", "--frames", "200", "--fps", "0", "--title-frames", "5", "--load-frames", "5",
                      "--move-every", "40"],
     check=check_all(check_moves, check_end(moves=4, poisoned=64, freed=0)),
     what="statics that move: every singleton and the main player to a new address, the old one a Tombstone")
case("moves-free", ["--no-window", "--frames", "200", "--fps", "0", "--title-frames", "5", "--load-frames", "5",
                    "--move-every", "40", "--move-mode", "free"],
     check=check_all(check_moves, check_end(moves=4, poisoned=0, freed=64)),
     what="statics that move, the old place released, so a stale read faults")
case("online", ["--no-window", "--frames", "80", "--online-at", "50"],
     expect=[r"^FAKEGAME session online frame=50"], what="the session turns online mid-game (the gate's input)")
case("register", ["--no-window", "--frames", "120", "--selftest-task"],
     expect=[r"^FAKEGAME register accepted group=5 thread=other",
             r"^FAKEGAME task-active group=5 name=Fg_ActorSettle foreign=1"],
     check=check_all(check_end(foreign_tasks=1, foreign_runs=(90, 120), rejected=0),
                     check_selftest(registered=1, faulted=0, attach=1, runs=(90, 120), queries=(1, 2), wrong_thread=0,
                                    wrong_group=0, body_ok=1)),
     what="a task registered from another thread runs on the game thread every frame, in its group")
case("register-swapped", ["--no-window", "--frames", "60", "--selftest-task", "--selftest-abi", "swapped"],
     toolchains=("clang-cl",),
     expect=[r"^FAKEGAME register rejected reason=hub", r"^FAKEGAME selftest register faulted code=0xC0000005"],
     check=check_end(foreign_tasks=0, rejected=1),
     what="a call with the arguments in the wrong order faults in the caller's thread, where SEH catches it")
case("register-swapped-unguarded", ["--no-window", "--frames", "60", "--selftest-task", "--selftest-abi", "swapped"],
     toolchains=("mingw",), exit=AV, expect=[r"^FAKEGAME register rejected reason=hub"], forbid=[r"^FAKEGAME end"],
     what="the same fault with no guard (MinGW has no __try) ends the program")
case("register-fault", ["--no-window", "--frames", "60", "--selftest-task", "--register", "fault"],
     toolchains=("clang-cl",),
     expect=[r"^FAKEGAME register fault-on-request", r"^FAKEGAME selftest register faulted code=0xC0000005"],
     check=check_end(foreign_tasks=0, builtin_runs=240),
     what="registration faults on request, even with good arguments")
case("register-ignore", ["--no-window", "--frames", "60", "--selftest-task", "--register", "ignore"],
     expect=[r"^FAKEGAME register ignored"],
     check=check_all(check_end(foreign_runs=0, ignored=1), check_selftest(registered=1, runs=0, attach=0)),
     what="registration answers but the task never runs (no first tick)")
case("object-short", ["--no-window", "--frames", "60", "--selftest-task", "--selftest-object-size", "0x10"],
     check=check_selftest(registered=1, body_ok=0),
     what="a task object smaller than the hub's fields: the hub overwrites the body pointer")
case("shift-groups", ["--no-window", "--frames", "60", "--selftest-task", "--shift-groups", "2"],
     expect=[r"^FAKEGAME ready standin=7 groups=12", r"^FAKEGAME task-active group=7 name=Fg_ActorSettle"],
     check=check_selftest(wrong_group=0),
     what="the group table shifted, as by a patch: the stand-in group's index moves")
case("group-mismatch", ["--no-window", "--frames", "60", "--selftest-task", "--shift-groups", "1",
                        "--selftest-group", "5"],
     expect=[r"^FAKEGAME task-active group=5 name=Fg_ActorMove foreign=1"],
     what="a task registered at a stale index lands in another group, whose name tells (the first-tick check)")
case("exit-code", ["--no-window", "--frames", "5", "--exit-code", "42"], exit=42, check=check_end(exit=42),
     what="a clean exit with a chosen code")
case("bad-option", ["--no-window", "--bogus"], exit=2, expect=[r"^FAKEGAME error unknown option: --bogus"],
     what="an unknown option is refused")
case("help", ["--help"], expect=[r"^FAKEGAME usage "], what="lists its options")
case("missing-dll", ["--no-window", "--frames", "5", "--load", "boot:C:\\nonexistent\\absent.dll"],
     expect=[r"^FAKEGAME load moment=boot dll=absent\.dll ok=0 error=126"], what="a DLL that cannot load is reported")

CRASHES = [("av-read", AV), ("av-write", AV), ("av-exec", AV), ("div-zero", 0xC0000094), ("illegal", 0xC000001D),
           ("stack-overflow", 0xC00000FD), ("breakpoint", 0x80000003)]
for kind, code in CRASHES:
    case("crash-" + kind, ["--no-window", "--frames", "100", "--crash", kind, "--crash-at", "20", "--game-filter"],
         exit=code, expect=[r"^FAKEGAME crash kind=%s thread=game" % kind, r"^FAKEGAME filter code=0x%08X" % code],
         forbid=[r"^FAKEGAME end"], what="crashes on request; the program's own filter sees the code")
case("crash-fastfail", ["--no-window", "--frames", "100", "--crash", "fastfail", "--crash-at", "20", "--game-filter"],
     exit=0xC0000409, expect=[r"^FAKEGAME crash kind=fastfail"], forbid=[r"^FAKEGAME filter code", r"^FAKEGAME end"],
     what="a fast fail ends the process past every handler and filter")
case("crash-terminate", ["--no-window", "--frames", "100", "--crash", "terminate", "--crash-at", "20"],
     exit=0x46470099, expect=[r"^FAKEGAME crash kind=terminate"], forbid=[r"^FAKEGAME end"],
     what="the program ends itself with TerminateProcess")
case("crash-worker", ["--no-window", "--frames", "100", "--crash", "av-read", "--crash-at", "20", "--crash-thread",
                      "worker", "--game-filter"],
     exit=AV, expect=[r"^FAKEGAME crash kind=av-read thread=worker", r"^FAKEGAME filter code=0xC0000005"],
     what="a crash on a thread that is not the game's")
case("crash-no-filter", ["--no-window", "--frames", "100", "--crash", "av-read", "--crash-at", "20"],
     exit=AV, expect=[r"^FAKEGAME crash kind=av-read"], forbid=[r"^FAKEGAME filter"],
     what="a crash with no filter of the program's own")
case("filter-continue", ["--no-window", "--frames", "100", "--crash", "av-read", "--crash-at", "20", "--game-filter",
                         "--game-filter-result", "continue"],
     exit=AV, expect=[r"^FAKEGAME filter code=0xC0000005"], what="the program's filter passes the crash on")
case("filter-late", ["--no-window", "--frames", "100", "--game-filter-at", "10", "--crash", "av-read", "--crash-at",
                     "20"],
     exit=AV, check=check_order("FAKEGAME filter installed", "FAKEGAME crash kind=av-read",
                                "FAKEGAME filter code=0xC0000005"),
     what="the program installs its filter late, over any other (a game that replaces a crash filter)")
case("handled-seh", ["--no-window", "--frames", "60", "--handled-every", "10"], toolchains=("clang-cl",),
     check=check_end(handled=6, frames=60), what="access violations the program raises and handles itself")
case("handled-cxx", ["--no-window", "--frames", "60", "--handled-every", "10", "--handled-kind", "cxx"],
     check=check_end(handled=6, frames=60), what="C++ exceptions the program throws and catches itself")

VEH = ["--load", "boot:{vehprobe}"]
case("vehprobe-pass", ["--no-window", "--frames", "60", "--handled-every", "10"] + VEH, toolchains=("clang-cl",),
     env={"VEHPROBE_MODE": "pass"},
     expect=[r"^VEHPROBE installed mode=pass first=1 handler=1", r"^FAKEGAME load moment=boot dll=vehprobe\.dll ok=1",
             r"^VEHPROBE saw code=0xC0000005 .* n=6 mode=pass", r"^VEHPROBE detach seen=6 passed=6"],
     check=check_end(handled=6), what="the stand-in crash reporter sees each fault first and passes it on")
case("vehprobe-swallow", ["--no-window", "--frames", "60", "--handled-every", "10"] + VEH, toolchains=("clang-cl",),
     env={"VEHPROBE_MODE": "swallow"}, exit=86,
     expect=[r"^VEHPROBE saw code=0xC0000005 .* n=1 mode=swallow", r"^VEHPROBE swallow code=0xC0000005 exit=86"],
     forbid=[r"^FAKEGAME end"], what="the stand-in ends the process at a fault a frame handler would have caught")
case("vehprobe-ignores-cxx", ["--no-window", "--frames", "60", "--handled-every", "10", "--handled-kind", "cxx"] + VEH,
     env={"VEHPROBE_MODE": "swallow"},
     expect=[r"^VEHPROBE detach seen=0 passed=0 ignored=([6-9]|[1-9][0-9]+)"], check=check_end(handled=6),
     what="C++ exceptions are not a crash reporter's business")
case("vehprobe-crash", ["--no-window", "--frames", "100", "--crash", "av-read", "--crash-at", "20",
                        "--game-filter"] + VEH,
     env={"VEHPROBE_MODE": "pass"}, exit=AV,
     check=check_order("VEHPROBE installed", "FAKEGAME crash kind=av-read", "VEHPROBE saw code=0xC0000005",
                       "FAKEGAME filter code=0xC0000005"),
     what="a real crash: the vectored handler first, then the unhandled-exception filter")
case("vehprobe-last", ["--no-window", "--frames", "20"] + VEH, env={"VEHPROBE_MODE": "pass", "VEHPROBE_FIRST": "0"},
     expect=[r"^VEHPROBE installed mode=pass first=0 handler=1"], what="the handler goes last in the list")
case("vehprobe-off", ["--no-window", "--frames", "20", "--crash", "av-read", "--crash-at", "10"] + VEH,
     env={"VEHPROBE_MODE": "off"}, exit=AV, expect=[r"^VEHPROBE installed mode=off first=1 handler=0"],
     forbid=[r"^VEHPROBE saw"], what="loaded with no handler")
case("vehprobe-late", ["--no-window", "--frames", "60", "--load", "title:{vehprobe}"], env={"VEHPROBE_MODE": "pass"},
     check=check_order("FAKEGAME phase title", "VEHPROBE installed", "FAKEGAME load moment=title dll=vehprobe.dll ok=1"),
     what="loaded late, at the title, as a loader that waits would")
case("status-file", ["--no-window", "--frames", "10", "--status-file", "{status}"],
     check=lambda r: [] if r.status_lines and r.status_lines[-1].startswith("FAKEGAME end frames=10")
     else ["status file: %s" % r.status_lines[-3:]],
     what="the same lines in a file, for a run with no console (started by a launcher on Windows)")
case("describe", ["--describe"], check=None, what="describes every invented fact; the file agrees from outside")

# The derivation's offline round (O89): eldennet-engine probe-exe on fakegame.exe must recover what --describe says. Each
# case runs --describe first, then the tool under Wine (the Windows build R0 runs); cmd_run's probe_exe() does the rest.
case("probe-exe", [], program="{engine}", needs=("engine", "leads"),
     what="probe-exe --derive recovers the fingerprint, the FD4 singletons, the RTTI sets, the registration and the "
          "group, with the decoys refused, and its report lints clean")
case("probe-exe-slots", [], program="{engine}", needs=("engine", "leads"),
     what="given the statics' slots, probe-exe cuts a unique interior pattern at a reference to each AOB static")
case("probe-exe-lint", [], program="{engine}", needs=("engine", "leads"),
     what="lint --report refuses a path, a free string and a byte run longer than a pattern")
case("probe-exe-sections", [], program="{engine}", needs=("engine", "leads"),
     what="probe-exe --sections prints the section table's numbers, as the file holds them, in numbers and fixed words "
          "only; a section the loader refuses is named by its rule, index and numbers")
case("probe-exe-loose", [], program="{engine}", needs=("engine", "leads"),
     what="a layout the loader accepts (the last section's raw data past the end of the file, SizeOfImage short of "
          "its alignment) derives as the tidy one")


# The game-access layer in game (part 4): galtest.dll, loaded into the fake game, discovers its facts from gal/ files
# that the harness writes from probe-exe's derive.json (with the AOB statics' slots) and gal-layout.toml.in,
# registers its task once and reads every group; its GALTEST lines are checked against --describe. Each case first
# makes gal/ (make_gal); `{galdir}` names it.
GAL = ["--no-window", "--fps", "60", "--title-frames", "30", "--load-frames", "10"]
GAL_ENV = {"EN_GALTEST_DIR": "{galdir}"}
GAL_NEEDS = ("engine", "leads", "galtest", "gallayout")
case("gal-world", GAL + ["--frames", "900", "--load", "ready:{galtest}"], env=GAL_ENV, needs=GAL_NEEDS,
     toolchains=("clang-cl",), timeout=120, check=lambda r: check_gal(r, "world"),
     what="the GAL in game: discovery from gal/ data, one registration, every group read at 4 Hz, the stores, the "
          "probe's slot searches and slot counts, no allocation on the game thread")
case("gal-window", GAL + ["--frames", "900", "--statics-delay-ms", "1500", "--load", "window:{galtest}"], env=GAL_ENV,
     needs=GAL_NEEDS, toolchains=("clang-cl",), timeout=120, check=lambda r: check_gal(r, "world"),
     what="loaded at the window, before the statics: discovery runs on the image, registration waits for the hub")
case("gal-moves-poison", GAL + ["--frames", "900", "--move-every", "90", "--load", "ready:{galtest}"], env=GAL_ENV,
     needs=GAL_NEEDS, toolchains=("clang-cl",), timeout=120, check=lambda r: check_gal(r, "moves"),
     what="every singleton and the main player move, the old places tombstones: re-resolved every tick (R5)")
case("gal-moves-free", GAL + ["--frames", "900", "--move-every", "90", "--move-mode", "free", "--load",
                              "ready:{galtest}"], env=GAL_ENV, needs=GAL_NEEDS, toolchains=("clang-cl",),
     timeout=120, check=lambda r: check_gal(r, "moves"),
     what="the same with the old places released: nothing stale is ever read")
case("gal-reload", GAL + ["--frames", "900", "--load-frames", "40", "--reload-every", "240", "--stall-at", "1",
                          "--stall-ms", "1500", "--load", "ready:{galtest}"],
     env=GAL_ENV,
     needs=GAL_NEEDS, toolchains=("clang-cl",), timeout=120, check=lambda r: check_gal(r, "reload"),
     what="loading screens: the lifecycle subset only while loading (R11), a playthrough each time the world returns; "
          "a first frame of 1.5 s, and a run that ends loading")
case("gal-online", GAL + ["--frames", "720", "--online-at", "420", "--load", "ready:{galtest}"], env=GAL_ENV,
     needs=GAL_NEEDS, toolchains=("clang-cl",), timeout=120, check=lambda r: check_gal(r, "online"),
     what="the session turns online: Dormant, the session and the lifecycle subset only")
case("gal-fault-camera", GAL + ["--frames", "720", "--load", "ready:{galtest}"],
     env=dict(GAL_ENV, EN_GALTEST_FAULT="camera:1"), needs=GAL_NEEDS, toolchains=("clang-cl",), timeout=120,
     check=lambda r: check_gal(r, "fault-camera"),
     what="real faults injected in an optional group: its breaker trips at the third (L3), the rest reads on")
case("gal-fault-world", GAL + ["--frames", "720", "--load", "ready:{galtest}"],
     env=dict(GAL_ENV, EN_GALTEST_FAULT="world:1"), needs=GAL_NEEDS, toolchains=("clang-cl",), timeout=120,
     check=lambda r: check_gal(r, "fault-world"),
     what="real faults in a structural group: it trips and the task goes inert (L1), reading nothing more")
case("gal-rpm", GAL + ["--frames", "900", "--load", "ready:{galtest}"],
     env=dict(GAL_ENV, EN_GALTEST_COPY="rpm", EN_GALTEST_FAULT="camera:1"), needs=GAL_NEEDS, toolchains=("clang-cl",),
     timeout=120, check=lambda r: check_gal(r, "rpm"),
     what="the ReadProcessMemory copy as the setting (S0-D): the same reads, and injected faults trip the camera")
# The same DLL with the frame service's own-thread provider (EN_GALTEST_FRAME=own; proposal 0005 §9.4, §10; O101), as
# EldenNet v1 starts: a reader thread of its own steps the task ten times a second, registers nothing with the game and
# calls nothing of it. The same truth is read, and the fake hub never sees a task of ours.
GAL_OWN = dict(GAL_ENV, EN_GALTEST_FRAME="own")
case("gal-own-world", GAL + ["--frames", "900", "--load", "ready:{galtest}"], env=GAL_OWN, needs=GAL_NEEDS,
     toolchains=("clang-cl",), timeout=120, check=lambda r: check_gal(r, "world", own=True),
     what="the reader on a thread of our own: no registration and no call into the game, every group read at 10 Hz, "
          "the stores, no allocation on the reader")
# With a table that has only the fields EldenNet's table of the game has (as_table): what the reader does in the game.
case("gal-own-as-table", GAL + ["--frames", "900", "--load", "ready:{galtest}"], env=GAL_OWN, needs=GAL_NEEDS,
     toolchains=("clang-cl",), timeout=120, check=lambda r: check_gal(r, "as-table", own=True),
     what="the same with a table cut to the fields the game's own table has: every group still runs, play is solo by "
          "the player set alone, and what has no field reads as nothing")
case("gal-own-window", GAL + ["--frames", "900", "--statics-delay-ms", "1500", "--load", "window:{galtest}"],
     env=GAL_OWN, needs=GAL_NEEDS, toolchains=("clang-cl",), timeout=120,
     check=lambda r: check_gal(r, "world", own=True),
     what="our own thread, loaded at the window before the statics: the reader starts once the game has")
case("gal-own-moves-free", GAL + ["--frames", "900", "--move-every", "90", "--move-mode", "free", "--load",
                                  "ready:{galtest}"], env=GAL_OWN, needs=GAL_NEEDS, toolchains=("clang-cl",),
     timeout=120, check=lambda r: check_gal(r, "moves", own=True),
     what="our own thread while every singleton and the main player move and the old places are released: a reading "
          "out of step with the frame is dropped or its fault left unconfirmed, and nothing stale is published")
case("gal-own-reload", GAL + ["--frames", "900", "--load-frames", "40", "--reload-every", "240", "--stall-at", "1",
                              "--stall-ms", "1500", "--load", "ready:{galtest}"],
     env=GAL_OWN, needs=GAL_NEEDS, toolchains=("clang-cl",), timeout=120,
     check=lambda r: check_gal(r, "reload", own=True),
     what="our own thread across loading screens: each change of lifecycle published at its second sighting")
case("gal-own-online", GAL + ["--frames", "720", "--online-at", "420", "--load", "ready:{galtest}"], env=GAL_OWN,
     needs=GAL_NEEDS, toolchains=("clang-cl",), timeout=120, check=lambda r: check_gal(r, "online", own=True),
     what="our own thread when the session turns online: Dormant")
case("gal-own-fault-camera", GAL + ["--frames", "720", "--load", "ready:{galtest}"],
     env=dict(GAL_OWN, EN_GALTEST_FAULT="camera:1"), needs=GAL_NEEDS, toolchains=("clang-cl",), timeout=120,
     check=lambda r: check_gal(r, "fault-camera", own=True),
     what="our own thread with real faults in an optional group: counted once they come twice running, its breaker "
          "trips, the rest reads on")
case("gal-own-fault-world", GAL + ["--frames", "720", "--load", "ready:{galtest}"],
     env=dict(GAL_OWN, EN_GALTEST_FAULT="world:1"), needs=GAL_NEEDS, toolchains=("clang-cl",), timeout=120,
     check=lambda r: check_gal(r, "fault-world", own=True),
     what="our own thread with real faults in a structural group: it trips and the reader goes inert")
case("gal-group-shift", GAL + ["--frames", "300", "--shift-groups", "1", "--load", "ready:{galtest}"], env=GAL_ENV,
     needs=GAL_NEEDS, toolchains=("clang-cl",), timeout=120, check=lambda r: check_gal(r, "group-shift"),
     what="the group table shifted since the derivation: the first tick finds another name there and goes inert")

# The launcher and its crash watcher (part 7): eldennet-launcher starts the fake game (a copy in the case's own folder,
# with the case's own %APPDATA%), and, with galtest.dll as the DLL, injects, watches and records. Its lines are checked
# ("LAUNCHER <event> key=value"), and so are the fake game's, galtest's and vehprobe's (in the status file, as a game
# started by a launcher has no console), and the files it leaves: the appid file and its record, backups, the
# watcher's records, the spikes' logs. `launcher_setup` makes the folders; a case's `prepare` adds its own invented
# files (saves, a stale record, Steam folders). Every name, number and file here is invented, the app id excepted:
# it is the launcher's own constant, which it writes into the fake game's folder.
APPID = "1245620"
# ELDENNET_SPIKE_DIR as an earlier run might have left it in the launcher's own environment: only an observer's run
# (S0-E, S4) gives the game the variable, naming its own folder.
LEFTOVER_SPIKE_DIR = {"ELDENNET_SPIKE_DIR": "C:\\no-such-folder\\spike"}
LBASE = ["--no-dialogs", "--appdata", "{appdata}", "--gal", "{galdir}"]
LGAME = LBASE + ["--no-steam-check", "--game", "{game}", "--no-backup"]
# The read rounds' paced cases: each paced task lasts the tests' pace and a tenth of a second. Their timings were
# written when the launcher's loop, five turns a second, ended each task a tenth late on average and the lateness
# added up (the marks' times in their comments); the pace now keeps to its own schedule (tasks.hpp), so the cases
# ask for that tenth outright, and the n-th mark comes n times 8.1 s after the first in every build.
PACE_MS = ["--read-pace-ms", "100"]
GALTEST_ENV = {"EN_GALTEST_DIR": "{galdir}", "EN_GALTEST_STATUS": "{status}"}
LNEEDS = ("launcher",)
LGAL_NEEDS = ("launcher", "engine", "leads", "galtest", "gallayout")


def game(*extra, frames=180):
    """The fake game's own arguments, after `--`."""
    return ["--", "--frames", str(frames), "--fps", "60", "--status-file", "{status}"] + list(extra)


def lines_of(result, source, event):
    return result.events(source, event)


def want(result, source, event, /, which="last", **kv):
    """One line's values: each key equal to a string, or a number within (lo, hi); `which` first or last."""
    found = [e for e in result.events(source, event) if all(k in e for k in kv)]
    if not found:
        return ["no %s %s line with %s" % (source, event, ", ".join(sorted(kv)))]
    line = found[-1] if which == "last" else found[0]
    failures = []
    for key, value in kv.items():
        got = line.get(key)
        if isinstance(value, tuple):
            ok = got is not None and re.match(r"^-?[0-9.]+$", got) and value[0] <= float(got) <= value[1]
            need(ok, "%s %s %s=%s, wanted %s..%s" % (source, event, key, got, value[0], value[1]), failures)
        else:
            need(got == str(value), "%s %s %s=%s, wanted %s" % (source, event, key, got, value), failures)
    return failures


def no_appid_file(result):
    path = os.path.join(result.paths["gamedir"], "steam_appid.txt")
    return ["steam_appid.txt is still in the game folder"] if os.path.exists(path) else []


def crash_records(result):
    folder = os.path.join(result.paths["appdata"], "EldenNet", "crashes")
    if not os.path.isdir(folder):
        return []
    out = []
    for name in sorted(os.listdir(folder)):
        with open(os.path.join(folder, name), encoding="utf-8") as f:
            out.append(json.load(f))
    return out


def record_is_clean(rec):
    """A record holds numbers, fixed words and module file names only: no path, no user name."""
    text = json.dumps(rec)
    failures = []
    need(":\\\\" not in text and "/" not in text.replace("\\/", ""), "a record holds a path: %s" % text[:200], failures)
    need(os.environ.get("USER", "\0") not in text, "a record holds the user's name", failures)
    return failures


def check_lines(*pairs, **files):
    """Checks lines as (source, event, {key: value}) triples, then each `files` check (a function of the result)."""
    def check(result):
        failures = []
        for source, event, kv in pairs:
            failures += want(result, source, event, **kv)
        for f in files.values():
            failures += f(result)
        return failures
    return check


def with_saves(paths):
    # Two invented save folders (17 digits) and one that is no SteamID; the files' contents invented.
    saves = os.path.join(paths["appdata"], "EldenRing")
    for sid, body in (("76500000000000042", b"invented save A"), ("76500000000000077", b"invented save B")):
        os.makedirs(os.path.join(saves, sid))
        with open(os.path.join(saves, sid, "ER0000.sl2"), "wb") as f:
            f.write(body * 100)
    with open(os.path.join(saves, "76500000000000042", "ER0000.sl2.bak"), "wb") as f:
        f.write(b"invented backup")
    os.makedirs(os.path.join(saves, "not-a-steam-id"))


def with_stale_record(paths):
    # A steam_appid.txt this launcher made in an earlier session and never removed (its record says so).
    target = os.path.join(paths["gamedir"], "steam_appid.txt")
    with open(target, "w") as f:
        f.write(APPID)
    cfg = os.path.join(paths["appdata"], "EldenNet", "config")
    os.makedirs(cfg)
    with open(os.path.join(cfg, "launcher-state.toml"), "w") as f:
        f.write('schema = 1\n[appid]\nfile = "%s"\ncreated_by_us = true\ncreated_at = "20261116-101500"\n'
                % paths["as_windows"](target).replace("\\", "\\\\"))


def with_old_pictures(paths):
    # Two pictures of an earlier run of the foes watch, and a file of the tester's own beside them: a new run
    # deletes the two, says so, and leaves the other.
    shots = os.path.join(paths["appdata"], "EldenNet", "probe", "shots")
    os.makedirs(shots, exist_ok=True)
    for name in ("shot-000000000-test.jpg", "shot-000123456-menu.jpg", "notes.txt"):
        with open(os.path.join(shots, name), "wb") as f:
            f.write(b"an earlier run's")


def with_saves_and_old_pictures(paths):
    with_saves(paths)
    with_old_pictures(paths)


def with_foreign_appid(paths):
    with open(os.path.join(paths["gamedir"], "steam_appid.txt"), "w") as f:
        f.write("4242")  # someone else's file: never ours to touch


def with_old_crash(paths):
    # The watcher's record of a crash in an earlier session, not explained yet: the next start explains it.
    folder = os.path.join(paths["appdata"], "EldenNet", "crashes")
    os.makedirs(folder)
    with open(os.path.join(folder, "crash-20261116-090000-77.json"), "w") as f:
        json.dump({"record": 1, "kind": "crash", "exit_code": 3221225477, "crash": {"module": "fakegame.exe"},
                   "explained": False}, f)


def with_steam(paths):
    # An invented Steam folder: libraryfolders.vdf naming a second library, which holds the app's manifest and, at
    # the path the launcher forms, a copy of the fake game standing in for the game's executable.
    steam = os.path.join(paths["case"], "Steam")
    lib = os.path.join(paths["case"], "Library Two")
    os.makedirs(os.path.join(steam, "steamapps"))
    os.makedirs(os.path.join(lib, "steamapps", "common", "Invented Install", "Game"))
    esc = lambda p: paths["as_windows"](p).replace("\\", "\\\\")
    with open(os.path.join(steam, "steamapps", "libraryfolders.vdf"), "w") as f:
        f.write('"libraryfolders"\n{\n\t"0"\n\t{\n\t\t"path"\t\t"%s"\n\t}\n\t"1"\n\t{\n\t\t"path"\t\t"%s"\n\t}\n}\n'
                % (esc(steam), esc(lib)))
    with open(os.path.join(lib, "steamapps", "appmanifest_%s.acf" % APPID), "w") as f:
        f.write('"AppState"\n{\n\t"appid"\t\t"%s"\n\t"installdir"\t\t"Invented Install"\n}\n' % APPID)
    shutil.copy2(paths["game"], os.path.join(lib, "steamapps", "common", "Invented Install", "Game", "eldenring.exe"))
    paths["steam"] = steam


def check_spike_report_s0a(result):
    """spike-report s0a over the launcher's own log (--need 3 for the case's three runs): each run's mode is there,
    the early rules pass, and the late load, not run, leaves the verdict incomplete."""
    failures = []
    folder = os.path.join(result.paths["appdata"], "EldenNet", "spikes")
    logs = [os.path.join(folder, n) for n in sorted(os.listdir(folder)) if n.startswith("s0a-") and
            n.endswith(".jsonl")]  # the runs' own folders, s0a-<n>, are no logs
    out = os.path.join(result.paths["case"], "s0a-report.json")
    code, text, _ = run_engine(result.args, result.env, ["spike-report", "s0a", "--need", "3", "--log",
                                                         result.as_win(logs[-1]), "--out", result.as_win(out)])
    need(code == 1 and "verdict=incomplete" in text, "spike-report s0a: exit %s %s" % (code, text[-300:]), failures)
    if os.path.exists(out):
        with open(out) as f:
            rep = json.load(f)
        rules = {(x["rule"], x.get("mode")): x["status"] for x in rep["rules"]}
        need(rules.get(("runs_per_mode", "suspended")) == "pass" and rules.get(("ready_or_l1", "suspended")) == "pass"
             and rules.get(("both_modes", None)) == "not_measured", "spike-report s0a's rules: %s" % rules, failures)
    return failures


def spike_log(result, spike):
    """The spike's newest log (`<word>-<stamp>.jsonl`; an observer's run's folder, `<word>-<n>`, is no log)."""
    folder = os.path.join(result.paths["appdata"], "EldenNet", "spikes")
    names = [n for n in sorted(os.listdir(folder)) if n.startswith(spike + "-") and n.endswith(".jsonl")
             and os.path.isfile(os.path.join(folder, n))] if os.path.isdir(folder) else []
    if not names:
        return None
    with open(os.path.join(folder, names[-1]), encoding="utf-8") as f:
        return [json.loads(l) for l in f if l.strip()]


def check_vanilla(result):
    failures = check_lines(("LAUNCHER", "started", {"ok": 1, "mode": "vanilla", "inject": 0, "eldennet": 0}),
                           ("FAKEGAME", "spike_dir", {"set": 0, "exists": 0}),
                           ("LAUNCHER", "appid", {"removal": "removed", "at": "window"}),
                           ("LAUNCHER", "end", {"kind": "clean", "exit_code": "0x00000000", "crash_filter": 0}),
                           ("LAUNCHER", "run", {"outcome": "game_ended", "record": 0}),
                           ("LAUNCHER", "last_crash", {"explained": 1}),
                           ("FAKEGAME", "end", {"frames": 180}))(result)
    failures += want(result, "LAUNCHER", "appid", which="first", method="file", step="created")
    failures += want(result, "LAUNCHER", "end", modules=(3, 500))
    failures += no_appid_file(result)
    recs = crash_records(result)
    need(len(recs) == 1 and recs[0]["explained"] is True, "the old record is not marked explained: %s" % recs, failures)
    state = os.path.join(result.paths["appdata"], "EldenNet", "config", "launcher-state.toml")
    need(os.path.exists(state) and "[appid]" not in open(state).read(), "launcher-state.toml still records the file",
         failures)
    return failures


def check_vanilla_crash(result):
    failures = check_lines(("LAUNCHER", "end", {"kind": "crash", "exit_code": "0xC0000005", "crash_filter": 0}),
                           ("LAUNCHER", "record", {"kept": 1, "kind": "crash"}),
                           ("FAKEGAME", "crash", {"kind": "av-read"}))(result)
    recs = crash_records(result)
    need(len(recs) == 1, "%d crash records, wanted 1" % len(recs), failures)
    if recs:
        r = recs[0]
        need(r["kind"] == "crash" and r["exit_code_hex"] == "0xC0000005" and r["crash"] is None,
             "the record: %s" % r, failures)
        need("fakegame.exe" in r["modules"] and r["mode"] == "vanilla", "the record's modules: %s" % r["modules"],
             failures)
        need(r["explained"] is False, "a new record is not yet explained", failures)
        failures += record_is_clean(r)
    return failures


def check_backup_only(result):
    failures = check_lines(("LAUNCHER", "backup", {"folders": 2, "made": 2, "unchanged": 0, "problems": 0}),
                           ("LAUNCHER", "finish", {"exit": 0}))(result)
    root = os.path.join(result.paths["appdata"], "EldenNet", "save-backups")
    for sid, files in (("76500000000000042", {"ER0000.sl2", "ER0000.sl2.bak", "manifest.toml"}),
                       ("76500000000000077", {"ER0000.sl2", "manifest.toml"})):
        stamps = os.listdir(os.path.join(root, sid)) if os.path.isdir(os.path.join(root, sid)) else []
        need(len(stamps) == 1, "%s: %d backups" % (sid, len(stamps)), failures)
        if stamps:
            got = set(os.listdir(os.path.join(root, sid, stamps[0])))
            need(got == files, "%s: %s" % (sid, sorted(got)), failures)
            man = open(os.path.join(root, sid, stamps[0], "manifest.toml")).read()
            need('name = "ER0000.sl2"' in man and "blake3 = " in man, "manifest: %s" % man[:200], failures)
    need(not os.path.exists(os.path.join(root, "not-a-steam-id")), "a folder that is no SteamID was backed up",
         failures)
    return failures


# The launcher on the fake game, with no DLL (both builds).
case("launcher-vanilla", LGAME + ["--vanilla-offline"] + game(), program="{launcher}", needs=LNEEDS,
     prepare=with_old_crash, check=check_vanilla, timeout=120, env=LEFTOVER_SPIKE_DIR,
     what="starts the fake game offline with no DLL: the appid file made, removed once the window shows, a clean "
          "end watched; the last session's crash record explained and marked so; the launcher's own "
          "ELDENNET_SPIKE_DIR not passed on")
case("launcher-vanilla-crash", LGAME + ["--vanilla-offline"] + game("--crash", "av-read", "--crash-at", "60"),
     program="{launcher}", needs=LNEEDS, check=check_vanilla_crash, timeout=120,
     what="a crash with no EldenNet in the game: the watcher keeps a record from the exit code and the module list")
case("launcher-env", LGAME + ["--vanilla-offline", "--appid-method", "env"] + game(), program="{launcher}",
     needs=LNEEDS, timeout=120, env=LEFTOVER_SPIKE_DIR,
     check=check_lines(("LAUNCHER", "appid", {"method": "env"}), ("LAUNCHER", "end", {"kind": "clean"}),
                       ("FAKEGAME", "spike_dir", {"set": 0, "exists": 0}), files=no_appid_file),
     what="the SteamAppId method (pending S0-C): no file written in the game's folder")
case("launcher-foreign-appid", LGAME + ["--vanilla-offline"] + game(), program="{launcher}", needs=LNEEDS,
     prepare=with_foreign_appid, timeout=120,
     check=lambda r: want(r, "LAUNCHER", "appid", step="foreign") + want(r, "LAUNCHER", "end", kind="clean") +
     ([] if open(os.path.join(r.paths["gamedir"], "steam_appid.txt")).read() == "4242"
      else ["someone else's steam_appid.txt was changed"]),
     what="a steam_appid.txt that is not the launcher's is left as it is; that start uses the environment")
case("launcher-backup-only", LBASE + ["--backup-only"], program="{launcher}", needs=LNEEDS, prepare=with_saves,
     check=check_backup_only, timeout=60,
     what="--backup-only: each SteamID folder's save files copied with a BLAKE3 manifest; nothing else touched")
case("launcher-cleanup", LGAME[:-1] + ["--cleanup"], program="{launcher}", needs=LNEEDS, prepare=with_stale_record,
     timeout=60,
     check=check_lines(("LAUNCHER", "appid", {"stale": 1, "removal": "removed"}),
                       ("LAUNCHER", "cleanup", {"appid": "done"}), files=no_appid_file),
     what="--cleanup removes a stale steam_appid.txt the launcher's record says it made")
case("launcher-diagnostics", LBASE + ["--steam", "{steam}", "--print-diagnostics"], program="{launcher}",
     needs=LNEEDS, prepare=with_steam, timeout=60,
     check=check_lines(("LAUNCHER", "diagnostics", {"how": "steam", "found": 1, "libraries": 2, "manifests": 1}),
                       ("LAUNCHER", "gate", {"result": "passed", "build": "3.14.15.0-ww"})),
     what="--print-diagnostics through invented Steam folders: the library list, the app manifest, the gate")
case("launcher-e02", LBASE + ["--game", "{game}", "--no-backup", "--vanilla-offline"], program="{launcher}",
     needs=LNEEDS, exit=12, timeout=60, check=check_lines(("LAUNCHER", "error", {"code": "E02", "exit": 12})),
     what="no Steam running: E02, nothing started")
def with_unknown_build(paths):
    # builds.toml naming the fake game's version with another TimeDateStamp: a build EldenNet does not know.
    with open(os.path.join(paths["galdir"], "builds.toml")) as f:
        text = re.sub(r"time_date_stamp = 0x([0-9A-F]+)",
                      lambda m: "time_date_stamp = 0x%X" % ((int(m.group(1), 16) + 1) & 0xFFFFFFFF), f.read())
    paths["galdir"] = os.path.join(paths["case"], "gal-unknown")
    os.makedirs(paths["galdir"])
    with open(os.path.join(paths["galdir"], "builds.toml"), "w") as f:
        f.write(text)


case("launcher-e05", LGAME + ["--dll", "{vehprobe}"] + game(), program="{launcher}", needs=LNEEDS, exit=15,
     timeout=60, prepare=with_unknown_build,
     check=check_lines(("LAUNCHER", "gate", {"result": "unknown"}),
                       ("LAUNCHER", "error", {"code": "E05", "answer": "no"})),
     what="a build builds.toml does not know: E05, answered no, nothing started")
case("launcher-e08", LGAME + ["--dll", "{vehprobe}"] + game(), program="{launcher}", needs=LNEEDS, exit=18,
     timeout=60, check=check_lines(("LAUNCHER", "preflight", {"dll_ours": 0}), ("LAUNCHER", "error", {"code": "E08"})),
     what="a DLL whose ProductName is not EldenNet: E08 before anything starts")
case("launcher-usage", ["--inject-at", "later"], program="{launcher}", needs=LNEEDS, exit=2, timeout=30,
     expect=[r'^LAUNCHER usage error="--inject-at is suspended, window or title"'], what="a usage error: exit 2")


def check_inject(where):
    def check(result):
        failures = check_lines(("LAUNCHER", "inject", {"dll": "galtest.dll", "ok": 1}),
                               ("LAUNCHER", "init", {"state": "ready"}),
                               ("LAUNCHER", "end", {"kind": "clean", "crash_filter": 0}),
                               ("LAUNCHER", "run", {"outcome": "ready"}),
                               ("GALTEST", "watch", {"attached": 1}),
                               ("GALTEST", "registered", {"ok": 1}),
                               ("LAUNCHER", "mark", {"n": 1}),
                               ("GALTEST", "watch", {"marks": 1}),
                               ("FAKEGAME", "pressed", {"key": "pause", "sent": 2}))(result)
        failures += want(result, "LAUNCHER", "mark", which="first", hotkey="pause", registered=1)
        failures += want(result, "LAUNCHER", "status", init="ready", snapshots=(8, 1e9), tripped="0x0")
        if where == "world":
            # en-core's slice in galtest (part 5): the world reached, and the gate open after its 5 s hold.
            failures += want(result, "GALTEST", "core", phase="in_world", level="L2", gate=1, dormant=0, badge=0,
                             why="none", playthroughs=1)
            failures += want(result, "LAUNCHER", "status", flags="0x9")  # the core's, the gate open, not dormant
        else:
            failures += want(result, "GALTEST", "core", phase="title", level="L2", gate=1, dormant=1)
        return failures + no_appid_file(result)
    return check


# The launcher with galtest.dll as the DLL (clang-cl): injected suspended, at the window or at the title; watched;
# the dev console's status lines; the Mark pressed in game (the fake game sends Pause) and seen in galtest's block.
case("launcher-inject", LGAME + ["--dll", "{galtest}", "--console"] + game("--press-pause-at", "300", frames=720),
     program="{launcher}", needs=LGAL_NEEDS, toolchains=("clang-cl",), env=GALTEST_ENV, timeout=180,
     check=check_inject("world"),
     what="injected into the suspended game: T1 to Ready, the world, the gate open after 5 s (en-core), the dev "
          "console's status, a Mark on Pause stamped into the block, a clean end")
case("launcher-inject-window", LGAME + ["--dll", "{galtest}", "--console", "--inject-at", "window"] +
     game("--press-pause-at", "300", frames=720), program="{launcher}", needs=LGAL_NEEDS, toolchains=("clang-cl",),
     env=GALTEST_ENV, timeout=180, check=check_inject("world"),
     what="injected once the window shows (a late load)")
case("launcher-inject-title", LGAME + ["--dll", "{galtest}", "--console", "--inject-at", "title", "--title-wait", "1"] +
     game("--stay-title", "--press-pause-at", "300", frames=720), program="{launcher}", needs=LGAL_NEEDS,
     toolchains=("clang-cl",), env=GALTEST_ENV, timeout=180, check=check_inject("title"),
     what="injected at the title (a late load): Dormant there, the title clause's gate open")


def check_crash(thread, filter_ran=True):
    def check(result):
        failures = want(result, "LAUNCHER", "end", kind="crash", exit_code="0xC0000005",
                        crash_filter=1 if filter_ran else 0, at_crash=1 if filter_ran else 0)
        failures += want(result, "LAUNCHER", "record", kept=1, kind="crash")
        if filter_ran:
            failures += want(result, "LAUNCHER", "crash", code="0xC0000005", thread=thread)
        else:
            need(not result.events("LAUNCHER", "crash"), "the crash filter ran, though the game replaced it", failures)
        recs = crash_records(result)
        need(len(recs) == 1, "%d crash records" % len(recs), failures)
        if recs:
            r = recs[0]
            if filter_ran:
                need(r["crash"] is not None and r["crash"]["thread"] == thread and r["modules_at_crash"],
                     "the record's crash: %s" % r.get("crash"), failures)
                need(r["crash"] is not None and r["crash"]["module"].lower() in ("fakegame.exe", "kernelbase.dll",
                                                                                 "ntdll.dll", "galtest.dll"),
                     "the record's module: %s" % (r["crash"] or {}).get("module"), failures)
            else:
                need(r["crash"] is None, "a crash record without the filter: %s" % r.get("crash"), failures)
            need("galtest.dll" in r["modules"] and r["status"]["init"] == "ready", "the record: %s" % r, failures)
            failures += record_is_clean(r)
        return failures
    return check


case("launcher-crash", LGAME + ["--dll", "{galtest}"] + game("--crash", "av-read", "--crash-at", "400", frames=720),
     program="{launcher}", needs=LGAL_NEEDS, toolchains=("clang-cl",), env=GALTEST_ENV, timeout=180,
     check=check_crash("game"),
     what="the game crashes on its game thread: EldenNet's filter writes the record, the watcher lists the modules "
          "while it waits, and keeps a scrubbed record (no dump)")
case("launcher-crash-filter-replaced", LGAME + ["--dll", "{galtest}"] +
     game("--game-filter-at", "300", "--crash", "av-read", "--crash-at", "400", frames=720), program="{launcher}",
     needs=LGAL_NEEDS, toolchains=("clang-cl",), env=GALTEST_ENV, timeout=180, check=check_crash("game", False),
     what="the game replaces EldenNet's crash filter (S0-D): the exit code and the module list remain")
case("launcher-also-vehprobe", LGAME + ["--also", "{vehprobe}", "--dll", "{galtest}"] +
     game("--crash", "av-read", "--crash-at", "400", frames=720), program="{launcher}", needs=LGAL_NEEDS,
     toolchains=("clang-cl",), env=dict(GALTEST_ENV, VEHPROBE_MODE="pass", VEHPROBE_LOG="{status}"), timeout=180,
     check=lambda r: (check_order("LAUNCHER inject dll=vehprobe.dll ok=1", "LAUNCHER inject dll=galtest.dll ok=1")(r) +
                      want(r, "VEHPROBE", "saw", code="0xC0000005") + check_crash("game")(r)),
     what="--also loads a stand-in crash reporter first; its vectored handler sees the fault, then EldenNet's filter")


def check_spike(spike, runs, **tally):
    def check(result):
        failures = want(result, "LAUNCHER", "tally", spike=spike, runs=runs, passed=1, **tally)
        log = spike_log(result, spike)
        need(log is not None and len(log) == runs + 1, "the spike's log: %s" % log, failures)
        if log:
            need(log[-1].get("tally") == 1 and log[-1].get("passed") is True, "the log's tally: %s" % log[-1], failures)
            need(all(l["spike"] == spike for l in log), "a line of another spike", failures)
        return failures + no_appid_file(result)
    return check


# The S0 spikes' loops (clang-cl, with galtest): S0-A's runs to the title, S0-D's crashes on request, S0-C's session.
case("launcher-spike-s0a", LGAME + ["--dll", "{galtest}", "--spike", "s0a", "--runs", "3", "--run-timeout", "60"] +
     ["--", "--forever", "--stay-title", "--fps", "60", "--status-file", "{status}"], program="{launcher}",
     needs=LGAL_NEEDS, toolchains=("clang-cl",), env=GALTEST_ENV, timeout=240,
     check=lambda r: check_spike("s0a", 3, ready=3, crashes=0, timeout=0)(r) + check_spike_report_s0a(r),
     what="--spike s0a --runs 3: each run starts, injects, reaches Ready at the title, is closed; the tally passes; "
          "spike-report reads the log: three early runs pass their rules, the late load not run yet")
case("launcher-spike-s0d-crash", LGAME + ["--dll", "{galtest}", "--spike", "s0d-crash", "--runs", "2",
                                          "--run-timeout", "60"] +
     ["--", "--forever", "--stay-title", "--fps", "60", "--status-file", "{status}"], program="{launcher}",
     needs=LGAL_NEEDS, toolchains=("clang-cl",), env=GALTEST_ENV, timeout=240,
     check=lambda r: check_spike("s0d-crash", 2, crashes=2, records=2, filter_records=2)(r) +
     want(r, "LAUNCHER", "crash", thread="init"),
     what="--spike s0d-crash --runs 2: a crash asked for at the title each run, every one recorded by the watcher")
case("launcher-spike-s0c", LGAME + ["--dll", "{galtest}", "--spike", "s0c"] + game(frames=300), program="{launcher}",
     needs=LGAL_NEEDS, toolchains=("clang-cl",), env=dict(GALTEST_ENV, **LEFTOVER_SPIKE_DIR), timeout=180,
     check=lambda r: (check_spike("s0c", 1, crashes=0, reports=0)(r) +
                      check_lines(("LAUNCHER", "spike_dir", {"spike": "s0c", "n": 1, "made": 1}),
                                  ("FAKEGAME", "spike_dir", {"set": 1, "exists": 1}),
                                  ("LAUNCHER", "s0", {"report": "missing"}))(r)),
     what="--spike s0c: one watched session, the game's connections counted (none), the tally kept; since 2026-11-23 "
          "the run's own folder in place of a leftover variable, where galtest writes no report of the run")
case("launcher-watch", GAL + ["--frames", "720", "--load", "ready:{galtest}", "--crash", "av-read", "--crash-at", "400"],
     needs=LGAL_NEEDS, toolchains=("clang-cl",), exit=AV, settle=True, timeout=180,
     env=dict(GALTEST_ENV, EN_GALTEST_WATCHER="{launcher}",
              EN_GALTEST_WATCHER_ARGS='--no-dialogs --appdata "{appdata}"'),
     check=lambda r: (want(r, "GALTEST", "watcher", started=1) + want(r, "GALTEST", "watch", which="first", attached=1) +
                      want(r, "LAUNCHER", "watch", ok=1, block_created=1) +
                      want(r, "LAUNCHER", "crash", code="0xC0000005", thread="game") +
                      want(r, "LAUNCHER", "end", kind="crash", crash_filter=1) +
                      want(r, "LAUNCHER", "record", kept=1)),
     what="loaded by another loader (the fake game's own --load): EldenNet starts the watcher (--watch <pid>), which "
          "makes the block, sees the crash and keeps its record")


# --- EldenNet's DLL (part 6): eldennet.dll, injected by the launcher into the fake game -----------------------------------
# Each case installs the DLL as a player would (`{case}/eldennet/eldennet.dll` with gal/ beside it: the derivation's for
# the fake game, as make_gal writes it), with an %APPDATA% of the case's own (ELDENNET_APPDATA, the launcher's
# --appdata), where its settings.toml, its log, its recordings and the reports live. Its log lines (`ELDENNET <event>
# key=value ... t=<ms>`) join the case's lines.
EN_NEEDS = ("launcher", "engine", "leads", "gallayout", "eldennet")
EN_PROBE_NEEDS = EN_NEEDS + ("eldennet_probe",)
# The launcher takes pictures of the game's window only in a tree with the probe option on (K264); the tests build the
# probe's DLL without it too. "pictures" is no path: CMake names it among what it has where the option is on.
EN_PICTURE_NEEDS = EN_PROBE_NEEDS + ("pictures",)
EN_ENV = {"ELDENNET_APPDATA": "{appdata}"}


def install_eldennet(settings="", probe=False, gal_change=None, copies=(), then=None, setup_done=True):
    """A case's prepare: the DLL and its gal/ in eldennet/ beside the game's folder, settings.toml in {appdata} (none when `settings` is
    None, as on a PC that never had one), `copies` of files (name, source key) beside the game for --also and --load,
    and `then`, another prepare, last. `setup_done`: settings.toml says that First light was finished, as on a PC past
    its first run, so that the menu opens on Home; the setup's own case leaves it out."""
    def prepare(paths):
        folder = os.path.join(paths["home"], "eldennet")
        os.makedirs(folder)
        dll = os.path.join(folder, "eldennet.dll")
        shutil.copy2(paths["eldennet_probe" if probe else "eldennet"], dll)
        shutil.copytree(paths["galdir"], os.path.join(folder, "gal"))
        with open(os.path.join(paths["case"], "gal-leads.toml")) as f:
            leads = f.read()
        with open(os.path.join(folder, "gal", "leads.toml"), "w") as f:
            f.write(leads)
        if gal_change is not None:
            gal_change(os.path.join(folder, "gal"))
        cfg = os.path.join(paths["appdata"], "EldenNet", "config")
        os.makedirs(cfg)
        if settings is not None:
            with open(os.path.join(cfg, "settings.toml"), "w") as f:
                f.write(settings)
                if setup_done:
                    f.write("%s[setup]\ndone = true\n" % ("" if settings.endswith("\n") or not settings else "\n"))
        paths["eldennetdll"] = dll
        paths["endir"] = folder
        for name, key in copies:
            target = os.path.join(paths["home"], name)
            shutil.copy2(paths[key], target)
            paths[name.split(".")[0].replace("-", "_").lower()] = target
        if then is not None:
            then(paths)
    return prepare


def unknown_build_for_dll(gal):
    # builds.toml naming the fake game with another TimeDateStamp, in the DLL's gal/ alone: the launcher's gate passes,
    # the DLL's refuses.
    path = os.path.join(gal, "builds.toml")
    with open(path) as f:
        text = re.sub(r"time_date_stamp = 0x([0-9A-F]+)",
                      lambda m: "time_date_stamp = 0x%X" % ((int(m.group(1), 16) + 1) & 0xFFFFFFFF), f.read())
    with open(path, "w") as f:
        f.write(text)


def any_line(result, source, event, **kv):
    """Some line of the event holds every key=value given (where `want` reads the last line that has the keys)."""
    for e in result.events(source, event):
        if all(e.get(k) == str(v) for k, v in kv.items()):
            return []
    return ["no %s %s line with %s" % (source, event, " ".join("%s=%s" % i for i in sorted(kv.items())))]


def no_store(result):
    """A read round starts no store (Engine's ruling, 2026-11-28): the DLL says so once, never tells the store's
    counts, and nothing is written under EldenNet's saves folder."""
    failures = any_line(result, "ELDENNET", "store", state="off", why="read_round")
    need(not [e for e in result.events("ELDENNET", "store") if e.get("state") == "started"],
         "a read round started the store", failures)
    need(not result.events("ELDENNET", "store_status"), "a read round told the store's counts", failures)
    saves = os.path.join(result.paths["appdata"], "EldenNet", "saves")
    kept = [os.path.join(d, f) for d, _, files in os.walk(saves) for f in files] if os.path.isdir(saves) else []
    need(not kept, "files under EldenNet's saves folder after a read round: %s" % kept[:4], failures)
    return failures


def en_log_is_clean(result):
    """The DLL's log holds numbers and words only: no path, no user name."""
    failures = []
    lines = [l for l in result.lines if l.startswith("ELDENNET ")]
    need(lines, "no ELDENNET line", failures)
    text = "\n".join(lines)
    need(":\\" not in text and "/" not in text and "\\" not in text, "the DLL's log holds a path", failures)
    need(os.environ.get("USER", "\0") not in text, "the DLL's log holds the user's name", failures)
    need("redacted" not in text, "the DLL's log redacted something it was given", failures)
    need("Wanderer" not in text, "the DLL's log holds the character's name", failures)
    need("Brine Keeper" not in text, "the DLL's log holds a name of the game's", failures)
    return failures


def en_recordings(result):
    folder = os.path.join(result.paths["appdata"], "EldenNet", "recordings")
    return sorted(os.path.join(folder, n) for n in os.listdir(folder)) if os.path.isdir(folder) else []


def check_recordings(min_snaps):
    def check(result):
        failures = []
        files = en_recordings(result)
        need(len(files) == 1, "%d recordings" % len(files), failures)
        for path in files:
            code, out, _ = run_engine(result.args, result.env, ["lint", "--recording", result.as_win(path)])
            need(code == 0 and "the recording is clean" in out, "lint --recording: exit %s %s" % (code, out[-400:]),
                 failures)
            with open(path, encoding="utf-8") as f:
                records = [json.loads(l) for l in f if l.strip()]
            kinds = [r["k"] for r in records]
            need(kinds and kinds[0] == "header", "the first record is %s" % (kinds[:1],), failures)
            need(kinds.count("snap") >= min_snaps, "%d snapshots recorded" % kinds.count("snap"), failures)
            need("life" in kinds and "change" in kinds and "mark" in kinds, "kinds recorded: %s" % sorted(set(kinds)),
                 failures)
            lives = [r.get("life_kind") for r in records if r["k"] == "life"]
            need("data_ready" in lives, "the lifecycle records: %s" % lives, failures)
            ts = [r["t"] for r in records if r["k"] == "snap"]
            need(ts == sorted(ts), "the snapshots' times go back", failures)
            with open(path, encoding="utf-8") as f:
                text = f.read()
            need("Wanderer" not in text and "Test W" not in text, "the character's name was recorded", failures)
            need(not any(w in text for w in ("Ash Warden", "Brine Keeper", "Quiet Vale", "Lantern")),
                 "game text was recorded", failures)
            # The part 9 tools on the real recording: rec-stats counts what the DLL wrote, and replay steps its inputs
            # through en-core again and answers the changes the DLL's core answered.
            stats_out, replay_out = path + ".stats.json", path + ".replay.json"
            code, _, err = run_engine(result.args, result.env, ["rec-stats", result.as_win(path), "--out",
                                                                 result.as_win(stats_out)])
            need(code == 0 and os.path.exists(stats_out), "rec-stats: exit %s %s" % (code, err[-300:]), failures)
            if code == 0 and os.path.exists(stats_out):
                with open(stats_out) as f:
                    st = json.load(f)
                need(st["snapshots"]["count"] == kinds.count("snap") and st["marks"] == kinds.count("mark") and
                     st["life"]["data_ready"] == lives.count("data_ready"), "rec-stats' counts: %s" %
                     {k: st[k] for k in ("snapshots", "marks", "life")}, failures)
            code, _, err = run_engine(result.args, result.env, ["replay", result.as_win(path), "--out",
                                                                 result.as_win(replay_out)])
            agree = False
            if os.path.exists(replay_out):
                with open(replay_out) as f:
                    rp = json.load(f)
                agree = rp["agree"] and rp["recorded"] == rp["replayed"] > 0
            need(code == 0 and agree, "replay: exit %s %s" % (code, err[-300:]), failures)
        return failures
    return check


def ready_no_call(r):
    """A start that reads on EldenNet's own thread: the reader's states and none of the game task's, and the fake
    game's registration never reached from outside (the hub's live tasks are the program's own four)."""
    states = [e.get("state") for e in r.events("ELDENNET", "init")]
    failures = []
    need("reader" in states and "first_reading" in states and "register" not in states and "first_tick" not in states,
         "T1's states: %s" % states, failures)
    need(not r.events("ELDENNET", "register") and not r.events("ELDENNET", "first_tick"),
         "the DLL registered a task with the game", failures)
    if r.events("FAKEGAME", "end"):
        failures += want(r, "FAKEGAME", "end", foreign_tasks=0, live=4, rejected=0, ignored=0)
    if r.events("FAKEGAME", "register"):
        failures.append("the fake game's registration was called")
    return failures


def check_en_ready(where):
    def check(result):
        failures = check_lines(("LAUNCHER", "inject", {"dll": "eldennet.dll", "ok": 1}),
                               ("LAUNCHER", "init", {"state": "ready"}),
                               ("LAUNCHER", "end", {"kind": "clean", "crash_filter": 0}),
                               ("ELDENNET", "safety", {"first_copy": 1, "anticheat": 0, "watched": 1, "logging": 1}),
                               ("ELDENNET", "gate", {"result": "passed"}),
                               ("ELDENNET", "discovery", {"ready": 1, "getter_calls": 0}),
                               ("ELDENNET", "reader", {"started": 1}),
                               ("ELDENNET", "first_reading", {"state": "running"}),
                               ("ELDENNET", "init", {"state": "ready"}),
                               ("ELDENNET", "connect", {"ok": 0, "outcome": "absent", "installed": 0, "looks": 1}))(
                                   result)
        failures += want(result, "LAUNCHER", "status", init="ready", snapshots=(8, 1e9), tripped="0x0")
        # The reading runs on a thread of EldenNet's own (O101): nothing was registered with the game and nothing of it
        # was called (the hub's live tasks are the program's own; ready_no_call below), and T1 never took the game
        # task's states.
        failures += ready_no_call(result)
        phases = [e.get("to") for e in result.events("ELDENNET", "change") if e.get("what") == "phase"]
        if where == "world":
            need("in_world" in phases, "the core's phases: %s" % phases, failures)
            need(any(e.get("what") == "gate_opened" for e in result.events("ELDENNET", "change")),
                 "the gate never opened", failures)
            failures += want(result, "LAUNCHER", "status", flags="0x9")  # the core's, the gate open, not dormant
        else:
            need("title" in phases and "in_world" not in phases, "the core's phases: %s" % phases, failures)
        return failures + en_log_is_clean(result) + no_appid_file(result)
    return check


EN_RECORD = 'schema = 2\ndebug = { record_sessions = true }\n'

case("launcher-eldennet", LGAME + ["--dll", "{eldennetdll}", "--console"] + game("--press-pause-at", "300", frames=900),
     program="{launcher}", needs=EN_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=180,
     prepare=install_eldennet(EN_RECORD),
     check=lambda r: (check_en_ready("world")(r) + check_recordings(20)(r) +
                      want(r, "ELDENNET", "mark", n=1) + want(r, "LAUNCHER", "mark", n=1) +
                      want(r, "ELDENNET", "recording", which="first", open=1)),
     what="eldennet.dll injected into the suspended game: T1 from Pin to Ready, the core in the world with the gate "
          "open, the dev console's status, a Mark recorded, a numbers-only recording that lints clean, a clean exit")
case("launcher-eldennet-late", LGAME + ["--dll", "{eldennetdll}", "--console", "--inject-at", "title",
                                        "--title-wait", "1"] + game("--stay-title", frames=600),
     program="{launcher}", needs=EN_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=180,
     prepare=install_eldennet(), check=check_en_ready("title"),
     what="injected at the title (a late load): the window there at once, Ready, the core at the title, Dormant")
case("launcher-eldennet-online", LGAME + ["--dll", "{eldennetdll}"] + game("--online-at", "600", frames=900),
     program="{launcher}", needs=EN_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=180,
     prepare=install_eldennet(),
     check=lambda r: (any_line(r, "ELDENNET", "change", what="gate_opened") +
                      any_line(r, "ELDENNET", "change", what="gate_closed", to="not_solo") +
                      any_line(r, "ELDENNET", "change", what="badge", to="up") +
                      want(r, "LAUNCHER", "end", kind="clean")),
     what="the gate: open in a solo world, closed with the badge up when the session turns online")

def check_coopmod(at_start):
    """A co-op mod's module in a solo world (O230): seen, and the gate never opens, though the player is alone."""
    def check(r):
        failures = check_lines(("ELDENNET", "safety", {"anticheat": 0, "ersc": 1 if at_start else 0}),
                               ("ELDENNET", "init", {"state": "ready"}),
                               ("LAUNCHER", "end", {"kind": "clean"}))(r)
        failures += any_line(r, "ELDENNET", "change", what="phase", to="in_world")
        failures += any_line(r, "ELDENNET", "status", why="coop_mod", gate=0, dormant=1, badge=0)
        if not at_start:
            failures += any_line(r, "ELDENNET", "ersc", loaded=1)
        opened = [e for e in r.events("ELDENNET", "change") if e.get("what") == "gate_opened"]
        return failures + (["the gate opened beside a co-op mod"] if opened else []) + en_log_is_clean(r)
    return check


case("launcher-eldennet-coopmod", LGAME + ["--also", "{ersc}", "--dll", "{eldennetdll}"] + game(frames=900),
     program="{launcher}", needs=EN_NEEDS, toolchains=("clang-cl",), env=dict(EN_ENV, VEHPROBE_MODE="off"), timeout=180,
     prepare=install_eldennet(copies=(("ersc.dll", "vehprobe"),)), check=check_coopmod(True),
     what="a co-op mod loaded before EldenNet (a module named ersc.dll): the start's own look finds it, no gate opens")
case("launcher-eldennet-coopmod-late", LGAME + ["--dll", "{eldennetdll}"] +
     game("--load", "window:{ersc}", frames=900),
     program="{launcher}", needs=EN_NEEDS, toolchains=("clang-cl",), env=dict(EN_ENV, VEHPROBE_MODE="off"), timeout=180,
     prepare=install_eldennet(copies=(("ersc.dll", "vehprobe"),)), check=check_coopmod(False),
     what="a co-op mod loaded after EldenNet's start: the watcher's first look finds it before the gate's hold is over")
case("launcher-eldennet-gate", LGAME + ["--dll", "{eldennetdll}", "--console"] + game(frames=420),
     program="{launcher}", needs=EN_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=180,
     prepare=install_eldennet(gal_change=unknown_build_for_dll),
     check=lambda r: (check_lines(("ELDENNET", "gate", {"result": "unknown_build"}),
                                  ("ELDENNET", "banner", {"reason": "unknown_build"}),
                                  ("ELDENNET", "init", {"state": "banner"}),
                                  ("LAUNCHER", "status", {"init": "banner"}),
                                  ("LAUNCHER", "end", {"kind": "clean"}))(r) +
                      any_line(r, "ELDENNET", "change", what="banner", to="unknown_build") +
                      any_line(r, "ELDENNET", "change", what="level", to="L1") +
                      (["the DLL started its reader on an unknown build"]
                       if r.events("ELDENNET", "reader") or r.events("ELDENNET", "register") else []) +
                      en_log_is_clean(r)),
     what="a build the DLL's gal/ does not know: its own gate refuses it, L1's banner, no task, the game unharmed")
case("launcher-eldennet-anticheat", LGAME + ["--also", "{easyanticheat_eos}", "--dll", "{eldennetdll}", "--console"] +
     game(frames=420), program="{launcher}", needs=EN_NEEDS, toolchains=("clang-cl",),
     env=dict(EN_ENV, VEHPROBE_MODE="off"), timeout=180,
     prepare=install_eldennet(copies=(("EasyAntiCheat_EOS.dll", "vehprobe"),)),
     check=lambda r: (check_lines(("ELDENNET", "safety", {"anticheat": 1}),
                                  ("ELDENNET", "banner", {"reason": "anticheat", "detail": "module"}),
                                  ("LAUNCHER", "status", {"init": "banner"}),
                                  ("LAUNCHER", "end", {"kind": "clean"}))(r) +
                      any_line(r, "LAUNCHER", "inject", dll="EasyAntiCheat_EOS.dll", ok=1) +
                      any_line(r, "ELDENNET", "change", what="banner", to="anticheat") +
                      (["the DLL started its reader beside anti-cheat"]
                       if r.events("ELDENNET", "reader") or r.events("ELDENNET", "register") else [])),
     what="a simulated anti-cheat hit (a module named EasyAntiCheat_EOS.dll): the Safety state's check, L1's banner, "
          "no task")
case("launcher-eldennet-twice", LGAME + ["--dll", "{eldennetdll}"] +
     game("--load", "window:{eldennet_copy}", frames=600), program="{launcher}", needs=EN_NEEDS,
     toolchains=("clang-cl",), env=EN_ENV, timeout=180,
     prepare=install_eldennet(copies=(("eldennet-copy.dll", "eldennet"),)),
     check=lambda r: (want(r, "ELDENNET", "init", state="ready") + want(r, "ELDENNET", "second_copy", idle=1) +
                      want(r, "FAKEGAME", "load", which="first", moment="window", ok=1) +
                      (["%d copies started" % len(r.events("ELDENNET", "safety"))]
                       if len(r.events("ELDENNET", "safety")) != 1 else []) +
                      want(r, "LAUNCHER", "end", kind="clean")),
     what="two loads (the launcher's and the game's own loader's): the second copy idles behind R16's mutex, writes "
          "nothing, and the first names it at Ready")
case("launcher-eldennet-crash", LGAME + ["--dll", "{eldennetdll}"] + game("--crash", "av-read", "--crash-at", "400",
                                                                          frames=720),
     program="{launcher}", needs=EN_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=180,
     prepare=install_eldennet(),
     check=lambda r: (want(r, "LAUNCHER", "end", kind="crash", exit_code="0xC0000005", crash_filter=1, at_crash=1) +
                      want(r, "LAUNCHER", "crash", code="0xC0000005", thread="game") +
                      want(r, "LAUNCHER", "record", kept=1, kind="crash") +
                      [f for rec in crash_records(r) for f in record_is_clean(rec)] +
                      (["the record: %s" % crash_records(r)]
                       if len(crash_records(r)) != 1 or "eldennet.dll" not in crash_records(r)[0]["modules"] or
                       crash_records(r)[0]["status"]["init"] != "ready" else [])),
     what="the game crashes on its game thread: eldennet.dll's own filter writes the record into the block and waits "
          "for the watcher, which keeps a scrubbed record")
case("launcher-eldennet-overflow", LGAME + ["--dll", "{eldennetdll}"] +
     game("--crash", "stack-overflow", "--crash-at", "400", frames=720),
     program="{launcher}", needs=EN_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=180,
     prepare=install_eldennet(),
     check=lambda r: (want(r, "LAUNCHER", "end", kind="crash", exit_code="0xC00000FD", crash_filter=1, at_crash=1) +
                      want(r, "LAUNCHER", "crash", code="0xC00000FD", thread="game") +
                      want(r, "LAUNCHER", "record", kept=1, kind="crash") +
                      [f for rec in crash_records(r) for f in record_is_clean(rec)]),
     what="a stack overflow on the game thread: the DLL's filter, in the little stack left, still writes the record "
          "(no module look-up) and waits for the watcher")
case("launcher-eldennet-watch", GAL[1:] + ["--frames", "720", "--load", "ready:{eldennetdll}", "--crash", "av-read",
                                           "--crash-at", "400"],
     needs=EN_NEEDS, toolchains=("clang-cl",), exit=AV, settle=True, timeout=180, env=EN_ENV,
     prepare=install_eldennet(copies=(("eldennet/eldennet-launcher.exe", "launcher"),)),
     check=lambda r: (want(r, "ELDENNET", "safety", watched=1, watcher_started=1) +
                      want(r, "LAUNCHER", "watch", ok=1, block_created=1) +
                      want(r, "LAUNCHER", "crash", code="0xC0000005", thread="game") +
                      want(r, "LAUNCHER", "end", kind="crash", crash_filter=1) +
                      want(r, "LAUNCHER", "record", kept=1)),
     what="loaded by another loader (the fake game's own --load): eldennet.dll starts the watcher beside it "
          "(--watch <pid>), which makes the block, sees the crash through the DLL's filter and keeps its record")
case("launcher-eldennet-later", GAL[1:] + ["--frames", "900", "--load", "world:{eldennetdll}"],
     needs=EN_NEEDS, toolchains=("clang-cl",), settle=True, timeout=180, env=EN_ENV,
     prepare=install_eldennet(copies=(("eldennet/eldennet-launcher.exe", "launcher"),)),
     check=lambda r: (want(r, "FAKEGAME", "load", which="first", moment="world", ok=1) +
                      want(r, "ELDENNET", "init", state="ready") +
                      any_line(r, "ELDENNET", "change", what="phase", to="in_world") +
                      any_line(r, "ELDENNET", "change", what="gate_opened") +
                      want(r, "LAUNCHER", "end", kind="clean") + en_log_is_clean(r)),
     what="loaded by another loader once the player already stands in the world (ARCH §12.4's delayed injector): Ready, "
          "the world read as it is, the gate open after its hold")


# --- The runs of GraceUI's observer (S0-E's present-hook half, S4): EldenNet's side ---------------------------------------
# `--spike s0e|s4`: the launcher makes the run's folder (spikes\<word>-<n>) before the game starts and names it in the
# game's ELDENNET_SPIKE_DIR (the fake game says only whether it is set and whether the folder exists); eldennet.dll
# stops at the start of Reader with the spike_run banner, before its reader is made, and calls nothing (the fake hub's live tasks stay the
# program's own four, and no registration from outside reaches it), and runs on as a stopped start does. `--spike s0e_alone` loads the --also DLLs alone.
def spike_folders(result):
    folder = os.path.join(result.paths["appdata"], "EldenNet", "spikes")
    return sorted(n for n in os.listdir(folder) if os.path.isdir(os.path.join(folder, n))) if os.path.isdir(folder) \
        else []


def no_call(r):
    """The fake game's registration never reached from outside: the hub's live tasks are the program's own four, and
    no registration of a task of ours was accepted, ignored, refused or faulted."""
    return (want(r, "FAKEGAME", "end", foreign_tasks=0, live=4, rejected=0, ignored=0) +
            (["the fake game's registration was called"] if r.events("FAKEGAME", "register") else []))


def check_spike_folder(word):
    def check(r):
        failures = check_lines(("LAUNCHER", "begin", {"spike": word}),
                               ("LAUNCHER", "spike_dir", {"spike": word, "n": 1, "made": 1}),
                               ("FAKEGAME", "spike_dir", {"set": 1, "exists": 1}))(r)
        need(spike_folders(r) == ["%s-1" % word], "the spike folders: %s" % spike_folders(r), failures)
        lines = "\n".join(l for l in r.lines if l.startswith("LAUNCHER "))
        # "spikes" as a folder's name (a package's label, 0.1.0-spikes.N, is no path)
        need(":\\" not in lines and "\\" not in lines and not re.search(r"spikes[\\/]", lines) and
             "no-such-folder" not in lines, "the launcher's lines hold a path", failures)
        return failures + check_spike(word, 1, crashes=0)(r)
    return check


def check_en_spike(word, grace=False):
    def check(r):
        failures = check_spike_folder(word)(r) + check_lines(
            ("LAUNCHER", "started", {"ok": 1, "inject": 1, "eldennet": 1}),
            ("LAUNCHER", "inject", {"dll": "eldennet.dll", "ok": 1}),
            ("ELDENNET", "safety", {"spike": word, "watched": 1}),
            ("ELDENNET", "gate", {"result": "passed"}),
            ("ELDENNET", "discovery", {"ready": 1}),
            ("ELDENNET", "reader", {"skipped": 1, "why": "spike", "spike": word}),
            ("ELDENNET", "banner", {"reason": "spike_run", "detail": word}),
            ("ELDENNET", "init", {"state": "banner"}),
            ("LAUNCHER", "status", {"init": "banner"}),
            ("LAUNCHER", "run", {"outcome": "banner"}),
            ("LAUNCHER", "end", {"kind": "clean", "crash_filter": 0, "init": "banner"}))(r)
        failures += any_line(r, "ELDENNET", "init", state="reader")
        failures += any_line(r, "ELDENNET", "change", what="banner", to="spike_run")
        failures += any_line(r, "ELDENNET", "change", what="level", to="L1")
        failures += any_line(r, "ELDENNET", "status", level="L1", phase="banner")  # T6 runs on after T1 stopped
        need(not any("started" in e for e in r.events("ELDENNET", "reader")) and not r.events("ELDENNET", "register"),
             "the DLL started its reader", failures)
        need(not r.events("ELDENNET", "first_reading") and not r.events("ELDENNET", "first_tick"),
             "the DLL waited for a first reading", failures)
        failures += no_call(r)
        if grace:
            failures += want(r, "ELDENNET", "connect", ok=1, outcome="connected", path="main", installed=1)
            failures += any_line(r, "ELDENNET", "notice", what="banner", reason="spike_run", status=0)
        else:
            failures += want(r, "ELDENNET", "connect", ok=0, outcome="absent", installed=0)
        return failures + en_log_is_clean(r)
    return check


def check_spike_recording(word):
    """The recorder runs in the stopped start: its header carries the word, its banner line the spike_run reason, and
    the file lints clean; rec-stats counts the banner."""
    def check(r):
        failures = []
        files = en_recordings(r)
        need(len(files) == 1, "%d recordings" % len(files), failures)
        for path in files:
            code, out, _ = run_engine(r.args, r.env, ["lint", "--recording", r.as_win(path)])
            need(code == 0 and "the recording is clean" in out, "lint --recording: exit %s %s" % (code, out[-400:]),
                 failures)
            with open(path, encoding="utf-8") as f:
                records = [json.loads(l) for l in f if l.strip()]
            need(records and records[0]["k"] == "header" and records[0].get("spike") == word,
                 "the header: %s" % records[:1], failures)
            need([x.get("reason") for x in records if x["k"] == "banner"] == ["spike_run"],
                 "the banners recorded: %s" % [x for x in records if x["k"] == "banner"], failures)
            need(not any(x["k"] in ("snap", "life") for x in records), "a snapshot or a lifecycle line was recorded",
                 failures)
            stats_out = path + ".stats.json"
            code, _, err = run_engine(r.args, r.env, ["rec-stats", r.as_win(path), "--out", r.as_win(stats_out)])
            need(code == 0 and os.path.exists(stats_out), "rec-stats: exit %s %s" % (code, err[-300:]), failures)
            if code == 0 and os.path.exists(stats_out):
                with open(stats_out) as f:
                    st = json.load(f)
                need(st["header"]["spike"] == word and st["banners"] == [{"reason": "spike_run", "count": 1}],
                     "rec-stats: %s" % {k: st.get(k) for k in ("header", "banners")}, failures)
        return failures
    return check


# The tester's panel in the observer's runs (the owner's request, 2026-11-23; observer_tasks.hpp): the run's tasks,
# each line on the console under its own prefix, every task of the tester's confirmed (paced here) and stamped as a
# Mark while the launcher holds the ring, and the run's folder saying that the panel was shown.
OBSERVER_TASKS = {"s0e": (7, 5), "s0e_alone": (6, 4), "s4": (8, 7)}  # tasks, and those of the tester's
OBSERVER_WHO = {"s0e": "Spike S0-E: ", "s0e_alone": "Spike S0-E (GraceUI alone): ", "s4": "Spike S4: "}


def check_observer_panel(word, launcher_marks=True, by="time"):
    """The observer's run's panel: its tasks listed and shown, the tester's confirmed (`by` time, paced, or mark: an
    owner's Pause that EldenNet's own Mark took into the ring), the Marks the launcher stamped while it held the ring,
    and launcher-run.json in the run's folder."""
    count, mine = OBSERVER_TASKS[word]

    def check(r):
        failures = any_line(r, "LAUNCHER", "tasks", count=count, panel=1, spike=word)
        failures += any_line(r, "LAUNCHER", "task", n=1, of=count, by=by, mark=1)
        failures += said(r, OBSERVER_WHO[word], "Task 1 of %d: " % count)
        if launcher_marks:
            failures += any_line(r, "LAUNCHER", "mark", n=mine)
        path = os.path.join(r.paths["appdata"], "EldenNet", "spikes", "%s-1" % word, "launcher-run.json")
        if not os.path.exists(path):
            return failures + ["no launcher-run.json in %s-1" % word]
        with open(path) as f:
            run = json.load(f)
        need(run.get("panel") is True and run.get("spike") == word and run.get("tasks") == count and
             run.get("tasks_done", 0) >= (mine if by == "time" else 1), "launcher-run.json: %s" % run, failures)
        # The game's modules as last listed, by name alone (WHY§515): the game's own among them, nothing like a path.
        mods = run.get("modules")
        need(isinstance(mods, list) and any(m.lower() in ("fakegame.exe", "eldenring.exe") for m in mods) and
             not any(("\\" in m or "/" in m or ":" in m) for m in mods),
             "launcher-run.json's modules: %s" % (mods if not isinstance(mods, list) else mods[:6]), failures)
        log = spike_log(r, word)
        need(log and log[0].get("panel") is True, "the run's line says no panel: %s" % (log and log[0]), failures)
        return failures
    return check


case("launcher-eldennet-spike-s0e", LGAME + ["--dll", "{eldennetdll}", "--console", "--spike", "s0e",
                                             "--spike-pace-s", "1"] +
     game(frames=900), program="{launcher}", needs=EN_NEEDS, toolchains=("clang-cl",),
     env=dict(EN_ENV, **LEFTOVER_SPIKE_DIR), timeout=180, prepare=install_eldennet(EN_RECORD),
     check=lambda r: check_en_spike("s0e")(r) + check_spike_recording("s0e")(r) + check_observer_panel("s0e")(r),
     what="S0-E with the release DLL: the run's folder made and named in the game's environment (the launcher's own "
          "variable replaced), the DLL stopped at Reader with the spike_run banner and no call into the game, "
          "T6 and the recorder running on, a clean end")
case("launcher-eldennet-spike-s4", LGAME + ["--dll", "{eldennetdll}", "--console", "--spike", "s4",
                                            "--spike-pace-s", "1"] + game(frames=900),
     program="{launcher}", needs=EN_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=180,
     prepare=install_eldennet(), check=lambda r: check_en_spike("s4")(r) + check_observer_panel("s4")(r),
     what="S4 (input), as S0-E: its own folder, no call into the game, the banner")
case("launcher-eldennet-spike-s0e-alone", LGAME + ["--also", "{vehprobe}", "--console", "--spike", "s0e_alone",
                                                   "--spike-pace-s", "1"] +
     game(frames=600), program="{launcher}", needs=EN_NEEDS, toolchains=("clang-cl",),
     env=dict(EN_ENV, VEHPROBE_MODE="pass", VEHPROBE_LOG="{status}"), timeout=180, prepare=install_eldennet(),
     check=lambda r: (check_spike_folder("s0e_alone")(r) +
                      check_lines(("LAUNCHER", "preflight", {"dll": "none"}),
                                  ("LAUNCHER", "started", {"ok": 1, "inject": 1, "also": 1, "eldennet": 0}),
                                  ("LAUNCHER", "inject", {"dll": "vehprobe.dll", "ok": 1}),
                                  ("VEHPROBE", "installed", {"mode": "pass"}),
                                  ("LAUNCHER", "run", {"outcome": "game_ended"}),
                                  ("LAUNCHER", "end", {"kind": "clean", "init": "none"}))(r) +
                      (["eldennet.dll was loaded"] if any(e.get("dll") == "eldennet.dll"
                                                          for e in r.events("LAUNCHER", "inject")) else []) +
                      (["an ELDENNET line"] if any(l.startswith("ELDENNET ") for l in r.lines) else []) +
                      want(r, "FAKEGAME", "end", foreign_tasks=0, live=4) + check_observer_panel("s0e_alone")(r)),
     what="S0-E's baseline: the --also DLL alone (a stand-in for GraceUI's observer), no eldennet.dll in the process, "
          "the run's folder named in the game's environment; the panel's tasks with no Round task, the launcher's "
          "Marks")



# --- The S0 spikes on the table-based start (DESIGN §16.1; roadmap S10.1.b): the probe build of eldennet.dll, as the S0
# package carries it, with the fake game's gal/ given a build's table (s0_table: schema 2, every static the fake game
# has under the catalogue's label, its place and the places in the code that load it, from --describe), so that a
# start takes each id from the table and checks it, and searches for none of them. Each run's folder holds
# eldennet.dll's report of it (eldennet-spike.json, linted), and spike-report reads the spikes folder whole. Each spike
# runs whole on the fake game; then each again with the table and the patterns lacking game_state, a required static,
# as the real game's layout lacks it today (WHY§459): the start ends at the discovery banner, S0-A, S0-C and S0-D
# report what they can, and S0-B says it waits, failing nothing.
def s0_table(drop=()):
    """A prepare's `then`: the build's table in the case's eldennet gal/ (and the catalogue beside it); `drop`'s labels
    left out of it, and their patterns out of patterns.toml, so that nothing can find them."""
    def prepare(paths):
        gal = os.path.join(paths["endir"], "gal")
        truth = paths["truth"]
        shutil.copy2(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "gal", "ids.toml"),
                     os.path.join(gal, "ids.toml"))
        with open(os.path.join(gal, "ids.toml")) as f:
            ids = {m.group(2): int(m.group(1)) for m in re.finditer(r'n = (\d+)\nlabel = "(\w+)"', f.read())}
        items = []  # (label, rva, witnesses, recipe)
        for e in truth["fd4"]["singletons"]:
            label = READ_SINGLETONS.get(e["name"])
            if label is None:
                continue
            sites = sorted({x["site"] for x in e["sites"] if x["static"] == e["static_rva"]})[:8]
            items.append((label, e["static_rva"], sites, "accessor"))
        aob_labels = {"global_hinstance": "module_handle", "GameDataMan": "save_data", "GameMan": "game_state",
                      "FieldArea": "field_area"}
        for a in truth["aob"]:
            if a["role"] in aob_labels and "target_rva" in a:
                # The instruction that holds the capture: a 7-byte load or store with a RIP-relative operand.
                items.append((aob_labels[a["role"]], a["target_rva"], [a["hit_rva"] + a["capture"]["insn_end"] - 7],
                              "invariant"))
        text = []
        for label, rva, witnesses, recipe in sorted(items):
            if label in drop:
                continue
            text.append('[item.%s]\nid = %d\nkind = "static"\nrva = 0x%X\nfound_by = ["%s"]\nwitnesses = [%s]\n'
                        'checks = ["placement", "witness"]\nstatus = "lead"\n'
                        % (label, ids[label], rva, recipe, ", ".join("0x%X" % w for w in witnesses)))
        layout = os.path.join(gal, "layouts", "fakegame.toml")
        with open(layout) as f:
            body = f.read()
        body = body.replace("schema = 1\n", "schema = 2\n", 1)
        body += ('\n[provenance]\nmethod = "own-derivation"\ntool = "0.1.0-test"\ntool_sha256 = "%s"\nround = "fakegame"'
                 '\ndate = "2026-11-23"\n\n' % ("0" * 64)) + "\n".join(text)
        with open(layout, "w") as f:
            f.write(body)
        if drop:
            pats = os.path.join(gal, "patterns.toml")
            with open(pats) as f:
                blocks = f.read().split("[[pattern]]")
            with open(pats, "w") as f:
                f.write("[[pattern]]".join(b for b in blocks if not any('id = "%s"' % d in b for d in drop)))
        paths["table_items"] = str(len([i for i in items if i[0] not in drop]))
    return prepare


S0_DLL = ["--dll", "{eldennetdll}", "--console"]
S0_MISSING = ("game_state",)


def s0_reports(result, word):
    """eldennet.dll's reports of the runs of `word`, by folder: each linted clean by the engine first."""
    folder = os.path.join(result.paths["appdata"], "EldenNet", "spikes")
    out, failures = {}, []
    for name in sorted(os.listdir(folder)) if os.path.isdir(folder) else []:
        m = re.fullmatch(r"%s-(\d+)" % re.escape(word), name)
        path = os.path.join(folder, name, "eldennet-spike.json")
        if not m or not os.path.exists(path):
            continue
        code, text, _ = run_engine(result.args, result.env, ["lint", "--report", result.as_win(path)])
        need(code == 0 and "the report is clean" in text, "lint --report on %s's report: %s %s" % (name, code, text),
             failures)
        with open(path, encoding="utf-8") as f:
            raw = f.read()
        need(":\\" not in raw and "\\\\" not in raw and "/" not in raw, "%s's report holds a path" % name, failures)
        out[int(m.group(1))] = json.loads(raw)
    return out, failures


def s0_spike_report(result, spike, *extra):
    """spike-report over the case's spikes folder and recordings folder, as the package's .cmd files run it."""
    en = os.path.join(result.paths["appdata"], "EldenNet")
    out = os.path.join(result.paths["case"], "report-%s.json" % spike)
    argv = ["spike-report", spike, "--spikes", result.as_win(os.path.join(en, "spikes")), "--recordings",
            result.as_win(os.path.join(en, "recordings")), "--out", result.as_win(out)] + list(extra)
    code, text, _ = run_engine(result.args, result.env, argv)
    rep = None
    if os.path.exists(out):
        with open(out) as f:
            rep = json.load(f)
        lcode, ltext, _ = run_engine(result.args, result.env, ["lint", "--report", result.as_win(out)])
        if lcode != 0:
            rep = None
            text += " (its report did not lint: %s)" % ltext[-200:]
    return code, text, rep


def s0_rules(rep):
    return {(x["rule"], x.get("mode")): x for x in (rep or {}).get("rules", [])}


def said(result, who, part):
    """The launcher's plain words on the console: a line of `who`'s holding `part`."""
    if any(l.startswith(who) and part in l for l in result.lines):
        return []
    return ["no console line of %r with %r" % (who, part)]


def check_s0(word, runs=1, missing=False, rules=None, verdict=None, extra=(), **tally):
    """An S0 run on the probe DLL: its folders and reports; the table checked at the start and again, none refused or
    changed; no call into the game; the start Ready (or, `missing`, at the discovery banner, waiting for its layout,
    said on the console); the launcher's tally passing; spike-report's verdict and the rules given (rule: status, or
    a tuple of the statuses allowed). The task's p99 is Wine's on a shared machine here, not the owner's PC: a fail of
    task_p99_us alone, where `rules` allows it, leaves a verdict of pass wanted as fail."""
    who = {"s0a": "EldenNet S0-A: ", "s0b": "EldenNet S0-B: ", "s0c": "EldenNet S0-C: ", "s0d": "EldenNet S0-D: ",
           "s0d-crash": "EldenNet S0-D's crashes: "}[word]

    def check(r):
        failures = check_spike(word, runs, reports=runs, table_failed=0, waiting=runs if missing else 0, **tally)(r)
        reports, lint = s0_reports(r, word)
        failures += lint
        need(sorted(reports) == list(range(1, runs + 1)), "the runs' reports: folders %s" % sorted(reports), failures)
        items = int(r.paths.get("table_items", "0"))
        for n, rep in reports.items():
            t, d = rep["table"], rep["discovery"]
            need(rep["spike"] == word and rep["probe_build"] is True and rep["pid"] > 0, "report %d: %s" % (n, rep),
                 failures)
            need(t["items"] == items and t["refused"] == 0 and t["rechecked"] and t["again_refused"] == 0 and
                 t["changed"] == 0 and t["witnesses"] >= items and d["getter_calls"] == 0 and d["ran"],
                 "report %d's table: %s, discovery %s (the table's %d)" % (n, t, d, items), failures)
            if missing:
                need(rep["state"] == "banner" and rep["banner"] == "discovery_failed" and rep["waits"] == "layout" and
                     not d["ready"] and not rep["reading"]["started"], "report %d stopped: %s" % (n, rep), failures)
            else:
                need(rep["state"] == "ready" and rep["waits"] == "none" and d["ready"] and rep["reading"]["started"],
                     "report %d ready: %s" % (n, rep), failures)
        failures += any_line(r, "LAUNCHER", "s0", report="read", state="banner" if missing else "ready",
                             waits="layout" if missing else "none", table=items, refused=0, changed=0)
        failures += said(r, who, "ids of the build's table passed their checks")
        if missing:
            failures += said(r, who, "The start's layout is not complete yet")
            failures += any_line(r, "ELDENNET", "banner", reason="discovery_failed")
        else:
            failures += ready_no_call(r)
        failures += en_log_is_clean(r)
        if verdict is not None:
            code, text, rep = s0_spike_report(r, "s0d" if word == "s0d-crash" else word, *extra)
            got = s0_rules(rep)
            wanted = verdict
            if verdict == "pass" and got.get(("task_p99_us", None), {}).get("status") == "fail" and \
                    [k for k, x in got.items() if x["status"] == "fail"] == [("task_p99_us", None)]:
                wanted = "fail"
            need(rep is not None and rep["verdict"] == wanted and code == (0 if wanted == "pass" else 1),
                 "spike-report %s: exit %s %s %s" % (word, code, text[-400:], rep and rep["verdict"]), failures)
            for (rule, mode), status in (rules or {}).items():
                ok = status if isinstance(status, tuple) else (status,)
                need(got.get((rule, mode), {}).get("status") in ok, "spike-report %s's %s: %s, wanted %s" % (
                    word, rule, got.get((rule, mode)), status), failures)
            if missing and word != "s0a":
                need(rep is not None and rep["waits"] == "layout" and "waits=layout" in text and
                     not any(x["status"] == "fail" for x in rep["rules"]),
                     "spike-report %s waits: %s %s" % (word, text[-300:], rep and rep["rules"]), failures)
        return failures
    return check


S0_GAME = ["--", "--forever", "--stay-title", "--fps", "60", "--status-file", "{status}"]
for _missing in (False, True):
    _tag, _drop = ("-nostatic", S0_MISSING) if _missing else ("", ())
    _how = ("with game_state missing from the table, as on the real game today: " if _missing else
            "on the whole fake game: ")
    case("launcher-eldennet-s0a" + _tag, LGAME + S0_DLL + ["--spike", "s0a", "--runs", "2", "--run-timeout", "90"] +
         S0_GAME, program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=300,
         prepare=install_eldennet(probe=True, then=s0_table(_drop)),
         check=check_s0("s0a", runs=2, missing=_missing, verdict="incomplete", extra=("--need", "2"),
                        rules={("runs_per_mode", "suspended"): "pass", ("ready_or_l1", "suspended"): "pass",
                               ("table_checked", None): "pass", ("table_unchanged", None): "pass",
                               ("no_call", None): "pass", ("both_modes", None): "not_measured"},
                        **({"banner": 2} if _missing else {"ready": 2})),
         what="S0-A " + _how + "two early runs, each its table's ids checked at the start and again, no call, closed "
              "by the launcher; spike-report passes every rule but the late load, not run")
    case("launcher-eldennet-s0b" + _tag, LGAME + S0_DLL + ["--spike", "s0b", "--spike-pace-s", "2"] +
         game(frames=1500), program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV,
         timeout=240, prepare=install_eldennet(probe=True, then=s0_table(_drop)),
         check=check_s0("s0b", missing=_missing, verdict="incomplete" if _missing else "pass",
                        extra=("--session-s", "8"),
                        rules=({("ready_start", None): "not_measured", ("session_length", None): "not_measured",
                                ("no_crash", None): "pass"} if _missing else
                               {("ready_start", None): "pass", ("session_length", None): "pass",
                                ("faults", None): "pass", ("no_trip", None): "pass",
                                ("task_p99_us", None): ("pass", "fail")})),
         what="S0-B " + _how + "the reader on EldenNet's own thread, the panel's tasks paced, the session recorded and "
              "joined to its run; spike-report's rules (8 s in place of two hours)" if not _missing else
              "S0-B " + _how + "the start stops at the discovery banner; the console and the report say S0-B waits "
              "for the layout, the panel's list ends there, and nothing fails")
    case("launcher-eldennet-s0c" + _tag, LGAME + S0_DLL + ["--spike", "s0c", "--spike-pace-s", "2"] +
         game(frames=900), program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",),
         env=dict(EN_ENV, **LEFTOVER_SPIKE_DIR), timeout=240, prepare=install_eldennet(probe=True, then=s0_table(_drop)),
         check=check_s0("s0c", missing=_missing, verdict="incomplete" if _missing else "pass",
                        rules=({("gate_closed_unless_solo", None): "not_measured", ("connections", None): "pass"}
                               if _missing else {("gate_closed_unless_solo", None): "pass",
                                                 ("connections", None): "pass", ("no_crash", None): "pass"})),
         what="S0-C " + _how + "offline, the connections counted, the session recorded; the gate " +
              ("waits for the layout" if _missing else "checked on every snapshot"))
    case("launcher-eldennet-s0d" + _tag, LGAME + S0_DLL + ["--spike", "s0d", "--spike-pace-s", "2"] +
         game(frames=1200), program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV,
         timeout=240, prepare=install_eldennet(probe=True, then=s0_table(_drop)),
         check=lambda r, _m=_missing: (
             check_s0("s0d", missing=_m, verdict="incomplete",
                      rules=({("faults_caught", None): "pass", ("breaker_tripped", None): "not_measured",
                              ("crashes_recorded", None): "not_measured"} if _m else
                             {("faults_caught", None): "pass", ("breaker_tripped", None): "pass",
                              ("no_crash", None): "pass", ("crashes_recorded", None): "not_measured"}))(r) +
             any_line(r, "ELDENNET", "spike_trial", seh_forced=20, seh_caught=20, rpm_forced=20, rpm_caught=20) +
             (any_line(r, "ELDENNET", "tripped", group="camera") +
              any_line(r, "ELDENNET", "spike_inject", group="camera", every=1) if not _m else [])),
         what="S0-D " + _how + "20 forced faults by each copy primitive, all caught; " +
              ("the breakers wait for the layout" if _missing else "camera's injected faults trip its breaker"))
    case("launcher-eldennet-s0d-crash" + _tag, LGAME + S0_DLL + ["--spike", "s0d-crash", "--runs", "2",
                                                                "--run-timeout", "90"] + S0_GAME,
         program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=300,
         prepare=install_eldennet(probe=True, then=s0_table(_drop)),
         # A start that stops at a banner once the window has shown installs the crash filter too (WHY§510), so the
         # crash is recorded by EldenNet's filter as well as by the watcher, at the discovery banner as at Ready.
         check=check_s0("s0d-crash", runs=2, missing=_missing, crashes=2, records=2, filter_records=2),
         what="S0-D's forced crashes " + _how + "a crash asked for once the start has stopped (" +
              ("at the discovery banner" if _missing else "Ready") + "), each recorded by the watcher")


# --- GraceUI with eldennet.dll (part 12): the GraceUI folder of a test build of GraceUI (EN_GRACEUI_DIR: graceui.dll
# with its test exports, LICENSE.txt, NOTICE.txt and the graceui.toml GraceUI's build writes of each file's size and
# SHA-256, its D52 and D165), installed as it is in the fake game's folder as GraceUI's release lays it out (its D51);
# the launcher's pre-flight checks it. The fake game presents on Direct3D 12 (--d3d12), so that GraceUI's overlay binds
# its swap chain and draws, presses F11 and Pause into its window, and reports what GraceUI's test exports say
# (--grace-report): EldenNet's connection, its notices by key, the panels made, shown and drawn, the world-state
# providers, and the pixels of the F11 view's ground read back from the frame. The view's place and ground are
# en-overlay's (src/en-overlay/include/en/overlay/view.hpp): at 24, 24, 680 by 500, ground (22, 28, 38); the probe keeps
# left of the notices at the top right.
GRACE_NEEDS = EN_NEEDS + ("graceui",)
# GraceUI's test build serves the browser view on a loopback port the system has free (GRACEUI_TEST_PORT, GraceUI
# 0.2.31's D234), never the settings' 8642, so that two trees running GraceUI's cases at once never share a port; the
# cases read the port in use from the fake game's report (GraceUI_Test_GetServer's `port=`). An older GraceUI ignores
# the variable.
GRACE_ENV = dict(EN_ENV, GRACEUI_TEST_PORT="free", GRACEUI_TEST_HEAP_GUARD="off")
# The spikes package's runs keep the test build's heap guard on, as the owner's do (GraceUI D235); EldenNet's own
# GraceUI cases turn it off, since its slower warm-up perturbs what they time (WHY§548).
PKG_GRACE_ENV = {k: v for k, v in GRACE_ENV.items() if k != "GRACEUI_TEST_HEAP_GUARD"}
EN_PANEL = 'schema = 2\ndebug = { panel = true, record_sessions = true }\n'
VIEW_PROBE = "30,60,640,440,22,28,38"
VIEW_AREA = (640 - 30) * (440 - 60)


def install_graceui(paths):
    """GraceUI's folder beside the fake game, copied as GraceUI's build laid it out (its D165): no file of ours in it."""
    folder = os.path.join(paths["gamedir"], "GraceUI")
    shutil.copytree(os.path.dirname(paths["graceui"]), folder, symlinks=False)
    paths["gracedll"] = os.path.join(folder, "graceui.dll")


GRACE_OLD = "0.2.1"


def install_old_graceui(paths):
    """An invented older GraceUI beside the fake game, with settings of the player's and a file of somebody else's, for
    the launcher to replace by the test build's (graceui_install.hpp)."""
    folder = os.path.join(paths["gamedir"], "GraceUI")
    os.makedirs(os.path.join(folder, "user"))
    old = b"an older GraceUI, not a DLL"
    for name, data in (("graceui.dll", old), ("gone.txt", old), ("mine.txt", b"theirs"),
                       (os.path.join("user", "kept.txt"), b"theirs")):
        with open(os.path.join(folder, name), "wb") as f:
            f.write(data)
    with open(os.path.join(folder, "graceui.toml"), "w", encoding="utf-8") as f:
        f.write('graceui = "%s"\nabi = [1, 0]\n[files]\n' % GRACE_OLD)
        for name in ("gone.txt", "graceui.dll"):
            f.write('"%s" = { size = %d, sha256 = "%s" }\n' % (name, len(old), hashlib.sha256(old).hexdigest()))
    paths["carried"] = os.path.dirname(paths["graceui"])


def any_line_kv(result, source, event, kv):
    """any_line, with the values in a dictionary: for a key named as one of its parameters (`source`)."""
    for e in result.events(source, event):
        if all(e.get(k) == str(v) for k, v in kv.items()):
            return []
    return ["no %s %s line with %s" % (source, event, " ".join("%s=%s" % i for i in sorted(kv.items())))]


def want_grace(result, frame, _event="grace", **kv):
    """The fake game's report of GraceUI's state at `frame`: each key equal to a string, a number within (lo, hi), or
    a callable that answers whether the value is right. `_event` "grace_copies" reads the report's line of the copies
    loaded instead."""
    line = next((e for e in result.events("FAKEGAME", _event) if e.get("frame") == str(frame)), None)
    if line is None:
        return ["no FAKEGAME %s line at frame %d" % (_event, frame)]
    failures = []
    for key, value in kv.items():
        got = line.get(key)
        if callable(value):
            ok = got is not None and value(got)
        elif isinstance(value, tuple):
            ok = got is not None and re.match(r"^-?[0-9.]+$", got) and value[0] <= float(got) <= value[1]
        else:
            ok = got == str(value)
        need(ok, "FAKEGAME %s frame=%d %s=%s, wanted %s" % (_event, frame, key, got,
                                                            getattr(value, "__name__", value)), failures)
    return failures


def graceui_version(r):
    """The version and ABI the GraceUI folder under test declares, read from its graceui.toml (GraceUI's D52), as the
    launcher's pre-flight and the connect report them: ("0.2.1", "1.1")."""
    with open(os.path.join(os.path.dirname(r.paths["graceui"]), "graceui.toml"), encoding="utf-8") as f:
        text = f.read()
    version = re.search(r'^graceui = "([0-9.]+)"$', text, re.M)
    abi = re.search(r"^abi = \[([0-9]+), ([0-9]+)\]$", text, re.M)
    if not version or not abi:
        raise ValueError("graceui.toml without its graceui and abi lines")
    return version.group(1), "%s.%s" % (abi.group(1), abi.group(2))


def check_graceui_main(r):
    version, abi = graceui_version(r)
    return (check_lines(("LAUNCHER", "preflight", {"graceui": "ok", "version": version, "abi": abi}),
                        ("ELDENNET", "connect", {"ok": 1, "outcome": "connected", "path": "main", "how": "path",
                                                 "installed": 1, "graceui": version, "view": "ready", "mark": 1,
                                                 "mark_bound": 1, "world": 1}),
                        ("ELDENNET", "init", {"state": "ready"}),
                        ("LAUNCHER", "end", {"kind": "clean"}))(r) +
            # Connected, at the title or in the world: the panel made and hidden, the atlas registered, EldenNet a
            # world-state provider, no banner (the main path has none).
            # The view's panel and, on the main path, the conversation's three (S11.3, part C), all hidden.
            want_grace(r, 360, found=1, eldennet=1, notice_only=0, panels=4, shown=0, textures=(2, 8), providers=1,
                       banner="none", window_filter=1, presents=(100, 1e9),
                       caps=lambda c: all(w in c.split("_") for w in ("notices", "world-state", "hotkeys", "panels",
                                                                       "textures")),
                       probe=(0, VIEW_AREA // 100)) +
            # F11 (frame 420): GraceUI's hotkey, through poll; one list before the panel shows, then a list every wake;
            # GraceUI drew it on the game's frame: its ground read back over most of the probe.
            want_grace(r, 480, shown=1, submitted=(2, 1e9), refused=0, panel_frames=(1, 1e9),
                       probe=(VIEW_AREA // 2, VIEW_AREA)) +
            any_line(r, "ELDENNET", "view", presses=1, open=1) +
            # F11 again (frame 600): hidden, nothing of it on the frame.
            want_grace(r, 660, shown=0, refused=0, probe=(0, VIEW_AREA // 100)) +
            any_line(r, "ELDENNET", "view", presses=1, open=0) +
            # The Mark: GraceUI's hotkey on Pause, the launcher's console handing its ring over, then Pause (frame 540)
            # stamped by EldenNet, which the launcher's record takes from the ring.
            any_line_kv(r, "ELDENNET", "marks", {"source": "eldennet"}) +
            any_line_kv(r, "LAUNCHER", "mark", {"hotkey": "pause", "released": 1, "source": "eldennet"}) +
            want(r, "ELDENNET", "mark", n=1) + any_line_kv(r, "LAUNCHER", "mark", {"n": 1, "source": "eldennet"}) +
            (["%d Marks for one press" % len(r.events("ELDENNET", "mark"))]
             if len([e for e in r.events("ELDENNET", "mark") if "n" in e]) != 1 else []) +
            en_log_is_clean(r))


def check_graceui_carried(r):
    version, abi = graceui_version(r)
    game_dir, failures = r.paths["gamedir"], []
    folder, aside = os.path.join(game_dir, "GraceUI"), os.path.join(game_dir, "GraceUI.eldennet-old")
    for path, there in ((os.path.join(folder, "user", "kept.txt"), True), (os.path.join(aside, "mine.txt"), True),
                        (os.path.join(folder, "gone.txt"), False), (os.path.join(aside, "graceui.dll"), False),
                        (os.path.join(game_dir, "GraceUI.eldennet-new"), False)):
        need(os.path.exists(path) == there, "%s is %s" % (os.path.relpath(path, game_dir),
                                                         "missing" if there else "still there"), failures)
    return failures + check_lines(
        ("LAUNCHER", "graceui", {"step": "updated", "from": GRACE_OLD, "to": version, "aside": 1, "at": "none"}),
        ("LAUNCHER", "preflight", {"graceui": "ok", "version": version, "abi": abi}),
        ("ELDENNET", "connect", {"ok": 1, "outcome": "connected", "graceui": version}),
        ("LAUNCHER", "end", {"kind": "clean"}))(r)


def check_graceui_before(r):
    return (check_lines(("LAUNCHER", "preflight", {"graceui": "ok"}),
                        ("ELDENNET", "gate", {"result": "unknown_build"}),
                        ("ELDENNET", "connect", {"ok": 1, "outcome": "connected", "path": "banner", "how": "name",
                                                 "installed": 1, "view": "ready"}),
                        ("ELDENNET", "notice", {"what": "banner", "reason": "unknown_build", "status": 0}),
                        ("ELDENNET", "init", {"state": "banner"}),
                        ("LAUNCHER", "end", {"kind": "clean"}))(r) +
            any_line(r, "LAUNCHER", "inject", dll="graceui.dll", ok=1) +
            # The banner: one notice under EldenNet's key, duration 0, in the warning tone, with the build's number;
            # EldenNet's space registered for the game's view alone, so GraceUI's server never starts for it (PAGES
            # §4.4, GraceUI §7.2 item 1).
            want_grace(r, 300, found=1, eldennet=1, notice_only=0,
                       banner="EldenNet_inactive:_game_build_3.14.15.0_not_supported_yet", banner_tone=1,
                       badge="none", shown=0, server=0, spaces=1) +
            any_line(r, "ELDENNET", "connect", path="banner", pages=0) +
            # F11 on the banner path too (frame 360): the view shows L1 and why.
            want_grace(r, 460, shown=1, refused=0, panel_frames=(1, 1e9), probe=(VIEW_AREA // 2, VIEW_AREA),
                       banner="EldenNet_inactive:_game_build_3.14.15.0_not_supported_yet") +
            any_line(r, "ELDENNET", "view", presses=1, open=1) +
            (["the DLL started its reader on an unknown build"]
                       if r.events("ELDENNET", "reader") or r.events("ELDENNET", "register") else []) +
            en_log_is_clean(r))


def check_graceui_unbound(r):
    return (check_lines(("FAKEGAME", "grace_other", {"found": 1, "connect": 0, "hotkey": 0}),
                        ("LAUNCHER", "preflight", {"graceui": "ok"}),
                        ("LAUNCHER", "mark", {"hotkey": "pause", "registered": 1}),
                        ("ELDENNET", "connect", {"ok": 1, "outcome": "connected", "path": "main", "how": "name",
                                                 "installed": 1, "view": "ready", "mark": 1, "mark_bound": 0}),
                        ("ELDENNET", "marks", {"source": "launcher", "bound": 0}),
                        ("LAUNCHER", "end", {"kind": "clean"}))(r) +
            # Another mod (the fake game) holds Pause in GraceUI, so EldenNet's Mark registered unbound (D164): EldenNet
            # never asks for the ring, the launcher keeps its key, and the Pause pressed is the launcher's own Mark.
            want_grace(r, 360, found=1, eldennet=1, consumers=2, panels=4, shown=0) +
            (["the launcher let Pause go"] if any("released" in e for e in r.events("LAUNCHER", "mark")) else []) +
            (["the Marks' ring was asked for"] if any(e.get("source") in ("asked", "eldennet")
                                                       for e in r.events("ELDENNET", "marks")) else []) +
            any_line(r, "LAUNCHER", "mark", n=1) +
            (["the launcher's Mark named another source"] if any("source" in e and "n" in e
                                                                for e in r.events("LAUNCHER", "mark")) else []) +
            want(r, "ELDENNET", "mark", n=1) +
            (["a press was offered to EldenNet's unbound Mark"] if any(e.get("taken") == "0"
                                                                      for e in r.events("ELDENNET", "mark")) else []) +
            en_log_is_clean(r))


def check_graceui_anticheat(r):
    text = "EldenNet_inactive:_Easy_Anti-Cheat_is_running._EldenNet_only_runs_offline;_start_the_game_with_the_" \
           "EldenNet_launcher."
    return (check_lines(("ELDENNET", "safety", {"anticheat": 1}),
                        ("ELDENNET", "connect", {"ok": 1, "outcome": "notices_only", "path": "banner"}),
                        ("ELDENNET", "notice", {"what": "banner", "reason": "anticheat", "status": 0}),
                        ("LAUNCHER", "end", {"kind": "clean"}))(r) +
            # GraceUI's own check found the same module before it hooked: notices only, and EldenNet's banner among
            # them; no panel, no hotkey, no provider.
            want_grace(r, 300, found=1, eldennet=1, notice_only=1, banner=text, panels=0, shown=0, providers=0) +
            (["the DLL started its reader beside anti-cheat"]
                       if r.events("ELDENNET", "reader") or r.events("ELDENNET", "register") else []) +
            en_log_is_clean(r))


# Augur's events in F11's view (roadmap S10.2.d): the fake game's world raises Augur's events (its place entered, the
# boss bar's fight, the talk popup's native talk at frames 600 to 659, and the lifecycle's own), and the view, opened at
# frame 720, lists them, each line after a square of its source's colour (en-overlay's view.hpp: kViewMarks, 6 by 6
# pixels at panel x 9, 4 below the line's top). Two more probes count those squares in the panel's mark column: the
# world's green and the lifecycle's blue; each square is 36 pixels, so each count is a number of lines drawn.
EVENT_MARK_PX = 36
MARKS_RECT = "30,24,46,524"
WORLD_PROBE = MARKS_RECT + ",80,190,110"
LIFE_PROBE = MARKS_RECT + ",90,140,210"
VIEW_EVENTS = 10  # en-overlay's kViewEvents


def check_graceui_events(r):
    failures = []
    # Before F11 and after it again: no square on the frame.
    failures += want_grace(r, 660, shown=0, probe2=(0, 0), probe3=(0, 0))
    failures += want_grace(r, 900, shown=0, probe2=(0, 0), probe3=(0, 0))
    # Open: the ground over most of the probe, and squares of both colours, whole squares, at most the list's ten.
    failures += want_grace(r, 780, shown=1, refused=0, panel_frames=(1, 1e9), probe=(VIEW_AREA // 2, VIEW_AREA))
    line = next((e for e in r.events("FAKEGAME", "grace") if e.get("frame") == "780"), {})
    world = int(line.get("probe2", "0") or 0)
    life = int(line.get("probe3", "0") or 0)
    need(world >= EVENT_MARK_PX, "no world event drawn: probe2=%s" % world, failures)
    need(life >= EVENT_MARK_PX, "no lifecycle event drawn: probe3=%s" % life, failures)
    need(world % EVENT_MARK_PX == 0 and life % EVENT_MARK_PX == 0,
         "the squares are not whole: probe2=%s probe3=%s" % (world, life), failures)
    need((world + life) // EVENT_MARK_PX <= VIEW_EVENTS, "more than %d events drawn" % VIEW_EVENTS, failures)
    # The DLL's side: the view opened with events in it, and the status lines (every 10 s) count Augur's events.
    opened = [e for e in r.events("ELDENNET", "view") if e.get("open") == "1"]
    need(len(opened) == 1 and int(opened[0].get("events", "0")) >= 1,
         "the view's open line: %s" % [e.get("_rest", e) for e in opened], failures)
    seen = [int(e["events"]) for e in r.events("ELDENNET", "status") if "events" in e]
    need(bool(seen) and max(seen) >= 1, "the status lines' events: %s" % seen, failures)
    return (check_lines(("ELDENNET", "connect", {"ok": 1, "outcome": "connected", "view": "ready"}),
                        ("LAUNCHER", "end", {"kind": "clean"}))(r) +
            failures + any_line(r, "ELDENNET", "view", presses=1, open=0) + en_log_is_clean(r))


# EldenNet's pages (S11.4.a; GraceUI D169, D171), at the title screen (in the world the fake game's player reads as in
# danger, which keeps GraceUI's menu shut, invariant 9): F5 opens GraceUI's menu on EldenNet's Home; Page Down past AI's
# two pages, Characters › Journey, Named NPCs and NPC types (S14.3, S7.2.b, S13.3.a), History's
# four pages (S12.2.b, S13.3.a, S14.3.a, greyed at the title: "Load a character to see this."), Encyclopedia (S15.1.h,
# greyed as they are) and Behaviour's five (S13.3.a) to System › Status, then Performance and Traces (PAGES §4.6.7), and once more to Logs, drawn in game since
# GraceUI 0.2.50 (D257: its rows, as the browser's are, and its filter bar), where the tail's Level filter has the first focus (since GraceUI 0.2.55, D262: a stream's bar comes
# before its rows, and the first focus is the body's first control). ↓ reads on through the tail, which is as long as
# the log has lines (GraceUI 0.2.143, D383), so ↓ is pressed to the page's end, where it stays, and ↑ twice, past the
# two Related links, to Log detail's shortcut row; Enter on it opens its home, Settings › Developer, with the row focused; →
# there changes it (a command to EldenNet, answered); Page Up twice, past Settings › Interface (the chat box's settings,
# proposal 0012 §3.6), to Tools › Bug report (PAGES §4.6.8), the category before Settings; then Page Down four times,
# past Interface back to Settings › Developer and on to Docs and Content packs at the rail's foot (PAGES §4.6.9); F5
# closes the menu. While it runs, a browser of the tests' own (tests/pages/browser.py) joins GraceUI's server on
# loopback, at the port the fake game's report gives, reads EldenNet's topics (Content packs', Docs' and Bug report's
# among them; the logs stream let go once read, so that the menu meets Logs with no rows held), sends commands, and
# gives Bug report words of the case's own, which reach no other topic, no log line, no recording and no file. The
# overrides folder holds a disable.toml of our own, which turns the test persona off, and a folder nested past the four
# levels the DLL reads, which it leaves out.
PAGES_KEYS = ("600:f5," + ",".join("%d:next" % (665 + 13 * i) for i in range(16)) + ",990:next,"
              "1050:next,1140:next," + ",".join("%d:down" % (1146 + 2 * i) for i in range(30)) + ",1208:up,1212:up,"
              "1260:return,1380:right,1500:prior,"
              "1525:prior,1600:next,1625:next,1680:next,1800:next,1920:f5")
PAGES_REPORTS = "360,660,960,1020,1080,1230,1320,1440,1560,1650,1740,1860,1980"
PAGES_FRAMES = 2100
# What happened, in words of the case's own (invented), with a line break and a fragment no page shows.
PAGES_TYPED = ("The lamplighter's line stopped halfway, after I asked about the teal kettle.\n"
               "Pressing Esc closed the box.")
PAGES_TYPED_BIT = "teal kettle"
PAGES_USER = os.environ.get("USER") or pwd.getpwuid(os.getuid()).pw_name  # what Wine calls its user too
PAGES_NAMED_BIT = "The brass bell rang, and nobody came."
PAGES_TYPED_NAMED = PAGES_NAMED_BIT + " Written by %s at C:\\users\\%s\\bell.txt." % (PAGES_USER, PAGES_USER)
PAGES_DISABLE = 'personas = ["lantern_keeper"]\n'
PAGES_DEEP = "drafts/old/a/b/c"  # the fifth level of folders, which the DLL does not read
# What the menu draws on Logs in game (GraceUI 0.2.6's MenuShows): a row the DLL writes at every start, and the search
# of the tail's filter bar (D257).
PAGES_SHOWS = "init state=ready|Find in the log"


def source_path(*parts):
    """A file of the source tree the harness was built from."""
    return os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", *parts)


def shipped_cast():
    """The shipped cast in the game's realm, as Content packs counts it (PAGES §4.6.9; content/view.cpp): the rows of
    identity/personas.toml that are not test_only (the Lantern-Keeper is)."""
    with open(source_path("content", "eldenring", "identity", "personas.toml"), "rb") as f:
        return sum(1 for row in tomllib.load(f).get("persona", []) if not row.get("test_only"))


def shipped_characters():
    """The characters of the shipped index (identity/characters.toml, NPC §4.5), which the engine loads as personas beside
    a case's own."""
    with open(source_path("content", "eldenring", "identity", "characters.toml"), "rb") as f:
        return len(tomllib.load(f).get("character", []))


def shipped_rows():
    """The rows bound in the shipped index of characters, which `bound` counts beside a case's own."""
    with open(source_path("content", "eldenring", "identity", "characters.toml"), "rb") as f:
        return sum(len(row.get("bindings", [])) for row in tomllib.load(f).get("character", []))


def shipped_but(keep):
    """The shipped cast's ids but `keep`, for a disable.toml that leaves a case's list of Named NPCs one row long."""
    with open(source_path("content", "eldenring", "identity", "personas.toml"), "rb") as f:
        return [row["id"] for row in tomllib.load(f).get("persona", []) if not row.get("test_only") and row["id"] != keep]


def pages_minor():
    """The protocol minor EldenNet's page data names: pages.json's, which tools/pages/build.py writes beside
    space_data.cpp from the same source."""
    with open(source_path("src", "en-overlay", "pages", "pages.json"), encoding="utf-8") as f:
        return json.load(f)["minor"]


def kind_names():
    """The event kinds' names by the variant's index (en-augur's kKindNames), as Workshop's kinds topic lists them."""
    with open(source_path("src", "en-augur", "include", "en", "augur", "events.hpp"), encoding="utf-8") as f:
        m = re.search(r"kKindNames = \{(.*?)\};", f.read(), re.S)
    return re.findall(r'"([A-Za-z]+)"', m.group(1)) if m else []


def install_pages(paths):
    """GraceUI's folder, and an overrides folder of our own: a disable.toml, and a folder nested too deep."""
    install_graceui(paths)
    folder = os.path.join(paths["appdata"], "EldenNet", "overrides")
    os.makedirs(os.path.join(folder, *PAGES_DEEP.split("/")), exist_ok=True)
    with open(os.path.join(folder, "disable.toml"), "w", encoding="utf-8", newline="\n") as f:
        f.write(PAGES_DISABLE)
    with open(os.path.join(folder, *PAGES_DEEP.split("/"), "notes.toml"), "w", encoding="utf-8", newline="\n") as f:
        f.write("# An invented note, never read.\n")


def browse_eldennet(paths, out):
    """The browser's part: once the fake game's report names GraceUI's server running with a space, a page load's
    cookie, a ticket and a WebSocket; each of EldenNet's topics watched and its first frame kept; three commands and
    their answers. What it got goes in `out`; nothing of it is printed but in a failure."""
    deadline = time.monotonic() + 120
    port = None
    while time.monotonic() < deadline and port is None:
        try:
            with open(paths["status"], encoding="utf-8", errors="replace") as f:
                text = f.read()
        except OSError:
            text = ""
        for line in text.splitlines():
            m = re.search(r"^FAKEGAME grace .* server=1 port=([0-9]+) spaces=([1-9])", line)
            if m:
                port = int(m.group(1))
        if port is None:
            time.sleep(0.25)
    if port is None:
        out["error"] = "no report named the server running"
        return
    view = None
    try:
        view = browser.Browser(port, timeout=10)
        out["welcome"] = view.welcome
        for topic in ("status", "errors", "system.status", "logs", "settings", "content", "docs.list", "docs/about",
                      "docs/troubleshooting", "report"):
            view.sub("eldennet", topic)
            out[topic] = view.state("eldennet", topic, timeout=10)
            if topic == "logs":
                # Let go at once: GraceUI keeps a stream's rows for the menu while any view watches it (D257), and with
                # them held the tail's filter bar could take Logs' first focus; so the menu meets Logs with none, as a
                # player does, whatever the browser's timing, its focus on the shortcut row (D256).
                view.unsub("eldennet", topic)
        # Bug report (PAGES §4.6.8; GraceUI D251): the player's words, the log's part left out, an always part refused.
        out["report_typed"] = view.command("eldennet", "report.build", {"what": PAGES_TYPED})
        out["report_after"] = view.wait("eldennet", "report", lambda b: any(
            p.get("id") == "happened" for p in b.get("parts", [])), timeout=10)
        out["report_off"] = view.command("eldennet", "report.part", {"id": "log", "on": False})
        out["report_left_out"] = view.wait("eldennet", "report", lambda b: any(
            p.get("id") == "log" and p.get("included") is False for p in b.get("parts", [])), timeout=10)
        out["report_always"] = view.command("eldennet", "report.part", {"id": "versions", "on": False})
        # Its Save (GraceUI D263), sent as GraceUI's menu sends it in game: the words written again with the PC's own
        # name of its user in them, then two saves of a day, the second beside the first.
        out["report_named"] = view.command("eldennet", "report.build", {"what": PAGES_TYPED_NAMED})
        out["report_share"] = (view.wait("eldennet", "report", lambda b: PAGES_NAMED_BIT in b.get("share", {}).get(
            "text", ""), timeout=10) or {}).get("share", {})
        out["report_saved"] = [view.command("eldennet", "report.save", {}) for _ in range(2)]
        # System › Logs' button (PAGES §4.6.7): the folder opens in the system's own file window, a program of its own.
        out["logs_opened"] = view.command("eldennet", "logs.open", {})
        out["set_ok"] = view.command("eldennet", "settings.set", {"key": "debug.record_sessions", "value": False})
        out["set_bad"] = view.command("eldennet", "settings.set", {"key": "debug.log_level", "value": "loud"})
        out["reset_unconfirmed"] = view.command("eldennet", "settings.reset",
                                                {"scope": "page", "target": "settings.developer"})
        # The settings as the change left them: the newest state seen, which a command's wait for its own result may
        # have passed over already, or the next to come.
        out["settings_after"] = {"body": view.wait("eldennet", "settings", lambda b: b.get("values", {}).get(
            "debug.record_sessions") is False, timeout=10)}
    except (browser.BrowserError, OSError, ValueError, KeyError) as e:
        out["error"] = repr(e)
    finally:
        if view is not None:
            out["received"] = list(view.received)
            view.close()


def check_graceui_pages(r):
    d = r.during
    failures = []
    if "error" in d:
        return ["the browser: %s" % d["error"]]
    body = lambda topic: d.get(topic, {}).get("body", {})
    # The browser: the welcome names EldenNet's space at its increment; every topic watched came back, built by
    # EldenNet from what it knows, in its own words; each command answered once, by EldenNet's one command path.
    spaces = {s.get("id"): s for s in d.get("welcome", {}).get("spaces", [])}
    need(spaces.get("eldennet", {}).get("increment") == "0.4" and spaces["eldennet"].get("version") == "0.1.0",
         "the welcome named %s" % sorted(spaces), failures)
    status = body("status")
    items = {i.get("label"): i.get("value") for i in body("system.status").get("items", [])}
    need(status.get("word") == "Waiting for a character" and status.get("tone") == "glint" and
         status.get("page") == "system.status" and
         "title screen" in status.get("reason", ""), "the status lamp: %s" % {k: status.get(k) for k in
                                                                              ("word", "tone", "page", "reason")},
         failures)
    # Home's How it stands is one sentence; the versions and the session are System › Status's.
    need(status.get("sentence") == "At the title screen: EldenNet waits until a character is loaded." and
         "items" not in status, "Home's How it stands: %s" % status, failures)
    need(items.get("Game build") == "3.14.15.0, supported" and items.get("This session"),
         "System › Status's state: %s" % items, failures)
    need(body("errors").get("checks") == [], "Problems: %s" % body("errors"), failures)
    # EldenNet's parts: what wants a look first (this game has no statuses to read, and no fault either), what waits,
    # then one line for those that pass, which the folded section has by name.
    first = body("system.status").get("checks", [])
    parts = {c.get("label"): c.get("state") for c in body("system.status").get("passed", {}).get("checks", [])}
    need(all(parts.get(x) == "pass" for x in ("Start", "Reading the game", "Recording", "GraceUI")) and
         set(parts.values()) == {"pass"}, "EldenNet's parts that pass: %s" % parts, failures)
    need(first and re.match(r"^(All )?%d (others|parts) pass$" % len(parts), first[-1].get("label", "")) is not None and
         {"label": "Statuses", "state": "warn", "detail": "Not read on this game build"} in first and
         all(c.get("state") in ("warn", "wait") for c in first[:-1]), "EldenNet's parts, first: %s" % first, failures)
    # System › Status's Compatibility tab reads the topic's `compatibility` member (GraceUI D185's props.field).
    compatibility = [c.get("label") for c in body("system.status").get("compatibility", {}).get("checks", [])]
    need("Game build 3.14.15.0" in compatibility and "EldenNet 0.1.0" in compatibility and
         "GraceUI %s" % graceui_version(r)[0] in compatibility,
         "Compatibility: %s" % compatibility, failures)
    logs = d.get("logs", {})
    lines = [row.get("line", "") for row in logs.get("rows", [])]
    need(logs.get("t") == "rows" and logs.get("from_seq") == 1 and any(l.startswith("boot ") for l in lines) and
         any(l.startswith("connect ok=1") for l in lines), "the logs stream: %s" % lines[:3], failures)
    need(not any("\\" in l or "Users" in l for l in lines), "a log row holds a path", failures)
    # Each row's level, the logger's own, in GraceUI D257's words: what Logs' Level filter offers in both views.
    levels = {row.get("level") for row in logs.get("rows", [])}
    need(bool(levels) and levels <= {"error", "warning", "info", "debug", "trace"} and "info" in levels and
         all(row.get("level") == "info" for row in logs.get("rows", []) if row.get("line", "").startswith("boot ")),
         "the logs stream's levels: %s" % sorted(map(str, levels)), failures)
    settings = body("settings")
    need(settings.get("values", {}).get("debug.panel") is True and settings.get("schema", {}).get("number") == 2,
         "the settings topic: %s" % settings.get("values"), failures)
    need(d.get("set_ok", {}).get("ok") is True, "settings.set: %s" % d.get("set_ok"), failures)
    need(d.get("set_bad", {}).get("error") == "invalid_value", "a value refused: %s" % d.get("set_bad"), failures)
    need(d.get("reset_unconfirmed", {}).get("error") == "confirm_required",
         "a page's reset unconfirmed: %s" % d.get("reset_unconfirmed"), failures)
    need(body("settings_after").get("values", {}).get("debug.record_sessions") is False,
         "the settings after the change: %s" % body("settings_after").get("values"), failures)
    # Content packs (PAGES §4.6.9): the shipped content's cast in the game's realm (all but the test persona),
    # knowledge and rules as included; the overrides by their paths relative to the folder (PV5), disable.toml loaded
    # and the folder nested too deep left out; the test persona turned off by id; the start's load.
    content = body("content")
    shipped = content.get("shipped", {}).get("sentence", "")
    need(shipped.startswith("EldenNet 0.1.0 brings %d personas" % shipped_cast()) and " cards" not in shipped and
         "what characters know and the event rules" in shipped, "Content packs' shipped content: %s" % shipped, failures)
    files = {row.get("file"): row for row in content.get("overrides", {}).get("rows", [])}
    need(sorted(files) == ["disable.toml", PAGES_DEEP] and files["disable.toml"].get("state") == "Loaded" and
         files[PAGES_DEEP].get("state") == "Not read" and "too deep" in files[PAGES_DEEP].get("problem", ""),
         "Content packs' overrides: %s" % files, failures)
    off = {i.get("label"): i.get("value") for i in content.get("off", {}).get("items", [])}
    need(off == {"Personas": "lantern_keeper"}, "Content packs' turned off: %s" % off, failures)
    reloads = content.get("reloads", {}).get("rows", [])
    need(len(reloads) == 1 and reloads[0].get("result") == "Loaded" and
         reloads[0].get("layer") == "Shipped content and your overrides", "Content packs' reloads: %s" % reloads,
         failures)
    text = json.dumps(content, ensure_ascii=False)
    need("\\" not in text and ":/" not in text and "Users" not in text and "AppData" not in text and
         os.environ.get("USER", "\0") not in text, "Content packs' body holds a path or a name: %s" % text, failures)
    # Docs (PAGES §4.6.9; GraceUI D251): the eleven documents in their order, bundled in the DLL; About with the versions
    # and the build's label filled in; a document whole, within GraceUI's 64 KiB.
    ids = [row.get("id") for row in body("docs.list").get("rows", [])]
    need(ids[:1] == ["getting-started"] and ids[-1:] == ["about"] and len(ids) == 11 and
         all(row.get("title") and row.get("headings") for row in body("docs.list").get("rows", [])),
         "Docs' list: %s" % ids, failures)
    about = {}
    for block in body("docs/about").get("blocks", []):
        for row in block.get("table", {}).get("rows", []):
            about[row.get("part")] = row.get("version")
    need(about.get("EldenNet") == "0.1.0" and about.get("GraceUI") == graceui_version(r)[0] and
         re.match(r"^[0-9]+\.[0-9]+\.[0-9]+(-[a-z][a-z0-9]*(\.[0-9]+)?)?$", about.get("Build") or ""),
         "About's versions: %s" % about, failures)
    trouble = d.get("docs/troubleshooting", {})
    need(body("docs/troubleshooting").get("title") == "Troubleshooting" and
         len(json.dumps(trouble.get("body", {}), ensure_ascii=False).encode("utf-8")) < 64 * 1024,
         "Docs' Troubleshooting: %s" % body("docs/troubleshooting").get("title"), failures)
    # Bug report: its parts in plain data before the words; the words first after them, the log's part left out on its
    # switch, an always part's switch refused; nothing personal in it (PV5, PV7).
    parts = [p.get("id") for p in body("report").get("parts", [])]
    need(parts == ["versions", "state", "settings", "content", "log"], "Bug report's parts: %s" % parts, failures)
    fields = {f.get("label"): f.get("value") for p in body("report").get("parts", []) if p.get("id") == "versions"
              for f in p.get("fields", [])}
    need(fields.get("EldenNet") == "0.1.0" and fields.get("GraceUI") == graceui_version(r)[0] and
         fields.get("Game build") == "3.14.15.0, supported", "Bug report's versions: %s" % fields, failures)
    after = d.get("report_after") or {}
    happened = (after.get("parts") or [{}])[0]
    need(d.get("report_typed", {}).get("ok") is True and happened.get("id") == "happened" and
         happened.get("fields", [{}])[0].get("value") == PAGES_TYPED, "Bug report's words: %s" % happened, failures)
    left_out = {p.get("id"): p.get("included") for p in (d.get("report_left_out") or {}).get("parts", [])}
    need(d.get("report_off", {}).get("ok") is True and left_out.get("log") is False and left_out.get("state") is True,
         "Bug report's switch: %s" % left_out, failures)
    need(d.get("report_always", {}).get("error") == "invalid_value", "an always part's switch: %s" %
         d.get("report_always"), failures)
    text = "\n".join("%s %s" % (f.get("label"), f.get("value")) for p in after.get("parts", [])
                     for f in p.get("fields", []))  # the words themselves, not their JSON's escapes
    need("\\" not in text and ":/" not in text and "Users" not in text and "AppData" not in text and
         "Wanderer" not in text and os.environ.get("USER", "\0") not in text,
         "Bug report's preview holds a path or a name: %s" % text[:2000], failures)
    # Saved: two files of the day under EldenNet's own folder, each the text the page shared, with no path in the answer
    # but EldenNet's own and no name of the PC's user in the file.
    share = d.get("report_share") or {}
    day = re.match(r"^eldennet-report-([0-9]{4}-[0-9]{2}-[0-9]{2})\.txt$", share.get("file", ""))
    need(day is not None, "the report's file name: %s" % share.get("file"), failures)
    if day:
        names = ["eldennet-report-%s.txt" % day.group(1), "eldennet-report-%s-2.txt" % day.group(1)]
        need([(a.get("ok"), a.get("detail")) for a in d.get("report_saved", [])] ==
             [(True, "Saved as %s in %%APPDATA%%\\EldenNet\\reports." % n) for n in names],
             "the saves' answers: %s" % d.get("report_saved"), failures)
        folder = os.path.join(r.paths["appdata"], "EldenNet", "reports")
        need(os.path.isdir(folder) and sorted(os.listdir(folder)) == sorted(names),
             "the reports kept: %s" % (os.listdir(folder) if os.path.isdir(folder) else None), failures)
        for name in names:
            with open(os.path.join(folder, name), encoding="utf-8", newline="") as f:
                saved = f.read()
            need(saved.startswith("EldenNet bug report, %s\n\nWhat happened\n" % day.group(1)) and
                 PAGES_NAMED_BIT + " Written by redacted at redacted" in saved and "\nVersions\nEldenNet: 0.1.0\n" in saved
                 and "\r" not in saved and "\nSettings\n" in saved and "log\nNewest lines" not in saved,
                 "a saved report: %r" % saved[:600], failures)
            need("\\" not in saved and ":/" not in saved and "Wanderer" not in saved and
                 re.search(r"\b%s\b" % re.escape(PAGES_USER), saved) is None, "a saved report holds a path or a name",
                 failures)
        need(share.get("text", "").split("\nVersions\n")[0] == saved.split("\nVersions\n")[0],
             "the saved report's words are not the shared ones", failures)
    failures += any_line_kv(r, "ELDENNET", "page", {"what": "command", "name": "report.save", "result": "ok"})
    opened = d.get("logs_opened") or {}
    need((opened.get("ok"), opened.get("detail")) == (True, "Opened on this PC. Send eldennet.log and launcher.log."),
         "the logs folder's answer: %s" % opened, failures)
    failures += any_line_kv(r, "ELDENNET", "report", {"saved": 1, "copy": 2})
    need(not any(PAGES_NAMED_BIT in line for line in r.lines), "a log or report line holds the words", failures)
    # The words nowhere but Bug report's preview: no other topic's frame, no log or report line, no recording, no file.
    bit = PAGES_TYPED_BIT
    for frame_text in d.get("received", []):
        if bit in frame_text:
            frame = json.loads(frame_text)
            need(frame.get("t") == "state" and frame.get("topic") == "report",
                 "a frame of %s holds the words" % frame.get("topic"), failures)
    need(not any(bit in line for line in r.lines), "a log or report line holds the words", failures)
    need(bit not in r.out and bit not in r.err, "the run's output holds the words", failures)
    need(bool(en_recordings(r)), "no recording to look in", failures)
    for folder in (r.paths["case"], r.paths["appdata"]):
        held = files_holding(folder, bit.encode("utf-8"))
        need(not held, "files hold the words: %s" % held, failures)
    # In game: F5's menu on EldenNet's Home; System › Status and Logs; Log detail's shortcut to its home on Settings ›
    # Developer, where → sends EldenNet a command it answers; F5 closes. The menu watched the settings while open.
    # Logs in game (D257): a row's line as the browser has it, scrubbed alike (PV5: the same frames), and the filter
    # bar's search; neither on Home.
    failures += (want_grace(r, 360, eldennet=1, server=1, spaces=1, menu_open=0) +
                 want_grace(r, 660, menu_open=1, menu_page="home", shows="00") +
                 want_grace(r, 960, menu_open=1, menu_page="system.status") +
                 want_grace(r, 1020, menu_open=1, menu_page="system.performance") +
                 want_grace(r, 1080, menu_open=1, menu_page="system.traces") +
                 want_grace(r, 1230, menu_open=1, menu_page="system.logs", menu_focused="shortcut:debug.log_level",
                            shows="11") +
                 want_grace(r, 1320, menu_open=1, menu_page="settings.developer",
                            menu_focused="setting:debug.log_level") +
                 want_grace(r, 1440, menu_open=1, menu_page="settings.developer", menu_refusals=0) +
                 want_grace(r, 1560, menu_open=1, menu_page="tools.report") +
                 want_grace(r, 1650, menu_open=1, menu_page="settings.developer") +
                 want_grace(r, 1740, menu_open=1, menu_page="docs") +
                 want_grace(r, 1860, menu_open=1, menu_page="content") +
                 want_grace(r, 1980, menu_open=0))
    failures += check_lines(("ELDENNET", "connect", {"ok": 1, "outcome": "connected", "path": "main", "pages": 0}),
                            ("LAUNCHER", "end", {"kind": "clean"}))(r)
    for name, key, result in (("settings.set", "debug.record_sessions", "ok"),
                              ("settings.set", "debug.log_level", "invalid_value"),
                              ("settings.reset", "settings.developer", "confirm_required"),
                              ("settings.set", "debug.log_level", "ok"),
                              ("report.part", "log", "ok")):
        failures += any_line_kv(r, "ELDENNET", "page", {"what": "command", "name": name, "key": key, "result": result})
    # A part's switch refused names no key: the space logs a part's id only once it is one of its own.
    failures += any_line_kv(r, "ELDENNET", "page", {"what": "command", "name": "report.part", "result": "invalid_value"})
    # Bug report's words: the command named alone, never its words (space.hpp).
    typed = [e for e in r.events("ELDENNET", "page") if e.get("name") == "report.build"]
    need(len(typed) == 2 and all(e.get("result") == "ok" and "key" not in e for e in typed),
         "report.build's log line: %s" % typed, failures)
    failures += any_line_kv(r, "ELDENNET", "setting", {"key": "debug.log_level", "effect": "now"})
    failures += any_line(r, "ELDENNET", "page", what="watched", topic="settings")
    failures += any_line(r, "ELDENNET", "settings_write", ok=1, keys=2)
    # settings.toml as the pages left it: both changes, the player's other keys kept.
    path = os.path.join(r.paths["appdata"], "EldenNet", "config", "settings.toml")
    try:
        with open(path, encoding="utf-8") as f:
            written = f.read()
    except OSError:
        written = ""
    need(re.search(r"""log_level = ["']debug["']""", written) and re.search(r"record_sessions = false", written) and
         re.search(r"panel = true", written) and re.search(r"schema = 2", written),
         "settings.toml after the pages: %r" % written, failures)
    answered = [e for e in r.events("ELDENNET", "page") if e.get("what") == "command"]
    need(len(answered) == 11, "%d commands answered, wanted 11" % len(answered), failures)
    return failures + en_log_is_clean(r)


case("launcher-eldennet-graceui-pages", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--stay-title", "--press-keys", PAGES_KEYS, "--grace-report", PAGES_REPORTS,
          frames=PAGES_FRAMES),
     program="{launcher}", needs=GRACE_NEEDS, toolchains=("clang-cl",),
     env=dict(GRACE_ENV, FAKEGAME_SHOWS=PAGES_SHOWS), timeout=240,
     prepare=install_eldennet(EN_PANEL, then=install_pages), during=browse_eldennet,
     check=check_graceui_pages,
     what="EldenNet's pages through GraceUI: register_pages at the connect; F5's menu on EldenNet's Home, then System › "
          "Status, Performance, Traces and Logs, a setting changed from Logs' shortcut row and answered, Settings › "
          "Developer, Tools › Bug "
          "report, Docs and Content packs; a browser on GraceUI's server reading EldenNet's topics (Content packs' "
          "shipped content, overrides by relative path, what is turned off and the start's load; Docs' list, About's "
          "versions and a document whole; Bug report's parts) and sending commands, each answered; Bug report's words "
          "in its preview alone, never in another topic, a log line, a recording or a file; settings.toml written "
          "after the pages' quiet")
# Tools › Workshop (PAGES §4.6.8, SP8; S11.4.a; GraceUI D258), at the title screen, with Developer views and Record
# sessions on from the start (settings.toml). A browser of the tests' own reads the page data, where Workshop is in the
# browser alone, shown with debug.panel, behind its gate in the owner's words and under the Spoilers ribbon, in Tools
# after Bug report; then Workshop's topics, which EldenNet fills while the switch is on: the recorder's state, every
# event of the start in the golden form, the shipped catalogue's flags, the kinds and the rules loaded. Record this
# session off, then on again: a second recording file of the session, its header first. Meanwhile F5's menu in game:
# Page Down 21 times to Tools › Bug report, where Tools' rail holds no Workshop, twice more, past Settings › Interface,
# to Settings › Developer, whose Related leaves it out, F5 closes; Workshop's own words are drawn at no report. Once the
# menu has closed, the browser turns Developer views off: each watched Workshop state topic is published empty, the
# events stream cleared by an empty batch past its rows, recording.set is refused, and settings.toml says the switch is
# off. The page and its topics are pc_only (D264), and the unknown characters' TOML has Copy alone (D263); the editor
# case's paired device checks that the device sees none of it. The gate drawn before the page and the ribbon at its top
# are GraceUI's web view's, checked by GraceUI's own DOM case for D258: here, the page data that drives them.
# Twenty-one Page Downs from Home to Tools › Bug report: AI's two, Characters' three, History's four, Encyclopedia,
# Behaviour's five, System's four and Tools' Event monitor.
WORKSHOP_KEYS = "600:f5," + ",".join("%d:next" % (668 + 18 * i) for i in range(21)) + ",1200:next,1230:next,1320:f5"
WORKSHOP_REPORTS = "360,660,1160,1260,1380"
WORKSHOP_FRAMES = 1800
# What the menu draws, looked for at each report (MenuShows, at most four texts): Workshop's name (in Tools' rail and
# its own page; Settings › Developer's help names it too), Bug report's, and two of Workshop's own words, its
# description's and a section's title, which nothing in game may draw.
WORKSHOP_SHOWS = "Workshop|Bug report|raw workings|Every event"
# And, by id (GraceUI 0.2.62's MenuPage, D269), whether the menu's last layout had each page present: Workshop absent
# (0), whatever any page's words name it, beside Bug report and Settings › Developer present (1); one rule decides the
# rail, the Related links and the search's reach, so one answer covers them.
WORKSHOP_PAGES = "eldennet/tools.workshop|eldennet/tools.report|eldennet/settings.developer"
WORKSHOP_STATES = ("workshop.exchange", "workshop.world", "workshop.known", "workshop.unknown", "workshop.status",
                   "workshop.kinds")
WORKSHOP_GATE = ("Workshop shows EldenNet's raw workings: the text sent to the model and its replies, every event, and "
                 "what each character knows. It contains spoilers. Open it for this session?")

# First light, the first-run setup (PAGES §4.6.10; GraceUI D278's flow; en-overlay's setup.hpp), on a PC with neither a
# providers file nor the mark in settings.toml: at the title EldenNet's invitation is posted once, and F5 opens GraceUI's
# menu on the setup instead of Home. A browser opens the same page beside it, is given where the setup stands at once
# (GraceUI D392), and walks it as a player would: Next and Next, Next refused in words on the provider's step, the three
# steps that may wait skipped, Finish; the mark is in settings.toml, the player's own keys kept, and the setup asks no
# more. F5 closes the menu.
SETUP_KEYS = "700:f5,960:f5"
SETUP_REPORTS = "360,660,840,1080"
SETUP_WALK = (("notices", "next"), ("status", "next"), ("provider", "next"), ("provider", "skip"), ("selftest", "skip"),
              ("lines", "skip"), ("ready", "done"))


def browse_setup(paths, out):
    """The browser's part: once a report of the fake game's shows the menu open on the setup, the flow walked to its end
    beside it, each answer and the state after it kept in `out`."""
    deadline = time.monotonic() + 120
    port = None
    while time.monotonic() < deadline and port is None:
        try:
            with open(paths["status"], encoding="utf-8", errors="replace") as f:
                text = f.read()
        except OSError:
            text = ""
        for line in text.splitlines():
            m = re.search(r"^FAKEGAME grace .* menu_open=1 menu_page=setup .* server=1 port=([0-9]+) spaces=([1-9])",
                          line)
            if m:
                port = int(m.group(1))
        if port is None:
            time.sleep(0.25)
    if port is None:
        out["error"] = "no report showed the menu open on the setup, with the server running"
        return
    view = None
    try:
        view = browser.Browser(port, timeout=10)
        view.sub("eldennet", "wizard")
        out["first"] = view.state("eldennet", "wizard", timeout=10).get("body")
        out["walk"] = []
        for step, go in SETUP_WALK:
            answer = view.command("eldennet", "wizard.step", {"step": step, "go": go})
            if answer.get("ok") and go != "done":
                after = view.wait("eldennet", "wizard", lambda b, s=step: b.get("step") != s, timeout=10)
            elif go == "done":
                after = view.wait("eldennet", "wizard", lambda b: b.get("start") is False, timeout=10)
            else:
                after = None
            out["walk"].append((step, go, answer, after))
    except (browser.BrowserError, OSError, ValueError, KeyError) as e:
        out["error"] = "%r, the frames before: %s" % (e, [f[:160] for f in view.received[-4:]] if view else None)
    finally:
        if view is not None:
            view.close()


def check_graceui_setup(r):
    d = r.during
    if "error" in d:
        return ["the browser: %s" % d["error"]]
    failures = []
    first = d.get("first") or {}
    need(first.get("step") == "notices" and first.get("start") is True and first.get("done") == [],
         "the setup at first: %s" % first, failures)
    walk = d.get("walk", [])
    need(len(walk) == len(SETUP_WALK), "%d steps walked" % len(walk), failures)
    for step, go, answer, after in walk:
        if (step, go) == ("provider", "next"):
            need(answer.get("error") == "not_now" and
                 answer.get("detail") == "Paste your key first, or skip this step.",
                 "Next with nobody to run the models: %s" % answer, failures)
        else:
            need(answer.get("ok") is True, "%s on %s: %s" % (go, step, answer), failures)
    last = (walk[-1][3] if walk else None) or {}
    # This game: one line while nothing is wrong (at the title screen here).
    need([c.get("label") for c in first.get("game", {}).get("checks", [])] == ["Everything is in place."],
         "the setup's This game: %s" % first.get("game"), failures)
    need(last.get("step") == "ready" and last.get("done") == ["notices", "status", "ready"] and
         last.get("start") is False, "the setup at its end: %s" % last, failures)
    failures += (want_grace(r, 360, eldennet=1, server=1, spaces=1, menu_open=0) +
                 want_grace(r, 840, menu_open=1, menu_page="setup") + want_grace(r, 1080, menu_open=0))
    failures += check_lines(("ELDENNET", "connect", {"ok": 1, "outcome": "connected", "path": "main", "pages": 0}),
                            ("ELDENNET", "notice", {"what": "setup", "status": 0}),
                            ("LAUNCHER", "end", {"kind": "clean"}))(r)
    need(sum(1 for e in r.events("ELDENNET", "notice") if e.get("what") == "setup") == 1, "the invitation more than once",
         failures)
    failures += any_line_kv(r, "ELDENNET", "page", {"what": "command", "name": "wizard.step", "key": "ready",
                                                    "result": "ok"})
    failures += any_line_kv(r, "ELDENNET", "setting", {"key": "setup.done", "effect": "now"})
    path = os.path.join(r.paths["appdata"], "EldenNet", "config", "settings.toml")
    try:
        with open(path, "rb") as f:
            kept = tomllib.load(f)
    except (OSError, tomllib.TOMLDecodeError) as e:
        kept = {"error": repr(e)}
    need(kept.get("setup") == {"done": True} and kept.get("schema") == 2, "settings.toml after the setup: %s" % kept,
         failures)
    return failures + en_log_is_clean(r)


case("launcher-eldennet-graceui-setup", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--stay-title", "--press-keys", SETUP_KEYS, "--grace-report", SETUP_REPORTS, frames=PAGES_FRAMES),
     program="{launcher}", needs=GRACE_NEEDS, toolchains=("clang-cl",), env=GRACE_ENV, timeout=240,
     prepare=install_eldennet("schema = 2\n", then=install_graceui, setup_done=False), during=browse_setup,
     check=check_graceui_setup,
     what="First light on a first run: the invitation once at the title, F5's menu on the setup, the flow walked in a "
          "browser with a step refused in words and three skipped, and its end kept in settings.toml")


def status_has(paths, needle, deadline):
    """Whether the fake game's status file came to hold `needle` before `deadline`."""
    while time.monotonic() < deadline:
        try:
            with open(paths["status"], encoding="utf-8", errors="replace") as f:
                if needle in f.read():
                    return True
        except OSError:
            pass
        time.sleep(0.25)
    return False


def browse_workshop(paths, out):
    port = grace_port(paths, time.monotonic() + 120)
    if port is None:
        out["error"] = "no report named the server running"
        return
    view = None
    E = "eldennet"
    recorder = lambda b: {i.get("label"): i.get("value") for i in b.get("recording", {}).get("items", [])}
    try:
        view = browser.Browser(port, timeout=10)
        out["welcome"] = view.welcome
        for topic in ("pages", "settings") + WORKSHOP_STATES:
            view.sub(E, topic)
        out["pages"] = view.wait(E, "pages", lambda b: bool(b.get("pages")), timeout=20)
        out["settings"] = view.wait(E, "settings", lambda b: "values" in b, timeout=20)
        for topic in WORKSHOP_STATES:
            out[topic] = view.wait(E, topic, lambda b: True, timeout=20)
        out["world"] = view.wait(E, "workshop.world", lambda b: bool(b.get("flags", {}).get("rows")), timeout=20)
        out["kinds"] = view.wait(E, "workshop.kinds", lambda b: bool(b.get("kinds", {}).get("rows")), timeout=20)
        view.sub(E, "workshop.events")
        out["events"] = view.state(E, "workshop.events", timeout=20)
        # Record this session, off and on again (GraceUI D256's header switch sends {"on": ...} flipped).
        out["rec_off"] = view.command(E, "recording.set", {"on": False})
        out["status_off"] = view.wait(E, "workshop.status", lambda b: b.get("recording_on") is False, timeout=10)
        out["rec_on"] = view.command(E, "recording.set", {"on": True})
        out["status_on"] = view.wait(E, "workshop.status", lambda b: b.get("recording_on") is True and
                                     recorder(b).get("Recording") == "On: started here", timeout=10)
        # Once the menu's walk is over (its last report), Developer views off: Workshop's topics cleared.
        out["walked"] = status_has(paths, "FAKEGAME grace frame=1380 ", time.monotonic() + 90)
        out["panel_off"] = view.command(E, "settings.set", {"key": "debug.panel", "value": False})
        out["cleared"] = view.wait(E, "workshop.status", lambda b: b == {}, timeout=10)
        for topic in WORKSHOP_STATES:
            out["cleared." + topic] = view.wait(E, topic, lambda b: b == {}, timeout=10)
        out["rec_refused"] = view.command(E, "recording.set", {"on": True})
        out["settings_after"] = view.wait(E, "settings", lambda b: b.get("values", {}).get("debug.panel") is False,
                                          timeout=10)
    except (browser.BrowserError, OSError, ValueError, KeyError) as e:
        out["error"] = repr(e)
    finally:
        if view is not None:
            out["received"] = list(view.received)
            view.close()


def check_workshop(r):
    d = r.during
    failures = []
    if "error" in d:
        failures.append("the browser: %s" % d["error"])
    pages = d.get("pages") or {}
    page = next((p for p in pages.get("pages", []) if p.get("id") == "tools.workshop"), {})
    need(page.get("browser_only") is True and page.get("pc_only") is True and page.get("shown_with") == "debug.panel"
         and page.get("gate") == {"words": WORKSHOP_GATE, "confirm": "Open Workshop"}
         and page.get("ribbon") == "Spoilers" and page.get("increment") == "0.2" and page.get("live") is True,
         "Workshop's page data: %s" % {k: page.get(k) for k in ("browser_only", "pc_only", "shown_with", "gate",
                                                                 "ribbon")},
         failures)
    tools = next((c for c in pages.get("categories", []) if c.get("id") == "tools"), {})
    need(tools.get("pages") == ["tools.monitor", "tools.report", "tools.workshop"] and pages.get("minor") == pages_minor(),
         "Tools' pages: %s (minor %s)" % (tools.get("pages"), pages.get("minor")), failures)
    action = (page.get("actions") or [{}])[0]
    need(action.get("command") == "recording.set" and action.get("label") == "Record this session" and
         action.get("state") == {"topic": "workshop.status", "field": "recording_on"} and
         "recording.set" in pages.get("sensitive_commands", []), "Workshop's header switch: %s" % action, failures)
    topics = {x.get("id"): x for x in pages.get("topics", [])}
    need(all(topics.get(x, {}).get("pc_only") is True for x in WORKSHOP_STATES + ("workshop.events",)),
         "Workshop's topics on this PC alone: %s" % {x: topics.get(x, {}).get("pc_only") for x in WORKSHOP_STATES},
         failures)
    blocks = [b for s in page.get("sections", []) for b in s.get("blocks", []) if "share" in b]
    need([(b.get("topic"), b.get("share")) for b in blocks] == [("workshop.unknown", {"copy": True})],
         "Workshop's Copy: %s" % blocks, failures)
    need((d.get("settings") or {}).get("values", {}).get("debug.panel") is True, "Developer views at the start: %s" %
         (d.get("settings") or {}).get("values"), failures)
    # The topics while the switch is on: the recorder from the start, the catalogue's flags unread (the title: no
    # frame), the kinds and rules loaded, nothing asked of a model yet, and events of the start in the golden form.
    status = d.get("workshop.status") or {}
    rec = {i.get("label"): i.get("value") for i in status.get("recording", {}).get("items", [])}
    need(status.get("recording_on") is True and rec.get("Recording") == "On: Record sessions was on at the start" and
         rec.get("Where") == "The recordings folder, in EldenNet's data folder", "the recorder's state: %s" % rec,
         failures)
    flags = (d.get("world") or {}).get("flags", {}).get("rows", [])
    with open(source_path("content", "eldenring", "flags", "catalog.toml"), encoding="utf-8") as f:
        seen = {x["alias"] for x in tomllib.loads(f.read())["flag"] if x.get("verified")}
    wrong = [f for f in flags if f.get("reads") != "U" or f.get("verified_here") != ("yes" if f.get("alias") in seen else "no")]
    need(flags and not wrong and any(f.get("alias") == "boss.godrick" for f in flags),
         "the world view's flags: %s of %d" % (wrong[:3], len(flags)), failures)
    kinds = (d.get("kinds") or {}).get("kinds", {}).get("rows", [])
    rules = (d.get("kinds") or {}).get("rules", {}).get("rows", [])
    need([k.get("name") for k in kinds] == kind_names() and rules and
         all(r.get("where", "").count(":") == 1 for r in rules) and
         any(k.get("name") == "Struck" and "frac_total" in k.get("fields", "") for k in kinds),
         "the kinds (%d) and rules (%d)" % (len(kinds), len(rules)), failures)
    need((d.get("workshop.exchange") or {}) == {}, "an exchange with no call: %s" % d.get("workshop.exchange"),
         failures)
    rows = (d.get("events") or {}).get("rows", [])
    need(rows and all(json.loads(x.get("line", "{}")).get("kind") == x.get("kind") for x in rows) and
         all(re.search(r"#[0-9a-fA-F]{6,}", x.get("line", "")) is None for x in rows),
         "the events stream: %s" % rows[:2], failures)
    # Record this session: off, then on, a second file of the session with its header first.
    need((d.get("rec_off") or {}).get("ok") is True and (d.get("rec_on") or {}).get("ok") is True,
         "recording.set: %s %s" % (d.get("rec_off"), d.get("rec_on")), failures)
    failures += any_line(r, "ELDENNET", "recording", open=0, why="stopped", file=1)
    failures += any_line(r, "ELDENNET", "recording", **{"from": "workshop"})
    files = en_recordings(r)
    need(len(files) == 2, "%d recordings, wanted 2: the start's and Workshop's" % len(files), failures)
    for path in files:
        with open(path, encoding="utf-8") as f:
            first = f.readline()
        need('"k":"header"' in first, "%s's first line: %s" % (os.path.basename(path), first[:80]), failures)
    # Developer views off: every watched state topic {} once, the stream cleared past a gap, recording.set refused.
    need(d.get("walked") is True and (d.get("panel_off") or {}).get("ok") is True, "the switch turned off: %s" %
         d.get("panel_off"), failures)
    for topic in WORKSHOP_STATES:
        need(d.get("cleared." + topic) == {}, "%s after the switch: %s" % (topic, d.get("cleared." + topic)), failures)
    batches = [json.loads(x) for x in d.get("received", []) if '"workshop.events"' in x]
    batches = [b for b in batches if b.get("t") == "rows"]
    last_seq = max((row.get("seq", 0) for b in batches for row in b.get("rows", [])), default=0)
    need(any(b.get("rows") == [] and b.get("from_seq", 0) > last_seq + 1 for b in batches),
         "no empty batch past the stream's rows: %s" % [(b.get("from_seq"), len(b.get("rows", []))) for b in batches],
         failures)
    need((d.get("rec_refused") or {}).get("error") == "not_now", "recording.set while off: %s" % d.get("rec_refused"),
         failures)
    failures += any_line(r, "ELDENNET", "workshop", on=1)
    failures += any_line(r, "ELDENNET", "workshop", on=0)
    path = os.path.join(r.paths["appdata"], "EldenNet", "config", "settings.toml")
    try:
        with open(path, encoding="utf-8") as f:
            written = f.read()
    except OSError:
        written = ""
    need(re.search(r"panel = false", written), "settings.toml after the switch: %r" % written, failures)
    # In game: Tools › Bug report and Settings › Developer, never Workshop (in the browser alone, D258), by its words
    # and by its id; after F5 closes the menu, its last layout's answer stands.
    failures += (want_grace(r, 660, menu_open=1, menu_page="home", shows="0000", pages="011") +
                 want_grace(r, 1160, menu_open=1, menu_page="tools.report", shows="0100", pages="011") +
                 want_grace(r, 1260, menu_open=1, menu_page="settings.developer", shows=lambda s: s[2:] == "00",
                            pages="011") +
                 want_grace(r, 1380, menu_open=0, pages="011"))
    failures += check_lines(("ELDENNET", "connect", {"ok": 1, "outcome": "connected", "path": "main", "pages": 0}),
                            ("LAUNCHER", "end", {"kind": "clean"}))(r)
    return failures + en_log_is_clean(r)


case("launcher-eldennet-graceui-workshop", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--stay-title", "--press-keys", WORKSHOP_KEYS, "--grace-report", WORKSHOP_REPORTS,
          frames=WORKSHOP_FRAMES),
     program="{launcher}", needs=GRACE_NEEDS, toolchains=("clang-cl",),
     env=dict(GRACE_ENV, FAKEGAME_SHOWS=WORKSHOP_SHOWS, FAKEGAME_PAGES=WORKSHOP_PAGES), timeout=240,
     prepare=install_eldennet(EN_PANEL, then=install_graceui), during=browse_workshop, check=check_workshop,
     what="Tools › Workshop through GraceUI: in the browser alone, shown with Developer views, gated in the owner's "
          "words, under the Spoilers ribbon; its topics filled while the switch is on (the recorder, every event, the "
          "flags, the kinds); Record this session off and on, a second file; never drawn in game, by its words and "
          "its id; and, the switch turned off, each topic cleared, the stream emptied, recording.set refused")
# GraceUI's Plain text (GraceUI › Menu; its D267, D268) on before the launch, in GraceUI's own settings file (user\
# settings.json in its folder, D179, as GraceUI's harness's settings scenarios keep it): at connect EldenNet's subtitles
# and chat box take Noto Sans Regular and SemiBold from GraceUI's folder (O134), and its log names them, three faces
# with no EB Garamond among them; GraceUI bakes its menu's own plain faces too; the F11 view is made with its own. A
# browser of the tests' own on this PC then turns Plain text off by GraceUI's own settings.set, after the report at
# 480: EldenNet notes the change for the next launch, and GraceUI's faces, uploads and atlas stay as they were
# (no face registered, nothing uploaded after warm-up: GraceUI's invariant 11).
PLAIN_REPORTS = "360,480,1500"
PLAIN_FRAMES = 1620
PLAIN_SETTINGS = 'schema = 2\ndebug = { panel = true, record_sessions = false, log_level = "debug" }\n'


def install_plain(paths):
    """GraceUI's folder, with Plain text kept on in its own settings."""
    install_graceui(paths)
    keep_plain_text(paths)


def keep_plain_text(paths):
    """Plain text kept on in GraceUI's own settings, its folder already installed."""
    user = os.path.join(paths["gamedir"], "GraceUI", "user")
    os.makedirs(user, exist_ok=True)
    with open(os.path.join(user, "settings.json"), "w", encoding="utf-8") as f:
        json.dump({"graceui_settings": 1, "values": {"ui.menu.plain_text": True}}, f)


def browse_plain(paths, out):
    port = grace_port(paths, time.monotonic() + 120)
    if port is None:
        out["error"] = "no report named the server running"
        return
    view = None
    G = "graceui"
    plain = lambda b: b.get("values", {}).get("ui.menu.plain_text")
    try:
        view = browser.Browser(port, timeout=10)
        view.sub(G, "settings")
        out["before"] = view.wait(G, "settings", lambda b: plain(b) is True, timeout=20)
        out["reported"] = status_has(paths, "FAKEGAME grace frame=480 ", time.monotonic() + 90)
        out["off"] = view.command(G, "settings.set", {"key": "ui.menu.plain_text", "value": False})
        out["after"] = view.wait(G, "settings", lambda b: plain(b) is False, timeout=10)
    except (browser.BrowserError, OSError, ValueError, KeyError) as e:
        out["error"] = repr(e)
    finally:
        if view is not None:
            view.close()


def check_graceui_plain(r):
    d = r.during
    failures = []
    if "error" in d:
        failures.append("the browser: %s" % d["error"])
    version, _ = graceui_version(r)
    failures += check_lines(("ELDENNET", "connect", {"ok": 1, "outcome": "connected", "path": "main",
                                                     "graceui": version, "view": "ready"}),
                            ("ELDENNET", "surfaces", {"state": "ready", "faces": 4, "italic": 0, "fonts": 1}),
                            ("ELDENNET", "faces", {"type": "plain", "plain_cap": 1, "files": 2,
                                                   "text": "NotoSans-Regular", "name": "NotoSans-SemiBold",
                                                   "tarnished": "NotoSans-Regular", "ui": "NotoSans-Regular"}),
                            ("LAUNCHER", "end", {"kind": "clean"}))(r)
    # GraceUI read the kept setting: its menu's own plain faces baked at warm-up (D267); EldenNet names the cap among
    # what it uses (the Installed mods page's "Plain text", D268).
    failures += want_grace(r, 360, eldennet=1, menu_plain_baked=1, faces=(3, 64),
                           caps=lambda c: "plain-text" in c.split("_"))
    # The test build's Plain text follows GraceUI's settings with the menu never opened (GraceUI 0.2.66, D273): on
    # from the kept setting, off once the browser turned it off.
    failures += want_grace(r, 360, menu_plain=1)
    failures += want_grace(r, 1500, menu_plain=0)
    need(d.get("reported") is True, "no report at 480 before the change", failures)
    need((d.get("off") or {}).get("ok") is True, "settings.set ui.menu.plain_text: %s" % d.get("off"), failures)
    need(d.get("after") is not None, "GraceUI's settings after the change: %s" % d.get("after"), failures)
    # EldenNet heard it in the display event, and keeps its faces until the next launch.
    failures += any_line(r, "ELDENNET", "plain_text", on=0, faces="plain", effect="next_launch")
    need(len(r.events("ELDENNET", "faces")) == 1, "more than one faces line: %s" % r.events("ELDENNET", "faces"),
         failures)
    # Nothing registered or uploaded for the change: GraceUI's faces, uploads and atlas as before it.
    before = next((e for e in r.events("FAKEGAME", "grace") if e.get("frame") == "480"), {})
    for key in ("faces", "faces_baked", "uploads", "atlas", "textures"):
        failures += want_grace(r, 1500, **{key: lambda v, was=before.get(key): v == was})
    return failures + en_log_is_clean(r)


case("launcher-eldennet-graceui-plain", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--stay-title", "--grace-report", PLAIN_REPORTS, frames=PLAIN_FRAMES),
     program="{launcher}", needs=GRACE_NEEDS, toolchains=("clang-cl",), env=GRACE_ENV, timeout=200,
     prepare=install_eldennet(PLAIN_SETTINGS, then=install_plain), during=browse_plain, check=check_graceui_plain,
     what="GraceUI's Plain text on before the launch, in its own settings file: EldenNet's subtitles and chat box in "
          "Noto Sans Regular and SemiBold from GraceUI's folder, named in its log, the F11 view with its own faces; "
          "Plain text turned off from a browser in the session: noted for the next launch, no face registered and "
          "nothing uploaded")
# AI › Models and servers (PAGES §4.6.2; the owner's play of the first package, 2026-12-24), at the title screen, against
# fake model servers of the tests' own on loopback (tests/pages/fake_models.py) with invented models. A models.toml beside
# the DLL names the first one for the services of the two cloud presets. A browser of the tests' own, as a player would:
# - pastes a wrong invented key on OpenRouter's row, which is only offered yet: the service is added, every job is on it
#   by itself, and once the gate allows network its list is refused, on its row and in the page's first line; then the
#   right key, which its row says is answered to with no press;
# - tries every job: a line for each of the four that are used;
# - says that models run on both sides: a second fake server, on the port LM Studio keeps, is found by itself, with the
#   model it holds loaded; it is removed, and stays away;
# - adds a server of its own by the address of one call, as such a program's page gives it, refused first for a public
#   address over http:// and for one holding a password; it is listed by itself and takes no key;
# - gives Combat and Target selector that server, which is all they need (refused first for one that is not there), then
#   Combat's model a name of the player's own (refused first for one like a path), and takes Target selector back;
# - gives every job to that server, then back; has the models run on the player's own servers alone, then in the cloud;
# - after the menu's turn, removes the server its jobs are on (they go to the service), pastes NanoGPT's key, removes
#   OpenRouter with its key (the jobs go to NanoGPT), and clears that key.
# In between GraceUI's menu opens the page (F5, Page Down) on its first row, where models run, and steps it to the
# player's own servers (←), whose card alone is there then, and back to both (→), when the cloud's is there again. Both
# keys' values must then be nowhere: no topic, log line, recording, report or file.
AI_KEYS = "3120:f5,3240:next,3400:left,3570:right,3840:f5"
# The early reports name GraceUI's server to the browser (grace_port), so that its first part ends long before the menu
# opens.
AI_REPORTS = "600,900,1200,1500,1800,2460,3060,3180,3300,3550,3780,3900"
AI_SETTINGS = 'schema = 2\ndebug = { panel = true, record_sessions = true, log_level = "debug" }\n'
AI_MODELS = ["invented-talker-small", "invented-talker-large", "invented-keeper"]
AI_OWN = "lantern-box"  # the server of the case's own: the id EldenNet makes of the name it is given
AI_OWN_NAME = "Lantern box"
AI_OWN_MODELS = ["invented-lantern-a", "invented-lantern-b"]  # what that server, which takes no key, lists
AI_FOUND = ["invented-embedding-small", "invented-found-a", "invented-found-b"]  # and the one that is found
AI_FOUND_PORT = 1234  # LM Studio's own port, one of the few EldenNet looks at on this PC
AI_JOBS = ("dialogue", "bark_pool", "decisions", "actions", "memory")
AI_JOB_NAMES = ["Dialogue", "Combat", "Target selector", "Memory"]  # those a request goes out for: Actions has none yet
AI_NAME = "My fighters"  # a name of the player's own for a job's model
AI_RUNS = {}  # a case's invented key and fake servers, by its folder


def install_ai(paths):
    """GraceUI's folder; the fake model servers, with a new invented key; models.toml beside the DLL naming the first."""
    install_graceui(paths)
    key = "fk-invented-" + os.urandom(12).hex()
    wrong = key[:24] + os.urandom(6).hex()  # a key the fake server refuses, with the same fragment as the right one
    server = fake_models.FakeModels(key, AI_MODELS, open_prefix="/own/", open_models=AI_OWN_MODELS, decided=[(0.1, "B")])
    give_up = time.monotonic() + 150  # another tree's run of this case may hold the port for its own hundred seconds
    while True:
        try:
            found = fake_models.FakeModels(key, [], open_prefix="/", open_models=AI_FOUND, loaded=[AI_FOUND[2]],
                                           port=AI_FOUND_PORT)
            break
        except OSError:
            if time.monotonic() > give_up:
                raise
            time.sleep(1)
    AI_RUNS[paths["case"]] = {"key": key, "wrong": wrong, "server": server, "found": found}
    # What the menu's report looks for (GraceUI_Test_MenuShows, at most four texts): a fragment both keys hold, which it
    # must never draw, and texts of the page's that it must: the server's name and how it and the service stand.
    paths["text_ai_shows"] = "|".join((key[12:24], AI_OWN_NAME, "Answers", "OpenRouter"))
    content = os.path.join(paths["endir"], "content", "eldenring")
    os.makedirs(content)
    with open(os.path.join(content, "models.toml"), "w") as f:
        f.write('schema = 1\n\n'
                '[preset.cloud-budget.providers.openrouter]\nname = "OpenRouter"\nflavor = "openai"\nkind = "cloud"\n'
                'base_url = "http://127.0.0.1:%d/v1"\n\n'
                '[preset.cloud-budget]\n'
                'dialogue = { provider = "openrouter", model = "invented-talker-small", '
                'fallback = "invented-talker-large" }\n'
                'memory = { provider = "openrouter", model = "invented-keeper" }\n\n'
                '[preset.cloud-nanogpt.providers.nanogpt]\nname = "NanoGPT"\nflavor = "openai"\nkind = "cloud"\n'
                'base_url = "http://127.0.0.1:%d/nano/v1"\n\n'
                '[preset.cloud-nanogpt]\n'
                'dialogue = { provider = "nanogpt", model = "invented-talker-small" }\n' % (server.port, server.port))


def grace_port(paths, deadline):
    """The port of GraceUI's server, once the fake game's report names it running with a space."""
    while time.monotonic() < deadline:
        try:
            with open(paths["status"], encoding="utf-8", errors="replace") as f:
                text = f.read()
        except OSError:
            text = ""
        for line in text.splitlines():
            m = re.search(r"^FAKEGAME grace .* server=1 port=([0-9]+) spaces=([1-9])", line)
            if m:
                return int(m.group(1))
        time.sleep(0.25)
    return None


def browse_ai(paths, out):
    run = AI_RUNS[paths["case"]]
    key = run["key"]
    port = grace_port(paths, time.monotonic() + 120)
    if port is None:
        out["error"] = "no report named the server running"
        return
    view = None
    E = "eldennet"
    rows = lambda b, side: b.get(side, {}).get("rows", [])
    row_of = lambda b, pid: next((r for side in ("services", "own") for r in rows(b, side) if r.get("id") == pid), {})
    values = lambda b: b.get("values", {})
    on = lambda b, provider, jobs=AI_JOBS: all(values(b).get("slots.%s.provider" % j) == provider for j in jobs)
    answers = lambda pid: lambda b: row_of(b, pid).get("state", "").startswith("Answers")

    def once_open(name, args, seconds):
        """A command that makes a call, asked again while the gate does not allow network yet."""
        tries, answer, give_up = 0, {}, time.monotonic() + seconds
        while time.monotonic() < give_up:
            tries += 1
            answer = view.command(E, name, args)
            if answer.get("error") != "not_now":
                break
            time.sleep(0.5)
        return answer, tries

    def pick(what, value):
        return view.command(E, "settings.set", {"key": what, "value": value})

    try:
        view = browser.Browser(port, timeout=10)
        out["welcome"] = view.welcome
        for topic in ("settings", "ai.status", "ai.where", "providers", "ai.budgets", "selftest", "ai.choices.providers",
                      "pages"):
            view.sub(E, topic)
        out["pages"] = view.wait(E, "pages", lambda b: bool(b.get("pages")))
        out["first_status"] = view.wait(E, "ai.status", lambda b: "sentence" in b)
        out["first_where"] = view.wait(E, "ai.where", lambda b: "cloud" in b)
        out["first_rows"] = view.wait(E, "providers", lambda b: len(rows(b, "services")) == 2, timeout=15)
        # A wrong key on a service that is only offered: added with it, and every job on it, in one press. Its list, asked
        # for by itself once the gate allows network (at the title, after 5 s of clean readings), is refused for it: the
        # row (D197) and the page's first line say so.
        out["set_wrong"] = view.command(E, "providers.key", {"id": "openrouter", "value": run["wrong"]})
        out["jobs_first"] = values(view.wait(E, "settings", lambda b: on(b, "openrouter"), timeout=15))
        out["refused"] = view.wait(E, "providers", lambda b: row_of(b, "openrouter").get("key") == "refused",
                                   timeout=60)
        out["refused_status"] = view.wait(E, "ai.status", lambda b: "refused its key" in b.get("sentence", ""),
                                          timeout=15)
        out["refused_choices"] = view.wait(E, "ai.choices.providers", lambda b: b.get("choices") == [], timeout=15)
        # The right key on its row: it answers, with nothing else pressed.
        out["set_key"] = view.command(E, "providers.key", {"id": "openrouter", "value": key})
        out["with_key"] = view.wait(E, "providers", answers("openrouter"), timeout=30)
        # Try every job.
        out["run"], out["run_tries"] = once_open("selftest.run", {}, 30)
        out["selftest"] = view.wait(E, "selftest", lambda b: len(b.get("checks", [])) == 4 and
                                    all(c.get("state") != "wait" for c in b["checks"]), timeout=60)
        # Both sides: the server on this PC is found by itself, asked for its models, and once removed stays away.
        out["both"] = pick("ai.where", "both")
        out["both_where"] = view.wait(E, "ai.where", lambda b: b.get("own") is True and b.get("cloud") is True, timeout=15)
        out["found"] = view.wait(E, "providers", lambda b: len(rows(b, "own")) == 1 and
                                 rows(b, "own")[0].get("state", "").startswith("Answers"), timeout=30)
        found_id = rows(out["found"], "own")[0].get("id")
        out["found_removed"] = view.command(E, "providers.remove", {"id": found_id, "confirm": True})
        out["found_gone"] = view.wait(E, "providers", lambda b: not rows(b, "own"), timeout=15)
        # A server of the case's own, through the form (D195): refused first, with words; then by the address of one
        # call, as such a program's own page gives it.
        own_url = "http://127.0.0.1:%d/own/v1" % run["server"].port
        out["own_plain"] = view.command(E, "providers.add", {"base_url": "http://192.0.2.7:1234/v1"})
        out["own_password"] = view.command(E, "providers.add", {"base_url": "https://someone:pw@models.invalid/v1"})
        out["own"] = view.command(E, "providers.add", {"base_url": own_url + "/chat/completions", "name": AI_OWN_NAME})
        out["own_added"] = view.wait(E, "providers", answers(AI_OWN), timeout=30)
        out["own_again"] = view.command(E, "providers.add", {"base_url": own_url + "/"})
        out["own_name"] = view.command(E, "providers.add", {"base_url": "http://127.0.0.1:9/v1",
                                                            "name": AI_OWN_NAME.upper()})
        # A server on this PC with no key's place takes none.
        out["own_key"] = view.command(E, "providers.key", {"id": AI_OWN, "value": key})
        out["provider_choices"] = view.wait(E, "ai.choices.providers", lambda b: len(b.get("choices", [])) == 2,
                                            timeout=15)
        # A job's provider, from the picker of those there are: one that is not there refused; the server of the case's
        # own, written at once with no model asked for. Then a name for its model, which may be any but one like a path.
        out["provider_bad"] = pick("slots.bark_pool.provider", "invented-nowhere")
        out["provider"] = pick("slots.bark_pool.provider", AI_OWN)
        out["meant_provider"] = pick("slots.decisions.provider", AI_OWN)
        out["shared"] = values(view.wait(E, "settings", lambda b: on(b, AI_OWN, ("bark_pool", "decisions")), timeout=15))
        out["shared_rows"] = view.wait(E, "providers", lambda b: "Target" in row_of(b, AI_OWN).get("jobs", ""), timeout=15)
        out["name_bad"] = pick("slots.bark_pool.model", "C:\\invented\\fighters.gguf")
        out["name"] = pick("slots.bark_pool.model", AI_NAME)
        out["meant_default"] = pick("slots.decisions.provider", "")  # the picker's Default (D199)
        out["mixed"] = values(view.wait(E, "settings", lambda b: on(b, "openrouter", ("decisions",)) and
                                        values(b).get("slots.bark_pool.model") == AI_NAME, timeout=15))
        # Every job to the server of the case's own, and back to the service.
        out["use_own"] = view.command(E, "providers.use", {"id": AI_OWN, "confirm": True})
        out["all_own"] = values(view.wait(E, "settings", lambda b: on(b, AI_OWN), timeout=15))
        out["use_cloud"] = view.command(E, "providers.use", {"id": "openrouter", "confirm": True})
        out["all_cloud"] = values(view.wait(E, "settings", lambda b: on(b, "openrouter"), timeout=15))
        # The player's own servers alone: the jobs follow; and in the cloud again, as they were there.
        out["to_own"] = pick("ai.where", "own")
        out["moved_own"] = values(view.wait(E, "settings", lambda b: on(b, AI_OWN), timeout=30))
        out["own_where"] = view.latest.get((E, "ai.where"))
        out["to_cloud"] = pick("ai.where", "cloud")
        out["moved_cloud"] = values(view.wait(E, "settings", lambda b: on(b, "openrouter"), timeout=30))
        out["to_both"] = pick("ai.where", "both")
        # Memory on the server of the case's own, for the menu's turn and for its removal.
        out["memory"] = pick("slots.memory.provider", AI_OWN)
        secrets = os.path.join(paths["appdata"], "EldenNet", "config", "secrets.toml")
        deadline = time.monotonic() + 10
        while time.monotonic() < deadline and "secrets_written" not in out:
            try:
                with open(secrets, encoding="utf-8") as f:
                    if key in f.read():
                        out["secrets_written"] = True
            except OSError:
                pass
            time.sleep(0.2)
        out["browser_done_s"] = time.monotonic()
        # The menu's turn; the browser comes back after it (GraceUI closes a view that reads nothing).
        out["received"] = list(view.received)
        view.close()
        view = None
        give_up = time.monotonic() + 150
        while time.monotonic() < give_up:
            with open(paths["status"], encoding="utf-8", errors="replace") as f:
                if re.search(r"^FAKEGAME grace frame=3780 ", f.read(), re.M):
                    break
            time.sleep(0.25)
        view = browser.Browser(port, timeout=10)
        for topic in ("settings", "ai.status", "providers", "ai.budgets"):
            view.sub(E, topic)
        view.wait(E, "providers", lambda b: len(rows(b, "own")) == 1, timeout=15)
        out["budgets"] = view.wait(E, "ai.budgets", lambda b: bool(b.get("rows")), timeout=15)
        # Remove on a row: GraceUI's server refuses it unconfirmed (D192). The server's job goes to the service.
        out["remove_unconfirmed"] = view.command(E, "providers.remove", {"id": AI_OWN})
        out["remove_own"] = view.command(E, "providers.remove", {"id": AI_OWN, "confirm": True})
        out["own_gone"] = view.wait(E, "providers", lambda b: not rows(b, "own"), timeout=15)
        out["memory_back"] = values(view.wait(E, "settings", lambda b: on(b, "openrouter"), timeout=15))
        # The other service by its key; OpenRouter, removed with its own key, leaves it every job.
        out["nano"] = view.command(E, "providers.key", {"id": "nanogpt", "value": key})
        out["nano_answers"] = view.wait(E, "providers", answers("nanogpt"), timeout=30)
        out["remove"] = view.command(E, "providers.remove", {"id": "openrouter", "confirm": True})
        out["on_nano"] = values(view.wait(E, "settings", lambda b: on(b, "nanogpt"), timeout=15))
        out["clear"] = view.command(E, "providers.key", {"id": "nanogpt", "value": ""})
        out["cleared"] = view.wait(E, "providers", lambda b: row_of(b, "nanogpt").get("key") == "", timeout=15)
        out["cleared_status"] = view.wait(E, "ai.status", lambda b: "waits for its key" in b.get("sentence", ""),
                                          timeout=15)
        time.sleep(1.5)  # T11's last write
    except (browser.BrowserError, OSError, ValueError, KeyError, IndexError) as e:
        out["error"] = repr(e)
    finally:
        if view is not None:
            out["received"] = out.get("received", []) + list(view.received)
            view.close()


def files_holding(folder, needle):
    """Every file under `folder` whose bytes hold `needle`."""
    found = []
    for root, _, names in os.walk(folder):
        for name in names:
            path = os.path.join(root, name)
            try:
                with open(path, "rb") as f:
                    if needle in f.read():
                        found.append(os.path.relpath(path, folder))
            except OSError:
                pass
    return found


def check_graceui_ai(r):
    run = AI_RUNS.pop(r.paths["case"], None)
    if run is None:
        return ["the case's fake servers were never made"]
    key, wrong = run["key"], run["wrong"]
    counts, found = run["server"].snapshot(), run["found"].snapshot()
    run["server"].close()
    run["found"].close()
    d = r.during
    failures = []
    if "error" in d:
        failures.append("the browser: %s" % d["error"])
    body = lambda name: d.get(name) or {}
    rows = lambda b, side: b.get(side, {}).get("rows", [])
    row_of = lambda b, pid: next((x for side in ("services", "own") for x in rows(b, side) if x.get("id") == pid), {})
    ok = lambda *names: [need(body(n).get("ok") is True, "%s: %s" % (n, d.get(n)), failures) for n in names]
    jobs = lambda b: {j: (b.get("slots.%s.provider" % j), b.get("slots.%s.model" % j)) for j in AI_JOBS}
    spaces = {x.get("id"): x for x in d.get("welcome", {}).get("spaces", [])}
    need(spaces.get("eldennet", {}).get("increment") == "0.4", "the welcome named %s" % sorted(spaces), failures)
    # The page as the browser view has it (GraceUI's pages topic, D169), and the page data's minor.
    models = next((pg for pg in body("pages").get("pages", []) if pg.get("id") == "ai.models"), {})
    need([x.get("id") for x in models.get("sections", [])] ==
         ["where", "cloud", "another", "own", "jobs", "try", "pools", "limits"] and
         body("pages").get("minor") == pages_minor(), "the page's sections: %s (minor %s)" %
         ([x.get("id") for x in models.get("sections", [])], body("pages").get("minor")), failures)
    # Before anything: the services EldenNet knows, each with a field for its key, and nobody to answer.
    need(body("first_status").get("sentence") == "Nobody can answer you yet: paste the key of a service below." and
         body("first_where") == {"cloud": True, "own": False}, "the first line: %s, %s" %
         (body("first_status"), body("first_where")), failures)
    need([(x.get("name"), x.get("key"), x.get("state")) for x in rows(body("first_rows"), "services")] ==
         [("OpenRouter", "", "Waits for its key"), ("NanoGPT", "", "Waits for its key")] and
         rows(body("first_rows"), "own") == [], "the first rows: %s" % body("first_rows"), failures)
    # A wrong key: the service added and every job on it at once; then refused by its list, its row and the lead saying so.
    ok("set_wrong")
    talk, keeper = ("openrouter", AI_MODELS[0]), ("openrouter", AI_MODELS[2])
    cloud = {j: keeper if j == "memory" else talk for j in AI_JOBS}
    need(jobs(body("jobs_first")) == cloud, "the jobs after the first key: %s" % jobs(body("jobs_first")), failures)
    refused = row_of(body("refused"), "openrouter")
    need(refused.get("key") == "refused" and refused.get("state") == "Refused its key" and
         refused.get("state_tone") == "rot", "the refused key's row: %s" % refused, failures)
    need(body("refused_status").get("sentence") == "OpenRouter refused its key: paste it again on its row.",
         "the lead on a refused key: %s" % body("refused_status"), failures)
    need(body("refused_choices").get("choices") == [], "a refused provider is a job's choice: %s" %
         body("refused_choices"), failures)
    ok("set_key")
    need("body" not in body("set_key"), "the key's answer holds a body: %s" % sorted(body("set_key")), failures)
    row = row_of(body("with_key"), "openrouter")
    need(row.get("key") == "set" and row.get("state_tone") == "moss" and row.get("models") == "3 models",
         "the row with the right key: %s" % row, failures)
    # Try every job: a line for each, with what is quick for it.
    need(body("run").get("ok") is True, "selftest.run: %s after %s tries" % (d.get("run"), d.get("run_tries")), failures)
    st = body("selftest")
    checks = st.get("checks", [])
    need([(c.get("label"), c.get("state")) for c in checks] == [(n, "pass") for n in AI_JOB_NAMES] and
         st.get("sentence") == "Every job gets an answer.", "Try every job: %s" % st, failures)
    if len(checks) == 4:
        need(re.match(r"^First words after [0-9.]+ s: quick enough for a conversation\.$", checks[0].get("detail", ""))
             is not None and re.match(r"^Answers in [0-9.]+ s\.$", checks[2].get("detail", "")) is not None,
             "the lines' words: %s" % [c.get("detail") for c in checks], failures)
    # Both sides: the server on this PC found, with the model it holds loaded; removed, it stays away.
    ok("both", "found_removed")
    own = (rows(body("found"), "own") or [{}])[0]
    need(own.get("name") == "LM Studio" and own.get("address") == "http://127.0.0.1:%d/v1" % AI_FOUND_PORT and
         own.get("models") == "%s loaded, 2 more" % AI_FOUND[2], "the server found: %s" % own, failures)
    # The form (D195): EldenNet's own checks, in words; then the server of the case's own, listed by itself.
    need(body("own_plain").get("error") == "invalid_value" and
         body("own_plain").get("detail", "").startswith("http:// goes only to this PC"),
         "a public address over http://: %s" % d.get("own_plain"), failures)
    need(body("own_password").get("error") == "invalid_value" and
         "no name or password" in body("own_password").get("detail", ""),
         "an address with a password: %s" % d.get("own_password"), failures)
    ok("own")
    own = rows(body("own_added"), "own")
    need(len(own) == 1 and own[0].get("id") == AI_OWN and own[0].get("name") == AI_OWN_NAME and
         own[0].get("key") == "none" and own[0].get("models") == "2 models" and
         own[0].get("address") == "http://127.0.0.1:%d/own/v1" % run["server"].port, "its row: %s" % own, failures)
    need(body("own_again").get("detail") == "%s is at that address already." % AI_OWN_NAME,
         "the same address again: %s" % d.get("own_again"), failures)
    need(body("own_name").get("detail") == "One is already called that: choose another name.",
         "the same name again: %s" % d.get("own_name"), failures)
    need(body("own_key").get("error") == "not_now" and
         body("own_key").get("detail", "").startswith("This one takes no key."),
         "a key on a row that needs none: %s" % d.get("own_key"), failures)
    # A job's provider, and a name for its model.
    need([(c.get("value"), c.get("label")) for c in body("provider_choices").get("choices", [])] ==
         [("openrouter", "OpenRouter"), (AI_OWN, AI_OWN_NAME)], "the servers' choices: %s" % body("provider_choices"),
         failures)
    need(body("provider_bad").get("error") == "invalid_value", "a server that is not there: %s" % d.get("provider_bad"),
         failures)
    need(body("name_bad").get("error") == "invalid_value", "a name like a path: %s" % d.get("name_bad"), failures)
    ok("provider", "meant_provider", "name", "meant_default")
    shared = dict(cloud, bark_pool=(AI_OWN, ""), decisions=(AI_OWN, ""))
    need(jobs(body("shared")) == shared, "two jobs given a provider alone: %s" % jobs(body("shared")), failures)
    need(row_of(body("shared_rows"), AI_OWN).get("jobs") == "Combat, Target selector", "that server's jobs: %s" %
         row_of(body("shared_rows"), AI_OWN), failures)
    need(jobs(body("mixed")) == dict(cloud, bark_pool=(AI_OWN, AI_NAME)), "the jobs shared out: %s" % jobs(body("mixed")),
         failures)
    # Every job on one, and where models run.
    ok("use_own", "use_cloud", "to_own", "to_cloud", "to_both", "memory")
    every = {j: (AI_OWN, "") for j in AI_JOBS}
    need(jobs(body("all_own")) == every, "every job on the server of the case's own: %s" % jobs(body("all_own")), failures)
    need(jobs(body("all_cloud")) == cloud, "every job on the service: %s" % jobs(body("all_cloud")), failures)
    need({p for p, _ in jobs(body("moved_own")).values()} == {AI_OWN} and
         body("own_where") == {"cloud": False, "own": True}, "the player's own servers alone: %s, %s" %
         (jobs(body("moved_own")), body("own_where")), failures)
    need(jobs(body("moved_cloud")) == cloud, "back in the cloud: %s" % jobs(body("moved_cloud")), failures)
    need(d.get("secrets_written") is True, "secrets.toml never held the key", failures)
    # The end: the server removed, its job on the service; the other service by its key alone; OpenRouter removed.
    need(body("remove_unconfirmed").get("error") == "confirm_required", "Remove unconfirmed: %s" %
         d.get("remove_unconfirmed"), failures)
    ok("remove_own", "nano", "remove", "clear")
    need({p for p, _ in jobs(body("memory_back")).values()} == {"openrouter"}, "the jobs without that server: %s" %
         jobs(body("memory_back")), failures)
    need(jobs(body("on_nano")) == {j: ("nanogpt", AI_MODELS[0]) for j in AI_JOBS}, "the jobs on the other service: %s" %
         jobs(body("on_nano")), failures)
    need(body("cleared_status").get("sentence") == "NanoGPT waits for its key: paste it on its row.",
         "the lead with the key cleared: %s" % body("cleared_status"), failures)
    need([x.get("job") for x in body("budgets").get("rows", [])] == AI_JOB_NAMES, "the limits' table: %s" %
         body("budgets").get("rows"), failures)
    # The fake servers: one list refused for the wrong key, every other keyed request with the right one; the servers on
    # this PC asked with no key.
    need(counts["refused"] == 1 and counts["unknown"] == 0 and counts["models"] >= 3 and counts["chats"] >= 1 and
         counts["json"] >= 2 and counts["decided"] == 1 and counts["open_models"] >= 1,
         "the fake server answered %s" % counts, failures)
    need(found["open_models"] >= 2 and found["open_chats"] == 0, "the server found answered %s" % found, failures)
    # In game: F5's menu on Home, then the page.
    failures += (want_grace(r, 3060, eldennet=1, server=1, spaces=1, menu_open=0) +
                 want_grace(r, 3180, menu_open=1, menu_page="home") +
                 want_grace(r, 3300, menu_open=1, menu_page="ai.models", shows="0111") +
                 want_grace(r, 3550, menu_open=1, menu_page="ai.models", shows="0110") +
                 want_grace(r, 3780, menu_open=1, menu_page="ai.models", menu_refusals=0, shows="0111") +
                 want_grace(r, 3900, menu_open=0))
    failures += check_lines(("ELDENNET", "connect", {"ok": 1, "outcome": "connected", "path": "main", "pages": 0}),
                            ("LAUNCHER", "end", {"kind": "clean"}))(r)
    for kv in ({"what": "command", "name": "providers.add", "result": "ok"},
               {"what": "command", "name": "providers.add", "result": "invalid_value"},
               {"what": "command", "name": "providers.key", "key": "openrouter", "result": "ok"},
               {"what": "command", "name": "providers.key", "key": AI_OWN, "result": "not_now"},
               {"what": "command", "name": "providers.use", "key": AI_OWN, "result": "ok"},
               {"what": "command", "name": "selftest.run", "result": "ok"},
               {"what": "command", "name": "settings.set", "key": "ai.where", "result": "ok"},
               {"what": "command", "name": "settings.set", "key": "slots.bark_pool.provider", "result": "invalid_value"},
               {"what": "command", "name": "settings.set", "key": "slots.bark_pool.model", "result": "invalid_value"},
               {"what": "command", "name": "settings.set", "key": "slots.decisions.provider", "result": "ok"},
               {"what": "command", "name": "providers.remove", "key": AI_OWN, "result": "ok"},
               {"what": "command", "name": "providers.remove", "key": "openrouter", "result": "ok"},
               {"what": "watched", "topic": "selftest"},
               {"what": "watched", "topic": "ai.where"}):
        failures += any_line_kv(r, "ELDENNET", "page", kv)
    failures += any_line_kv(r, "ELDENNET", "selftest", {"result": "passed", "jobs": "4", "jobs_passed": "4"})
    failures += any_line_kv(r, "ELDENNET", "models_list", {"result": "answered", "listed": "3", "loaded": "1"})
    failures += any_line_kv(r, "ELDENNET", "servers_found", {"result": "ok", "added": "1"})
    failures += any_line(r, "ELDENNET", "ai_write", file="secrets", ok=1)
    failures += any_line(r, "ELDENNET", "ai_write", file="providers", ok=1)
    failures += any_line_kv(r, "ELDENNET", "ai_config", {"result": "missing"})
    for what in ("add_service", "key", "jobs_preset", "where", "found", "remove", "add_own", "provider", "model",
                 "job_reset", "all_jobs", "jobs_server", "jobs_back"):
        failures += any_line_kv(r, "ELDENNET", "ai_change", {"what": what, "ok": "1"})
    # Each key is nowhere: no frame either view could have, no log or report line, no recording, no file left (the
    # removals and the clearing took the right one out of secrets.toml, which it replaced the wrong one in), and a
    # fragment both hold is drawn nowhere in the menu (shows' first bit). No address typed or found reaches a log line.
    for secret in (key, wrong):
        need(not any(secret in text for text in d.get("received", [])), "a frame to the browser holds a key", failures)
        need(not any(secret in line for line in r.lines), "a log or report line holds a key", failures)
        need(secret not in r.out and secret not in r.err, "the run's output holds a key", failures)
        for folder in (r.paths["case"], r.paths["appdata"]):
            held = files_holding(folder, secret.encode("utf-8"))
            need(not held, "files hold a key: %s" % held, failures)
    need(not any("/own/v1" in line or "192.0.2.7" in line or "models.invalid" in line for line in r.lines),
         "a log line holds an address typed in the form", failures)
    need(bool(en_recordings(r)), "no recording to look in", failures)
    path = os.path.join(r.paths["appdata"], "EldenNet", "config", "providers.toml")
    try:
        with open(path, encoding="utf-8") as f:
            written = f.read()
    except OSError:
        written = ""
    need(re.search(r"""preset = ["']cloud-nanogpt["']""", written) and re.search(r"""where = ["']both["']""", written) and
         "openrouter" not in written and AI_OWN not in written, "providers.toml after the pages: %r" % written, failures)
    return failures + en_log_is_clean(r)


# The first conversation (S11.3, part C; WHY§364) on the fake game, end to end: the test persona bound to the fake
# game's invented row 81100 through the tests' overrides folder (tests/scenarios/talk/overrides), in the tests' realm
# (ELDENNET_TEST_REALM, which only the probe build takes); a calm world (--calm); a local model server of the tests' own
# (tests/pages/fake_models.py, on its keyless path) with a scripted reply; B pressed (the talk key, O153), a line typed
# and sent, the reply shown in the lower third and committed, Esc. Invented words throughout.
TALK_REPLY = ["Evening, traveller. ", "The lamp burns low tonight, ", "but it still burns."]
TALK_TYPED = "Good evening"
TALK_KEYS = "1500:b,1700:return,2400:escape"
TALK_REPORTS = "1440,1530,1680,1760,1800,1840,1880,1920,2460"
# The lower third's text on the frame (960 by 540, a content scale of 0.5): the page panel, bottom centre, its block's
# bottom at 0.80 H; the text's ink, #E8E2D0.
# The glyphs are anti-aliased (GraceUI's EB Garamond at 15 px): the probes take a pixel within 72 of the ink in each
# channel, which the fake game's ground (16, 40, 32) and the box's are far from.
TALK_PAGE_PROBE = "144,362,816,432,232,226,208,72"
# The box's input row (proposal 0012 §3.1: 0.46 W, attached to the bottom edge, 147 px tall at this scale; its input
# from 106 to 127 px below its top): the typed line's ink, or the placeholder's muted words, which are within 72 too.
TALK_BOX_PROBE = "262,499,698,521,232,226,208,72"
TALK_SETTINGS = 'schema = 2\ndebug = { panel = false, record_sessions = false, log_level = "debug" }\n'
TALK_RUNS = {}


def install_talk(paths):
    """GraceUI's folder; the fake model server with its scripted reply; providers.toml naming its keyless path as a
    provider on this PC for the dialogue slot; the tests' overrides folder."""
    install_graceui(paths)
    server = fake_models.FakeModels("fk-invented-" + os.urandom(12).hex(), [], open_prefix="/own/",
                                    open_models=["invented-lantern-a"], scripted=[TALK_REPLY])
    TALK_RUNS[paths["case"]] = server
    cfg = os.path.join(paths["appdata"], "EldenNet", "config")
    with open(os.path.join(cfg, "providers.toml"), "w") as f:
        f.write('schema = 1\npreset = "custom"\n\n[[provider]]\nid = "lantern-box"\nflavor = "openai"\n'
                'kind = "local"\nbase_url = "http://127.0.0.1:%d/own/v1"\n\n'
                '[slots.dialogue]\nprovider = "lantern-box"\nmodel = "invented-lantern-a"\n' % server.port)
    here = os.path.dirname(os.path.abspath(__file__))
    shutil.copytree(os.path.join(here, "..", "scenarios", "talk", "overrides"),
                    os.path.join(paths["appdata"], "EldenNet", "overrides"))


def install_overrides(paths):
    here = os.path.dirname(os.path.abspath(__file__))
    shutil.copytree(os.path.join(here, "..", "scenarios", "talk", "overrides"),
                    os.path.join(paths["appdata"], "EldenNet", "overrides"))


def check_talk(r, rows=1, files=None, later=0, replies=1):
    """The first conversation. `rows`: the game rows its own persona is bound to (none for a companion with no body);
    `files`: the overrides folder's; `later`: how many frames after the first case's its keys are pressed; `replies`: how
    many scripted lines the model server gives by its end."""
    server = TALK_RUNS.pop(r.paths["case"], None)
    counts = server.snapshot() if server is not None else {}
    if server is not None:
        server.close()
    failures = []
    version, _ = graceui_version(r)
    # GraceUI's own faces as EldenNet's: EB Garamond and Noto Sans and, where GraceUI's folder has it (0.2.36, D241),
    # EB Garamond Italic for the Tarnished's lines; Noto Sans SemiBold for the box's names (proposal 0012 §3.2).
    italic = tuple(int(n) for n in version.split(".")) >= (0, 2, 36)
    # Plain text off (GraceUI's default): the serif's type (O134), its faces named in the log.
    failures += check_lines(("ELDENNET", "connect", {"ok": 1, "outcome": "connected", "path": "main", "graceui": version}),
                            ("ELDENNET", "surfaces", {"state": "ready", "faces": 4 if italic else 3,
                                                      "italic": int(italic), "talk": "bound", "chord": "asked",
                                                      "wake": 1}),
                            ("ELDENNET", "faces", {"type": "serif", "text": "EBGaramond-Regular",
                                                   "name": "EBGaramond-Regular", "ui": "NotoSans-Regular",
                                                   "tarnished": "EBGaramond-Italic" if italic else
                                                   "EBGaramond-Regular"}),
                            ("ELDENNET", "realm", {"asked": "eval", "accepted": 1}),
                            ("ELDENNET", "content", {"overrides": 1, "files": files or (1 if rows else 3), "realm": "eval"}),
                            ("ELDENNET", "content_load", {"ok": 1, "personas": 1 + shipped_characters(),
                                                          "bound": rows + shipped_rows()}),
                            ("LAUNCHER", "end", {"kind": "clean"}))(r)
    failures += any_line(r, "ELDENNET", "net", dialogue=1)
    # B: GraceUI's hotkey, the box opened by the core, its first frame submitted, input held with the holder's events.
    failures += any_line(r, "ELDENNET", "chat", what="open_key", via="talk_key")
    opened = [e for e in r.events("ELDENNET", "chat") if e.get("what") == "opened"]
    keys = [e for e in r.events("FAKEGAME", "key_down") if e.get("key") == "0x42"]
    need(opened and keys, "no box opened (%d) or no B pressed (%d)" % (len(opened), len(keys)), failures)
    if opened and keys:
        latency = int(opened[0]["submitted_ms"]) - int(keys[0]["qpc_ms"])
        print("talk key to the box's first submitted frame: %d ms (T6's part %s ms)" % (latency, opened[0].get("ms")))
        need(0 <= latency <= 50, "the box's first frame %d ms after the talk key (NPC 5.1: 50 ms)" % latency, failures)
    failures += want_grace(r, 1440 + later, holder=0)
    failures += want_grace(r, 1530 + later, holder=2, refused=0)
    # The line typed and sent, the talk key's own character never in it; the request to the model and its reply.
    failures += want(r, "ELDENNET", "chat", which="first", what="submit", chars=str(len(TALK_TYPED)))
    failures += want_grace(r, 1680 + later, holder=2, probe=0)
    # The typed line in the box's input row, in place of the placeholder that stood there at 1530 (the line empty).
    before = next((e for e in r.events("FAKEGAME", "grace") if e.get("frame") == str(1530 + later)), {})
    failures += want_grace(r, 1680 + later, probe2=lambda v: int(v) > 0 and v != before.get("probe2"))
    failures += any_line(r, "ELDENNET", "commit", kind="player_said", chars=len(TALK_TYPED))
    need(counts.get("open_chats", 0) >= 1 and counts.get("scripted", 0) == replies,
         "the model server answered %s" % counts, failures)
    need(counts.get("stops", 0) >= 1, "the dialogue's request carried no stop sequences: %s" % counts, failures)
    # The reply's first page on the frame, in the lower third, acknowledged on its first frame and committed on display.
    failures += any_line(r, "ELDENNET", "chat", what="page_shown", index=0)
    failures += any_line(r, "ELDENNET", "commit", kind="npc_said", page=0)
    page_frames = [e for e in r.events("FAKEGAME", "grace") if e.get("probe") not in (None, "0")
                   and 1760 + later <= int(e.get("frame", "0")) <= 1920 + later]
    need(page_frames, "the lower third's text on no frame from %d to %d: %s" % (1760 + later, 1920 + later,
         [(e.get("frame"), e.get("panels"), e.get("shown"), e.get("submitted"), e.get("refused"), e.get("probe"),
           e.get("probe2")) for e in r.events("FAKEGAME", "grace")]), failures)
    # Esc: the box closed with its reason, input given back.
    failures += any_line(r, "ELDENNET", "chat", what="close", reason="escape")
    failures += want_grace(r, 2460 + later, holder=0)
    failures += en_log_is_clean(r)
    # No chat text in the log: neither the typed line nor the reply's words.
    text = "\n".join(l for l in r.lines if l.startswith("ELDENNET "))
    for words in [TALK_TYPED] + [p.strip() for p in TALK_REPLY]:
        need(words.split()[0] not in text.split(), "the log holds chat text: %s" % words.split()[0], failures)
    return failures


# Pause AI for this session (D15; S11.4.a), the DLL's side without the pages: the tests' switch ELDENNET_TEST_PAUSE=on,
# which the probe build alone takes, pauses AI from the start, and the first conversation's set-up then sends nothing.
# The ladder stays at L2 though the model is ready, the talk key reaches EldenNet and opens no box, and the fake model
# server is asked nothing at all, neither a chat nor a model list.
PAUSED_KEYS = "1500:b,1700:return"


def check_talk_paused(r):
    server = TALK_RUNS.pop(r.paths["case"], None)
    counts = server.snapshot() if server is not None else {}
    if server is not None:
        server.close()
    failures = check_lines(("ELDENNET", "connect", {"ok": 1, "outcome": "connected", "path": "main"}),
                           ("ELDENNET", "surfaces", {"state": "ready", "talk": "bound"}),
                           ("ELDENNET", "realm", {"asked": "eval", "accepted": 1}),
                           ("ELDENNET", "content_load", {"ok": 1, "personas": 1 + shipped_characters(),
                                                         "bound": 1 + shipped_rows()}),
                           ("LAUNCHER", "end", {"kind": "clean"}))(r)
    failures += any_line(r, "ELDENNET", "ai_pause", asked="test", accepted=1)
    failures += any_line(r, "ELDENNET", "ai_pause", on=1, changed=1)
    failures += any_line(r, "ELDENNET", "net", dialogue=1)  # the model is ready: the pause alone holds the ladder
    failures += any_line(r, "ELDENNET", "change", what="level", to="L2")
    levels = [e.get("to") for e in r.events("ELDENNET", "change") if e.get("what") == "level"]
    need("L3" not in levels and "L4" not in levels, "the ladder climbed while AI was paused: %s" % levels, failures)
    failures += any_line(r, "ELDENNET", "chat", what="open_key", via="talk_key")
    for what in ("opened", "submit"):
        need(not [e for e in r.events("ELDENNET", "chat") if e.get("what") == what],
             "a chat %s line while AI was paused" % what, failures)
    need(not r.events("ELDENNET", "commit"), "a commit while AI was paused", failures)
    need(not [e for e in r.events("ELDENNET", "llm") if e.get("what") == "submit"],
         "a request submitted while AI was paused", failures)
    need(server is not None and sum(counts.values()) == 0, "the model server was asked: %s" % counts, failures)
    return failures + en_log_is_clean(r)


case("launcher-eldennet-graceui-talk-paused", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--press-keys", PAUSED_KEYS, "--type-at", "1560:" + TALK_TYPED, frames=2100),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval", ELDENNET_TEST_PAUSE="on"), timeout=240,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_talk), check=check_talk_paused,
     what="Pause AI from the start (the tests' switch, a probe build's alone): the first conversation's set-up with "
          "the model ready, the ladder held at L2, the talk key opening no box, and the local model server asked "
          "nothing")


# Pause AI for this session from the pages (D15; GraceUI D252; S11.4.a), at the title screen, against a local model
# server of the tests' own on this PC that takes no key (providers.toml names its path for the dialogue slot). A browser
# of the tests' own reads the page data's quick switch (Pause AI, its state status.ai_paused, living on Home) and the
# live pages, sends the switch's command, ai.pause {"on": true}, as GraceUI's quick switches do, and sees
# status.ai_paused flip and Home's How it stands say so; the self-test and the model list are refused in en-proto's words,
# and the model server is asked nothing. Then ai.pause {"on": false}: the state flips back, and a model list, once the
# gate allows network, reaches the server and joins the calls' record as a model list's row. Last, Home's header switch
# (GraceUI D256), read from the page data: its command sent as GraceUI sends it, {"on": ...} flipped from what
# status.ai_paused says, on and then off, and status.ai_paused follows each time.
PAUSE_REPORTS = "300,600,900,1200,1800"
PAUSE_FRAMES = 2400
PAUSE_RUNS = {}
PAUSE_SELFTEST = "AI is paused for this session, so the self-test sends nothing. Turn Pause AI off to run it."
PAUSE_LIST = ("AI is paused for this session, so no provider is asked for its models. Turn Pause AI off to list "
              "them.")


def install_pause(paths):
    """GraceUI's folder; a local model server of the tests' own that takes no key; providers.toml naming it."""
    install_graceui(paths)
    server = fake_models.FakeModels("fk-invented-" + os.urandom(12).hex(), [], open_prefix="/own/",
                                    open_models=["invented-lantern-a"])
    PAUSE_RUNS[paths["case"]] = server
    cfg = os.path.join(paths["appdata"], "EldenNet", "config")
    with open(os.path.join(cfg, "providers.toml"), "w") as f:
        f.write('schema = 1\npreset = "custom"\n\n[[provider]]\nid = "lantern-box"\nflavor = "openai"\n'
                'kind = "local"\nbase_url = "http://127.0.0.1:%d/own/v1"\n\n'
                '[slots.dialogue]\nprovider = "lantern-box"\nmodel = "invented-lantern-a"\n' % server.port)


def browse_pause(paths, out):
    server = PAUSE_RUNS[paths["case"]]
    port = grace_port(paths, time.monotonic() + 120)
    if port is None:
        out["error"] = "no report named the server running"
        return
    view = None
    E = "eldennet"
    paused = lambda b: b.get("ai_paused")
    try:
        view = browser.Browser(port, timeout=10)
        for topic in ("pages", "status", "ai.status", "payloads", "usage"):
            view.sub(E, topic)
        out["pages"] = view.wait(E, "pages", lambda b: bool(b.get("pages")))
        out["before"] = view.wait(E, "status", lambda b: paused(b) is False and "title screen" in b.get("sentence", ""),
                                  timeout=30)
        out["asked_before"] = server.snapshot()
        out["calls_before"] = view.wait(E, "payloads", lambda b: "rows" in b, timeout=15)
        out["on"] = view.command(E, "ai.pause", {"on": True})
        out["paused"] = view.wait(E, "status", lambda b: paused(b) is True, timeout=15)
        out["lead"] = view.wait(E, "ai.status", lambda b: b.get("sentence", "").startswith("AI is paused"), timeout=15)
        out["selftest"] = view.command(E, "selftest.run", {})
        out["list"] = view.command(E, "models.list", {})
        time.sleep(1.0)  # what a refused call would have sent by now
        out["asked_paused"] = server.snapshot()
        out["calls_paused"] = view.latest.get((E, "payloads"))
        out["off"] = view.command(E, "ai.pause", {"on": False})
        out["resumed"] = view.wait(E, "status", lambda b: paused(b) is False, timeout=15)
        tries, answer, give_up = 0, {}, time.monotonic() + 60
        while time.monotonic() < give_up:
            tries += 1
            answer = view.command(E, "models.list", {})
            if answer.get("error") != "not_now":
                break
            time.sleep(0.5)
        out["list_after"], out["list_tries"] = answer, tries
        out["calls_after"] = view.wait(E, "payloads", lambda b: any(
            r.get("call") == "model list" and r.get("ended") != "waiting" for r in b.get("rows", [])), timeout=30)
        out["asked_after"] = server.snapshot()
        # Home's header switch: its command and state from the page data, its press as GraceUI makes it.
        home = next((pg for pg in out["pages"].get("pages", []) if pg.get("id") == "home"), {})
        switch = next((a for a in home.get("actions", []) if a.get("state")), {})
        out["header"] = switch
        topic, field = switch["state"]["topic"], switch["state"]["field"]
        for step in ("header_on", "header_off"):
            now = (view.latest.get((E, topic)) or {}).get(field)
            out[step] = view.command(E, switch["command"], {"on": not now})
            out[step + "_state"] = view.wait(E, topic, lambda b, want=not now: b.get(field) is want, timeout=15)
    except (browser.BrowserError, OSError, ValueError, KeyError) as e:
        out["error"] = repr(e)
    finally:
        if view is not None:
            out["received"] = list(view.received)
            view.close()


def check_graceui_pause(r):
    server = PAUSE_RUNS.pop(r.paths["case"], None)
    if server is not None:
        server.close()
    d = r.during
    failures = []
    if "error" in d:
        failures.append("the browser: %s" % d["error"])
    pages = d.get("pages") or {}
    need(pages.get("quick") == [{"id": "pause", "label": "Pause AI for this session", "command": "ai.pause",
                                 "state": {"topic": "status", "field": "ai_paused"}, "home": "home"}],
         "the quick switches: %s" % pages.get("quick"), failures)
    need([pg.get("id") for pg in pages.get("pages", []) if pg.get("live")] ==
         ["home", "system.performance", "system.traces", "ai.payloads", "characters.journey",
          "characters.named", "history.events", "history.conversations", "history.memories",
          "history.world", "encyclopedia", "tools.monitor", "tools.workshop"],
         "the live pages: %s" % [pg.get("id") for pg in pages.get("pages", []) if pg.get("live")], failures)
    need("ai.pause" not in pages.get("sensitive_commands", []), "ai.pause is sensitive", failures)
    stands = lambda name: (d.get(name) or {}).get("sentence", "")
    at_title = "At the title screen: EldenNet waits until a character is loaded."
    need(stands("before") == at_title, "How it stands before: %s" % stands("before"), failures)
    need(d.get("on", {}).get("ok") is True, "ai.pause on: %s" % d.get("on"), failures)
    need(stands("paused") == at_title + " AI is paused for this session.",
         "How it stands while paused: %s" % stands("paused"), failures)
    need((d.get("selftest") or {}).get("error") == "not_now" and (d.get("selftest") or {}).get("detail") ==
         PAUSE_SELFTEST, "selftest.run while paused: %s" % d.get("selftest"), failures)
    need((d.get("list") or {}).get("error") == "not_now" and (d.get("list") or {}).get("detail") == PAUSE_LIST,
         "models.list while paused: %s" % d.get("list"), failures)
    asked, before = d.get("asked_paused") or {}, d.get("asked_before") or {}
    need(asked and asked == before, "the model server was asked while paused: %s, then %s" % (before, asked),
         failures)
    ids = lambda b: [x.get("id") for x in (b or {}).get("rows", [])]
    need(ids(d.get("calls_paused")) == ids(d.get("calls_before")),
         "a call recorded while paused: %s" % d.get("calls_paused"), failures)
    need(d.get("off", {}).get("ok") is True, "ai.pause off: %s" % d.get("off"), failures)
    need(stands("resumed") == at_title, "How it stands after: %s" % stands("resumed"), failures)
    need((d.get("list_after") or {}).get("ok") is True, "models.list after: %s after %s tries" %
         (d.get("list_after"), d.get("list_tries")), failures)
    need((d.get("asked_after") or {}).get("open_models", 0) >= 1, "the model server after: %s" % d.get("asked_after"),
         failures)
    # Home's header switch (GraceUI D256, eldennet-changes §82): Pause AI, the quick switch's command and state; on by
    # its press, then off, status.ai_paused following.
    need(d.get("header") == {"id": "pause", "label": "Pause AI", "command": "ai.pause", "tone": "secondary",
                             "state": {"topic": "status", "field": "ai_paused"}}, "Home's header switch: %s" %
         d.get("header"), failures)
    for step, want in (("header_on", True), ("header_off", False)):
        need((d.get(step) or {}).get("ok") is True and (d.get(step + "_state") or {}).get("ai_paused") is want,
             "the header switch's %s: %s, then %s" % (step, d.get(step), (d.get(step + "_state") or {}).get(
                 "ai_paused")), failures)
    rows = (d.get("calls_after") or {}).get("rows", [])
    need(any(x.get("call") == "model list" and x.get("model") == "lantern-box" and
             x.get("ended") == "answered" for x in rows), "the calls after: %s" % rows, failures)
    # PV4 and PV2: no frame of the calls or the usage holds the server's address.
    for text in d.get("received", []):
        frame = json.loads(text)
        if frame.get("topic") in ("payloads", "usage"):
            need("127.0.0.1" not in text and "/own/" not in text, "a %s frame holds the address" % frame.get("topic"),
                 failures)
    for word in ("on", "off"):
        failures += any_line_kv(r, "ELDENNET", "page", {"what": "command", "name": "ai.pause", "key": word,
                                                        "result": "ok"})
    failures += any_line_kv(r, "ELDENNET", "page", {"what": "command", "name": "selftest.run", "result": "not_now"})
    failures += any_line(r, "ELDENNET", "ai_pause", on=1, changed=1)
    failures += any_line(r, "ELDENNET", "ai_pause", on=0, changed=1)
    # Both switches' commands, two of each word: the quick switch's and the header switch's.
    for word in ("on", "off"):
        sent = [e for e in r.events("ELDENNET", "page") if e.get("name") == "ai.pause" and e.get("key") == word]
        need(len(sent) == 2 and all(e.get("result") == "ok" for e in sent), "ai.pause %s: %s" % (word, sent), failures)
    failures += check_lines(("ELDENNET", "connect", {"ok": 1, "outcome": "connected", "path": "main"}),
                            ("LAUNCHER", "end", {"kind": "clean"}))(r)
    return failures + en_log_is_clean(r)


case("launcher-eldennet-graceui-pause", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--stay-title", "--grace-report", PAUSE_REPORTS, frames=PAUSE_FRAMES),
     program="{launcher}", needs=GRACE_NEEDS, toolchains=("clang-cl",), env=GRACE_ENV, timeout=240,
     prepare=install_eldennet(TALK_SETTINGS, then=install_pause), during=browse_pause, check=check_graceui_pause,
     what="Pause AI for this session from a browser, by the quick switch's command (GraceUI D252): status.ai_paused "
          "and Home's How it stands flip, the self-test and the model list are refused in en-proto's words and the "
          "local model server is asked nothing; resumed, the state flips back and a model list reaches the server "
          "and the calls' record; then on and off by Home's header switch (D256), status.ai_paused following")


# The config folder's files edited by hand while the game runs (ARCH §11.6, S15.1.f), on the pause case's set-up. The case
# saves settings.toml and providers.toml as a player's editor would, and a browser of the tests' own sees each edit on the
# pages within seconds: a good one shown; one with a mistake in it said in words, with what EldenNet had still in use and
# a change from the pages refused; one mended, taken. Last, a change from the pages goes into the file beside the
# player's own lines and their comment.
CONFIG_REPORTS = "300,600,900,1200,1800,2400"
CONFIG_FRAMES = 3000
CONFIG_NOTE = "# An invented note of the player's own."
CONFIG_KEPT = "Your settings file has a problem, so EldenNet keeps the settings it had."
CONFIG_AI_KEPT = "Your providers file has a problem, so EldenNet keeps the providers it had."


def browse_by_hand(paths, out):
    port = grace_port(paths, time.monotonic() + 120)
    if port is None:
        out["error"] = "no report named the server running"
        return
    folder = os.path.join(paths["appdata"], "EldenNet", "config")
    with open(os.path.join(folder, "providers.toml"), encoding="utf-8") as f:
        providers = f.read()
    view = None
    E = "eldennet"

    def save(name, text):
        with open(os.path.join(folder, name), "w", encoding="utf-8", newline="\n") as f:
            f.write(text)

    settings = lambda rows: TALK_SETTINGS + "%s\n[setup]\ndone = true\n[chat]\nrows = %d\n[features]\ncallout = false\n" % (
        CONFIG_NOTE, rows)
    labels = lambda b: [c.get("label") for c in b.get("checks", [])]
    shows = lambda key, value: lambda b: b.get("values", {}).get(key) == value
    try:
        view = browser.Browser(port, timeout=10)
        for topic in ("status", "errors", "settings"):
            view.sub(E, topic)
        out["first"] = view.wait(E, "settings", shows("slots.dialogue.model", "invented-lantern-a"), timeout=30)["values"]
        save("settings.toml", settings(9))
        out["edited"] = view.wait(E, "settings", shows("chat.rows", 9), timeout=20)["values"]
        save("settings.toml", settings(900))
        out["refused"] = labels(view.wait(E, "errors", lambda b: CONFIG_KEPT in labels(b), timeout=20))
        out["not_now"] = view.command(E, "settings.set", {"key": "chat.rows", "value": 4})
        out["held"] = dict((view.latest.get((E, "settings")) or {}).get("values", {}))
        save("settings.toml", settings(10))
        out["mended"] = view.wait(E, "settings", shows("chat.rows", 10), timeout=20)["values"]
        out["mended_errors"] = labels(view.wait(E, "errors", lambda b: CONFIG_KEPT not in labels(b), timeout=20))
        other = providers.replace('model = "invented-lantern-a"', 'model = "invented-lantern-b"')
        save("providers.toml", other)
        out["model"] = view.wait(E, "settings", shows("slots.dialogue.model", "invented-lantern-b"), timeout=20)["values"]
        save("providers.toml", other.replace("http://", "ftp://"))
        out["ai_refused"] = labels(view.wait(E, "errors", lambda b: CONFIG_AI_KEPT in labels(b), timeout=20))
        save("providers.toml", other)
        out["ai_mended"] = labels(view.wait(E, "errors", lambda b: CONFIG_AI_KEPT not in labels(b), timeout=20))
        out["set"] = view.command(E, "settings.set", {"key": "journey.pictures", "value": 120})
        view.wait(E, "settings", shows("journey.pictures", 120), timeout=20)
        until = time.monotonic() + 4.0  # the pages' change written, and that write read again: nothing comes of it
        while time.monotonic() < until:
            try:
                view.frame(max(0.1, until - time.monotonic()))
            except browser.BrowserError as e:
                if "timed out" not in str(e):
                    raise
        out["after"] = dict((view.latest.get((E, "settings")) or {}).get("values", {}))
        out["errors_after"] = labels(view.latest.get((E, "errors")) or {})
        with open(os.path.join(folder, "settings.toml"), encoding="utf-8") as f:
            out["file"] = f.read()
    except (browser.BrowserError, OSError, ValueError, KeyError) as e:
        out["error"] = repr(e)
    finally:
        if view is not None:
            view.close()


def check_graceui_by_hand(r):
    server = PAUSE_RUNS.pop(r.paths["case"], None)
    if server is not None:
        server.close()
    d = r.during
    if "error" in d:
        return ["the browser: %s" % d["error"]]
    failures = []
    got = lambda part, *keys: {k: d.get(part, {}).get(k) for k in keys}
    need(got("first", "chat.rows", "features.callout") == {"chat.rows": 6, "features.callout": True},
         "the settings at first: %s" % got("first", "chat.rows", "features.callout"), failures)
    need(d["edited"].get("features.callout") is False, "the second key of an edit: %s" % d["edited"], failures)
    need(d["not_now"].get("error") == "not_now", "a page's change while the file is refused: %s" % d["not_now"], failures)
    need(got("held", "chat.rows", "features.callout") == {"chat.rows": 9, "features.callout": False},
         "the settings held while refused: %s" % got("held", "chat.rows", "features.callout"), failures)
    need(d["set"].get("ok") is True, "a page's change after: %s" % d["set"], failures)
    need(got("after", "chat.rows", "journey.pictures", "slots.dialogue.model") ==
         {"chat.rows": 10, "journey.pictures": 120, "slots.dialogue.model": "invented-lantern-b"},
         "the settings at the end: %s" % got("after", "chat.rows", "journey.pictures", "slots.dialogue.model"), failures)
    need(CONFIG_KEPT not in d["errors_after"] and CONFIG_AI_KEPT not in d["errors_after"],
         "a problem left at the end: %s" % d["errors_after"], failures)
    try:
        kept = tomllib.loads(d["file"])
    except tomllib.TOMLDecodeError as e:
        kept = {"error": repr(e)}
    need(CONFIG_NOTE in d["file"] and kept.get("chat") == {"rows": 10} and kept.get("features") == {"callout": False} and
         kept.get("journey") == {"pictures": 120}, "settings.toml at the end: %s" % kept, failures)
    for event, kv in (("setting", {"key": "chat.rows", "effect": "now", "by": "hand"}),
                      ("setting", {"key": "features.callout", "effect": "next_step", "by": "hand"}),
                      ("settings_again", {"refused": 0, "taken": 2}), ("settings_again", {"refused": 1, "taken": 0}),
                      ("settings_again", {"refused": 0, "taken": 1}), ("ai_again", {"result": "ready"}),
                      ("ai_again", {"result": "refused", "in_use": 1}), ("ai_again", {"result": "taken_back"})):
        failures += any_line_kv(r, "ELDENNET", event, kv)
    failures += check_lines(("LAUNCHER", "end", {"kind": "clean"}))(r)
    # The pages' own write is no hand edit: nothing is taken from it.
    need(not any(e.get("key") == "journey.pictures" and e.get("by") == "hand" for e in r.events("ELDENNET", "setting")),
         "the pages' own change taken as a hand edit", failures)
    return failures + en_log_is_clean(r)


case("launcher-eldennet-graceui-by-hand", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--stay-title", "--grace-report", CONFIG_REPORTS, frames=CONFIG_FRAMES),
     program="{launcher}", needs=GRACE_NEEDS, toolchains=("clang-cl",), env=GRACE_ENV, timeout=240,
     prepare=install_eldennet(TALK_SETTINGS, then=install_pause), during=browse_by_hand, check=check_graceui_by_hand,
     what="settings.toml and providers.toml edited by hand while the game runs: each good edit on the pages within "
          "seconds, a mistake said in words with the last good one still in use, a mended one taken, and a page's own "
          "change written beside the player's lines")


# AI › Payloads after a conversation's reply (PAGES §4.6.2; S11.4.a, S13.2.k, O239): the first conversation's run (above),
# with a browser of the tests' own on GraceUI's server reading `payloads` and `usage` once the reply is shown: a line for
# the reply (Conversation, a reply, the persona as shown, the model, its first words and its time in all, the tokens the
# server reported, shown), and no frame of either topic holding the line typed, the persona's prompt words or the
# server's address (PV4, PV2); then that line opened: the call's payload, the line typed and the persona's words in what
# was sent, the reply as the server wrote it in what came back, and the address nowhere (PV2, O183).
TALK_CALLS_REPORTS = "600,900," + TALK_REPORTS
TALK_PROMPT_BIT = "Patient and dry"  # the test persona's personality: in its prompt, never on a page


# The model calls' two files beside the log (O240; en-shell's callfiles.hpp): each entry a header, the PC's date and time,
# and one JSON object.
CALL_FILES = ("requests.log", "requests.1.log", "replies.log", "replies.1.log")
CALLS_LEFT = "An entry the last run left.\n"


def call_file(paths, name):
    return os.path.join(paths["appdata"], "EldenNet", "logs", name)


def call_text(paths, name):
    """One of the files as it stands; empty when it is not there."""
    try:
        with open(call_file(paths, name), encoding="utf-8", newline="") as f:
            return f.read()
    except FileNotFoundError:
        return ""


def leave_calls(paths, *names):
    os.makedirs(os.path.dirname(call_file(paths, "")), exist_ok=True)
    for name in names:
        with open(call_file(paths, name), "w", encoding="utf-8") as f:
            f.write(CALLS_LEFT)


def call_entries(text):
    """The entries of one of the files, by the reader we use on them (tools/calls): whole, or it raises."""
    where = pathlib.Path(__file__).resolve().parents[2] / "tools" / "calls" / "calls.py"
    spec = importlib.util.spec_from_file_location("eldennet_calls", where)
    reader = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(reader)
    found, bad = reader.entries(text)
    if bad:
        raise ValueError("%d entries that can't be read" % bad)
    return [{k: v for k, v in e.items() if k != "when"} for e in found]


def install_talk_calls(paths):
    leave_calls(paths, "requests.log", "replies.log")
    install_talk(paths)


def browse_talk_calls(paths, out):
    port = grace_port(paths, time.monotonic() + 120)
    if port is None:
        out["error"] = "no report named the server running"
        return
    view = None
    E = "eldennet"
    reply = lambda b: next((x for x in b.get("rows", []) if x.get("call") == "reply"), None)
    try:
        view = browser.Browser(port, timeout=10)
        for topic in ("payloads", "usage"):
            view.sub(E, topic)
        out["calls"] = view.wait(E, "payloads", lambda b: (reply(b) or {}).get("ended") == "shown" and
                                 "total" in (reply(b) or {}), timeout=150)
        opened = "payload/" + reply(out["calls"])["id"]
        view.sub(E, opened)
        out["opened"] = view.wait(E, opened, lambda b: "Ended: Answered." in json.dumps(b), timeout=15)
        # The usage once a second (it may lag the row): the reply's reported tokens counted.
        out["usage"] = view.wait(E, "usage", lambda b: any(
            t.get("label") == "Tokens in" and t.get("value") != "0" for t in b.get("tiles", [])), timeout=15)
    except (browser.BrowserError, OSError, ValueError, KeyError) as e:
        out["error"] = repr(e)
    finally:
        if view is not None:
            out["received"] = list(view.received)
            view.close()


def check_talk_calls(r):
    failures = check_talk(r)  # the first conversation as its own case checks it; its server closed
    d = r.during
    if "error" in d:
        failures.append("the browser: %s" % d["error"])
    rows = (d.get("calls") or {}).get("rows", [])
    row = next((x for x in rows if x.get("call") == "reply"), {})
    # The speaker as the fake game names its row 81100 (world.cpp's text table), never by the test persona's own record.
    need(row.get("job") == "Conversation" and row.get("who") == "Brine Keeper" and
         row.get("model") == "invented-lantern-a" and row.get("ended") == "shown" and
         row.get("tokens") == "36" and "first" in row and "first_ms" in row, "the reply's row: %s" % row, failures)
    blocks = (d.get("opened") or {}).get("blocks", [])
    code = "\n".join(b["code"] if isinstance(b.get("code"), str) else json.dumps(b.get("code")) for b in blocks
                     if "code" in b)
    shown = "".join(TALK_REPLY).strip()
    need(TALK_TYPED in code and TALK_PROMPT_BIT in code and shown.split("\n")[0] in code and
         any(b.get("paragraph", "").startswith("Provider: lantern-box") for b in blocks),
         "the opened call: %s" % json.dumps(blocks)[:2000], failures)
    home = (d.get("usage") or {}).get("home", {}).get("sentence", "")
    need(re.match(r"^([0-9]+ calls? to a model this session, (and it worked|none failed)\.)$", home) is not None,
         "Home's line on the calls: %s" % home, failures)
    tiles = {t.get("label"): t.get("value") for t in (d.get("usage") or {}).get("tiles", [])}
    need(int(tiles.get("Tokens in", "0").replace(",", "")) >= 24 and "Cost reported" not in tiles,
         "the tiles: %s" % tiles, failures)
    # The two files (O240): what went out and what came back, whole, paired by the request's id; the last run's entries
    # moved aside, and the server's address in neither.
    texts = {name: call_text(r.paths, name) for name in CALL_FILES}
    need(texts["requests.1.log"] == CALLS_LEFT and texts["replies.1.log"] == CALLS_LEFT,
         "the last run's calls: %r, %r" % (texts["requests.1.log"][:200], texts["replies.1.log"][:200]), failures)
    try:
        sent, came = call_entries(texts["requests.log"]), call_entries(texts["replies.log"])
    except ValueError as e:
        return failures + ["the calls' files: %s" % e]
    ask = next((x for x in sent if x.get("purpose") == "reply"), {})
    answer = next((x for x in came if x.get("request") == ask.get("request")), {})
    words = json.dumps(ask.get("body", {}).get("messages"), ensure_ascii=False)
    need(ask.get("speaker") == "Brine Keeper" and ask.get("provider") == "lantern-box" and ask.get("attempt") == 1 and
         ask["body"].get("model") == "invented-lantern-a" and TALK_TYPED in words and TALK_PROMPT_BIT in words,
         "the request's entry: %s" % json.dumps(ask)[:2000], failures)
    need(answer.get("content", "").strip() == shown and answer.get("purpose") == "reply" and "error" not in answer and
         answer.get("prompt_tokens") == 24, "the reply's entry: %s" % json.dumps(answer)[:2000], failures)
    for name in ("requests.log", "replies.log"):
        for bit in ("127.0.0.1", "/own/"):
            need(bit not in texts[name], "%s holds %r" % (name, bit), failures)
    for text in d.get("received", []):
        frame = json.loads(text)
        opened = str(frame.get("topic")).startswith("payload/")
        if not opened and frame.get("topic") not in ("payloads", "usage"):
            continue
        for bit in ("127.0.0.1", "/own/") if opened else (TALK_TYPED, TALK_PROMPT_BIT, "127.0.0.1", "/own/"):
            need(bit not in text, "a %s frame holds %r" % (frame.get("topic"), bit), failures)
    return failures


case("launcher-eldennet-graceui-talk-calls", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--press-keys", TALK_KEYS, "--type-at", "1560:" + TALK_TYPED,
          "--grace-report", TALK_CALLS_REPORTS, "--grace-probe", TALK_PAGE_PROBE, "--grace-probe", TALK_BOX_PROBE,
          frames=2700),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval"), timeout=240,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_talk_calls), during=browse_talk_calls,
     check=check_talk_calls,
     what="AI › Payloads after the first conversation's reply: a browser reads the calls' list, the reply's line in "
          "PAGES' words with the persona as shown, the model, its times and reported tokens, shown; no frame of the "
          "list or the usage holds the line typed, the prompt's words or the server's address; the line opened has "
          "the call whole, and no address; and requests.log and replies.log hold it too, the last run's kept beside "
          "them")


# Tools › Workshop after a conversation's reply (PAGES §4.6.8; S11.4.a): the first conversation's run with Developer
# views on, the line typed holding the character's name. A browser of the tests' own reads workshop.exchange once the
# reply has ended: the request as sent (its job, its purpose, its system and user messages, the test persona's
# personality and the line typed among them, the character's name masked whole) and the reply as the fake server wrote
# it, with its provider and model; the events stream of the session; and the unknown characters' rows with their TOML.
# No Workshop frame holds the character's name, the server's address or its path; the prompt's words and the line typed
# reach no log line.
WORKSHOP_TYPED = "Good evening from Test Wanderer"  # --type-at's list takes no comma
WORKSHOP_TALK_SETTINGS = 'schema = 2\ndebug = { panel = true, record_sessions = false, log_level = "debug" }\n'


def browse_talk_workshop(paths, out):
    port = grace_port(paths, time.monotonic() + 120)
    if port is None:
        out["error"] = "no report named the server running"
        return
    view = None
    E = "eldennet"
    items = lambda b: {i.get("label"): i.get("value") for i in b.get("facts", {}).get("items", [])}
    try:
        view = browser.Browser(port, timeout=10)
        for topic in ("workshop.exchange", "workshop.unknown", "workshop.known", "workshop.status"):
            view.sub(E, topic)
        view.sub(E, "workshop.events")
        out["exchange"] = view.wait(E, "workshop.exchange", lambda b: items(b).get("Outcome") == "Answered" and
                                    items(b).get("Purpose") == "reply", timeout=150)
        out["unknown"] = view.wait(E, "workshop.unknown", lambda b: True, timeout=15)
        out["known"] = view.wait(E, "workshop.known", lambda b: True, timeout=15)
    except (browser.BrowserError, OSError, ValueError, KeyError) as e:
        out["error"] = repr(e)
    finally:
        if view is not None:
            out["received"] = list(view.received)
            view.close()


def check_talk_workshop(r):
    server = TALK_RUNS.pop(r.paths["case"], None)
    counts = server.snapshot() if server is not None else {}
    if server is not None:
        server.close()
    d = r.during
    failures = []
    if "error" in d:
        failures.append("the browser: %s" % d["error"])
    failures += check_lines(("ELDENNET", "content_load", {"ok": 1, "personas": 1 + shipped_characters(),
                                                          "bound": 1 + shipped_rows()}),
                            ("LAUNCHER", "end", {"kind": "clean"}))(r)
    failures += any_line(r, "ELDENNET", "commit", kind="npc_said", page=0)
    failures += any_line(r, "ELDENNET", "workshop", on=1)
    need(counts.get("scripted", 0) == 1, "the model server answered %s" % counts, failures)
    x = d.get("exchange") or {}
    facts = {i.get("label"): i.get("value") for i in x.get("facts", {}).get("items", [])}
    need(facts.get("Job") == "dialogue" and facts.get("Provider") == "lantern-box" and
         facts.get("Model") == "invented-lantern-a" and facts.get("Outcome") == "Answered" and "Total" in facts,
         "the exchange's facts: %s" % facts, failures)
    parts = x.get("parts", {}).get("parts", [])
    texts = [f.get("value", "") for p in parts for f in p.get("fields", [])]
    prompt = "\n".join(f.get("value", "") for p in parts if p.get("id") != "reply" for f in p.get("fields", []))
    need(any(p.get("label", "").endswith("System") or "System ·" in p.get("label", "") for p in parts) and
         any("User" in p.get("label", "") for p in parts), "the messages' parts: %s" %
         [p.get("label") for p in parts], failures)
    need(TALK_PROMPT_BIT in prompt, "the prompt as sent holds the persona's personality (%r)" % TALK_PROMPT_BIT,
         failures)
    need("Good evening from [the Tarnished's name]" in prompt, "the line typed, its name masked: %r" %
         [l for l in prompt.splitlines() if "Good evening" in l], failures)
    reply = next((p for p in parts if p.get("id") == "reply"), {})
    shown = "".join(TALK_REPLY).strip()
    need(reply.get("fields") and reply["fields"][0].get("value", "").strip() == shown and all(f.get("code") for f in
                                                                                  reply["fields"]),
         "the reply as written: %s" % reply.get("fields"), failures)
    for row in (d.get("unknown") or {}).get("rows", {}).get("rows", []):
        need(isinstance(row.get("param"), int) and "Wanderer" not in json.dumps(row), "an unknown row: %s" % row,
             failures)
    for part in (d.get("unknown") or {}).get("toml", {}).get("parts", []):
        toml = part.get("fields", [{}])[0].get("value", "")
        need(toml.startswith("[[persona]]\n") and "npc_params" in toml, "an unknown character's TOML: %r" % toml,
             failures)
    # No Workshop frame holds the character's name, the server's address or its path.
    for text in d.get("received", []):
        if '"workshop.' not in text:
            continue
        for bit in ("Wanderer", "127.0.0.1", "/own/"):
            need(bit not in text, "a Workshop frame holds %r" % bit, failures)
    need(any('"workshop.events"' in text and '"rows":[{' in text for text in d.get("received", [])),
         "no event reached Workshop's stream", failures)
    # The prompt's words and the line typed: on Workshop alone, never in the log.
    text = "\n".join(l for l in r.lines if l.startswith("ELDENNET "))
    need(TALK_PROMPT_BIT.split()[0] not in text.split() and "evening" not in text.split(),
         "the log holds the prompt or the line typed", failures)
    return failures + en_log_is_clean(r)


case("launcher-eldennet-graceui-talk-workshop", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--press-keys", TALK_KEYS, "--type-at", "1560:" + WORKSHOP_TYPED,
          "--grace-report", TALK_CALLS_REPORTS, frames=2700),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval"), timeout=240,
     prepare=install_eldennet(WORKSHOP_TALK_SETTINGS, probe=True, then=install_talk), during=browse_talk_workshop,
     check=check_talk_workshop,
     what="Tools › Workshop after the first conversation's reply, Developer views on: the request as sent, its "
          "messages with the persona's personality and the line typed, the character's name masked whole; the reply "
          "as written, with its provider and model; the session's events and unknown characters; no Workshop frame "
          "holding the name or the server's address, and the prompt's words in no log line")


# System › Traces and System › Performance after a conversation's reply (PAGES §4.6.7; S11.4.a): the first
# conversation's run (above), with a browser of the tests' own on GraceUI's server reading `traces` and
# `system.performance` once the reply is shown: the reply's line (a reply, Conversation, its queue, first token, first
# page shown and total, its verdict), the session's tiles (the first page's median, the lines shown) and the sentence
# against the targets for a local model (the case's server is on this PC); EldenNet's own steps (the core's, the
# reader's, each reading) with C3's limits and the conversations' log in memory. No frame of either topic holds the
# line typed, the reply's words, the prompt's, the speaker, the provider, the model or the server's address.
TRACES_LEAKS = (TALK_TYPED, TALK_PROMPT_BIT, "traveller", "lamp burns", "invented-lantern", "lantern-box", "127.0.0.1",
                "/own/", "speaker")


def browse_talk_traces(paths, out):
    port = grace_port(paths, time.monotonic() + 120)
    if port is None:
        out["error"] = "no report named the server running"
        return
    view = None
    E = "eldennet"
    line = lambda b: next((x for x in b.get("rows", []) if x.get("kind") == "reply"), None)
    try:
        view = browser.Browser(port, timeout=10)
        for topic in ("traces", "system.performance"):
            view.sub(E, topic)
        out["traces"] = view.wait(E, "traces", lambda b: all(k in (line(b) or {}) for k in
                                                             ("first_page", "total", "verdict")), timeout=150)
        # Performance once a second: the conversation's entries in the log the core keeps in memory.
        out["performance"] = view.wait(E, "system.performance", lambda b: any(
            i.get("label") == "Kept in memory" and not i.get("value", "").startswith("0 ")
            for i in b.get("storage", {}).get("items", [])), timeout=15)
    except (browser.BrowserError, OSError, ValueError, KeyError) as e:
        out["error"] = repr(e)
    finally:
        if view is not None:
            out["received"] = list(view.received)
            view.close()


def check_talk_traces(r):
    failures = check_talk(r)  # the first conversation as its own case checks it; its server closed
    d = r.during
    if "error" in d:
        failures.append("the browser: %s" % d["error"])
    traces = d.get("traces") or {}
    row = next((x for x in traces.get("rows", []) if x.get("kind") == "reply"), {})
    seconds = re.compile(r"^[0-9]+\.[0-9]{2} s$")
    need(row.get("slot") == "Conversation" and row.get("verdict") in ("quick", "acceptable", "slow") and
         all(seconds.match(row.get(k, "")) for k in ("queue", "first_token", "first_page", "total")),
         "the reply's line: %s" % row, failures)
    tiles = {t.get("label"): t.get("value") for t in traces.get("tiles", [])}
    need(tiles.get("Lines this session") == "1" and seconds.match(tiles.get("Half the lines show within") or "") and
         "9 in 10 lines show within" not in tiles, "the traces' tiles: %s" % tiles, failures)
    need((traces.get("sentence") or "").startswith("With a local model EldenNet aims to show half the lines within "),
         "the traces' sentence: %s" % traces.get("sentence"), failures)
    perf = d.get("performance") or {}
    tasks = {x.get("task"): x for x in perf.get("tasks", {}).get("rows", [])}
    want = {"Reading the game: each step", "Reading the game: each reading built", "The core: each step"}
    need(want <= set(tasks) and all(re.match(r"^[0-9][0-9,]*$", x.get("steps", "")) and
                                    x.get("p99", "").endswith(" ms") for x in tasks.values()),
         "Performance's tasks: %s" % sorted(tasks), failures)
    labels = [t.get("label") for t in perf.get("tiles", [])]
    need(labels == ["99 in 100 core steps within", "99 in 100 game readings within"], "Performance's tiles: %s" % labels, failures)
    budgets = [c.get("label") for c in perf.get("budgets", {}).get("checks", [])]
    need(budgets == ["Reading the game: the mean step", "Reading the game: 99 steps in 100"],
         "Performance's budgets: %s" % budgets, failures)
    kept = next((i.get("value", "") for i in perf.get("storage", {}).get("items", []) if i.get("label") ==
                 "Kept in memory"), "")
    need(re.match(r"^[1-9][0-9]* entr(y|ies) from this session's conversations, 4,096 at most$", kept),
         "Performance's storage: %r" % kept, failures)
    for text in d.get("received", []):
        frame = json.loads(text)
        if frame.get("topic") not in ("traces", "system.performance"):
            continue
        for bit in TRACES_LEAKS:
            need(bit not in text, "a %s frame holds %r" % (frame.get("topic"), bit), failures)
        need("\\\\" not in text and "AppData" not in text and not re.search(r"7656119[0-9]{10}", text),
             "a %s frame holds a path or a SteamID" % frame.get("topic"), failures)
    return failures


case("launcher-eldennet-graceui-talk-traces", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--press-keys", TALK_KEYS, "--type-at", "1560:" + TALK_TYPED,
          "--grace-report", TALK_CALLS_REPORTS, "--grace-probe", TALK_PAGE_PROBE, "--grace-probe", TALK_BOX_PROBE,
          frames=2700),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval"), timeout=240,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_talk), during=browse_talk_traces,
     check=check_talk_traces,
     what="System › Traces and Performance after the first conversation's reply: a browser reads the reply's line (its "
          "queue, first token, first page shown, total and verdict), the session's tiles and the sentence against the "
          "targets for a local model, and EldenNet's own steps with C3's limits and its log in memory; no frame of "
          "either holds the line typed, the reply's or the prompt's words, the speaker, the provider, the model or the "
          "server's address")


def check_realm_release(r):
    failures = check_lines(("ELDENNET", "realm", {"asked": "eval", "accepted": 0, "probe_build": 0}),
                           ("ELDENNET", "content", {"overrides": 1, "files": 1, "realm": "game"}),
                           ("ELDENNET", "content_load", {"ok": 1, "bound": shipped_rows()}),
                           ("ELDENNET", "ai_pause", {"asked": "test", "accepted": 0}))(r)
    # The tests' pause switch refused likewise: no pause was ever taken.
    need(not [e for e in r.events("ELDENNET", "ai_pause") if e.get("on") is not None],
         "the release DLL took the tests' pause", failures)
    return failures + en_log_is_clean(r)


# What the request says of the here and now (block 9; en-core's here.hpp), of the fake game's own player: the hour with no
# place (the fake game's ground is in no region), and he or she, the coat, the weapon and the wounds (none), the gear by
# the names in the fake game's own tables (--items).
TALK_LOOKS = re.compile(r"Here, (?:at dawn|by day|at dusk|at night)\.\s.*?"
                        r"The Tarnished: s?he, in Invented phrase, carrying Invented phrase, unhurt\.", re.S)


def check_talk_looks(r):
    server = TALK_RUNS.get(r.paths["case"])
    prompts = [str(p) for p in server.prompts_seen()] if server is not None else []
    failures = check_talk(r)
    need(prompts and TALK_LOOKS.search(prompts[-1].replace("\\n", "\n")),
         "the request's here and now: %s" % [p[p.find("Here and now"):][:300] for p in prompts], failures)
    return failures


case("launcher-eldennet-graceui-talk", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--items", "--press-keys", TALK_KEYS, "--type-at", "1560:" + TALK_TYPED,
          "--grace-report", TALK_REPORTS, "--grace-probe", TALK_PAGE_PROBE, "--grace-probe", TALK_BOX_PROBE,
          frames=2700),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval"), timeout=240,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_talk), check=check_talk_looks,
     what="The first conversation on the fake game: the test persona bound through the overrides folder in the tests' "
          "realm, the talk key opening the chat box within 50 ms, a line typed and sent with the key's own character "
          "swallowed, a scripted reply from a local model server shown in the lower third, acknowledged on its first "
          "frame and committed on display, and Esc closing the box; no chat text in the log; the request says the hour "
          "and how the Tarnished looks")


# The same conversation with a table that has only the rows EldenNet's own table of the game has (as_table), as a player
# meets it: what the reader has no place for must not read as an answer. A talk that asks the game whether its subtitles
# are on, and takes no answer for no, shows no line in the lower third.
case("launcher-eldennet-graceui-talk-as-table", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--press-keys", TALK_KEYS, "--type-at", "1560:" + TALK_TYPED,
          "--grace-report", TALK_REPORTS, "--grace-probe", TALK_PAGE_PROBE, "--grace-probe", TALK_BOX_PROBE,
          frames=2700),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval"), timeout=240,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_talk), check=check_talk,
     what="The first conversation on the fake game with only the fields that the game's own table has: the same talk, "
          "its reply in the lower third too")


# A companion with no body (O242; en-core's companions.hpp): the test persona bound to no character at all, there by its
# own rule wherever the player goes, once a flag of the fake game's (4321010, which stands from the start) puts it at the
# stage its rule names. The flag's alias is a test's own: its evidence is a `ci:` record, read in the tests' realm alone.
ALONG_FLAG = """
[[flag]]
alias = "ci.along"
id = 4321010
kind = "outcome"
ng = "unknown"
spoiler = 0
src = ["ci:talk_along"]
verified = true
evidence = ["ci:talk_along"]
note = "The fake game's own flag, for the test persona's stage with no body."
"""
ALONG_STAGE = """
[[stages]]
id = "along"
when = "flag('ci.along')"
gist = "You go with the Tarnished, and nobody sees you."
where = "wherever the Tarnished goes"
at = "here"

[presence]
by = "tarnished"
stages = ["along"]
"""


def install_talk_along(paths):
    """The first conversation's set-up, with the persona's row taken away, its stage and rule added, and the flag."""
    install_talk(paths)
    over = os.path.join(paths["appdata"], "EldenNet", "overrides")
    for folder in ("identity", "personas", "flags"):
        os.makedirs(os.path.join(over, folder), exist_ok=True)
    with open(os.path.join(over, "identity", "personas.toml"), "w", encoding="utf-8") as f:
        f.write('schema = 1\n\n[[persona]]\nid = "lantern_keeper"\nfile = "personas/lantern_keeper.toml"\n'
                'test_only = true\n')
    for name, more in (("personas/lantern_keeper.toml", ALONG_STAGE), ("flags/catalog.toml", ALONG_FLAG)):
        with open(source_path("content", "eldenring", *name.split("/")), encoding="utf-8") as f:
            text = f.read()
        with open(os.path.join(over, *name.split("/")), "w", encoding="utf-8") as f:
            f.write(text + more)


def check_talk_along(r):
    """The talk key with nobody bound near opens the box on the one who travels along; the talk is anyone's. A step's
    number of the shipped catalogue is set in play, which the step watch (S14.1.a) tells the log, once."""
    failures = check_talk(r, rows=0)
    rose = [e for e in r.events("ELDENNET", "step_rose") if e.get("step") == "400480"]
    need(len(rose) == 1, "the step that rose in play, in the log: %s" % rose, failures)
    return failures


case("launcher-eldennet-graceui-talk-along", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--foe-flag", "400480,15", "--press-keys", TALK_KEYS, "--type-at", "1560:" + TALK_TYPED,
          "--grace-report", TALK_REPORTS, "--grace-probe", TALK_PAGE_PROBE, "--grace-probe", TALK_BOX_PROBE,
          frames=2700),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval"), timeout=240,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_talk_along), check=check_talk_along,
     what="The first conversation with a companion who has no body (O242): the test persona bound to no character, there "
          "by its own rule once a flag is read, the talk key opening the box on it with nobody near, and the reply shown "
          "and committed as anyone's; and a step's number, set in play, told in the log")


# A visit (O245; en-core's visits.hpp): the same persona, bound to no character and with no rule that puts it beside the
# player yet, comes of its own accord when a stage of the world is reached: the general's fall, whose flag (the shipped
# catalogue's own number) the game sets 15 s on. Its line stands in the strip of the history, which holds no input; the
# talk key, 14 s after it, well past the ten seconds any other line may be answered in, opens the box on it, and the
# talk of the first case goes on from there, 300 frames later. The observer's check is a `ci:` record, in the tests' realm.
VISIT_FLAG = 9130  # boss.radahn
VISIT_LATER = 300
VISIT_LINE = ["Fallen, that great one. ", "And here thou standest."]
VISIT_STAGES = """
[[stages]]
id = "tower"
when = "flag('ci.along')"
gist = "You have met the Tarnished before."
where = "in a tower of your own"

[[stages]]
id = "along"
when = "false"
at = "here"

[presence]
by = "tarnished"
stages = ["along"]

[presence.visits]
stages = ["tower"]
where = "You show yourself to this Tarnished, who alone sees and hears you."

[[presence.visits.moment]]
on = "world"
is = "general_fallen"
words = "A great one has fallen. You have chosen to show yourself, and may speak of it."
"""
# The strip's rows, on the box's own panel (its ink as the box's words have it), and no part of the lower third's page.
VISIT_REPORTS = "840,960,1020,1080,1140,1200,1400,1700"
VISIT_HINT_PIXELS = 60


def install_talk_visit(paths):
    install_talk_with(paths, [VISIT_LINE, TALK_REPLY])
    over = os.path.join(paths["appdata"], "EldenNet", "overrides")
    for folder in ("identity", "personas", "flags", "checks"):
        os.makedirs(os.path.join(over, folder), exist_ok=True)
    with open(os.path.join(over, "identity", "personas.toml"), "w", encoding="utf-8") as f:
        f.write('schema = 1\n\n[[persona]]\nid = "lantern_keeper"\nfile = "personas/lantern_keeper.toml"\n'
                'test_only = true\n')
    for name, more in (("personas/lantern_keeper.toml", VISIT_STAGES), ("flags/catalog.toml", ALONG_FLAG)):
        with open(source_path("content", "eldenring", *name.split("/")), encoding="utf-8") as f:
            text = f.read()
        with open(os.path.join(over, *name.split("/")), "w", encoding="utf-8") as f:
            f.write(text + more)
    # A record of the fake game's own build: the shipped one is of the real game's, which this process is not.
    with open(source_path("content", "eldenring", "checks", "2.7.2.0-ww.toml"), encoding="utf-8") as f:
        text = f.read()
    for was, now in (('build = "2.7.2.0-ww"', 'build = "3.14.15.0-ww"'),
                     ("observer = { verified = false, evidence = [] }",
                      'observer = { verified = true, evidence = ["ci:talk_visit"] }')):
        assert text.count(was) == 1
        text = text.replace(was, now)
    with open(os.path.join(over, "checks", "3.14.15.0-ww.toml"), "w", encoding="utf-8") as f:
        f.write(text)


def check_talk_visit(r):
    failures = check_talk(r, rows=0, files=4, later=VISIT_LATER, replies=2)
    admitted = [e for e in r.events("ELDENNET", "bark_note") if e.get("what") == "admitted"]
    need(admitted and admitted[0].get("trigger") == "visit", "the visit's line, admitted: %s" % admitted, failures)
    # The strip's words on the box's own ground, from its line to the talk key, with no input held and nothing in the
    # lower third; none of it before the flag.
    probes = {int(e["frame"]): (int(e.get("probe") or 0), int(e.get("probe3") or 0), e.get("holder"))
              for e in r.events("FAKEGAME", "grace")}
    need(probes.get(840, (1, 1, ""))[1] == 0, "words in the strip before the visit: %s" % probes, failures)
    need(any(n[1] > 0 for f, n in probes.items() if 960 <= f <= 1200), "no line in the strip: %s" % probes, failures)
    need(probes.get(1700, (0, 0, ""))[1] > 0, "the line gone from the strip while the visit lasts: %s" % probes, failures)
    failures += check_lines(("ELDENNET", "content_load", {"ok": 1, "checks": 1}))(r)  # the record of this build is read
    # The hint that she can be answered stands above the strip, and its key counts a few pixels there; a page of words,
    # far more.
    need(not any(n[0] > VISIT_HINT_PIXELS for f, n in probes.items() if f <= 1700),
         "the visit's line in the lower third: %s" % probes, failures)
    need(all(n[2] == "0" for f, n in probes.items() if f <= 1700), "input held by the strip: %s" % probes, failures)
    text = "\n".join(l for l in r.lines if l.startswith("ELDENNET "))
    need("Fallen," not in text.split(), "the log holds the visit's words", failures)
    return failures


# The portrait beside the box (O243; GraceUI's D434): the test persona in its own body first, going round the player before
# a camera that follows them, its head and shoulders (here all of it: the fake game's screen is small) taken from the
# frame once they lie whole and still in it; then the flag, 23 s on, by which its body is no one's (`until_stage`) and
# it goes along unseen; and the talk of the first case, 300 frames later, with the picture beside the box while it
# speaks.
PORTRAIT_FLAG = 4000123  # of a group the fake game makes for it (--foe-flag)
PORTRAIT_LATER = 300


def later(keys, by=PORTRAIT_LATER):
    """The first case's `frame:what` list, or its frames, `by` frames on."""
    return ",".join(":".join([str(int(part.split(":")[0]) + by)] + part.split(":")[1:]) for part in keys.split(","))


# The first conversation from the real game's start (the owner's first test, 2026-12-24: EldenNet gave up 0.6 s after the
# process began, for none of the game's objects was there yet): for four seconds nothing is there but the task hub, the
# title stands for twenty with the characters, the HUD, the save's slot and the clock still missing, and all of it is
# there once the world loads. The table is the game's own rows (as_table), as a player has it.
START_LATER = 1200


def check_talk_real_start(r):
    failures = check_talk(r, later=START_LATER)
    need(not r.events("ELDENNET", "tripped"), "groups off: %s" % [e.get("group") for e in r.events("ELDENNET", "tripped")],
         failures)
    need(not r.events("ELDENNET", "banner"), "a banner: %s" % r.events("ELDENNET", "banner"), failures)
    # The log says when each group passed and when each object came, which the owner's next log is read by.
    passed = {e.get("name"): int(e["t"]) for e in r.events("ELDENNET", "group") if e.get("state") == "ok"}
    need(set(passed) == {"session", "world", "player", "combat", "flags", "ui", "place", "camera", "text", "params"},
         "the groups that passed: %s" % sorted(passed), failures)
    seen = {}
    for e in r.events("ELDENNET", "object"):
        seen.setdefault(e.get("name"), []).append((e.get("there"), int(e["t"])))
    came = {name: next((t for there, t in rows if there == "1"), None) for name, rows in seen.items()}
    need([there for there, _ in seen.get("characters", [])][:2] == ["0", "1"], "the characters' object: %s" %
         seen.get("characters"), failures)
    if passed.get("session") and passed.get("camera") and came.get("characters") and came.get("camera"):
        need(passed["session"] - passed["camera"] > 10000 and came["characters"] - came["camera"] > 10000,
             "the title's groups and the world's: %s, %s" % (passed, came), failures)
    # At the title the gate is open (nothing is online there and nothing says so): models can be set up and tried.
    need(any(e.get("what") == "gate_opened" and int(e["t"]) < (passed.get("session") or 0)
             for e in r.events("ELDENNET", "change")), "no open gate at the title", failures)
    return failures


case("launcher-eldennet-graceui-talk-real-start", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--late-statics", "240", "--title-frames", str(30 + START_LATER),
          "--press-keys", later(TALK_KEYS, START_LATER), "--type-at", "%d:" % (1560 + START_LATER) + TALK_TYPED,
          "--grace-report", later(TALK_REPORTS, START_LATER), "--grace-probe", TALK_PAGE_PROBE,
          "--grace-probe", TALK_BOX_PROBE, frames=2700 + START_LATER),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval"), timeout=300,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_talk), check=check_talk_real_start,
     what="The first conversation from the real game's start: nothing of the game's objects there for four seconds, "
          "some of them missing for the whole title, twenty seconds of it, and all there in the world; no group is "
          "turned off, no banner is shown, and the talk goes as the first case's")


# The ground around the picture, #0B0A08: right of the box (its right edge at 701 px on this frame) and level with it.
PORTRAIT_PROBE = "704,392,853,540,11,10,8,8"


def install_talk_portrait(paths):
    """The companion's set-up, its row kept until its stage, and the portrait's table."""
    install_talk_along(paths)
    over = os.path.join(paths["appdata"], "EldenNet", "overrides")
    with open(os.path.join(over, "identity", "personas.toml"), "w", encoding="utf-8") as f:
        f.write('schema = 1\n\n[[persona]]\nid = "lantern_keeper"\nfile = "personas/lantern_keeper.toml"\n'
                'npc_params = [ { param = 81100, form = "default", expect_name_id = 0, verified = true, '
                'until_stage = "along" } ]\ntest_only = true\n')
    with open(os.path.join(over, "personas", "lantern_keeper.toml"), "a", encoding="utf-8") as f:
        f.write('\n[portrait]\nstages = ["default"]\nlow_m = 0.0\nhigh_m = 3.6\n')
    path = os.path.join(over, "flags", "catalog.toml")
    with open(path, encoding="utf-8") as f:
        text = f.read()
    assert text.count("id = 4321010") == 1
    with open(path, "w", encoding="utf-8") as f:
        f.write(text.replace("id = 4321010", "id = %d" % PORTRAIT_FLAG))


def check_talk_portrait(r):
    failures = check_talk(r, rows=1, files=3, later=PORTRAIT_LATER)
    said = [(e.get("capture"), e.get("shown")) for e in r.events("ELDENNET", "portrait")]
    need(said.count(("asked", None)) >= 1 and said.count(("taken", None)) == 1 and said.count((None, "ready")) == 1 and
         not [x for x in said if x[1] not in (None, "ready")], "the portrait's lines: %s" % said, failures)
    # Beside the box while it speaks, and on no frame before its first words or after the box closed.
    probes = {int(e["frame"]): int(e.get("probe3") or 0) for e in r.events("FAKEGAME", "grace")}
    words, end = 1760 + PORTRAIT_LATER, 1920 + PORTRAIT_LATER
    need(any(n > 0 for f, n in probes.items() if words <= f <= end), "no portrait beside the box: %s" % probes, failures)
    need(not any(n for f, n in probes.items() if f < 1700 + PORTRAIT_LATER or f > 2400 + PORTRAIT_LATER),
         "a portrait with no words or no box: %s" % probes, failures)
    return failures


case("launcher-eldennet-graceui-talk-portrait", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--near-ring", "--camera-follow", "--foe-flag", "%d,23" % PORTRAIT_FLAG,
          "--press-keys", later(TALK_KEYS), "--type-at", later("1560:" + TALK_TYPED),
          "--grace-report", later(TALK_REPORTS), "--grace-probe", TALK_PAGE_PROBE, "--grace-probe", TALK_BOX_PROBE,
          "--grace-probe", PORTRAIT_PROBE, frames=2700 + PORTRAIT_LATER),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval"), timeout=240,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_talk_portrait), check=check_talk_portrait,
     what="A companion with no body has their portrait beside the chat box (O243): taken from the player's own frame while "
          "the character stood in it, kept by GraceUI, and shown while they speak")


# The strip's last row, at the panel's foot: the strip has no hints and no input row under it.
VISIT_STRIP_PROBE = "262,521,698,539,232,226,208,72"

case("launcher-eldennet-graceui-talk-visit", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--foe-flag", "%d,15" % VISIT_FLAG,
          "--press-keys", later(TALK_KEYS), "--type-at", later("1560:" + TALK_TYPED),
          "--grace-report", VISIT_REPORTS + "," + later(TALK_REPORTS), "--grace-probe", TALK_PAGE_PROBE,
          "--grace-probe", TALK_BOX_PROBE, "--grace-probe", VISIT_STRIP_PROBE, frames=2700 + VISIT_LATER),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval"), timeout=240,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_talk_visit), check=check_talk_visit,
     what="A visit of one with no body (O245): it comes when a stage of the world is reached, its one line stands in the "
          "history's strip with no input held, and the talk key opens the talk on it well after any other line's answer "
          "is over")


def check_talk_after_fight(r):
    """The first conversation as its own case checks it, once a foe the player fought has fallen."""
    failures = check_talk(r)
    failures += any_line(r, "FAKEGAME", "foe_hit", frame=600, actor=3)
    failures += any_line(r, "FAKEGAME", "foe_felled", frame=660, actor=3)
    return failures


case("launcher-eldennet-graceui-talk-after-fight", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--foe-actor", "3", "--hit-foe-at", "600", "--fell-foe-at", "660",
          "--press-keys", TALK_KEYS, "--type-at", "1560:" + TALK_TYPED,
          "--grace-report", TALK_REPORTS, "--grace-probe", TALK_PAGE_PROBE, "--grace-probe", TALK_BOX_PROBE,
          frames=2700),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval"), timeout=240,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_talk), check=check_talk_after_fight,
     what="The first conversation, 14 s after the player killed a foe they fought in sight of the persona: a death "
          "ends the fight, so the talk key opens the box as ever")


# ---- Own-initiative lines in the DLL (v0.4 slice 3; S13.2.a; NPC §9.4, §10.3, §10.4; DESIGN §9.5, §1.3's C4) -------
# The fake game's third character near (its invented row 81300, 10 m from the player, beyond Augur's 8 m of nearness)
# on a hostile team (--foe-actor 3), struck by the player at frame 1500 (--hit-foe-at), in a calm world (--calm: no
# boss bar, no strike of the game's own, no native talk), with the probe DLL in the tests' realm
# (ELDENNET_TEST_REALM=eval) and an overrides folder of the case's own: the shipped castle soldiers' card made the
# tests' card, matched to row 81300 by a ci: record (which holds in the eval's realm alone) and recorded
# `scripted = "none"` there, as S7's camps would record it. Its `engaged` seed shows in the feed, acknowledged on its
# first frame, with a label while the camera reads; with the card left `unknown`, nothing shows; with a camera that
# holds no view (--no-camera), the feed's line alone, and no label; online, nothing shows and no request goes on
# bark_live or bark_pool (C4's counters, at zero). Invented numbers and our own words throughout; no line's text in the
# log.
BARK_HIT = 1500
BARK_REPORTS = "1440,1530,1560,1620,1700,1920"
# The feed on the frame (960 by 540, a content scale of 0.5): from 0.03 W (29 px), its bottom at 0.70 H (378 px), its
# lines EB Garamond at 10 px: the line's ink, #E8E2D0, within 72 a channel; the name's gold, #C8B27A, within 60 (the
# ink is 86 from it in blue, the fake game's ground (16, 40, 32) far from both).
BARK_INK_PROBE = "24,340,330,384,232,226,208,72"
BARK_GOLD_PROBE = "24,340,330,384,200,178,122,60"
BARK_SETTINGS = 'schema = 2\ndebug = { panel = false, record_sessions = false }\n'
BARK_GAME = ("--d3d12", "--calm", "--foe-actor", "3", "--hit-foe-at", str(BARK_HIT), "--grace-report", BARK_REPORTS,
             "--grace-probe", BARK_INK_PROBE, "--grace-probe", BARK_GOLD_PROBE)


def castle_card():
    here = os.path.dirname(os.path.abspath(__file__))
    with open(os.path.join(here, "..", "..", "content", "eldenring", "archetypes", "godrick_soldier.toml"),
              encoding="utf-8") as f:
        return f.read()


def install_barks(scripted):
    """GraceUI's folder, and an overrides folder of the case's own holding the shipped castle soldiers' card matched to
    the fake game's row 81300 by a ci: record, its scripted lines recorded as `scripted` says."""
    def prepare(paths):
        install_graceui(paths)
        card, matched = re.subn(r"^match = \{[^\n]*\}", 'match = { params = [81300], verified = true, evidence = '
                                '["ci: the fake game\'s invented row 81300"] }', castle_card(), count=1, flags=re.M)
        card, recorded = re.subn(r'^scripted = "(?:unknown|none)"', 'scripted = "%s"' % scripted, card, count=1,
                                 flags=re.M)
        assert matched == 1 and recorded == 1, "the castle soldiers' card has changed its form"
        folder = os.path.join(paths["appdata"], "EldenNet", "overrides", "archetypes")
        os.makedirs(folder)
        with open(os.path.join(folder, "godrick_soldier.toml"), "w", encoding="utf-8") as f:
            f.write(card)
    return prepare


def check_barks(kind):
    """`shows`: the seed in the feed, with a label; `held`: nothing; `no_camera`: the feed's line alone; `online`:
    nothing, and no request on a bark slot."""
    def check(r):
        failures = check_lines(("ELDENNET", "connect", {"ok": 1, "outcome": "connected", "path": "main"}),
                               ("ELDENNET", "surfaces", {"state": "ready"}),
                               ("ELDENNET", "realm", {"asked": "eval", "accepted": 1}),
                               ("ELDENNET", "content", {"overrides": 1, "files": 1, "realm": "eval"}),
                               ("ELDENNET", "content_load", {"ok": 1}),
                               ("ELDENNET", "checks", {"build": "3.14.15.0-ww"}),
                               ("LAUNCHER", "end", {"kind": "clean"}))(r)
        failures += any_line(r, "FAKEGAME", "foe_hit", frame=BARK_HIT, actor=3)
        shown = [e for e in r.events("ELDENNET", "bark") if e.get("what") == "shown"]
        admitted = [e for e in r.events("ELDENNET", "bark_note") if e.get("what") == "admitted"]
        reports = {e.get("frame"): e for e in r.events("FAKEGAME", "grace")}
        ink = [f for f in ("1530", "1560", "1620", "1700") if reports.get(f, {}).get("probe") not in (None, "0")]
        gold = [f for f in ("1530", "1560", "1620", "1700") if reports.get(f, {}).get("probe2") not in (None, "0")]
        before = reports.get("1440", {})
        after = reports.get("1920", {})
        print("the feed's region: ink %s, gold %s, at frames %s" % (
            [reports.get(f, {}).get("probe") for f in sorted(reports)],
            [reports.get(f, {}).get("probe2") for f in sorted(reports)], sorted(reports)))
        need(before.get("probe") == "0", "the feed's region holds ink before the hit: %s" % before, failures)
        need(after.get("probe") == "0", "the feed's line outlived its 4 s: %s" % after, failures)
        if kind in ("shows", "no_camera", "as_table"):
            need(len(admitted) == 1 and admitted[0].get("trigger") == "engaged" and admitted[0].get("seed") == "1",
                 "the lines admitted: %s" % admitted, failures)
            need(len(shown) == 1, "the lines shown: %s" % shown, failures)
            need(ink and gold, "the feed's line (its ink on %s, its name's gold on %s) of %s" %
                 (ink, gold, [(e.get("frame"), e.get("probe"), e.get("probe2")) for e in reports.values()]), failures)
            if shown and admitted:
                need(shown[0].get("id") == admitted[0].get("id"), "shown %s for admitted %s" % (shown, admitted),
                     failures)
            if kind != "no_camera":
                # The camera reads: the core tracked the speaker, the render feed carried its head, and it had a label.
                need(shown and shown[0].get("label") == "1" and shown[0].get("render") == "1",
                     "no label with the camera: %s" % shown, failures)
                need(any(int(e.get("renders", "0")) > 0 for e in r.events("ELDENNET", "status")),
                     "no render feed while the foe's line was up", failures)
            else:
                need(shown and shown[0].get("label") == "0" and shown[0].get("chevron") == "0" and
                     shown[0].get("render") == "0", "a label without the camera: %s" % shown, failures)
        else:
            need(not shown and not admitted, "a line with the card %s: %s %s" % (kind, admitted, shown), failures)
            need(not ink and not gold, "the feed's region holds a line: %s" % [(e.get("frame"), e.get("probe"))
                                                                               for e in reports.values()], failures)
            need(all(e.get("renders") == "0" for e in r.events("ELDENNET", "status")),
                 "a render feed with nobody tracked: %s" % [e.get("renders") for e in r.events("ELDENNET", "status")],
                 failures)
        if kind == "online":
            failures += any_line(r, "ELDENNET", "change", what="gate_closed", to="not_solo")
            failures += any_line(r, "ELDENNET", "change", what="badge", to="up")
        # C4 for own-initiative lines: no request on bark_live or bark_pool, none refused (none was made), none at all.
        statuses = [e for e in r.events("ELDENNET", "status") if "bark_sent" in e]
        need(statuses and all(e.get("bark_sent") == "0" and e.get("bark_refused") == "0" for e in statuses),
             "C4's counters for the bark slots: %s" % [(e.get("bark_sent"), e.get("bark_refused")) for e in statuses],
             failures)
        need(not [e for e in r.events("ELDENNET", "llm") if e.get("what") == "submit"], "a request was submitted",
             failures)
        # No line's text in the log: none of the card's engaged seeds.
        seeds = tomllib.loads(castle_card())["seed"]["engaged"]
        text = "\n".join(l for l in r.lines if l.startswith("ELDENNET "))
        for seed in seeds:
            need(seed not in text, "the log holds a seed's text", failures)
        return failures + en_log_is_clean(r)
    return check


for _kind, _what, _extra, _scripted in (
        ("shows", "a struck foe's engaged seed in the feed for the tests' card recorded scripted = \"none\", "
                  "acknowledged on its first frame, with a label over it while the camera reads", (), "none"),
        ("held", "the same with the card's scripted lines left unknown: nothing shows", (), "unknown"),
        ("no_camera", "the same with a camera that holds no view: the feed's line alone, no label",
         ("--no-camera",), "none"),
        ("online", "the session online before the hit: dormant, nothing shows, and no request on bark_live or "
                   "bark_pool (C4)", ("--online-at", "1400"), "none"),
        ("as_table", "the first again with the fake game's table cut to the fields that the game's own has, which can't "
                     "say who struck whom: the player locks on to the foe and strikes it, and it speaks",
         ("--lock-on-at", str(BARK_HIT - 60)), "none")):
    case("launcher-eldennet-graceui-barks" + ("" if _kind == "shows" else "-" + _kind.replace("_", "-")),
         LGAME + ["--dll", "{eldennetdll}", "--console"] + game(*(BARK_GAME + _extra), frames=2100),
         program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
         env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval"), timeout=240,
         prepare=install_eldennet(BARK_SETTINGS, probe=True, then=install_barks(_scripted)),
         check=check_barks(_kind), what="Own-initiative lines on the fake game (v0.4): " + _what)


# The call-out in the DLL (S15.1.a; NPC §9.7; DESIGN §9.6): the barks cases' foe, matched to the tests' card, kept 14 m
# ahead of the camera (--foe-ahead) and never struck, with the talk cases' model server on the quick lines' slot. B opens
# the small box (its red edge on the frame, the camera left to the game), the line typed goes with Enter and closes it,
# the fake model answers, and its line shows in the feed as the foe's. Neither the line called nor the answer is in the
# log or kept as something said. Then the player locks on: B opens nothing.
CALLOUT_TYPED = "Who holds this gate"
CALLOUT_REPLY = ["None that ", "you will pass, ", "Tarnished."]
CALLOUT_KEYS = "1500:b,1700:return,2300:b"
# The box has a second to open before it is looked at and typed into: half of one was missed once, three cases at a time.
CALLOUT_REPORTS = "1440,1560,1680,1760,1800,1840,1880,1920,2360"
# The box's edge, #9E3B32, along the foot of the frame (0.36 W centred: from x 307 to 653; 46 px tall).
CALLOUT_EDGE_PROBE = "300,488,660,540,158,59,50,40"


def install_callout(paths):
    install_barks("none")(paths)
    server = fake_models.FakeModels("fk-invented-" + os.urandom(12).hex(), [], open_prefix="/own/",
                                    open_models=["invented-lantern-a"], scripted=[CALLOUT_REPLY])
    TALK_RUNS[paths["case"]] = server
    cfg = os.path.join(paths["appdata"], "EldenNet", "config")
    with open(os.path.join(cfg, "providers.toml"), "w") as f:
        f.write('schema = 1\npreset = "custom"\n\n[[provider]]\nid = "lantern-box"\nflavor = "openai"\n'
                'kind = "local"\nbase_url = "http://127.0.0.1:%d/own/v1"\n\n'
                '[slots.dialogue]\nprovider = "lantern-box"\nmodel = "invented-lantern-a"\n\n'
                '[slots.bark_live]\nprovider = "lantern-box"\nmodel = "invented-lantern-a"\n' % server.port)


def check_callout(r):
    server = TALK_RUNS.pop(r.paths["case"], None)
    counts = server.snapshot() if server is not None else {}
    prompts = list(server.prompts) if server is not None else []
    if server is not None:
        server.close()
    failures = check_lines(("ELDENNET", "surfaces", {"state": "ready", "talk": "bound"}),
                           ("ELDENNET", "content_load", {"ok": 1}),
                           ("LAUNCHER", "end", {"kind": "clean"}))(r)
    reports = {e.get("frame"): e for e in r.events("FAKEGAME", "grace")}
    print("the frames: %s" % [(f, e.get("holder"), e.get("cursor"), e.get("shown"), e.get("probe"), e.get("probe2"))
                              for f, e in sorted(reports.items(), key=lambda x: int(x[0]))])
    failures += want_grace(r, 1440, holder=0, probe=0)
    # The box: input held, the mouse left to the game, its red edge on the frame.
    opened = [e for e in r.events("ELDENNET", "chat") if e.get("what") == "opened"]
    need(len(opened) == 1, "boxes opened: %s" % opened, failures)
    failures += want_grace(r, 1560, holder=2, cursor=0, probe=lambda v: int(v) > 100)
    failures += want(r, "ELDENNET", "chat", which="first", what="submit", chars=str(len(CALLOUT_TYPED)))
    failures += want_grace(r, 1760, holder=0, probe=0)
    # One request, on the quick lines' slot, with the line called in it; its answer in the feed as the foe's.
    need(counts.get("scripted") == 1 and len(prompts) == 1 and CALLOUT_TYPED in prompts[0],
         "the model server answered %s, %d prompts" % (counts, len(prompts)), failures)
    statuses = [e for e in r.events("ELDENNET", "status") if "bark_sent" in e]
    need(statuses and statuses[-1].get("bark_sent") == "1", "the quick lines' requests: %s" %
         [e.get("bark_sent") for e in statuses], failures)
    admitted = [e for e in r.events("ELDENNET", "bark_note") if e.get("what") == "admitted"]
    need(len(admitted) == 1 and admitted[0].get("trigger") == "addressed" and admitted[0].get("seed") == "0",
         "the lines admitted: %s" % admitted, failures)
    shown = [e for e in r.events("ELDENNET", "bark") if e.get("what") == "shown"]
    need(len(shown) == 1, "the lines shown: %s" % shown, failures)
    need([f for f in ("1760", "1800", "1840", "1880", "1920") if reports.get(f, {}).get("probe2") not in (None, "0")],
         "the answer in the feed on no frame", failures)
    # Locked on: nothing opens, and nothing said is kept.
    failures += want_grace(r, 2360, holder=0, probe=0)
    need(not r.events("ELDENNET", "commit"), "something said was kept: %s" % r.events("ELDENNET", "commit"), failures)
    text = "\n".join(l for l in r.lines if l.startswith("ELDENNET "))
    for words in [CALLOUT_TYPED] + [p.strip() for p in CALLOUT_REPLY]:
        need(words not in text, "the log holds what was said: %s" % words, failures)
    return failures + en_log_is_clean(r)


case("launcher-eldennet-graceui-callout", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--foe-actor", "3", "--foe-ahead", "14", "--press-keys", CALLOUT_KEYS, "--type-at",
          "1590:" + CALLOUT_TYPED, "--lock-on-at", "2200", "--grace-report", CALLOUT_REPORTS,
          "--grace-probe", CALLOUT_EDGE_PROBE, "--grace-probe", BARK_INK_PROBE, frames=2420),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval"), timeout=240,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_callout), check=check_callout,
     what="A call-out: the talk key on a foe 14 m ahead opens the small red-edged box, the mouse the game's; the line "
          "typed closes it and goes to the quick lines' model, whose answer shows in the feed as the foe's; locked on, "
          "the key opens nothing; nothing said is in the log or kept")


# ---- The store in the DLL (v0.3; MEM §8.2, §8.6, §9.1; ARCH §1.2's T9) -----------------------------------------------
# The talk case's conversation, with a folder of the case's own standing for %APPDATA%\EldenRing (ELDENNET_TEST_SAVES,
# a probe build's switch): two invented account folders, the newer save's chosen (MEM §8.2), its playthrough file made
# under the case's %APPDATA%\EldenNet\saves\<SteamID64>\, the conversation's rows in it, and nothing of the account,
# the file or the chat in the log. The prefix's own account folder (setup's) is not read.
STORE_ACCOUNTS = ("76561190000000021", "76561190000000022")  # invented: the older save's, the newer's
STORE_PLAY_S = 3600  # the save's play time when it loads: an hour in
STORE_TYPED = "Back again"  # the second session's line
STORE_REPLY = ["Back, are you. ", "The lamp remembers ", "your face."]
STORE_ENV = dict(GRACE_ENV, ELDENNET_TEST_REALM="eval", ELDENNET_TEST_SAVES="{eldenring}")


def install_talk_with(paths, scripted):
    """install_talk's files, with the fake model server's replies the case's own, in order."""
    install_graceui(paths)
    server = fake_models.FakeModels("fk-invented-" + os.urandom(12).hex(), [], open_prefix="/own/",
                                    open_models=["invented-lantern-a"], scripted=scripted)
    TALK_RUNS[paths["case"]] = server
    cfg = os.path.join(paths["appdata"], "EldenNet", "config")
    with open(os.path.join(cfg, "providers.toml"), "w") as f:
        f.write('schema = 1\npreset = "custom"\n\n[[provider]]\nid = "lantern-box"\nflavor = "openai"\n'
                'kind = "local"\nbase_url = "http://127.0.0.1:%d/own/v1"\n\n'
                '[slots.dialogue]\nprovider = "lantern-box"\nmodel = "invented-lantern-a"\n' % server.port)
    install_overrides(paths)


def install_store(scripted):
    def install(paths):
        install_talk_with(paths, scripted)
        folder = os.path.join(paths["case"], "eldenring")
        now = time.time()
        make_account(folder, STORE_ACCOUNTS[0], mtime=now - 7200)
        make_account(folder, STORE_ACCOUNTS[1], name="invented.co2", mtime=now - 60)
        os.makedirs(os.path.join(folder, "GraphicsConfig"), exist_ok=True)  # not an account: not 17 digits
        paths["eldenring"] = folder
    return install


def store_files(r, account=STORE_ACCOUNTS[1]):
    """The playthrough files (MEM §8.1) under an account's folder of the case's %APPDATA%\\EldenNet\\saves."""
    folder = os.path.join(r.paths["appdata"], "EldenNet", "saves", account)
    if not os.path.isdir(folder):
        return []
    return sorted(os.path.join(folder, n) for n in os.listdir(folder) if re.match(r"^pt-s\d+-[0-9a-f]{8}\.sqlite$", n))


def store_query(path, sql):
    """Rows of `sql` over a copy of the playthrough file and its WAL (the DLL never closes it at exit, R14): our own
    test output, read with the standard library's SQLite."""
    import sqlite3
    import tempfile
    with tempfile.TemporaryDirectory() as tmp:
        copy = os.path.join(tmp, "pt.sqlite")
        shutil.copy2(path, copy)
        if os.path.exists(path + "-wal"):
            shutil.copy2(path + "-wal", copy + "-wal")
        con = sqlite3.connect(copy)
        try:
            return con.execute(sql).fetchall()
        finally:
            con.close()


def store_log_is_clean(r, typed=(TALK_TYPED,)):
    """No account, path, file name or chat in the DLL's log."""
    failures = en_log_is_clean(r)
    text = "\n".join(l for l in r.lines if l.startswith("ELDENNET "))
    for account in STORE_ACCOUNTS + (PREFIX_ACCOUNT,):
        need(account not in text, "the DLL's log names an account", failures)
    need(".sqlite" not in text and "pt-s" not in text, "the DLL's log names a playthrough file", failures)
    for words in typed:
        need(words.split()[0] not in text.split(), "the log holds chat text: %s" % words.split()[0], failures)
    return failures


def check_store_open(r):
    server = TALK_RUNS.pop(r.paths["case"], None)
    if server is not None:
        server.close()
    failures = check_lines(("ELDENNET", "store", {"state": "started"}),
                           ("ELDENNET", "account", {"why": "newest", "folders": 2}),
                           ("ELDENNET", "store_open", {"rollback": "clean", "journey": 1, "created": 1,
                                                       "restored_backup": 0, "low_disk": 0, "closed": 0}),
                           ("ELDENNET", "content_load", {"ok": 1, "personas": 1 + shipped_characters(),
                                                         "bound": 1 + shipped_rows()}),
                           ("LAUNCHER", "end", {"kind": "clean"}))(r)
    need(not r.events("ELDENNET", "store_failed") and not r.events("ELDENNET", "store_tripped"),
         "the store failed: %s" % (r.events("ELDENNET", "store_failed") + r.events("ELDENNET", "store_tripped")),
         failures)
    failures += any_line(r, "ELDENNET", "commit", kind="player_said", chars=len(TALK_TYPED))
    failures += any_line(r, "ELDENNET", "commit", kind="npc_said", page=0)
    files = store_files(r)
    need(len(files) == 1, "playthrough files under the newer account: %s" % files, failures)
    need(not store_files(r, STORE_ACCOUNTS[0]), "a file under the older account", failures)
    if len(files) == 1:
        need(store_query(files[0], "SELECT count(*) FROM conversations") == [(1,)], "not one conversation", failures)
        said = store_query(files[0], "SELECT text FROM events WHERE kind = 'PlayerSaid'")
        need(said == [(TALK_TYPED,)], "the Tarnished's line in the file: %s" % said, failures)
        reply = store_query(files[0], "SELECT text FROM events WHERE kind = 'NpcSaid'")
        need(len(reply) == 1 and reply[0][0].startswith(TALK_REPLY[0].strip()), "the reply in the file: %s" % reply,
             failures)
        meta = dict(store_query(files[0], "SELECT k, v FROM meta"))
        need(meta.get("slot") == "2", "the file's meta: slot %s" % meta.get("slot"), failures)
        need(not any(STORE_ACCOUNTS[1] in v or "steam" in k for k, v in meta.items()),
             "the file's meta records the account", failures)
        need("Wanderer" not in json.dumps(meta), "the file's meta holds the character's name", failures)
    return failures + store_log_is_clean(r)


case("launcher-eldennet-graceui-store", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--play-time-s", str(STORE_PLAY_S), "--press-keys", TALK_KEYS,
          "--type-at", "1560:" + TALK_TYPED, "--grace-report", TALK_REPORTS, frames=2700),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",), env=STORE_ENV,
     timeout=240, prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_store([TALK_REPLY])),
     check=check_store_open,
     what="The store in the DLL: T9 started, the account of the newer save chosen among two (MEM 8.2), the "
          "playthrough's file made under it at the first playthrough and opened clean, the conversation's line and "
          "reply written to it as they show; no account, file or chat in the log")


# The dashboard with the game closed (O76; proposal 0014): the store case's session, and once the game has ended a program
# of the tests' own in the place of the dashboard's (off_game_host.cpp), which loads GraceUI and the same DLL over the
# same %APPDATA%. EldenNet starts with no gate and no reader, finds the account and its one saved character, opens the
# file for reading alone, puts its pages with GraceUI for the browser, and stops when asked; its log is a file of its
# own. Every file the game left, the write-ahead log of the session that never closed its store among them, is byte for
# byte and time for time what it was; a log's index (-shm) is SQLite's scratch, which a reader makes again. A program of
# another release, and one with no GraceUI, are each told why the dashboard does not open.
def files_state(folder):
    """Every file under a folder with its time and its bytes, without what SQLite's readers leave beside a file: a log's
    index, and a log that holds nothing (en-store's test_browse.cpp says the same)."""
    out = {}
    for at, _, names in os.walk(folder):
        for n in names:
            path = os.path.join(at, n)
            if n.endswith("-shm") or n.endswith("-wal") and os.path.getsize(path) == 0:
                continue
            with open(path, "rb") as f:
                out[os.path.relpath(path, folder)] = (os.stat(path).st_mtime_ns, hashlib.sha256(f.read()).hexdigest())
    return out


def off_game(r, *more, program=None):
    """The program's exit code and lines, with those of EldenNet's dashboard log (both parsed as a session's are)."""
    log = os.path.join(r.paths["appdata"], "EldenNet", "logs", "dashboard.log")
    at = os.path.getsize(log) if os.path.exists(log) else 0
    argv = [program or r.paths["off_game_host"], "--dll", r.as_win(r.paths["eldennetdll"])] + list(more)
    code, out, err, killed = launch(r.args, argv, r.env, 100, None, False, None, None)
    text = ""
    if os.path.exists(log):
        with open(log, encoding="utf-8", errors="replace") as f:
            f.seek(at)
            text = f.read()
    return Result(code, out, err, killed, text)


def check_off_game(r):
    failures = check_store_open(r)
    # The build the dashboard names as the one last played is this word of the game's log (saved.hpp's last_game).
    failures += any_line_kv(r, "ELDENNET", "gate", {"result": "passed", "game": "3.14.15.0"})
    data = os.path.join(r.paths["appdata"], "EldenNet")
    game_log = os.path.join(data, "logs", "eldennet.log")
    before, log_before = files_state(os.path.join(data, "saves")), os.path.getsize(game_log)
    need(any(n.endswith(".sqlite") for n in before), "no saved file to look at: %s" % sorted(before), failures)
    d = off_game(r, "--grace", r.as_win(r.paths["graceui"]), "--seconds", "4")
    need(d.code == 0 and not d.killed, "the dashboard's program: exit %s, %s" % (d.code, d.out[-600:]), failures)
    failures += check_lines(("ELDENNET", "safety", {"off_game": 1, "anticheat": 0, "logging": 1}),
                            ("ELDENNET", "account", {"why": "newest", "folders": 2}),
                            ("ELDENNET", "saved", {"characters": 1, "ready": 1}),
                            ("ELDENNET", "browse", {"slot": 2}),
                            ("ELDENNET", "store_open", {"rollback": "clean", "journey": 1, "created": 0, "closed": 0,
                                                        "restored_backup": 0, "migrated": 0}),
                            ("ELDENNET", "connect", {"ok": 1, "outcome": "connected", "path": "off_game", "mark": 0}),
                            ("ELDENNET", "content_load", {"ok": 1}))(d)
    failures += any_line(d, "ELDENNET", "off_game", state="open")
    failures += any_line(d, "ELDENNET", "off_game", state="stopping")
    failures += any_line_kv(d, "ELDENNET", "served", {"what": "stopped", "status": "0"})
    need(re.search(r"served port=[1-9]\d* tabs=0", d.out) is not None and re.search(r"stopped=1 ms=\d+ port=0", d.out)
         is not None, "the program was not told its port, or not that it is free: %s" % d.out[-600:], failures)
    for never in ("gate", "discovery", "reader", "commit", "store_failed", "store_tripped", "banner"):
        need(not d.events("ELDENNET", never), "off game the log has %s" % d.events("ELDENNET", never), failures)
    need(files_state(os.path.join(data, "saves")) == before, "the look changed a saved file", failures)
    for why, more in (("version", ("--version", "1")), ("graceui", ())):
        n = off_game(r, *more)
        need(n.code == 3 and "failed why=%s" % why in n.out, "wanted a refusal for %s: exit %s, %s" %
             (why, n.code, n.out[-400:]), failures)
        failures += any_line(n, "ELDENNET", "off_game", state="failed", why=why)
        failures += store_log_is_clean(n)
    # GraceUI serves alone only where nothing has asked for its table yet, and never in the game's own program (D408).
    program = r.paths["off_game_host"]
    as_game = os.path.join(r.paths["case"], "as_game", "eldenring.exe")
    os.makedirs(os.path.dirname(as_game), exist_ok=True)
    shutil.copyfile(program, as_game)
    for what, answer, exe, more in (("late", 10, program, ("--late", "1")), ("the game's name", 4, as_game, ())):
        n = off_game(r, "--grace", r.as_win(r.paths["graceui"]), *more, program=exe)
        need(n.code == 2 and "serve_only known=1 answer=%d" % answer in n.out, "GraceUI did not refuse to serve alone "
             "(%s): exit %s, %s" % (what, n.code, n.out[-400:]), failures)
    need(files_state(os.path.join(data, "saves")) == before, "a refused start changed a saved file", failures)
    need(os.path.getsize(game_log) == log_before, "the dashboard wrote to the game's log", failures)
    return failures + store_log_is_clean(d)


case("launcher-eldennet-graceui-off-game", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--play-time-s", str(STORE_PLAY_S), "--press-keys", TALK_KEYS,
          "--type-at", "1560:" + TALK_TYPED, "--grace-report", TALK_REPORTS, frames=2700),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe", "off_game_host"), toolchains=("clang-cl",),
     env=STORE_ENV, timeout=240,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_store([TALK_REPLY])), check=check_off_game,
     what="The dashboard with the game closed: after a session with a conversation, a program with no game loads "
          "GraceUI and the DLL; the saved character is opened for reading alone, the pages are with GraceUI, the "
          "program ends when asked, and no saved file has changed")
# The compatibility matrix's row of names (ARCH §12.4), LETTERS above.
case("launcher-eldennet-graceui-letters", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--play-time-s", str(STORE_PLAY_S), "--press-keys", TALK_KEYS,
          "--type-at", "1560:" + TALK_TYPED, "--grace-report", TALK_REPORTS, frames=2700),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe", "off_game_host"), toolchains=("clang-cl",),
     env=STORE_ENV, timeout=240, places=LETTERS,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_store([TALK_REPLY])), check=check_off_game,
     what="The game's folder and the Windows user's with letters of four alphabets and a space in them: the start, a "
          "conversation, its saved file and the dashboard with the game closed go as they do in a plain folder")


# --- The devkit's reader and its page (proposal 0013 §13; O75, O78, O79) ---------------------------------------------------
# The invented games are the devkit's own tests' (devkit/tests/child_test.py): one with all that the tools read, one
# with a fault nearly everywhere.


def devkit_games(paths):
    here = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "devkit", "tests", "child_test.py")
    spec = importlib.util.spec_from_file_location("en_devkit_child_test", here)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    folder = os.path.join(paths["case"], "games")
    os.makedirs(folder)
    paths["whole_game"], paths["faulty_game"], _, plain, dark = module.games(folder, "")
    paths["devkit_tiles"] = {"plain": plain, "dark": dark, "cut": module.cut(plain, 169)}
    paths["devkit_words"] = module.WORDS
    paths["devkit_pictures"] = [tile for _, tile in module.icon_pictures()]


def install_reader(paths):
    devkit_games(paths)
    for name in ("reader-check.exe", "reader-double.exe"):
        shutil.copy2(paths["reader_check"], os.path.join(paths["case"], name))
    with open(os.path.join(paths["case"], "not-a-program.exe"), "w") as f:
        f.write("not a program")
    paths["reader_own"] = os.path.join(paths["case"], "reader-check.exe")


def check_reader(r):
    failures = []
    said = dict(l.split("=", 1) for l in r.out.splitlines() if "=" in l and not l.startswith("FAILED"))
    failures += [l for l in r.out.splitlines() if l.startswith("FAILED")]
    # Wine gives every process variables of its own, and it takes a job's limits without keeping to them: what the job
    # refuses is seen on Windows alone. That the reader goes with the job is seen here too (the check's `left`).
    env = [e for e in said.get("environment", "").split("|") if e and (r.args.native or not e.startswith(("WINE", "SystemDrive=")))]
    need(len(env) == 1 and re.fullmatch(r"SystemRoot=[A-Za-z]:\\[^\\]+", env[0]) is not None,
         "its environment is %r" % env, failures)
    need(said.get("folder", "").lower().endswith("\\system32"), "its folder is %r" % said.get("folder"), failures)
    if r.args.native:
        need(said.get("start") == "refused", "it could start a process", failures)
        need(said.get("memory") == "refused", "it could take more memory than its share", failures)
    else:
        print("not shown under Wine: that the job lets it start no process and take no more memory than its share")
    good = "none " * 7
    for what, reader, game, wants in (
            ("the whole game", "devkit_child", r.paths["whole_game"],
             {"state": "2", "archives": "1", "usable": "1", "oodle": "no_oodle", "checked": "1", "parts": good,
              "notes": "0::ok 1:open:ok 1:check:ok 3::ok "}),
            ("the faulty game", "devkit_child", r.paths["faulty_game"],
             {"state": "2", "checked": "1", "parts": "none none unsupported no_oodle unsupported none not_found "}),
            ("no game there", "devkit_child", os.path.join(r.paths["case"], "agame.exe"),
             {"state": "3", "why": "3", "game": "not_found", "checked": "0"}),
            ("another program", "vehprobe", r.paths["whole_game"], {"state": "3", "why": "2"})):
        code, out, err, killed = launch(r.args, [r.paths["reader_own"], "kit", r.as_win(r.paths[reader]), r.as_win(game)],
                                        r.env, 90)
        need(code == 0 and not killed, "%s: exit %s, %s" % (what, code, out[-400:]), failures)
        got = dict(l.split("=", 1) for l in out.splitlines() if "=" in l)
        for key, value in wants.items():
            need(got.get(key) == value, "%s: %s=%r, wanted %r" % (what, key, got.get(key), value), failures)
    return failures


case("launcher-devkit-reader", ["own"], program="{reader_own}", needs=("reader_check", "devkit_child"),
     prepare=install_reader, timeout=120, check=check_reader,
     what="the devkit's reader as the DLL runs it: its two pipes and no other handle, an environment of SystemRoot "
          "alone, no process and no more memory than its share, gone when it is ended and when whoever started it dies; "
          "then the devkit's own program on invented games")


# The page through the DLL: a view's part, played from a file by the graceui.dll of the tests' own.
DEVKIT_PLAY = """watch devkit
until devkit Nothing has been read
cmd devkit.check {}
cmd devkit.agree {"on":true}
until devkit SENTENCE
cmd devkit.check {}
wait 300
until devkit SENTENCE
unwatch devkit
wait 1000
watch devkit
until devkit SENTENCE
cmd devkit.agree {"on":false}
until devkit Nothing has been read
cmd devkit.agree {"on":true}
until devkit SENTENCE
cmd settings.set {"key":"debug.panel","value":false}
until devkit "body":{}
cmd devkit.check {}
cmd settings.set {"key":"debug.panel","value":true}
until devkit SENTENCE
"""


# Tools › Game texts on the same invented game: a table's first text, a number, the texts beside it, and what is not there.
TEXTS_PLAY = """watch devkit.texts
until devkit.texts Nothing has been read
cmd devkit.text {"id":"items/0"}
cmd devkit.agree {"on":true}
until devkit.texts "menus/0"
cmd devkit.text {"number":"103"}
cmd devkit.text {"id":"items/0"}
until devkit.texts Number 100 in table 0
cmd devkit.before {}
cmd devkit.after {}
until devkit.texts Number 101 in table 0 of the item texts: its text is empty
cmd devkit.after {}
until devkit.texts Number 103 in table 0
cmd devkit.text {"number":"102"}
until devkit.texts has the number 102, without a text
cmd devkit.text {"number":"104"}
until devkit.texts has no number 104
cmd devkit.text {"number":"a word"}
cmd devkit.text {"id":"menus/0"}
until devkit.texts Number 100 in table 0 of the menu texts
cmd devkit.agree {"on":false}
until devkit.texts Nothing has been read
"""


# Tools › Game map on the same game: its tiles, those it has none of, the map's edge, a revision that is not the map's,
# the expansion's map, which it hasn't, and none once the agreement is taken back.
MAP_PLAY = """watch devkit.map
watch devkit.map.base
until devkit.map Nothing has been read
tile devkit.map.base 0 0 3 33
cmd devkit.agree {"on":true}
until devkit.map.base "body":{"rev":1}
until devkit.map The map as your copy of the game has it
tile devkit.map.base 1 0 3 33
tile devkit.map.base 1 0 3 32
tile devkit.map.base 1 0 37 0
tile devkit.map.base 1 0 3 31
tile devkit.map.base 1 2 8 8
tile devkit.map.base 2 0 3 33
tile devkit.map.expansion 1 0 3 33
watch devkit.map.under
until devkit.map.under "body":{"rev":1}
tile devkit.map.under 1 0 3 33
cmd devkit.agree {"on":false}
until devkit.map.base "body":{"rev":2}
until devkit.map.under "body":{"rev":2}
until devkit.map Nothing has been read
tile devkit.map.base 1 0 3 33
tile devkit.map.base 2 0 3 33
"""


# Tools › Game pictures on the same game: the first icon, one that is no pack and is stepped over, the pack of three with
# its tiles at the picture's own size, finer and coarser, past its edge and of a revision gone by; its second image, of a
# form the reader doesn't unpack, and its third, magnified; a number the game hasn't; and none without the agreement.
PICTURES_PLAY = """watch devkit.pictures
watch devkit.picture
until devkit.pictures Nothing has been read
cmd devkit.picture {"number":"30"}
cmd devkit.agree {"on":true}
until devkit.pictures Your game has 4 item icons
cmd devkit.picture.before {}
cmd devkit.picture.after {}
until devkit.pictures "Number 7."
until devkit.picture "body":{"rev":1}
tile devkit.picture 1 4 0 0
cmd devkit.picture.after {}
until devkit.pictures Number 12 could not be read
until devkit.picture "body":{"rev":2}
cmd devkit.picture.after {}
until devkit.pictures Number 30, picture 1 of 3
until devkit.picture "body":{"rev":3}
tile devkit.picture 3 1 0 0
tile devkit.picture 3 1 4 1
tile devkit.picture 3 1 5 0
tile devkit.picture 3 0 2 0
tile devkit.picture 3 2 2 0
tile devkit.picture 3 3 1 0
tile devkit.picture 1 1 0 0
cmd devkit.picture {"id":"1"}
until devkit.pictures of a form that the viewer can't show
until devkit.picture "body":{"rev":4}
tile devkit.picture 4 4 0 0
cmd devkit.picture {"id":"2"}
until devkit.pictures picture 3 of 3
until devkit.picture "body":{"rev":5}
tile devkit.picture 5 4 0 0
cmd devkit.picture {"number":"31"}
until devkit.pictures no picture under number 31
cmd devkit.picture {"number":"a word"}
cmd devkit.picture {"id":"7"}
cmd devkit.agree {"on":false}
until devkit.pictures Nothing has been read
"""


def magnified(tile, times, column=0):
    """A tile's pixels from `column` on, each `times` times across and down, as far as they go."""
    rows = [tile[y * 1024 + column * 4:(y + 1) * 1024] for y in range(256 // times)]
    wide = [b"".join(row[x * 4:x * 4 + 4] * times for x in range(256 // times)) for row in rows]
    return b"".join(row * times for row in wide)


def tile_sum(pixels):
    """FNV-1a, as the tests' graceui.dll writes it of a tile's bytes."""
    out = 2166136261
    for byte in pixels:
        out = (out ^ byte) * 16777619 & 0xFFFFFFFF
    return out


def install_devkit_page(paths):
    devkit_games(paths)
    folder, grace = os.path.join(paths["home"], "eldennet"), os.path.join(paths["case"], "grace")
    os.makedirs(folder), os.makedirs(grace)
    paths["eldennetdll"] = shutil.copy2(paths["eldennet"], os.path.join(folder, "eldennet.dll"))
    paths["reader"] = shutil.copy2(paths["devkit_child"], os.path.join(folder, "eldennet-devkit.exe"))
    paths["grace"] = shutil.copy2(paths["fake_graceui"], os.path.join(grace, "graceui.dll"))
    shutil.copytree(paths["galdir"], os.path.join(folder, "gal"))
    config = os.path.join(paths["appdata"], "EldenNet", "config")
    os.makedirs(config)
    with open(os.path.join(config, "settings.toml"), "w") as f:
        f.write(EN_PANEL + "[setup]\ndone = true\n")


def play_for(paths, text):
    with open(os.path.join(os.path.dirname(paths["grace"]), "script.txt"), "w") as f:
        f.write(text)


def played(paths, topic="devkit"):
    """What the view saw: each frame of the page's body, each command's result, and whether the play came to its end."""
    with open(os.path.join(os.path.dirname(paths["grace"]), "played.txt"), encoding="utf-8") as f:
        lines = f.read().splitlines()
    frames = [json.loads(l[6:]) for l in lines if l.startswith("frame ")]
    answers = [(l.split(" ", 2)[1], json.loads(l.split(" ", 2)[2])) for l in lines if l.startswith("answer ")]
    return [f["body"] for f in frames if f["topic"] == topic], answers, lines[-1:] == ["done"], lines


def check_devkit_page(r):
    failures = []
    # The log and the page say "folder" themselves, so the games' folders are looked for by their whole names.
    folders = [os.path.basename(os.path.dirname(r.paths[g])) for g in ("whole_game", "faulty_game")]
    words = [w for w in r.paths["devkit_words"] if w != "folder"] + folders + ["eldennet-devkit"]
    names = []

    def clean(result, bodies):
        """Neither the log nor the page has a path or a word of the game's, but for the text that Game texts shows and the
        names of an icon's pack."""
        text = "\n".join(l for l in result.lines if l.startswith("ELDENNET "))
        need(":\\" not in text and not any(w in text for w in words), "the log holds a path or a word of the game's", failures)
        bodies = [{k: v for k, v in b.items() if k != "parts"} for b in bodies]
        for row in (row for b in bodies for row in b.get("rows", [])):
            names.append(row.pop("name", None))  # an icon's own, on Game pictures alone
        page = json.dumps(bodies, ensure_ascii=False)
        need("\\" not in page and not any(w in page for w in words[:-1]), "the page holds a path or a word of the game's",
             failures)

    def look(what, script, *more, topic="devkit"):
        play_for(r.paths, script)
        seconds = {"the whole game": "12", "the texts": "8", "the map": "8", "the pictures": "12"}.get(what, "6")
        result = off_game(r, "--grace", r.as_win(r.paths["grace"]), "--seconds", seconds, *more)
        bodies, answers, done, lines = played(r.paths, topic)
        need(result.code == 0 and not result.killed, "%s: exit %s, %s" % (what, result.code, result.out[-400:]), failures)
        need(done, "%s: the play stopped after: %s" % (what, [l[:200] for l in lines[-3:]]), failures)
        clean(result, bodies)
        return result, bodies, answers

    whole = ("--game", r.as_win(r.paths["whole_game"]))
    result, bodies, answers = look("the whole game", DEVKIT_PLAY.replace("SENTENCE", "The devkit can read"), *whole)
    need([(n, a.get("error", "ok")) for n, a in answers] ==
         [("devkit.check", "not_now"), ("devkit.agree", "ok"), ("devkit.check", "ok"), ("devkit.agree", "ok"),
          ("devkit.agree", "ok"), ("settings.set", "ok"), ("devkit.check", "not_now"), ("settings.set", "ok")],
         "the commands' results: %s" % answers, failures)
    need(bodies and bodies[0]["checks"] == [] and bodies[0]["agreed"] is False, "the first body is %s" % bodies[:1], failures)
    full = [b for b in bodies if len(b.get("checks", [])) == 9 and all(c["state"] != "wait" for c in b["checks"])]
    need(full and [c["state"] for c in full[-1]["checks"]] == ["pass", "fail"] + ["pass"] * 7,
         "the self-test's lines: %s" % full[-1:], failures)  # the invented game has no unpacker, and needs none
    asked = [(e.get("what"), e.get("result", e.get("why"))) for e in result.events("ELDENNET", "devkit")]
    need(asked == [("start", None), ("open", "ok"), ("check", "ok"), ("closed", None)] * 4,
         "the log's devkit lines: %s" % asked, failures)  # the check asked for opens the game anew

    result, bodies, answers = look("the texts", TEXTS_PLAY, *whole, topic="devkit.texts")
    need([(n, a.get("error", "ok")) for n, a in answers] ==
         [("devkit.text", "not_now"), ("devkit.agree", "ok"), ("devkit.text", "not_now"), ("devkit.text", "ok"),
          ("devkit.before", "not_now"), ("devkit.after", "ok"), ("devkit.after", "ok"), ("devkit.text", "ok"),
          ("devkit.text", "ok"), ("devkit.text", "invalid_value"), ("devkit.text", "ok"), ("devkit.agree", "ok")],
         "the texts' commands: %s" % answers, failures)
    need(bodies[0]["rows"] == [] and bodies[-1]["rows"] == [] and bodies[-1]["parts"] == [],
         "without the agreement the page has nothing of the game's: %s" % bodies[-1:], failures)
    full = [b for b in bodies if len(b["rows"]) == 3]
    need(full and [(x["id"], x["numbers"], x["texts"]) for x in full[0]["rows"]] ==
         [("items/0", "4", "3"), ("items/1", "30", "30"), ("menus/0", "4", "4")], "the tables: %s" % full[:1], failures)
    shown = [b["parts"][0]["fields"][0]["value"] for b in bodies if b["parts"]]
    need(shown and all(any(w in s for w in r.paths["devkit_words"]) for s in shown), "the texts shown: %d" % len(shown),
         failures)
    asked = [(e.get("what"), e.get("result", e.get("why"))) for e in result.events("ELDENNET", "devkit")]
    need(asked[:4] == [("start", None), ("open", "ok"), ("tables", "ok"), ("tables", "ok")] and
         asked[-1] == ("closed", None) and set(asked[4:-1]) == {("text", "ok")}, "the texts' log lines: %s" % asked, failures)

    result, bodies, _ = look("the map", MAP_PLAY, *whole, topic="devkit.map")
    need(bodies[0]["items"] == [] and bodies[-1]["items"] == [], "without the agreement: %s" % bodies[-1:], failures)
    known = [b["items"] for b in bodies if b["items"]]
    need(known and [i["value"] for i in known[-1]] ==
         ["3 pictures at the finest size.", "1 picture at the finest size.", "Not in your copy of the game."],
         "the maps: %s" % known[-1:], failures)
    shown, none, stale = 1, "2 0", "3 0"  # GRACEUI_TILE_*
    plain, dark, cut = ("%d %d" % (shown, tile_sum(r.paths["devkit_tiles"][k])) for k in ("plain", "dark", "cut"))
    answered = [l[5:].split(": ") for l in played(r.paths)[3] if l.startswith("tile ")]  # in the order of the answers
    tiles = dict(answered)
    want = {"base 0 0 3 33": none, "base 1 0 3 32": dark, "base 1 0 37 0": cut, "base 1 0 3 31": none,
            "base 1 2 8 8": none, "expansion 1 0 3 33": stale, "under 1 0 3 33": plain, "base 2 0 3 33": none}
    got = {k: tiles.get("devkit.map." + k) for k in want}
    need(got == want, "the tiles: %s, wanted %s" % (got, want), failures)
    twice = [[how for tile, how in answered if tile == "devkit.map.base " + t] for t in ("1 0 3 33", "2 0 3 33")]
    need(twice == [[plain, stale], [stale, none]], "a tile, another revision's, and both without the agreement: %s" %
         twice, failures)
    asked = [(e.get("what"), e.get("result", e.get("why"))) for e in result.events("ELDENNET", "devkit")]
    need(asked[:3] == [("start", None), ("open", "ok"), ("maps", "ok")] and asked[-1] == ("closed", None) and
         set(asked[3:-1]) == {("tiles", "ok")}, "the map's log lines: %s" % asked, failures)
    need(sum(int(e.get("count", 0)) for e in result.events("ELDENNET", "devkit")) == 6, "the tiles the log counts",
         failures)

    del names[:]
    result, bodies, answers = look("the pictures", PICTURES_PLAY, *whole, topic="devkit.pictures")
    need([(n, a.get("error", "ok")) for n, a in answers] ==
         [("devkit.picture", "not_now"), ("devkit.agree", "ok"), ("devkit.picture.before", "not_now")] +
         [("devkit.picture.after", "ok")] * 3 + [("devkit.picture", "ok")] * 3 + [("devkit.picture", "invalid_value")] * 2 +
         [("devkit.agree", "ok")], "the pictures' commands: %s" % answers, failures)
    need(all(bodies[at][k] == [] for at in (0, -1) for k in ("rows", "items")), "without the agreement: %s" %
         bodies[-1:], failures)
    packs = [b for b in bodies if len(b["rows"]) == 3]
    need(packs and [(x["size"], x["format"]) for x in packs[0]["rows"]] ==
         [("1200 by 300 pixels", "BC1"), ("8 by 8 pixels", "BC3"), ("12 by 8 pixels", "BC1")] and
         {"Fen", "Quillonberry", "Marrow", "Westfennel \u2014"} == set(names), "the pack: %s, %s" %
         (packs[:1], sorted(set(names))), failures)
    beside = [{i["label"]: i["value"] for i in b["items"]} for b in bodies if "Number 12 could not" in b["sentence"]]
    need(beside and beside[0] == {"Number before": "7", "Number after": "30"}, "beside one that can't be read: %s" %
         beside[:1], failures)
    wide, small = r.paths["devkit_pictures"]
    drawn = lambda pixels: "%d %d" % (shown, tile_sum(pixels))
    want = [("1 4 0 0", drawn(magnified(small(0, 0, 0)[1], 16))),
            ("3 1 0 0", drawn(wide(0, 0, 0)[1])), ("3 1 4 1", drawn(wide(0, 4, 1)[1])), ("3 1 5 0", none),
            ("3 0 2 0", drawn(magnified(wide(0, 1, 0)[1], 2))), ("3 2 2 0", drawn(wide(1, 2, 0)[1])),
            ("3 3 1 0", drawn(wide(2, 1, 0)[1])), ("1 1 0 0", stale), ("4 4 0 0", none),
            ("5 4 0 0", drawn(magnified(small(0, 0, 0)[1], 16)))]
    answered = [l[5:].split(": ") for l in played(r.paths)[3] if l.startswith("tile ")]
    got = [(tile[len("devkit.picture "):], how) for tile, how in answered]
    need(sorted(got) == sorted(want), "the picture's tiles: %s, wanted %s" % (got, want),
         failures)
    asked = [(e.get("what"), e.get("result", e.get("why"))) for e in result.events("ELDENNET", "devkit")]
    need([a for a in asked if a[0] != "tiles"] ==
         [("start", None), ("open", "ok"), ("packs", "ok"), ("pack", "ok"), ("pack", "malformed"), ("pack", "ok"),
          ("pack", "ok"), ("closed", None)] and {a[1] for a in asked if a[0] == "tiles"} == {"ok"},
         "the pictures' log lines: %s" % asked, failures)

    agreed = "watch devkit\ncmd devkit.agree {\"on\":true}\n"
    faulty = look("the faulty game", agreed + "until devkit only a part\n", "--game", r.as_win(r.paths["faulty_game"]))[1]
    need(faulty and [c["state"] for c in faulty[-1]["checks"]].count("fail") > 3, "the faulty game: %s" % faulty[-1:],
         failures)
    look("no game", agreed + "until devkit no copy of Elden Ring\n")
    os.remove(r.paths["reader"])
    look("no reader", agreed + "until devkit not beside eldennet.dll\ncmd devkit.check {}\nwait 300\n"
         "until devkit not beside eldennet.dll\n", *whole)
    return failures


case("launcher-eldennet-devkit-page", ["--dll", "{eldennetdll}", "--version", "1"], exit=3,
     program="{off_game_host}", needs=("eldennet", "off_game_host", "fake_graceui", "devkit_child"),
     toolchains=("clang-cl",), env=EN_ENV, timeout=120, prepare=install_devkit_page, check=check_devkit_page,
     what="Tools › Devkit with the game closed, after a program of another release is refused: nothing starts before the "
          "agreement; then the reader opens an invented game and the self-test's lines are on the page; it ends when the "
          "agreement is taken back and when Developer views go off; Game texts lists the tables and shows a text and those "
          "beside it, none of them in the log; Game map answers each tile once, to the byte, and has none left without "
          "the agreement; Game pictures steps from icon to icon over one that can't be read, shows a pack's images one by "
          "one, each tile to the byte, and names none of them in the log; and what is said of a faulty game, of none and of a reader that is not there")


# The dashboard's own program (O232; proposal 0014 §3 to §5), after the same session: eldennet-dashboard.exe loads GraceUI
# and EldenNet with no game and serves the pages. A second start of it has the first open the browser and ends; a
# browser of the tests' own reads the pages and the saved character's journey; and it ends by itself once no tab has
# been on it for a while. Then it is started again, and the launcher asks it to end before it looks at the files of the
# game it starts; a tab is on that game's dashboard as the game ends, so the launcher starts the program again, and the
# tab finds the pages at the address it had. A last start of the launcher ends it. No start of it changes a saved file.
DASH_IDLE_MS = 6000


def dash_program(r, *more):
    """The command line of the dashboard's program, over the case's own files, with no dialog and no browser."""
    return [r.paths["dashboard"], "--no-dialogs", "--no-browser", "--appdata", r.as_win(r.paths["appdata"]), "--game",
            r.as_win(r.paths["game"]), "--dll", r.as_win(r.paths["eldennetdll"])] + list(more)


def log_from(path, at):
    if not os.path.exists(path):
        return ""
    with open(path, encoding="utf-8", errors="replace") as f:
        f.seek(at)
        return f.read()


class Dashboards:
    """The logs of the dashboard's program and of EldenNet in it, from this moment on."""

    def __init__(self, r):
        folder = os.path.join(r.paths["appdata"], "EldenNet", "logs")
        self.paths = [os.path.join(folder, n) for n in ("dashboard-program.log", "dashboard.log", "launcher.log")]
        self.at = [os.path.getsize(p) if os.path.exists(p) else 0 for p in self.paths]

    def result(self, code=0, out="", err="", killed=False):
        return Result(code, out, err, killed, "".join(log_from(p, a) for p, a in zip(self.paths, self.at)))

    def wait(self, event, timeout=60, **want):
        """The first line of the program's own with these values, or None."""
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            for e in self.result().events("DASHBOARD", event):
                if all(e.get(k) == str(v) for k, v in want.items()):
                    return e
            time.sleep(0.25)
        return None


def free_port():
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


def beside(r, argv, timeout=100):
    """A second program in the prefix a first one runs in (launch() ends the prefix's programs before its own)."""
    cmd = argv if r.args.native else [r.args.xvfb_run, "-a", "-s", "-screen 0 1024x768x24", r.args.wine] + argv
    # Into a file, not a pipe: the dashboard's program that the launcher starts after a session holds the launcher's
    # output, and a pipe would only end with it.
    with tempfile.TemporaryFile() as out:
        done = subprocess.run(cmd, stdout=out, stderr=subprocess.DEVNULL, env=r.env, timeout=timeout, check=False)
        out.seek(0)
        return done.returncode, out.read().decode("utf-8", "replace")


# A second character of the same account, played an hour before the first: its file is the first's, told apart by the
# save slot, by the Tarnished's line, and by one subject of the Encyclopedia its journey has opened.
SECOND_SLOT, SECOND_SUBJECT = 7, "person.maliketh"


def second_character(first):
    import sqlite3
    path = os.path.join(os.path.dirname(first), "pt-s%d-0badcafe.sqlite" % SECOND_SLOT)
    rows = store_query(first, "SELECT v FROM meta WHERE k = 'current_journey'")
    source, copy = sqlite3.connect("file:%s?mode=ro" % first, uri=True), sqlite3.connect(path)
    try:
        source.backup(copy)
        with copy:
            copy.execute("INSERT INTO meta (k, v) VALUES (?, '1')",
                         ("book.%s.%s@%s" % (rows[0][0], SECOND_SUBJECT, SECOND_SUBJECT.split(".")[1]),))
    finally:
        copy.close()
        source.close()
    before = os.path.getmtime(first) - 3600
    os.utime(path, (before, before))


def dash_character(view):
    """What the header and the Encyclopedia show of the character that is open: its journey's label and the subjects."""
    journeys = view.wait("eldennet", "journeys", lambda b: b.get("current") and not b["current"].startswith("c"), 20)
    label = next(c["label"] for c in journeys["choices"] if c["id"] == journeys["current"])
    topic = "encyclopedia/%s" % journeys["current"]
    view.sub("eldennet", topic)
    book = view.wait("eldennet", topic, lambda b: bool(b.get("rows")), 20)
    view.unsub("eldennet", topic)
    view.latest.pop(("eldennet", topic), None)
    return label, [row["title"] for row in book["rows"]]


def dash_served(r, d, out):
    """Beside the first start: a second one, then a browser that reads, picks the other character and leaves."""
    try:
        out["served"] = d.wait("served", port=DASH_PORTS[r.paths["case"]], tabs=0)
        out["second"] = beside(r, dash_program(r))
        out["shown"] = d.wait("browser", opened=0)
        view = browser.Browser(DASH_PORTS[r.paths["case"]], timeout=10)
        out["welcome"] = view.welcome
        for topic in ("status", "journeys", "settings"):
            view.sub("eldennet", topic)
            out[topic] = view.state("eldennet", topic, timeout=10)
        scope = out["journeys"].get("body", {}).get("current")
        topic = "named.journey/%s" % scope
        view.sub("eldennet", topic)
        out["people"] = view.state("eldennet", topic, timeout=10)
        out["first_shown"] = dash_character(view)
        # The header's pick, as a page makes it: it watches its topic under the id picked, and the choices follow.
        other = [c for c in view.latest[("eldennet", "journeys")]["choices"] if c["id"].startswith("c")]
        out["others"] = [c["label"] for c in other]
        view.unsub("eldennet", topic)
        view.latest.pop(("eldennet", "journeys"))
        view.sub("eldennet", "named.journey/%s" % other[0]["id"])
        out["second_shown"] = dash_character(view)
        out["tab"] = d.wait("served", port=DASH_PORTS[r.paths["case"]], tabs=1)
        view.close()
    except (browser.BrowserError, OSError, ValueError, KeyError, subprocess.TimeoutExpired) as e:
        out["error"] = repr(e)


def dash_gives_way(r, d, out):
    """Beside the next start: the launcher and a game with a tab on its dashboard, then the pages once it has ended, then
    the launcher once more, with no tab."""
    port = DASH_PORTS[r.paths["case"]]
    start = lambda frames: [r.paths["launcher"]] + [
        r.as_win(r.paths[a[1:-1]]) if re.fullmatch(r"\{\w+\}", a) else a
        for a in LGAME + ["--dll", "{eldennetdll}"] + game("--d3d12", "--calm", frames=frames)]
    try:
        out["served"] = d.wait("served", port=port, tabs=0)
        played = {}
        session = threading.Thread(target=lambda: played.update(zip(("code", "out"), beside(r, start(1500), 200))),
                                   daemon=True)
        session.start()
        out["asked"] = d.wait("end", why="asked")
        deadline, view = time.monotonic() + 60, None
        while view is None and time.monotonic() < deadline:
            try:
                view = browser.Browser(port, timeout=5)
                view.sub("eldennet", "status")
                out["in_game"] = view.state("eldennet", "status", timeout=10)
                if out["in_game"].get("body", {}).get("word") == "Game closed":  # the program, on its way out
                    view.close()
                    raise browser.BrowserError("the program that gives way still answers")
            except (browser.BrowserError, OSError):
                view = None
                time.sleep(0.5)
        try:
            while True:
                view.frame(timeout=60)  # until the game ends and the connection with it
        except (browser.BrowserError, OSError, AttributeError):
            pass
        session.join(timeout=60)
        out["played"] = played
        out["again"] = d.wait("begin", after_game=1)
        deadline, view = time.monotonic() + 60, None
        while view is None and time.monotonic() < deadline:  # as the page does: it tries the same address again
            try:
                view = browser.Browser(port, timeout=5)
            except (browser.BrowserError, OSError):
                time.sleep(0.5)
        out["back"] = view is not None
        if view is not None:
            view.sub("eldennet", "status")
            out["after"] = view.state("eldennet", "status", timeout=10)
            view.close()
        out["last"] = beside(r, start(300), 200)
    except (browser.BrowserError, OSError, ValueError, KeyError, subprocess.TimeoutExpired) as e:
        out["error"] = repr(e)


DASH_PORTS = {}  # by the case's folder: the one address of its game and of its dashboard


def install_dashboard(paths):
    DASH_PORTS[paths["case"]] = free_port()
    paths["text_port"] = str(DASH_PORTS[paths["case"]])


def check_dashboard(r):
    failures = check_store_open(r)
    port = DASH_PORTS.pop(r.paths["case"])
    DASH_PORTS[r.paths["case"]] = port
    saves = os.path.join(r.paths["appdata"], "EldenNet", "saves")
    second_character(store_files(r)[0])
    before = files_state(saves)

    d, out = Dashboards(r), {}
    ran = launch(r.args, dash_program(r, "--idle-ms", str(DASH_IDLE_MS)), r.env, 120, None, False, None,
                 lambda: dash_served(r, d, out))
    one = d.result(*ran)
    need("error" not in out, "the browser: %s" % out.get("error"), failures)
    need(one.code == 0 and not one.killed, "the program: exit %s, %s" % (one.code, one.out[-600:]), failures)
    failures += any_line_kv(one, "DASHBOARD", "first", {"step": "serve", "game": "0"})
    failures += any_line_kv(one, "DASHBOARD", "serve_only", {"known": "1", "answer": "0"})
    failures += any_line_kv(one, "DASHBOARD", "browser", {"opened": "0", "port": str(port)})
    failures += any_line_kv(one, "DASHBOARD", "end", {"why": "idle"})
    failures += any_line_kv(one, "DASHBOARD", "stopped", {"ok": "1"})
    need(out.get("second", (None,))[0] == 0, "the second start: %s" % (out.get("second"),), failures)
    failures += any_line_kv(one, "DASHBOARD", "first", {"step": "other"})
    need(len(one.events("DASHBOARD", "browser")) == 2, "the browser opened %d times, wanted at the start and at the "
         "second start" % len(one.events("DASHBOARD", "browser")), failures)
    need(out.get("tab") is not None, "no tab was counted", failures)
    need("closed" in str(out.get("status", {}).get("body", {}).get("reason", "")), "Home's state: %s" %
         out.get("status", {}).get("body"), failures)
    need(bool(out.get("people", {}).get("body", {}).get("rows")), "the saved character's page is empty", failures)
    slot = lambda label: label.startswith("Slot %d " % (SECOND_SLOT + 1))
    (first, book), (second, opened) = out.get("first_shown", ("", [])), out.get("second_shown", ("", []))
    need(first and not slot(first) and len(out["others"]) == 1 and slot(out["others"][0]) and slot(second),
         "the header: first %r, offered %r, picked %r" % (first, out.get("others"), second), failures)
    need(len(book) > 100 and set(opened) - set(book) == {"Maliketh"} and not set(book) - set(opened),
         "the Encyclopedia of the two: %d and %d subjects, %s" % (len(book), len(opened),
                                                                sorted(set(opened) ^ set(book))), failures)
    for never in ("gate", "discovery", "reader", "commit", "store_failed", "store_tripped", "banner"):
        need(not one.events("ELDENNET", never), "off game the log has %s" % one.events("ELDENNET", never), failures)
    need(files_state(saves) == before, "the look changed a saved file", failures)

    d, out = Dashboards(r), {}
    ran = launch(r.args, dash_program(r), r.env, 120, None, True, None, lambda: dash_gives_way(r, d, out))
    two = d.result(*ran)
    need("error" not in out, "beside the game: %s" % out.get("error"), failures)
    need(two.code == 0 and out.get("asked") is not None, "it did not give way: exit %s" % two.code, failures)
    failures += any_line_kv(two, "LAUNCHER", "dashboard", {"asked": "1", "gone": "1"})
    shown = out.get("in_game", {}).get("body") or {}
    need(shown and shown.get("word") != "Game closed", "the game's dashboard was not at the same address: %s" % shown,
         failures)
    failures += any_line_kv(two, "LAUNCHER", "dashboard", {"started": "1", "tabs": "1"})
    need(out.get("again") is not None and out.get("back"), "after the session the tab found nothing: %s" % out, failures)
    need(len(two.events("DASHBOARD", "browser")) == 1, "a browser was opened after the session", failures)
    need(out.get("last", (None,))[0] == 0 and len(two.events("LAUNCHER", "dashboard", "asked")) == 2,
         "the last start of the launcher: %s" % (out.get("last"),), failures)
    return failures + store_log_is_clean(one) + store_log_is_clean(two)


case("launcher-eldennet-graceui-dashboard", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--play-time-s", str(STORE_PLAY_S), "--press-keys", TALK_KEYS,
          "--type-at", "1560:" + TALK_TYPED, "--grace-report", TALK_REPORTS, frames=2700),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe", "dashboard"), toolchains=("clang-cl",),
     env=dict(STORE_ENV, GRACEUI_TEST_PORT="{text_port}"), timeout=240,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=lambda paths: (install_store([TALK_REPLY])(paths),
                                                                             install_dashboard(paths))),
     check=check_dashboard,
     what="eldennet-dashboard.exe: the pages with the game closed, a second start, its tabs counted, its end by itself, "
          "its end when the launcher starts the game, and its start after a session with a tab open")


# Two sessions of the same save: the first's conversation, then a second session an hour and a bit in, its file found
# again (not made), the first conversation closed by the open's recovery (the game left with it open), and the second
# conversation's prompt holding the first's lines (block 6a, the previous conversation's tail): memory across sessions.
def check_store_sessions(r):
    server = TALK_RUNS.pop(r.paths["case"], None)
    prompts = server.prompts_seen() if server is not None else []
    if server is not None:
        server.close()
    first, second = r.runs[0], r.runs[-1]
    failures = check_lines(("ELDENNET", "store_open", {"rollback": "clean", "created": 1}))(first)
    failures += check_lines(("ELDENNET", "store_open", {"rollback": "clean", "created": 0, "journey": 1}),
                            ("LAUNCHER", "end", {"kind": "clean"}))(second)
    failures += any_line(second, "ELDENNET", "commit", kind="player_said", chars=len(STORE_TYPED))
    files = store_files(r)
    need(len(files) == 1, "playthrough files: %s" % files, failures)
    if len(files) == 1:
        need(store_query(files[0], "SELECT count(*) FROM conversations") == [(2,)], "not two conversations", failures)
        said = store_query(files[0], "SELECT text FROM events WHERE kind = 'PlayerSaid' ORDER BY id")
        need(said == [(TALK_TYPED,), (STORE_TYPED,)], "the Tarnished's lines in the file: %s" % said, failures)
        ends = store_query(files[0], "SELECT end_reason FROM conversations ORDER BY id")
        need(ends and ends[0][0] is not None, "the first conversation not closed: %s" % ends, failures)
        backups = os.path.join(os.path.dirname(files[0]), "backups")
        need(os.path.isdir(backups) and any(n.endswith(".1.sqlite") for n in os.listdir(backups)),
             "no start backup at the second session", failures)
    need(len(prompts) >= 2, "the model server saw %d prompts" % len(prompts), failures)
    if len(prompts) >= 2:
        need(TALK_TYPED in prompts[-1], "the second session's prompt lacks the first's line: %d prompts, the last "
             "%s" % (len(prompts), prompts[-1][-1500:]), failures)
    for run in r.runs:
        failures += store_log_is_clean(run, (TALK_TYPED, STORE_TYPED))
    return failures


case("launcher-eldennet-graceui-store-sessions", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--play-time-s", str(STORE_PLAY_S), "--press-keys", TALK_KEYS,
          "--type-at", "1560:" + TALK_TYPED, frames=2700),
     again=[LGAME + ["--dll", "{eldennetdll}", "--console"] +
            game("--d3d12", "--calm", "--play-time-s", str(STORE_PLAY_S + 300), "--press-keys", TALK_KEYS,
                 "--type-at", "1560:" + STORE_TYPED, frames=2700)],
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",), env=STORE_ENV,
     timeout=240, prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_store([TALK_REPLY, STORE_REPLY])),
     check=check_store_sessions,
     what="Two sessions of one save: the file made in the first and found in the second, its start backup taken, the "
          "first conversation closed at the open, and the second conversation's prompt holding the first's line")


# A crash with the conversation open, its line and reply already shown: both were written as they showed (a shown line
# is never lost), and the next session's open closes the conversation as crashed (MEM §3.8).
def check_store_crash(r):
    server = TALK_RUNS.pop(r.paths["case"], None)
    if server is not None:
        server.close()
    first, second = r.runs[0], r.runs[-1]
    failures = want(first, "LAUNCHER", "end", kind="crash")
    failures += any_line(first, "ELDENNET", "commit", kind="npc_said", page=0)
    failures += check_lines(("ELDENNET", "store_open", {"rollback": "clean", "created": 0, "closed": 1}),
                            ("LAUNCHER", "end", {"kind": "clean"}))(second)
    files = store_files(r)
    need(len(files) == 1, "playthrough files: %s" % files, failures)
    if len(files) == 1:
        rows = store_query(files[0], "SELECT end_reason FROM conversations")
        need(rows == [("crash",)], "the conversation after the crash: %s" % rows, failures)
        said = store_query(files[0], "SELECT kind FROM events WHERE kind IN ('PlayerSaid', 'NpcSaid') ORDER BY id")
        need(said == [("PlayerSaid",), ("NpcSaid",)], "the shown lines after the crash: %s" % said, failures)
    for run in r.runs:
        failures += store_log_is_clean(run)
    return failures


case("launcher-eldennet-graceui-store-crash", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--play-time-s", str(STORE_PLAY_S), "--press-keys", "1500:b,1700:return",
          "--type-at", "1560:" + TALK_TYPED, "--crash", "av-read", "--crash-at", "2100", frames=2700),
     again=[LGAME + ["--dll", "{eldennetdll}", "--console"] +
            game("--d3d12", "--calm", "--play-time-s", str(STORE_PLAY_S + 300), frames=900)],
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",), env=STORE_ENV,
     timeout=240, prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_store([TALK_REPLY])),
     check=check_store_crash,
     what="The game crashes with a conversation open, its line and reply shown: both are in the file, and the next "
          "session's open closes the conversation as crashed")


# The rollback choice's panel (MEM §9.1, O144; WHY§690), driven with keys: a first session an hour in talks, and a
# second loads a save from a minute in, so what came after matters (a conversation's turns): the store asks, and
# EldenNet's own panel comes up centred on GraceUI's modal layer, holding input as the modal holder (kind 3). → moves
# its focus to Keep and ← back; the player's exit (the menu key twice) closes it with no answer; it is asked again 10 s
# later, its focus on Forget again, and Enter answers Forget: the conversation is forgotten, as if not yet happened.
ROLLBACK_KEYS = "1500:right,1560:left,1620:f5,1640:f5,2460:return"
ROLLBACK_REPORTS = "1440,1530,1590,1720,2400,2520"


def check_store_rollback(r):
    server = TALK_RUNS.pop(r.paths["case"], None)
    if server is not None:
        server.close()
    first, second = r.runs[0], r.runs[-1]
    failures = check_lines(("ELDENNET", "store_open", {"rollback": "clean", "created": 1}))(first)
    failures += check_lines(("ELDENNET", "store_open", {"rollback": "choice", "created": 0}),
                            ("ELDENNET", "store_resolved", {"rollback": "trimmed"}),
                            ("LAUNCHER", "end", {"kind": "clean"}))(second)
    shown = [e for e in second.events("ELDENNET", "choice") if e.get("what") == "shown"]
    need(len(shown) == 2 and shown[0].get("panel") != shown[1].get("panel"),
         "the panel shown %s, wanted twice with two ids" % shown, failures)
    focus = [e.get("focus") for e in second.events("ELDENNET", "choice") if e.get("what") == "focus"]
    need(focus[:2] == ["1", "0"], "the panel's focus moved %s, wanted 1 then 0" % focus, failures)
    failures += any_line(second, "ELDENNET", "choice", what="closed", reason="input_lost")
    answers = [e for e in second.events("ELDENNET", "choice") if e.get("what") == "answer"]
    need(len(answers) == 1 and answers[0].get("answer") == "forget" and shown and
         answers[0].get("panel") == shown[-1].get("panel"), "the answers: %s" % answers, failures)
    # The modal holder while it is up, none after the player's exit and after the answer.
    failures += want_grace(second, 1440, holder=2, holder_kind=3)  # EldenNet's, on the modal layer
    failures += want_grace(second, 1720, holder=0)
    failures += want_grace(second, 2400, holder=2, holder_kind=3)
    failures += want_grace(second, 2520, holder=0)
    files = store_files(r)
    need(len(files) == 1, "playthrough files: %s" % files, failures)
    if len(files) == 1:
        need(store_query(files[0], "SELECT count(*) FROM conversations") == [(0,)],
             "the conversation after Forget: %s" % store_query(files[0], "SELECT count(*) FROM conversations"),
             failures)
    for run in r.runs:
        failures += store_log_is_clean(run)
    return failures


case("launcher-eldennet-graceui-store-rollback", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--play-time-s", str(STORE_PLAY_S), "--press-keys", TALK_KEYS,
          "--type-at", "1560:" + TALK_TYPED, frames=2700),
     again=[LGAME + ["--dll", "{eldennetdll}", "--console"] +
            game("--d3d12", "--calm", "--play-time-s", "60", "--press-keys", ROLLBACK_KEYS,
                 "--grace-report", ROLLBACK_REPORTS, frames=2700)],
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",), env=STORE_ENV,
     timeout=240, prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_store([TALK_REPLY])),
     check=check_store_rollback,
     what="The rollback choice with keys: an older save loaded after a conversation, EldenNet's panel centred on the "
          "modal layer holding input, its focus moved by the arrows, closed by the player's exit and asked again 10 s "
          "later, and Forget answered with Enter: the conversation forgotten")


# A memory written, and Forget from the pages (MEM §3, §9.5; S12.3.b), through GraceUI, the space, the core and the
# store's thread. A conversation of two lines each way makes a memory job (§3.1); a local model writes it once the game
# has been calm for 45 s (§3.2), and it shows on the character's page. Forget is refused while they talk and while it is
# not confirmed, then answered once the store has done it: the backup taken first holds the conversation and the journal,
# the file and every page the browser watches no longer do. Then the journey's.
FORGET_KEEPER = "1.lantern_keeper"
FORGET_KEYS = "1500:b,1700:return,2300:return,2900:escape"
FORGET_TYPED = "Does the lamp ever go out"
FORGET_REPLY = ["Not while I sit by it. ", "Ask me again in winter."]
FORGET_MEMORY = {"summary": "A traveller asked after the lamp, and stayed to hear the answer.", "keep": [],
                 "keepsakes": [{"id": None, "text": "They asked whether the lamp ever goes out.", "basis": "said",
                                "weight": 0.5, "about": "tarnished", "emotion": "calm", "tags": [],
                                "refs": ["L3"], "check_key": None}],
                 "told_name": None, "disposition_delta": 1}


def install_forget(paths):
    leave_calls(paths, "requests.log", "replies.log", "dashboard-requests.log", "dashboard-replies.1.log")
    install_store([TALK_REPLY, FORGET_REPLY])(paths)
    TALK_RUNS[paths["case"]].memories = [json.dumps(FORGET_MEMORY)]
    path = os.path.join(paths["appdata"], "EldenNet", "config", "providers.toml")
    with open(path) as f:
        text = f.read()
    with open(path, "w") as f:  # by its schema the fake server knows a memory's call from a talk's
        f.write(text.replace('kind = "local"\n', 'kind = "local"\njson_mode = "json_schema"\n') +
                '\n[slots.memory]\nprovider = "lantern-box"\nmodel = "invented-lantern-a"\n')


def browse_forget(paths, out):
    port = grace_port(paths, time.monotonic() + 120)
    if port is None:
        out["error"] = "no report named the server running"
        return
    view = None
    E = "eldennet"
    rows = lambda b: b.get("rows", [])
    try:
        view = browser.Browser(port, timeout=15)
        for topic in ("payloads", "memories/1", "conversations/1", "journal/" + FORGET_KEEPER):
            view.sub(E, topic)
        view.wait(E, "payloads", lambda b: any(x.get("ended") == "shown" for x in rows(b)), timeout=150)
        ask = lambda name, **args: view.command(E, name, args)
        out["open"] = ask("memory.forget_npc", key=FORGET_KEEPER, confirm=True)
        view.wait(E, "memories/1", lambda b: any(x.get("id") == FORGET_KEEPER for x in rows(b)), timeout=60)
        listed = view.wait(E, "conversations/1", lambda b: len(rows(b)) == 1, timeout=15)
        talk = "conversation/" + rows(listed)[0]["id"]
        view.sub(E, talk)
        out["said"] = view.wait(E, talk, lambda b: len(b.get("lines", [])) >= 4, timeout=60)
        out["journal"] = view.wait(E, "journal/" + FORGET_KEEPER,
                                   lambda b: b.get("sentence") == FORGET_MEMORY["summary"], timeout=60)
        out["unconfirmed"] = ask("memory.forget_npc", key=FORGET_KEEPER)
        out["calls"] = {name: call_text(paths, name) for name in CALL_FILES}
        out["npc"] = ask("memory.forget_npc", key=FORGET_KEEPER, confirm=True)
        out["memories"] = view.wait(E, "memories/1", lambda b: not rows(b), timeout=15)
        out["conversations"] = view.wait(E, "conversations/1", lambda b: not rows(b), timeout=15)
        for topic in (talk, "journal/" + FORGET_KEEPER):  # the pages open on them emptied, not left as they were
            view.wait(E, topic, lambda b: b == {}, timeout=15)
        out["journey"] = ask("memory.forget_journey", confirm=True)
    except (browser.BrowserError, OSError, ValueError, KeyError) as e:
        out["error"] = repr(e)
    finally:
        if view is not None:
            view.close()


def check_forget(r):
    server = TALK_RUNS.pop(r.paths["case"], None)
    counts = server.snapshot() if server is not None else {}
    if server is not None:
        server.close()
    d = r.during
    if "error" in d:
        return ["the browser: %s" % d["error"]]
    failures = check_lines(("ELDENNET", "store_open", {"rollback": "clean", "created": 1}),
                           ("LAUNCHER", "end", {"kind": "clean"}))(r)
    need(d["open"].get("error") == "busy", "a Forget while they talk: %s" % d["open"], failures)
    need(d["unconfirmed"].get("error") == "confirm_required", "one not confirmed: %s" % d["unconfirmed"], failures)
    for which in ("npc", "journey"):
        need(d[which].get("ok") is True, "the %s's Forget: %s" % (which, d[which]), failures)
        failures += any_line(r, "ELDENNET", "memory_forget", what=which, end="done")
    need(any(TALK_TYPED in line.get("text", "") for line in d["said"].get("lines", [])),
         "the conversation as read before: %s" % d["said"], failures)
    # What was asked of a model and what it answered, in the calls' files until the Forget, which deletes every one.
    held = d.get("calls") or {}
    need(TALK_TYPED in held.get("requests.log", "") and held.get("requests.1.log") == CALLS_LEFT and
         FORGET_MEMORY["summary"] in held.get("replies.log", ""), "the calls' files before: %s" %
         {name: len(text) for name, text in held.items()}, failures)
    left = [name for name in os.listdir(os.path.dirname(call_file(r.paths, ""))) if "requests" in name or
            "replies" in name]
    need(not left, "the calls' files after the Forgets: %s" % left, failures)
    failures += any_line(r, "ELDENNET", "call_files", op="forget", ok=1)
    need(counts.get("memories") == 1, "the model server answered %s" % counts, failures)
    need([k.get("keepsake") for k in (d["journal"].get("keepsakes") or {}).get("rows", [])] ==
         [FORGET_MEMORY["keepsakes"][0]["text"]], "the memory on its page: %s" % d["journal"], failures)
    files = store_files(r)
    need(len(files) == 1, "playthrough files: %s" % files, failures)
    if len(files) == 1:
        count = lambda path, table: store_query(path, "SELECT count(*) FROM %s" % table)[0][0]
        for table in ("conversations", "npc_facts", "npc_journal", "memory_jobs", "events"):
            need(count(files[0], table) == 0, "%s after the Forgets: %d" % (table, count(files[0], table)), failures)
        need(count(files[0], "forgotten") == 2, "the acts' own rows: %d" % count(files[0], "forgotten"), failures)
        folder, name = os.path.split(files[0])
        nth = lambda n: os.path.join(folder, "backups", name[:-len(".sqlite")] + ".%d.sqlite" % n)
        need(os.path.exists(nth(1)) and os.path.exists(nth(2)), "the two backups: %s" %
             (os.listdir(os.path.join(folder, "backups")) if os.path.isdir(os.path.join(folder, "backups")) else None),
             failures)
        if os.path.exists(nth(2)):  # the first Forget's, moved along by the second's
            for table in ("conversations", "npc_journal"):
                need(count(nth(2), table) == 1, "the first Forget's backup holds %d of %s" %
                     (count(nth(2), table), table), failures)
    return failures + store_log_is_clean(r)


case("launcher-eldennet-graceui-forget", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--play-time-s", str(STORE_PLAY_S), "--press-keys", FORGET_KEYS,
          "--type-at", "1560:" + TALK_TYPED + ",2160:" + FORGET_TYPED, "--grace-report", TALK_CALLS_REPORTS,
          frames=5400),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",), env=STORE_ENV,
     timeout=240, prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_forget),
     during=browse_forget, check=check_forget,
     what="A memory written after a conversation, on the character's page; then Forget this character and Forget this "
          "journey from the pages: refused while they talk, asked to be confirmed, answered once the store has done "
          "it, the conversation and the journal gone from the file and from every page open on them, and still in the "
          "backup taken first; and requests.log and replies.log deleted, the last run's and the dashboard's too")


# No input leaks across the box, GraceUI's menu and F11's view (GraceUI's invariants 7, 8 and 17): the box takes the
# typing and F11 while it holds input, and the game's window gets none of it; the player's exit (the menu key twice)
# ends the box's holder with its draft kept, which the box opened again gives back; Esc closes the box and never reaches
# the game; after it, typing reaches the game and F11 opens the view.
LEAK_KEYS = "1500:b,1620:f11,1680:f5,1700:f5,1800:escape,1900:b,1960:return,2000:escape,2200:f11"
LEAK_REPORTS = "1440,1540,1660,1690,1760,1860,1940,1990,2040,2160,2260"
LEAK_SETTINGS = 'schema = 2\ndebug = { panel = true, record_sessions = false, log_level = "debug" }\n'


def check_talk_leaks(r):
    server = TALK_RUNS.pop(r.paths["case"], None)
    if server is not None:
        server.close()
    grace = {e.get("frame"): e for e in r.events("FAKEGAME", "grace")}
    keys = lambda f: int(grace.get(str(f), {}).get("game_keys", "-1"))
    chars = lambda f: int(grace.get(str(f), {}).get("game_chars", "-1"))
    failures = []
    failures += check_lines(("ELDENNET", "surfaces", {"state": "ready", "talk": "bound"}),
                            ("ELDENNET", "content_load", {"ok": 1, "bound": 1 + shipped_rows()}),
                            ("LAUNCHER", "end", {"kind": "clean"}))(r)
    # The box holds input: the B, the typing and F11 reach neither the game's window nor the view.
    failures += want_grace(r, 1540, holder=2) + want_grace(r, 1660, holder=2)
    need(keys(1660) == keys(1440) and chars(1660) == chars(1440),
         "keys or characters reached the game while the box held input: %s %s, %s %s" %
         (keys(1440), keys(1660), chars(1440), chars(1660)), failures)
    presses = [e for e in r.events("ELDENNET", "view") if "presses" in e]
    need(len(presses) == 1, "F11 reached the view %d times (once, after the box closed)" % len(presses), failures)
    # The menu key twice: the player's exit ends the box's holder; its draft kept.
    failures += any_line(r, "ELDENNET", "chat", what="close", reason="input_lost", draft=3)
    failures += want_grace(r, 1760, holder=lambda h: h != "2")
    # The box again: its draft back, sent; Esc closes it and never reaches the game.
    failures += want_grace(r, 1940, holder=2)
    failures += any_line(r, "ELDENNET", "chat", what="submit", chars=3)
    failures += want_grace(r, 2040, holder=0)
    need(keys(2040) == keys(1940), "the Esc that closed the box reached the game (%s, %s)" % (keys(1940), keys(2040)),
         failures)
    # After it the game has its keys, and F11 opens the view.
    failures += any_line(r, "ELDENNET", "view", presses=1, open=1)
    failures += en_log_is_clean(r)
    return failures


case("launcher-eldennet-graceui-talk-leaks", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--press-keys", LEAK_KEYS, "--type-at", "1560:abc,2100:x",
          "--grace-report", LEAK_REPORTS, frames=2400),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval"), timeout=240,
     prepare=install_eldennet(LEAK_SETTINGS, probe=True, then=install_talk), check=check_talk_leaks,
     what="No input leak across the chat box, GraceUI's menu and F11's view: the typing and F11 the box's while it "
          "holds input and none of it the game's, the player's exit keeping the draft, the box's Esc never the game's, "
          "and the game's keys and the view again once the box has closed")
# The talk hotkey's pad chord (S11.4.c; GraceUI D204, ABI 1.3, "pad-chords"), D-pad Up then View, against GraceUI's real
# test build: the fake game reads pad 0 through GraceUI's XInput filter once a frame (--pad-chord-at; Wine has no pad):
# Up alone for 250 ms, then Up and View for 650 ms. The game sees Up (the anchor) and never View; the hotkey fires once,
# and EldenNet opens the box as for B, by the chord (`via=pad_chord`: GraceUI 0.2.38's hotkey_by, D243, says the chord
# alone pressed it; `via=talk_key` from an older GraceUI, whose event does not say); no key is pressed. Then a line
# typed and sent, and Esc closing the box.
CHORD_KEYS = "1700:return,2400:escape"
CHORD_REPORTS = "1440,1600,1680,2460"


def check_talk_chord(r):
    server = TALK_RUNS.pop(r.paths["case"], None)
    counts = server.snapshot() if server is not None else {}
    if server is not None:
        server.close()
    grace = {e.get("frame"): e for e in r.events("FAKEGAME", "grace")}
    keys = lambda f: int(grace.get(str(f), {}).get("game_keys", "-1"))
    chars = lambda f: int(grace.get(str(f), {}).get("game_chars", "-1"))
    failures = check_lines(("ELDENNET", "surfaces", {"state": "ready", "talk": "bound", "chord": "asked"}),
                           ("ELDENNET", "content_load", {"ok": 1, "bound": 1 + shipped_rows()}),
                           ("FAKEGAME", "pad_chord", {"frame": 1500, "view_seen": 0}),
                           ("LAUNCHER", "end", {"kind": "clean"}))(r)
    # The chord as the game read it: the anchor seen, View held 650 ms and never seen, the packet number moved when
    # GraceUI hid both (the fire), so that the game reads the change.
    failures += want(r, "FAKEGAME", "pad_chord", up_seen=(1, 1e9), view_reads=(20, 1e9), packets=(1, 1e9))
    need(not [e for e in r.events("FAKEGAME", "key_down") if e.get("key") == "0x42"], "B was pressed", failures)
    # The hotkey's event, by the chord where GraceUI says so: the box opened by the core, input held.
    version, _ = graceui_version(r)
    by_chord = tuple(int(n) for n in version.split(".")) >= (0, 2, 38)
    failures += any_line(r, "ELDENNET", "chat", what="open_key", via="pad_chord" if by_chord else "talk_key")
    need([e for e in r.events("ELDENNET", "chat") if e.get("what") == "opened"], "no box opened", failures)
    failures += want_grace(r, 1440, holder=0) + want_grace(r, 1600, holder=2, refused=0)
    # The line typed reaches the box and is sent, none of it the game's.
    failures += want_grace(r, 1680, holder=2)
    need(keys(1680) == keys(1440) and chars(1680) == chars(1440),
         "keys or characters reached the game while the box held input: %s %s, %s %s" %
         (keys(1440), keys(1680), chars(1440), chars(1680)), failures)
    failures += want(r, "ELDENNET", "chat", which="first", what="submit", chars=str(len(TALK_TYPED)))
    failures += any_line(r, "ELDENNET", "commit", kind="player_said", chars=len(TALK_TYPED))
    need(counts.get("open_chats", 0) >= 1, "the model server answered %s" % counts, failures)
    # Esc: the box closed, input given back.
    failures += any_line(r, "ELDENNET", "chat", what="close", reason="escape")
    failures += want_grace(r, 2460, holder=0)
    text = "\n".join(l for l in r.lines if l.startswith("ELDENNET "))
    need(TALK_TYPED.split()[0] not in text.split(), "the log holds chat text", failures)
    return failures + en_log_is_clean(r)


case("launcher-eldennet-graceui-talk-chord", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--pad-chord-at", "1500", "--press-keys", CHORD_KEYS, "--type-at", "1620:" + TALK_TYPED,
          "--grace-report", CHORD_REPORTS, frames=2520),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval"), timeout=240,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_talk), check=check_talk_chord,
     what="The talk hotkey's pad chord through GraceUI's test build: D-pad Up then View read through its XInput filter "
          "opens the chat box with no key pressed, the game seeing the anchor and never View; a line typed and sent, "
          "none of it the game's, and Esc closing the box")
# A blow closes the menu (GraceUI's invariant 9, D78; en-core's Conversation::danger): the menu open in the world on F5,
# the player struck at frame 1061, with no lock-on, no boss and no fight read; EldenNet claims danger for three seconds
# after the health was lost, GraceUI closes the menu at once, F5 during them opens nothing, and F5 after them opens it
# again. The blow falls at a frame and the claim's checks come soon after it: on a busy machine three seconds are far
# fewer frames than 180.
BLOW_KEYS = "900:f5,1090:f5,1330:f5,1420:f5"
BLOW_REPORTS = "860,1040,1080,1110,1310,1390,1470"


def check_menu_blow(r):
    failures = check_lines(("ELDENNET", "surfaces", {"state": "ready"}), ("LAUNCHER", "end", {"kind": "clean"}))(r)
    failures += want_grace(r, 860, menu_open=0, world="0x0")
    failures += want_grace(r, 1040, menu_open=1, world="0x0")  # open: a calm world
    failures += any_line(r, "ELDENNET", "world", flags="0x1", status=0)
    failures += want_grace(r, 1080, menu_open=0, world="0x1", close_reason=3)  # struck: closed for danger
    failures += want_grace(r, 1110, menu_open=0, world="0x1")  # F5 at 1090: not now
    failures += want_grace(r, 1310, menu_open=0, world="0x0")  # the three seconds over
    failures += want_grace(r, 1390, menu_open=1) + want_grace(r, 1470, menu_open=0)
    return failures + en_log_is_clean(r)


case("launcher-eldennet-graceui-menu-blow", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--press-keys", BLOW_KEYS, "--hit-at-frame", "1061", "--grace-report", BLOW_REPORTS,
          frames=1540),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval"), timeout=240,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_talk), check=check_menu_blow,
     what="A blow closes GraceUI's menu: the player's health drops while the menu is open in the world, EldenNet claims "
          "danger for three seconds, the menu closes at once and opens again only after them")
# Danger closes the box (GraceUI's invariant 9, D78): EldenNet is the world-state provider, and claims danger
# while the player is locked on to a target (en-core's Conversation::danger), which its conversation's own rules (en-core's
# safe_context) do not count, so that the box is closed by GraceUI alone: the holder ended with GRACEUI_CLOSED_DANGER,
# which EldenNet takes as input lost, its draft kept (NPC §5.4). The box opened, "abc" typed, the lock-on from frame
# 1700 to 1900; T during it (1800) reopens the box in the core, whose rules see no danger, and GraceUI answers not now
# (danger): the conversation ends with no line said, and the draft stays kept (WHY§586); T again after it (2000) gives
# the draft back, which is sent; nothing typed reaches the game.
DANGER_KEYS = "1500:b,1800:b,2000:b,2100:return,2400:escape"
DANGER_REPORTS = "1440,1540,1680,1760,1860,1960,2060,2460"


def check_talk_danger(r):
    server = TALK_RUNS.pop(r.paths["case"], None)
    if server is not None:
        server.close()
    grace = {e.get("frame"): e for e in r.events("FAKEGAME", "grace")}
    keys = lambda f: int(grace.get(str(f), {}).get("game_keys", "-1"))
    chars = lambda f: int(grace.get(str(f), {}).get("game_chars", "-1"))
    failures = check_lines(("ELDENNET", "surfaces", {"state": "ready", "talk": "bound"}),
                           ("ELDENNET", "content_load", {"ok": 1, "bound": 1 + shipped_rows()}),
                           ("LAUNCHER", "end", {"kind": "clean"}))(r)
    failures += any_line(r, "FAKEGAME", "lock_on", frame=1700, on=1) + any_line(r, "FAKEGAME", "lock_on", frame=1900,
                                                                                on=0)
    # The box holds input, "abc" in it; EldenNet claims no danger yet.
    failures += want_grace(r, 1540, holder=2) + want_grace(r, 1680, holder=2, world="0x0")
    # Locked on: EldenNet's claim, and GraceUI ends the holder at once for danger (3); the box closed as input lost
    # with its three characters kept. Nothing typed reached the game, before the close or by it.
    failures += any_line(r, "ELDENNET", "world", flags="0x1", status=0)
    failures += want_grace(r, 1760, holder=0, world="0x1", providers=1, close_reason=3)
    failures += any_line(r, "ELDENNET", "chat", what="close", reason="input_lost", draft=3)
    need(not any(e.get("what") == "close" and e.get("reason") == "shut" for e in r.events("ELDENNET", "chat")),
         "the core closed the box itself", failures)
    need(keys(1760) == keys(1440) and chars(1760) == chars(1440),
         "keys or characters reached the game: %s %s, %s %s" % (keys(1440), keys(1760), chars(1440), chars(1760)),
         failures)
    # T during the danger: not now, the box never shown, the conversation ended, the draft not lost.
    failures += any_line(r, "ELDENNET", "chat", what="close", reason="not_now", detail="danger")
    failures += any_line(r, "ELDENNET", "conversation", ended="closed")
    failures += want_grace(r, 1860, holder=0, world="0x1")
    # The danger over (1900): the claim withdrawn; T opens the box again with its draft, which is sent.
    failures += want_grace(r, 1960, holder=0, world="0x0")
    failures += want_grace(r, 2060, holder=2)
    failures += any_line(r, "ELDENNET", "chat", what="submit", chars=3)
    failures += any_line(r, "ELDENNET", "chat", what="close", reason="escape")
    failures += want_grace(r, 2460, holder=0)
    return failures + en_log_is_clean(r)


case("launcher-eldennet-graceui-talk-danger", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--press-keys", DANGER_KEYS, "--type-at", "1560:abc", "--lock-on-at", "1700,1900",
          "--grace-report", DANGER_REPORTS, frames=2520),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval"), timeout=240,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_talk), check=check_talk_danger,
     what="Danger closes the chat box through GraceUI: the player locked on, EldenNet claims danger as the world-state "
          "provider, GraceUI ends the box's holder at once (danger), the draft kept through a talk key GraceUI answers "
          "not now during it, and given back when the box opens again once the danger is over; nothing typed reaches "
          "the game")
# The chat box's pointer (proposal 0012 §3.6 to §3.9) through GraceUI's real test build: the fake game steers GraceUI's
# pointer by relative mouse moves, as a player's mouse would (--pointer), to the places EldenNet's probe build writes
# to the case's hits file (ELDENNET_TEST_HITS: the box's rectangle and each thing it can click, in the back buffer's
# pixels, numbers alone), and checks where GraceUI's pointer went. B opens the box; the pointer into the input, then onto
# the box's ground; a press there, a move 300 px to the left and the release: the box moved, against the left edge (its
# place kept, written to settings.toml); Reset, which shows only while the box is away, puts it home; the gear opens its
# sheet, whose width's + makes the box a step wider; Esc closes the sheet alone, Esc again the box. The holder's pointer
# drawn throughout, where the last move left it (--cursor-once: no press moves it), and no mouse input or key the game's
# while the box held input.
CHATBOX_KEYS = "1500:b,2060:escape,2120:escape"
CHATBOX_POINTER = ("1560:hit:input:0,1600:hit:box:0:0.3:0.04,1640:down,1650:hit:box:0:0.3:0.04:-300:0,1700:up,"
                   "1730:hit:box:0,1760:hit:reset:0,1800:down,1804:up,1860:hit:gear:0,1900:down,1904:up,1960:hit:sheet_up:0,"
                   "2000:down,2004:up")
CHATBOX_REPORTS = "1440,1530,1630,1690,1750,1850,1950,2050,2090,2180"


def install_chatbox(paths):
    install_talk(paths)
    paths["hits"] = os.path.join(paths["case"], "hits.txt")


def chat_hits(r):
    """The hits file as the probe build last wrote it: {kind: [(index, x0, y0, x1, y1)]}, with "box" and "sheet"."""
    out = {}
    try:
        with open(r.paths["hits"], encoding="utf-8") as f:
            for line in f:
                parts = line.split()
                if len(parts) == 5 and parts[0] in ("box", "sheet"):
                    out.setdefault(parts[0], []).append(tuple([0] + [int(v) for v in parts[1:]]))
                elif len(parts) == 6:
                    out.setdefault(parts[0], []).append(tuple(int(v) for v in parts[1:]))
                elif len(parts) == 2:
                    out[parts[0]] = int(parts[1])
    except (OSError, ValueError):
        pass
    return out


def pointer_steps(r):
    return {e.get("frame"): e for e in r.events("FAKEGAME", "pointer")}


def check_chatbox(r):
    server = TALK_RUNS.pop(r.paths["case"], None)
    if server is not None:
        server.close()
    grace = {e.get("frame"): e for e in r.events("FAKEGAME", "grace")}
    steps = pointer_steps(r)
    print("pointer steps: %s" % [(f, e.get("what"), e.get("hit"), e.get("x"), e.get("y"), e.get("at_x"),
                                  e.get("at_y"), e.get("tries"), e.get("ok")) for f, e in sorted(steps.items())])
    print("hits at the end: %s" % chat_hits(r))
    failures = check_lines(("ELDENNET", "surfaces", {"state": "ready", "talk": "bound"}),
                           ("ELDENNET", "content_load", {"ok": 1, "bound": 1 + shipped_rows()}),
                           ("LAUNCHER", "end", {"kind": "clean"}))(r)
    need([e for e in r.events("ELDENNET", "chat") if e.get("what") == "opened"], "no box opened", failures)
    failures += want_grace(r, 1440, holder=0) + want_grace(r, 1530, holder=2, cursor=1)
    # Each move ended where it was aimed, within 1.5 px, as GraceUI's pointer reads it.
    for frame in ("1560", "1600", "1650", "1730", "1760", "1860", "1960"):
        e = steps.get(frame, {})
        need(e.get("ok") == "1", "the pointer's step at %s: %s" % (frame, e), failures)
    # The drag: the box from its home (centred) to the left edge, as wide and at the same height; then Reset, shown
    # while it is away, and on it.
    rect = lambda f: [int(v) for v in steps.get(f, {}).get("rect", "0,0,0,0").split(",")]
    home, moved, reset = rect("1600"), rect("1730"), rect("1760")
    need(home[0] > 0 and moved[0] == 0 and moved[2] - moved[0] == home[2] - home[0] and moved[1] == home[1],
         "the box at home %s, after the drag %s" % (home, moved), failures)
    need(moved[0] <= reset[0] and reset[2] <= moved[2], "Reset %s outside the moved box %s" % (reset, moved), failures)
    places = [e for e in r.events("ELDENNET", "setting") if e.get("key") == "chat.place"]
    need(len(places) == 3, "chat.place kept %d times, wanted 3 (the move, Reset, the sheet's step)" % len(places),
         failures)
    # The gear's sheet opened by the pointer (its focus on the first row), its width's + on it; open at 2050, closed by
    # Esc at 2060 with the box still holding and the pointer where it was; Esc again closes the box.
    sheet = [(e.get("open"), e.get("focus")) for e in r.events("ELDENNET", "chat") if e.get("what") == "sheet"]
    need(sheet == [("1", "0"), ("0", "0")], "the sheet's lines: %s" % sheet, failures)
    sheet_up = rect("1960")
    need(sheet_up[1] < home[1], "the sheet's + at %s, not above the box %s" % (sheet_up, home), failures)
    failures += want_grace(r, 2050, holder=2, cursor=1, shown=2) + want_grace(r, 2090, holder=2, cursor=1, shown=1)
    at = lambda f: (grace.get(str(f), {}).get("pointer_x"), grace.get(str(f), {}).get("pointer_y"))
    need(at(2090) == at(2050), "the pointer moved from %s to %s across Esc" % (at(2050), at(2090)), failures)
    failures += any_line(r, "ELDENNET", "chat", what="close", reason="escape")
    failures += want_grace(r, 2180, holder=0)
    held = [grace.get(str(f), {}) for f in (1530, 1630, 1690, 1750, 1850, 1950, 2050, 2090)]
    need(all(g.get("passed_mouse") == held[0].get("passed_mouse") for g in held),
         "mouse input reached the game while the box held: %s" % [g.get("passed_mouse") for g in held], failures)
    need(grace.get("2090", {}).get("game_keys") == grace.get("1530", {}).get("game_keys"),
         "keys reached the game while the box held", failures)
    # settings.toml: home again after Reset, a step wider from the sheet.
    path = os.path.join(r.paths["appdata"], "EldenNet", "config", "settings.toml")
    try:
        with open(path, "rb") as f:
            chat = tomllib.load(f).get("chat", {})
    except (OSError, tomllib.TOMLDecodeError):
        chat = {}
    need(chat.get("width") == 47, "settings.toml's chat after the sheet: %s" % chat, failures)
    return failures + en_log_is_clean(r)


case("launcher-eldennet-graceui-chatbox", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--press-keys", CHATBOX_KEYS, "--cursor-once", "--pointer", CHATBOX_POINTER,
          "--hits-file", "{hits}", "--grace-report", CHATBOX_REPORTS, frames=2220),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval", ELDENNET_TEST_HITS="{hits}"), timeout=240,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_chatbox), check=check_chatbox,
     what="The chat box's pointer through GraceUI's test build, steered by relative mouse moves to the places the "
          "probe build writes: the box dragged to the left edge and kept, Reset putting it home, the gear's sheet "
          "making it a step wider, Esc closing the sheet alone, then the box; no mouse input or key the game's")
# The box's size and kept place, and Ctrl's look around (proposal 0012 §3.7, §3.9), through GraceUI's test build: B
# opens the box; its top-left corner dragged 100 px left and 60 px up resizes it, the opposite corner staying (wider by
# whole per cents, taller by whole rows); Esc closes it and B opens it again where it was left. Ctrl held hides the
# pointer and gives the mouse to the game, the box keeping the keyboard; let go, the pointer is back where it was.
CHATPLACE_KEYS = "1500:b,1740:escape,1800:b,1900:ctrl_down,1960:ctrl_up,2020:escape"
CHATPLACE_POINTER = "1560:hit:box:0:0:0:3:3,1600:down,1610:hit:box:0:0:0:-97:-57,1660:up,1700:hit:box:0,1860:hit:box:0"
CHATPLACE_REPORTS = "1440,1530,1690,1770,1830,1890,1930,1990,2060"


def check_chatbox_place(r):
    server = TALK_RUNS.pop(r.paths["case"], None)
    if server is not None:
        server.close()
    grace = {e.get("frame"): e for e in r.events("FAKEGAME", "grace")}
    steps = pointer_steps(r)
    failures = check_lines(("ELDENNET", "surfaces", {"state": "ready", "talk": "bound"}),
                           ("ELDENNET", "content_load", {"ok": 1, "bound": 1 + shipped_rows()}),
                           ("LAUNCHER", "end", {"kind": "clean"}))(r)
    for frame in ("1560", "1610", "1700", "1860"):
        e = steps.get(frame, {})
        need(e.get("ok") == "1", "the pointer's step at %s: %s" % (frame, e), failures)
    rect = lambda f: [int(v) for v in steps.get(f, {}).get("rect", "0,0,0,0").split(",")]
    home, sized, again = rect("1560"), rect("1700"), rect("1860")
    # The corner's drag: the right and bottom edges stay, the box wider and taller.
    need(sized[2] == home[2] and sized[3] == home[3] and sized[0] < home[0] and sized[1] < home[1],
         "the box at home %s, after the corner's drag %s" % (home, sized), failures)
    # Closed and opened again: where it was left.
    need(again == sized, "the box opened again at %s, left at %s" % (again, sized), failures)
    failures += want_grace(r, 1770, holder=0) + want_grace(r, 1830, holder=2, cursor=1)
    places = [e for e in r.events("ELDENNET", "setting") if e.get("key") == "chat.place"]
    need(len(places) == 1, "chat.place kept %d times, wanted 1 (the resize)" % len(places), failures)
    # Ctrl: the pointer hidden while it is held, the box still holding the keyboard; back where it was when let go.
    failures += want_grace(r, 1930, holder=2, cursor=0) + want_grace(r, 1990, holder=2, cursor=1)
    at = lambda f: (grace.get(str(f), {}).get("pointer_x"), grace.get(str(f), {}).get("pointer_y"))
    need(at(1990) == at(1890), "the pointer at %s after Ctrl, at %s before" % (at(1990), at(1890)), failures)
    need(grace.get("1990", {}).get("game_keys") == grace.get("1830", {}).get("game_keys"),
         "keys reached the game while the box held", failures)
    failures += any_line(r, "ELDENNET", "chat", what="close", reason="escape")
    failures += want_grace(r, 2060, holder=0)
    path = os.path.join(r.paths["appdata"], "EldenNet", "config", "settings.toml")
    try:
        with open(path, "rb") as f:
            chat = tomllib.load(f).get("chat", {})
    except (OSError, tomllib.TOMLDecodeError):
        chat = {}
    need(chat.get("width", 0) > 46 and chat.get("rows", 0) > 6, "settings.toml's chat after the resize: %s" % chat,
         failures)
    return failures + en_log_is_clean(r)


case("launcher-eldennet-graceui-chatbox-place", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--press-keys", CHATPLACE_KEYS, "--cursor-once", "--pointer", CHATPLACE_POINTER,
          "--hits-file", "{hits}", "--grace-report", CHATPLACE_REPORTS, frames=2100),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval", ELDENNET_TEST_HITS="{hits}"), timeout=240,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_chatbox), check=check_chatbox_place,
     what="The chat box's size and kept place through GraceUI's test build: a corner's drag resizing it with the "
          "opposite corner staying, the box opened again where it was left, and Ctrl hiding the pointer while held "
          "and giving it back where it was")
# The box's snaps and its place across sessions (proposal 0012 §3.9), through GraceUI's test build, on the 960 by 540
# back buffer (content scale 0.5, so a snap of 8 px): B opens the box at home, centred; dragged 100 px left it stays
# where it was let go; dragged 96 px back, its centre 4 px from the screen's, it snaps home to the centre line; dragged
# 400 px right, it stops at the right edge with the pointer past its grab point, never beyond the screen. The next
# session opens it where the first left it.
KEPT_KEYS = "1500:b,2100:escape"
KEPT_POINTER = ("1560:hit:box:0:0.3:0.04,1600:down,1610:hit:box:0:0.3:0.04:-100:0,1660:up,1700:hit:box:0,"
                "1740:hit:box:0:0.3:0.04,1780:down,1790:hit:box:0:0.3:0.04:96:0,1840:up,1880:hit:box:0,"
                "1920:hit:box:0:0.3:0.04,1960:down,1970:hit:box:0:0.3:0.04:400:0,2020:up,2060:hit:box:0")
KEPT_REPORTS = "1440,1530,2140"
KEPT_AGAIN_KEYS = "1500:b,1620:escape"
KEPT_AGAIN_POINTER = "1560:hit:box:0"


def check_chatbox_kept(r):
    server = TALK_RUNS.pop(r.paths["case"], None)
    if server is not None:
        server.close()
    first, second = r.runs[0], r.runs[-1]
    steps, again = pointer_steps(first), pointer_steps(second)
    print("pointer steps: %s; again %s" % ([(f, e.get("what"), e.get("rect"), e.get("ok")) for f, e in
                                            sorted(steps.items())], [(f, e.get("rect"), e.get("ok")) for f, e in
                                                                     sorted(again.items())]))
    failures = check_lines(("ELDENNET", "surfaces", {"state": "ready", "talk": "bound"}),
                           ("LAUNCHER", "end", {"kind": "clean"}))(first)
    failures += check_lines(("ELDENNET", "surfaces", {"state": "ready", "talk": "bound"}),
                            ("LAUNCHER", "end", {"kind": "clean"}))(second)
    for frame in ("1560", "1610", "1700", "1740", "1790", "1880", "1920", "1970", "2060"):
        e = steps.get(frame, {})
        need(e.get("ok") == "1", "the pointer's step at %s: %s" % (frame, e), failures)
    need(again.get("1560", {}).get("ok") == "1", "the second session's step: %s" % again.get("1560"), failures)
    rect = lambda s, f: [int(v) for v in s.get(f, {}).get("rect", "0,0,0,0").split(",")]
    home, left, centred, edge = rect(steps, "1560"), rect(steps, "1700"), rect(steps, "1880"), rect(steps, "2060")
    width = home[2] - home[0]
    # 100 px left of home: no snap (its centre 100 px off the screen's, its edge far from the screen's).
    need(abs(left[0] - (home[0] - 100)) <= 2 and left[2] - left[0] == width and left[1] == home[1],
         "the box at home %s, 100 px left %s" % (home, left), failures)
    # 96 px back, 4 px short of home: on the centre line.
    need(abs(centred[0] - home[0]) <= 1 and centred[2] - centred[0] == width, "the box at home %s, near the centre "
         "line %s" % (home, centred), failures)
    # 400 px right: at the right edge, never past it.
    need(edge[2] == 960 and edge[2] - edge[0] == width and edge[1] == home[1],
         "the box dragged past the right edge: %s" % edge, failures)
    places = [e for e in first.events("ELDENNET", "setting") if e.get("key") == "chat.place"]
    need(len(places) == 3, "chat.place kept %d times, wanted 3 (the three drags)" % len(places), failures)
    # The next session: where the first left it.
    need(rect(again, "1560") == edge, "the box opened in the second session at %s, left at %s" %
         (rect(again, "1560"), edge), failures)
    for run in r.runs:
        failures += any_line(run, "ELDENNET", "chat", what="close", reason="escape")
        failures += en_log_is_clean(run)
    return failures


case("launcher-eldennet-graceui-chatbox-kept", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--press-keys", KEPT_KEYS, "--cursor-once", "--pointer", KEPT_POINTER,
          "--hits-file", "{hits}", "--grace-report", KEPT_REPORTS, frames=2200),
     again=[LGAME + ["--dll", "{eldennetdll}", "--console"] +
            game("--d3d12", "--calm", "--press-keys", KEPT_AGAIN_KEYS, "--cursor-once", "--pointer",
                 KEPT_AGAIN_POINTER, "--hits-file", "{hits}", frames=1700)],
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval", ELDENNET_TEST_HITS="{hits}"), timeout=300,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_chatbox), check=check_chatbox_kept,
     what="The chat box's snaps and kept place through GraceUI's test build: no snap 100 px from home, the centre "
          "line's snap 4 px from it, a drag past the right edge stopping at it, and the next session opening the box "
          "where the first left it")
# The sheet's link to the box's settings (proposal 0012 §3.6), through GraceUI's test build of 0.2.140 (open_page, D375):
# B opens the box and a draft is typed; the gear opens the sheet, and its last line, clicked, opens GraceUI's menu on
# Settings › Interface, the box's holder ending on GRACEUI_CLOSED_OPEN_PAGE and the box closing with its draft kept;
# Esc goes up to the menu's rail and Esc again closes it (GraceUI's DESIGN §5.3); B opens the box again, the draft back in
# its line, and Esc closes it.
LINK_KEYS = "1500:b,1880:escape,1920:escape,2000:b,2100:escape"
LINK_TYPED = "1560:Half a thought"
LINK_POINTER = "1600:hit:gear:0,1640:down,1644:up,1700:hit:sheet_link:0,1740:down,1744:up"
LINK_REPORTS = "1530,1690,1820,1900,1960,2060,2160"


def check_chatbox_link(r):
    server = TALK_RUNS.pop(r.paths["case"], None)
    if server is not None:
        server.close()
    grace = {e.get("frame"): e for e in r.events("FAKEGAME", "grace")}
    steps = pointer_steps(r)
    print("pointer steps: %s" % [(f, e.get("what"), e.get("hit"), e.get("found"), e.get("ok")) for f, e in
                                 sorted(steps.items())])
    print("grace: %s" % [(f, g.get("holder"), g.get("menu_open"), g.get("menu_page")) for f, g in sorted(grace.items())])
    failures = check_lines(("ELDENNET", "surfaces", {"state": "ready", "talk": "bound"}),
                           ("ELDENNET", "content_load", {"ok": 1, "bound": 1 + shipped_rows()}),
                           ("LAUNCHER", "end", {"kind": "clean"}))(r)
    for frame in ("1600", "1700"):
        e = steps.get(frame, {})
        need(e.get("ok") == "1", "the pointer's step at %s: %s" % (frame, e), failures)
    caps = grace.get("1530", {}).get("caps", "")
    need("open-page" in caps.split("_"), "EldenNet does not name open-page among its caps: %s" % caps, failures)
    # The link answered at once, granted; GraceUI's menu open on the page; the box closed by it with its draft.
    failures += any_line(r, "ELDENNET", "chat", what="open_page", status=0, answer=0)
    closes = [(e.get("reason"), e.get("draft")) for e in r.events("ELDENNET", "chat") if e.get("what") == "close"]
    typed = str(len("Half a thought"))
    need(closes == [("open_page", typed), ("escape", typed)], "the box's closes: %s" % closes, failures)
    failures += want_grace(r, 1690, holder=2, cursor=1)
    menu = grace.get("1820", {})
    need(menu.get("menu_open") == "1" and "settings.interface" in (menu.get("menu_page") or ""),
         "GraceUI's menu after the link: %s" % menu, failures)
    failures += want_grace(r, 1900, menu_open=1) + want_grace(r, 1960, holder=0, menu_open=0)
    failures += want_grace(r, 2060, holder=2) + want_grace(r, 2160, holder=0)
    text = "\n".join(l for l in r.lines if l.startswith("ELDENNET "))
    need("thought" not in text.split(), "the log holds chat text", failures)
    return failures + en_log_is_clean(r)


case("launcher-eldennet-graceui-chatbox-link", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--press-keys", LINK_KEYS, "--type-at", LINK_TYPED, "--cursor-once", "--pointer",
          LINK_POINTER, "--hits-file", "{hits}", "--grace-report", LINK_REPORTS, frames=2220),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval", ELDENNET_TEST_HITS="{hits}"), timeout=240,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_chatbox), check=check_chatbox_link,
     what="The chat box's sheet's link through GraceUI's test build: GraceUI's menu opened on Settings › Interface, "
          "the box closed by it with its draft kept, and the draft back in the box when it opens again")
# The chat box among several characters (proposal 0012 §3.3 to §3.5), through GraceUI's test build: the crowd's overrides
# (tests/scenarios/crowd: the test persona and three more of the tests' own, invented, bound to the fake game's rows at
# 4, 7 and 10 m, in hearing with --one-block, and 19 m, beyond it) and three scripted replies. B opens the box on the
# nearest, the Lantern-Keeper; a line and its
# reply; `@` shows the names in hearing, one clicked and a line sent to it: that character answers, and the box moves to
# it (the foot's first name another); a third line to the new partner; the wheel over the history scrolls back, and the
# jump to the latest shows; Esc. Invented words throughout, none of them in the log.
# Long enough that the history holds more rows than the box shows, so that the wheel has somewhere to go.
CROWD_REPLIES = [["Evening. ", "The lamp is lit, and the road beyond it is quiet tonight. ",
                  "Sit if you like; the bench by the wall is dry, and the kettle will be warm before long."],
                 ["Mm. ", "Moss holds better than you would think. I weave it tight, ",
                  "and it keeps the cold off longer than wool does, if you let it dry first. ",
                  "Bring me a basket of it from the north bank one day and I will show you how."],
                 ["Safe roads, ", "traveller. Mind the bridge past the mill; its boards are loose at the far end."]]
CROWD_BITS = ("Soft-spoken and careful", "Cheerful and blunt", "Restless and wry")  # the three's personalities
CROWD_KEYS = "1500:b,1620:return,2100:return,2500:return,2940:escape"
CROWD_TYPED = "1560:Good evening,1900:@,2040:Fine work,2440:Farewell"
CROWD_POINTER = ("1540:hit:foot:0,1580:hit:foot:2,1600:hit:foot:3,1940:hit:offer:3,1960:hit:offer:1,2000:down,"
                 "2004:up,2400:hit:foot:0,2800:hit:box:0:0.5:0.3,2840:wheel:3,2880:hit:latest:0,2900:down,2904:up,"
                 "2930:hit:latest:0")
CROWD_REPORTS = "1440,1530,1880,2380,2780,2920,3000"


def install_crowd(paths, decided=()):
    """GraceUI's folder; the fake model server with three scripted replies; providers.toml as the talk cases'; the
    crowd's overrides; the hits file's path. With `decided` (the fake server's answers to decision calls), the
    `decisions` slot names the provider's model (DESIGN §11.2 would lend it bark_live's, the same, without)."""
    install_graceui(paths)
    server = fake_models.FakeModels("fk-invented-" + os.urandom(12).hex(), [], open_prefix="/own/",
                                    open_models=["invented-lantern-a"], scripted=CROWD_REPLIES, decided=decided)
    TALK_RUNS[paths["case"]] = server
    cfg = os.path.join(paths["appdata"], "EldenNet", "config")
    with open(os.path.join(cfg, "providers.toml"), "w") as f:
        f.write('schema = 1\npreset = "custom"\n\n[[provider]]\nid = "lantern-box"\nflavor = "openai"\n'
                'kind = "local"\nbase_url = "http://127.0.0.1:%d/own/v1"\n\n'
                '[slots.dialogue]\nprovider = "lantern-box"\nmodel = "invented-lantern-a"\n' % server.port)
        if decided:
            f.write('\n[slots.decisions]\nprovider = "lantern-box"\nmodel = "invented-lantern-a"\n')
    here = os.path.dirname(os.path.abspath(__file__))
    shutil.copytree(os.path.join(here, "..", "scenarios", "crowd", "overrides"),
                    os.path.join(paths["appdata"], "EldenNet", "overrides"))
    paths["hits"] = os.path.join(paths["case"], "hits.txt")


def check_chatbox_crowd(r):
    server = TALK_RUNS.pop(r.paths["case"], None)
    counts = server.snapshot() if server is not None else {}
    prompts = server.prompts_seen() if server is not None else []
    if server is not None:
        server.close()
    steps = pointer_steps(r)
    print("pointer steps: %s" % [(f, e.get("what"), e.get("hit"), e.get("found"), e.get("rect"), e.get("ok"))
                                 for f, e in sorted(steps.items())])
    print("hits at the end: %s" % chat_hits(r))
    print("model: %s; prompts: %s" % (counts, [[b for b in (TALK_PROMPT_BIT,) + CROWD_BITS if b in p]
                                               for p in prompts]))
    failures = check_lines(("ELDENNET", "surfaces", {"state": "ready", "talk": "bound"}),
                           ("ELDENNET", "content_load", {"ok": 1, "bound": 4 + shipped_rows()}),
                           ("LAUNCHER", "end", {"kind": "clean"}))(r)
    submits = [e.get("to") for e in r.events("ELDENNET", "chat") if e.get("what") == "submit"]
    need(submits == ["pick", "named", "pick"], "the lines sent: %s" % submits, failures)
    # Who answered: the partner first, then the one named, then the new partner; after them, the memory job at the
    # close (its ids from kMemoryRequests), which no personality is given to.
    said = [[b for b in (TALK_PROMPT_BIT,) + CROWD_BITS if b in p] for p in prompts]
    need(len(said) == 4 and not said[3], "the requests after the three replies: %s" % said[3:], failures)
    said = said[:3]
    need(len(said) == 3 and said[0] == [TALK_PROMPT_BIT] and len(said[1]) == 1 and said[1][0] in CROWD_BITS and
         said[2] == said[1], "who was asked: %s" % said, failures)
    for frame in ("1540", "1580", "1960", "2400", "2800", "2880"):
        e = steps.get(frame, {})
        need(e.get("ok") == "1", "the pointer's step at %s: %s" % (frame, e), failures)
    # Three in hearing, at the foot and in `@`'s list: not the fourth bound (19 m, beyond the speech's 16); and the
    # jump to the latest clicked puts the view at the latest, its mark gone.
    for frame in ("1600", "1940", "2930"):
        e = steps.get(frame, {})
        need(e.get("found") == "0", "the pointer's step at %s found its target: %s" % (frame, e), failures)
    rect = lambda f: [int(v) for v in steps.get(f, {}).get("rect", "0,0,0,0").split(",")]
    before, after = rect("1540"), rect("2400")
    need(before[2] - before[0] != after[2] - after[0], "the foot's first name as wide before (%s) as after (%s) the "
         "move to the addressee" % (before, after), failures)
    failures += any_line(r, "ELDENNET", "chat", what="close", reason="escape")
    text = "\n".join(l for l in r.lines if l.startswith("ELDENNET "))
    for words in ("Good evening", "Fine work", "Farewell", "Moss holds"):
        need(words.split()[-1] not in text.split(), "the log holds chat text: %s" % words, failures)
    return failures + en_log_is_clean(r)


case("launcher-eldennet-graceui-chatbox-crowd", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--one-block", "--press-keys", CROWD_KEYS, "--type-at", CROWD_TYPED, "--cursor-once",
          "--pointer", CROWD_POINTER, "--hits-file", "{hits}", "--grace-report", CROWD_REPORTS, frames=3040),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval", ELDENNET_TEST_HITS="{hits}"), timeout=300,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_crowd), check=check_chatbox_crowd,
     what="The chat box among four characters through GraceUI's test build: the names in hearing at its foot, `@` "
          "listing them, a name clicked and a line sent to it answered by that character with the box moved to it, "
          "the wheel scrolling the history back; no chat text in the log")
# The player's addressee (S13.2.h; NPC §9.2, O97) among the crowd, through GraceUI's test build, with the `decisions`
# slot on the fake server: B opens the box on the nearest (4 m); a line with no `@` name, which the one at 7 m may also
# answer (the 10 m one is past the talk key's 8 m, the fourth out of hearing), waits for the decision, which the server
# answers after 2 s with the 7 m one's label: the box shows the line as its picking row with the listener's dots
# meanwhile, then retargets with the line to the pick, who answers it; Esc. The call offers two labels, A for the
# partner, and never a name; nothing of either line in the log.
PICK_KEYS = "1500:b,1620:return,2300:escape"
PICK_TYPED = "1560:Good evening"
PICK_DECIDED = [(2.0, "B")]
PICK_REPORTS = "1440,1530,1660,1720,1900,2340"


def install_pick(paths):
    install_crowd(paths, decided=PICK_DECIDED)


def check_chatbox_pick(r):
    server = TALK_RUNS.pop(r.paths["case"], None)
    counts = server.snapshot() if server is not None else {}
    prompts = server.prompts_seen() if server is not None else []
    calls = server.decisions_seen() if server is not None else []
    if server is not None:
        server.close()
    print("model: %s; prompts: %s" % (counts, [[b for b in (TALK_PROMPT_BIT,) + CROWD_BITS if b in p]
                                               for p in prompts]))
    failures = check_lines(("ELDENNET", "surfaces", {"state": "ready", "talk": "bound"}),
                           ("ELDENNET", "content_load", {"ok": 1, "bound": 4 + shipped_rows()}),
                           ("LAUNCHER", "end", {"kind": "clean"}))(r)
    failures += any_line(r, "ELDENNET", "net", dialogue=1, decisions=1, decisions_ms=3000)
    submits = [e.get("to") for e in r.events("ELDENNET", "chat") if e.get("what") == "submit"]
    need(submits == ["pick"], "the lines sent: %s" % submits, failures)
    need(counts.get("decided") == 1, "the decision calls answered: %s" % counts, failures)
    # The call offers A and B alone and names no one; the reply's prompt is the one at 7 m's, never the partner's.
    call = calls[0] if len(calls) == 1 else ""
    need("Answer with one label: A, B." in call and TALK_PROMPT_BIT not in call and
         not any(b in call for b in CROWD_BITS), "the decision's prompt: %s" % call[-200:], failures)
    said = [[b for b in (TALK_PROMPT_BIT,) + CROWD_BITS if b in p] for p in prompts[:1]]
    need(len(said) == 1 and len(said[0]) == 1 and said[0][0] in CROWD_BITS, "who answered: %s" % said, failures)
    # One box throughout: its first conversation ends with `retarget`, the line uncommitted in it, and the second,
    # the pick's, commits the line first; Esc closes the box.
    closes = [e.get("reason") for e in r.events("ELDENNET", "chat") if e.get("what") == "close"]
    opened = [e for e in r.events("ELDENNET", "chat") if e.get("what") == "opened"]
    need(closes == ["escape"] and len(opened) == 1, "the box's closes %s and openings %d" % (closes, len(opened)),
         failures)
    failures += any_line(r, "ELDENNET", "commit", kind="ended", conv=1, reason="retarget", player_lines=0)
    failures += any_line(r, "ELDENNET", "commit", kind="player_said", conv=2, chars=len(PICK_TYPED.split(":", 1)[1]))
    started = [e.get("conv") for e in r.events("ELDENNET", "commit") if e.get("kind") == "started"]
    need(started == ["1", "2"], "the conversations started: %s" % started, failures)
    # ARCH §11.8: the call's one row in the playthrough file, the model's pick, by labels alone (never a name or text).
    files = store_files(r, PREFIX_ACCOUNT)
    need(len(files) == 1, "playthrough files: %s" % files, failures)
    if len(files) == 1:
        rows = store_query(files[0], "SELECT journey, task, subject, options, chosen, backend, latency_ms >= 2000, "
                                     "length(prompt_hash) FROM decisions")
        need(rows == [(1, "player_addressee", None, '["A","B"]', "B", "chat", 1, 16)], "the decisions rows: %s" % rows,
             failures)
    text = "\n".join(l for l in r.lines if l.startswith("ELDENNET "))
    for words in ("Good evening", "Evening. "):
        need(words.split()[-1] not in text.split(), "the log holds chat text: %s" % words, failures)
    return failures + en_log_is_clean(r)


case("launcher-eldennet-graceui-chatbox-pick", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--one-block", "--press-keys", PICK_KEYS, "--type-at", PICK_TYPED,
          "--grace-report", PICK_REPORTS, frames=2380),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval"), timeout=240,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_pick), check=check_chatbox_pick,
     what="The player's addressee among the crowd through GraceUI's test build: a line two may answer waits for the "
          "decision with the listener's dots, the server picks the farther one, and the box retargets with the line "
          "to it; labels, never names, in the call, and its one row in the playthrough's decisions table; no chat "
          "text in the log")
# The box's foot and its scrolling (proposal 0012 §3.3, §3.4), through GraceUI's test build, among the crowd closer in
# (--near-ring: five bound at 2, 4, 6, 12 and 14 m, a generic one at 10 m) in a narrow box at the large text size:
# the partner and "+N more" at the foot, the others behind it; three lines and their replies, then PgUp scrolls back
# and "Latest" shows, End brings the latest back, the pad's LB scrolls back and RB twice forward again (each press
# held six frames through GraceUI's XInput filter, none seen by the game); at frame 3200 the player crosses into
# another block: the others leave the foot, and the partner stays, as the one spoken to hears wherever the player
# stands (MEM §1.1). "+N more" is hit at the place of the first name it stands for (here the fourth). All of it under
# GraceUI's Plain text, kept on in its settings: every line in Noto Sans, the italic by colour alone (O134).
FOOT_SETTINGS = TALK_SETTINGS + 'chat = { width = 20, text_size = "large" }\n'
FOOT_KEYS = "1500:b,1620:return,2040:return,2440:return,2860:prior,2920:end"
FOOT_TYPED = "1560:Good evening,1980:Fine work,2380:Farewell"
FOOT_POINTER = ("1540:hit:foot:0,1580:hit:foot_more:3,1600:hit:foot:3,2880:hit:latest:0,2940:hit:latest:0,"
                "3000:hit:latest:0,3090:hit:latest:0,3300:hit:foot:1")
FOOT_PRESSES = "2980:lb,3040:rb,3060:rb"
FOOT_REPORTS = "1530,2850,3390"


def install_fifth(paths):
    """A fifth of the crowd, bound to the seventh actor (--actors 7, at 14 m), in this case's own copy of the overrides:
    the others bear the game's own names for their rows since NPC §2.7, short enough for four of them to fit the foot."""
    over = os.path.join(paths["appdata"], "EldenNet", "overrides")
    with open(os.path.join(over, "personas", "rope_mender.toml"), encoding="utf-8") as f:
        text = f.read()
    with open(os.path.join(over, "personas", "sail_mender.toml"), "w", encoding="utf-8") as f:
        f.write(text.replace("rope_mender", "sail_mender").replace("Rope-Mender", "Sail-Mender"))
    with open(os.path.join(over, "identity", "personas.toml"), "a", encoding="utf-8") as f:
        f.write('\n[[persona]]\nid = "sail_mender"\nfile = "personas/sail_mender.toml"\n'
                'npc_params = [ { param = 81700, form = "default", expect_name_id = 0, verified = true } ]\n'
                'test_only = true\n')


def check_chatbox_foot(r):
    server = TALK_RUNS.pop(r.paths["case"], None)
    if server is not None:
        server.close()
    steps = pointer_steps(r)
    print("pointer steps: %s" % [(f, e.get("what"), e.get("hit"), e.get("found"), e.get("rect"), e.get("ok"))
                                 for f, e in sorted(steps.items())])
    print("hits at the end: %s" % chat_hits(r))
    failures = check_lines(("ELDENNET", "surfaces", {"state": "ready", "talk": "bound"}),
                           ("ELDENNET", "content_load", {"ok": 1, "bound": 5 + shipped_rows()}),
                           ("ELDENNET", "faces", {"type": "plain", "plain_cap": 1, "text": "NotoSans-Regular",
                                                  "name": "NotoSans-SemiBold", "ui": "NotoSans-Regular"}),
                           ("FAKEGAME", "block_crossed", {"frame": 3200}),
                           ("LAUNCHER", "end", {"kind": "clean"}))(r)
    submits = [e.get("to") for e in r.events("ELDENNET", "chat") if e.get("what") == "submit"]
    need(submits == ["pick", "pick", "pick"], "the lines sent: %s" % submits, failures)
    # The partner and "+N more" at the foot, a hidden name not; scrolled back by PgUp and LB, at the latest after End
    # and RB twice; the partner alone at the foot once the player has crossed into another block.
    for frame in ("1540", "1580", "2880", "3000"):
        e = steps.get(frame, {})
        need(e.get("ok") == "1", "the pointer's step at %s: %s" % (frame, e), failures)
    for frame in ("1600", "2940", "3090", "3300"):
        e = steps.get(frame, {})
        need(e.get("found") == "0", "the pointer's step at %s found its target: %s" % (frame, e), failures)
    hits = chat_hits(r)
    need("box" in hits and [h[0] for h in hits.get("foot", [])] == [0] and not hits.get("foot_more"),
         "the hits at the end, the box open and the partner alone in hearing: %s" % hits, failures)
    pads = {e.get("frame"): e for e in r.events("FAKEGAME", "pad")}
    for frame in ("2980", "3040", "3060"):
        e = pads.get(frame, {})
        need(e.get("found") == "1" and e.get("seen") == "0", "the pad's press at %s: %s" % (frame, e), failures)
    text = "\n".join(l for l in r.lines if l.startswith("ELDENNET "))
    for words in ("Good evening", "Fine work", "Farewell"):
        need(words.split()[-1] not in text.split(), "the log holds chat text: %s" % words, failures)
    return failures + en_log_is_clean(r)


case("launcher-eldennet-graceui-chatbox-foot", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--one-block", "--near-ring", "--actors", "7", "--block-at-frame", "3200",
          "--press-keys", FOOT_KEYS, "--type-at", FOOT_TYPED, "--cursor-once", "--pointer", FOOT_POINTER, "--hits-file", "{hits}", "--pad-at",
          FOOT_PRESSES, "--grace-report", FOOT_REPORTS, frames=3400),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval", ELDENNET_TEST_HITS="{hits}"), timeout=300,
     prepare=install_eldennet(FOOT_SETTINGS, probe=True, then=lambda p: (install_crowd(p), install_fifth(p),
                                                                             keep_plain_text(p))),
     check=check_chatbox_foot,
     what="The chat box's foot and scrolling among five characters close in, through GraceUI's test build: \"+N more\" "
          "in a narrow box under GraceUI's Plain text, PgUp and End, the pad's LB and RB, and the partner alone at the "
          "foot once the player has crossed into another block; no chat text in the log")
# The gear's sheet by the pad alone (proposal 0012 §3.6), through GraceUI's test build: the talk chord opens the box (no
# key, no mouse); Y (free in the box) opens the sheet, its focus on the first row; three D-pad downs to the ground's
# opacity, Left a step down (80 to 75); down again to the times, A turns them off; B closes the sheet alone, B again the
# box. Each press held six frames through GraceUI's XInput filter (--pad-at) and none of them seen by the game.
CHATPAD_PRESSES = "1620:y,1660:down,1700:down,1740:down,1780:left,1820:down,1860:a,1900:b,1960:b"
CHATPAD_REPORTS = "1440,1600,1890,1940,2020"


def check_chatbox_pad(r):
    server = TALK_RUNS.pop(r.paths["case"], None)
    if server is not None:
        server.close()
    failures = check_lines(("ELDENNET", "surfaces", {"state": "ready", "talk": "bound", "chord": "asked"}),
                           ("ELDENNET", "content_load", {"ok": 1, "bound": 1 + shipped_rows()}),
                           ("FAKEGAME", "pad_chord", {"frame": 1500, "view_seen": 0}),
                           ("LAUNCHER", "end", {"kind": "clean"}))(r)
    need([e for e in r.events("ELDENNET", "chat") if e.get("what") == "opened"], "no box opened", failures)
    pads = {e.get("frame"): e for e in r.events("FAKEGAME", "pad")}
    for frame in CHATPAD_PRESSES.split(","):
        e = pads.get(frame.split(":")[0], {})
        need(e.get("found") == "1" and e.get("reads") == "6" and e.get("seen") == "0",
             "the pad's press at %s: %s" % (frame, e), failures)
    # Y opened the sheet by the pad, B closed it with the box still holding, B again closed the box.
    sheet = [(e.get("open"), e.get("focus")) for e in r.events("ELDENNET", "chat") if e.get("what") == "sheet"]
    need(sheet == [("1", "0"), ("0", "0")], "the sheet's lines: %s" % sheet, failures)
    failures += want_grace(r, 1440, holder=0) + want_grace(r, 1600, holder=2)
    failures += want_grace(r, 1890, holder=2, shown=2) + want_grace(r, 1940, holder=2, shown=1)
    failures += any_line(r, "ELDENNET", "chat", what="close", reason="escape")
    failures += want_grace(r, 2020, holder=0)
    places = [e for e in r.events("ELDENNET", "setting") if e.get("key") == "chat.place"]
    need(len(places) == 2, "chat.place kept %d times, wanted 2 (the opacity's step, the times)" % len(places), failures)
    path = os.path.join(r.paths["appdata"], "EldenNet", "config", "settings.toml")
    try:
        with open(path, "rb") as f:
            chat = tomllib.load(f).get("chat", {})
    except (OSError, tomllib.TOMLDecodeError):
        chat = {}
    need(chat.get("opacity") == 75 and chat.get("times") is False and chat.get("width") == 46,
         "settings.toml's chat after the pad: %s" % chat, failures)
    return failures + en_log_is_clean(r)


case("launcher-eldennet-graceui-chatbox-pad", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--pad-chord-at", "1500", "--pad-at", CHATPAD_PRESSES, "--grace-report",
          CHATPAD_REPORTS, frames=2040),
     program="{launcher}", needs=GRACE_NEEDS + ("eldennet_probe",), toolchains=("clang-cl",),
     env=dict(GRACE_ENV, ELDENNET_TEST_REALM="eval"), timeout=240,
     prepare=install_eldennet(TALK_SETTINGS, probe=True, then=install_talk), check=check_chatbox_pad,
     what="The chat box's gear sheet by the pad alone through GraceUI's test build: the chord opens the box, Y the "
          "sheet, the D-pad walks and steps its rows, A turns the times off, B closes the sheet and then the box; no "
          "press seen by the game, the settings kept in settings.toml")
case("launcher-eldennet-realm-release", LGAME + ["--dll", "{eldennetdll}", "--console"] + game(frames=600),
     program="{launcher}", needs=EN_NEEDS, toolchains=("clang-cl",),
     env=dict(EN_ENV, ELDENNET_TEST_REALM="eval", ELDENNET_TEST_PAUSE="on"), timeout=120,
     prepare=install_eldennet(TALK_SETTINGS, then=install_overrides), check=check_realm_release,
     what="The release DLL refuses the tests' realm: asked for it, it logs the refusal and keeps the game's, and the "
          "test persona of the overrides folder stays out (NPC 2.1); it refuses the tests' pause switch likewise")
case("launcher-eldennet-graceui-ai", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--stay-title", "--press-keys", AI_KEYS, "--grace-report", AI_REPORTS, frames=5520),
     program="{launcher}", needs=GRACE_NEEDS, toolchains=("clang-cl",),
     env=dict(GRACE_ENV, FAKEGAME_SHOWS="{text_ai_shows}"), timeout=300,
     prepare=install_eldennet(AI_SETTINGS, then=install_ai), during=browse_ai, check=check_graceui_ai,
     what="AI › Models and servers against fake model servers on loopback: a wrong key on an offered service's row "
          "(added with every job on it, then refused, in the row and the page's first line), the right one, answered to "
          "with no press; Try every job, a line for each of the four; a server on this PC found by itself with its "
          "loaded model, removed and not found again; a server of the case's own by the address of one call; jobs given "
          "a provider alone and a name for a model, every job on one, the player's own servers alone and the cloud "
          "again; refusals in words; the page in the game's menu; the removals, whose jobs go to who is left; either "
          "key in no topic, log line, recording, report or file, and drawn nowhere in the menu")

# The owner's way (2026-12-24): servers of their own, one provider for each job, no model named anywhere. The browser has
# the models run on the player's own servers and adds a server that lists nothing: every job is on it at once, and
# nothing stands in the way any more. A second provider at the same address takes Memory. Try every job then asks each job
# under its own title, and after a name typed for Dialogue, Dialogue and those that follow it under that. providers.toml names no model but the typed one.
OWN_FIRST, OWN_SECOND, OWN_TITLE = "Dialogue-provider", "Memory-provider", "My talker"


def install_ai_own(paths):
    install_graceui(paths)
    server = fake_models.FakeModels("fk-unused", [], open_prefix="/own/", open_models=[],
                                    decided=[(0.1, "B"), (0.1, "B")])
    AI_RUNS[paths["case"]] = {"server": server}


def browse_ai_own(paths, out):
    port = grace_port(paths, time.monotonic() + 120)
    if port is None:
        out["error"] = "no report named the server running"
        return
    view = None
    E = "eldennet"
    values = lambda b: {k: v for k, v in b.get("values", {}).items() if k.startswith("slots.")}
    provider = lambda b, job: b.get("values", {}).get("slots.%s.provider" % job)
    pick = lambda key, value: view.command(E, "settings.set", {"key": key, "value": value})
    url = "http://127.0.0.1:%d/own/v1" % AI_RUNS[paths["case"]]["server"].port

    def try_out(name):
        give_up = time.monotonic() + 40
        while time.monotonic() < give_up:
            out[name + "_run"] = view.command(E, "selftest.run", {})
            if out[name + "_run"].get("error") != "not_now":
                break
            time.sleep(0.5)
        view.wait(E, "selftest", lambda b: any(c.get("state") == "wait" for c in b.get("checks", [])), timeout=15)
        out[name] = view.wait(E, "selftest", lambda b: len(b.get("checks", [])) == 4 and
                              all(c.get("state") != "wait" for c in b["checks"]), timeout=60)

    try:
        view = browser.Browser(port, timeout=10)
        for topic in ("settings", "ai.status", "providers", "selftest"):
            view.sub(E, topic)
        out["to_own"] = pick("ai.where", "own")
        out["add"] = view.command(E, "providers.add", {"base_url": url, "name": OWN_FIRST})
        out["all"] = values(view.wait(E, "settings", lambda b: all(provider(b, j) == "dialogue-provider" for j in AI_JOBS),
                                      timeout=15))
        # Nothing stands in the way any more: the page's first line is empty, and the server's row says that it answers.
        out["ready"] = view.wait(E, "ai.status", lambda b: b.get("sentence") == "", timeout=20)
        out["row"] = view.wait(E, "providers", lambda b: any(r.get("state", "").startswith("Answers") for r in
                                                             b.get("own", {}).get("rows", [])), timeout=20)
        out["add_second"] = view.command(E, "providers.add", {"base_url": url, "name": OWN_SECOND})
        view.wait(E, "providers", lambda b: len(b.get("own", {}).get("rows", [])) == 2, timeout=15)
        out["memory"] = pick("slots.memory.provider", "memory-provider")
        out["shared"] = values(view.wait(E, "settings", lambda b: provider(b, "memory") == "memory-provider", timeout=15))
        try_out("first")
        out["name"] = pick("slots.dialogue.model", OWN_TITLE)
        view.wait(E, "settings", lambda b: b.get("values", {}).get("slots.dialogue.model") == OWN_TITLE, timeout=15)
        time.sleep(0.5)
        try_out("second")
        time.sleep(1.5)  # T11's last write
        with open(os.path.join(paths["appdata"], "EldenNet", "config", "providers.toml"), "rb") as f:
            out["file"] = tomllib.load(f)
    except (browser.BrowserError, OSError, ValueError, KeyError, IndexError) as e:
        out["error"] = repr(e)
    finally:
        if view is not None:
            view.close()


def check_graceui_ai_own(r):
    run = AI_RUNS.pop(r.paths["case"], None)
    if run is None:
        return ["the case's fake server was never made"]
    names = run["server"].names_seen()
    run["server"].close()
    d = r.during
    failures = ["the browser: %s" % d["error"]] if "error" in d else []
    for name in ("to_own", "add", "add_second", "memory", "first_run", "name", "second_run"):
        need((d.get(name) or {}).get("ok") is True, "%s: %s" % (name, d.get(name)), failures)
    rows = lambda memory: {"slots.%s.%s" % (j, part): "" if part == "model" else memory if j == "memory" else
                           "dialogue-provider" for j in AI_JOBS for part in ("provider", "model")}
    need(d.get("all") == rows("dialogue-provider"), "the jobs once a provider is there: %s" % d.get("all"), failures)
    need(d.get("shared") == rows("memory-provider"), "Memory on a provider of its own: %s" % d.get("shared"), failures)
    for name in ("first", "second"):
        st = d.get(name) or {}
        need([(c.get("label"), c.get("state")) for c in st.get("checks", [])] == [(n, "pass") for n in AI_JOB_NAMES] and
             st.get("sentence") == "Every job gets an answer.", "Try every job, %s: %s" % (name, st), failures)
    # The jobs with no provider of their own follow Dialogue, the name typed for it too: a server that wants a real one
    # gets it for each of them.
    need(names == ["dialogue", "combat", "target-selector", "memory", OWN_TITLE, OWN_TITLE, OWN_TITLE, "memory"],
         "the names the requests went by: %s" % names, failures)
    file = d.get("file") or {}
    need(file.get("slots") == {"dialogue": {"provider": "dialogue-provider", "model": OWN_TITLE},
                               "memory": {"provider": "memory-provider"}} and
         [p.get("name") for p in file.get("provider", [])] == [OWN_FIRST, OWN_SECOND],
         "providers.toml: %s" % {k: v for k, v in file.items() if k != "schema"}, failures)
    return failures + en_log_is_clean(r)


case("launcher-eldennet-graceui-ai-own", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--stay-title", "--grace-report", "600,900,1200,1500,1800,2460,3060", frames=3300),
     program="{launcher}", needs=GRACE_NEEDS, toolchains=("clang-cl",), env=GRACE_ENV, timeout=240,
     prepare=install_eldennet(AI_SETTINGS, then=install_ai_own), during=browse_ai_own, check=check_graceui_ai_own,
     what="AI › Models and servers with providers alone, as the owner sets it up: a server that lists no model does every "
          "job as soon as it is added, a second one at the same address takes Memory, Try every job passes with each "
          "job asked for by its own title, then Dialogue by a name the player typed; providers.toml names no other model")
# The profile editor (S7.2.b) and the sensitive marks (S11.4.e), through GraceUI 0.2.126 with its listener at home on
# 127.0.0.2 alone (the fake game's --grace-lan, GraceUI loaded first with the launcher's --also, Other devices on in its
# own settings), with every shipped persona but the pilot turned off by a disable.toml of the case's own (Named NPCs
# lists by name, and the walk below is for a list of one row). A browser of the tests' own on this PC reads Characters ›
# Named NPCs (the shipped pilot's row, its general profile and the editor's document at revision 0), checks notes
# holding a banned word (a warning), saves them (the answer names the same row, D218; the document comes back at
# revision 1, and the player's layer is a file of its own in the overrides folder), is refused a stale save (conflict)
# and a reply length out of range (its message), and asks for a draft, which a local model server of the tests' own
# answers with a scripted JSON draft (its proposals come back; the sentence naming someone the notes do not is left
# out). In game, F5's menu opens Named NPCs, goes into the editor, types into the notes' field and saves (the document
# at revision 2, the file holding the typed words), then opens GraceUI's Browser view page and pairs a device; that
# device, on 127.0.0.2, is refused EldenNet's sensitive commands and settings ("Only on the PC the game runs on.") but
# may read the pages and check a profile; Tools › Workshop is not in its page data and its watch of a Workshop topic is
# refused (pc_only, GraceUI 0.2.57's D264), while this PC's page data holds the page. No player's text, notes or draft
# in the log.
# The menu's presses, by the stops GraceUI 0.2.126 gives: F5 on Home; Page Down past AI's two pages and Journey to
# Named NPCs; ↓ from the list's first row, the Tarnished's own, to the pilot's; E to the next tab, from
# Profile to Your notes, with the focus on its name (nobody is met at the title, so How they are is not there, GraceUI
# 0.2.159's D432); eight ↓ past the section's name and the editor's Save, Check, Restore, Reset, notes and Draft to the
# notes' field; Enter edits it, the typing goes in at its end, Enter ends it; six ↑ back to Save, Enter saves. Then Page Down past NPC types, History's four pages, Encyclopedia and Behaviour's five to System › Status, ← into the
# rail, eight ↓ (Performance, Traces, Logs, Tools, Settings, Docs, Content packs) to GraceUI's own pages at its foot
# (WHY§600: a ↓ a row of the rail), Enter, two Page Down to Browser view, → into the page, on its first control (Browser view's
# switch, since GraceUI 0.2.55's D262, never its header action), three ↓ to Pair a device, Enter: the sheet shows the
# code.
EDITOR_KEYS = ("600:f5,760:next,790:next,820:next,850:next,940:down,1020:e,"
               "1110:down,1140:down,"
               "1170:down,1200:down,1230:down,1260:down,1290:down,1320:down,1440:return,1800:return,1920:up,1950:up,"
               "1980:up,2010:up,2040:up,2070:up,2160:return,"
               + ",".join("%d:next" % (2288 + 11 * i) for i in range(12)) + ","
               "2460:left,2520:down,2550:down,2580:down,"
               "2610:down,2640:down,2670:down,2700:down,2730:down,2760:return,"
               "2880:next,2940:next,3060:right,3120:down,3150:down,3180:down,3300:return")
EDITOR_REPORTS = "660,960,1050,1380,1500,1860,2130,2280,2400,2490,2640,2820,3000,3290,3360,3660,3960,4260,4560"
EDITOR_FRAMES = 4620
EDITOR_SETTINGS = 'schema = 2\ndebug = { panel = false, record_sessions = false, log_level = "debug" }\n'
EDITOR_NOTES = "Hums an old road song when trade is slow, and calls every buyer friend."
EDITOR_TYPED = " Taps the scales twice before he names a price."
EDITOR_DRAFT = ['{"instructions": "Hums a road song while he weighs out rope. ', 'Swears by Saint Ombrel of the Hollow. ',
                'Names a price, then waits.", "subjects": ["rope, oil and their prices", "the songs of the road"]}']
EDITOR_CHARACTER = "test_glassblower"
EDITOR_KIND = "card.vulgar_militia"
EDITOR_RUNS = {}


def install_editor(paths):
    """GraceUI's folder with Other devices on in its own settings; the fake model server with the scripted draft;
    providers.toml naming its keyless path for the dialogue slot, which the draft slot borrows."""
    install_graceui(paths)
    user = os.path.join(paths["gamedir"], "GraceUI", "user")
    os.makedirs(user, exist_ok=True)
    # Other devices on, and no port: the browser view's port is the system's free one (GRACE_ENV's GRACEUI_TEST_PORT).
    with open(os.path.join(user, "settings.json"), "w", encoding="utf-8") as f:
        json.dump({"graceui_settings": 1, "values": {"dashboard.lan": True}}, f)
    server = fake_models.FakeModels("fk-invented-" + os.urandom(12).hex(), [], open_prefix="/own/",
                                    open_models=["invented-lantern-a"], scripted=[EDITOR_DRAFT])
    EDITOR_RUNS[paths["case"]] = server
    cfg = os.path.join(paths["appdata"], "EldenNet", "config")
    with open(os.path.join(cfg, "providers.toml"), "w") as f:
        f.write('schema = 1\npreset = "custom"\n\n[[provider]]\nid = "lantern-box"\nflavor = "openai"\n'
                'kind = "local"\nbase_url = "http://127.0.0.1:%d/own/v1"\n\n'
                '[slots.dialogue]\nprovider = "lantern-box"\nmodel = "invented-lantern-a"\n' % server.port)
    paths["text_editor_shows"] = "Named NPCs|Your notes on how they speak|" + EDITOR_TYPED[:24]
    # Every shipped persona but the pilot turned off: Named NPCs lists by name, and the walk chooses its first row.
    folder = os.path.join(paths["appdata"], "EldenNet", "overrides")
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, "disable.toml"), "w", encoding="utf-8", newline="\n") as f:
        f.write("personas = [%s]\n" % ", ".join('"%s"' % i for i in shipped_but("kale")))
    # A character of the tests' own (NPC §4.5), below the pilot in the list, whose row the walk chooses; its layer is
    # saved through the same command as a persona's, which takes only one the page lists.
    roster = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "scenarios", "talk", "roster-overrides")
    os.makedirs(os.path.join(folder, "characters"), exist_ok=True)
    os.makedirs(os.path.join(folder, "identity"), exist_ok=True)
    shutil.copy(os.path.join(roster, "characters", EDITOR_CHARACTER + ".toml"), os.path.join(folder, "characters"))
    with open(os.path.join(folder, "identity", "characters.toml"), "w", encoding="utf-8", newline="\n") as f:
        f.write('schema = 1\n\n[[character]]\nid = "%s"\nfile = "characters/%s.toml"\nbindings = '
                '[ { param = 99000200, form = "default", expect_name_id = 99000200, verified = true } ]\n'
                % (EDITOR_CHARACTER, EDITOR_CHARACTER))


def pairing_code(paths, deadline):
    """The six digits GraceUI's pairing sheet shows, once a report of the fake game's names them."""
    while time.monotonic() < deadline:
        try:
            with open(paths["status"], encoding="utf-8", errors="replace") as f:
                text = f.read()
        except OSError:
            text = ""
        m = re.search(r"^FAKEGAME grace .* pairing=([0-9]{6})", text, re.M)
        if m:
            return m.group(1)
        time.sleep(0.25)
    return None


def browse_editor(paths, out):
    port = grace_port(paths, time.monotonic() + 120)
    if port is None:
        out["error"] = "no report named the server running"
        return
    view = None
    phone = None
    try:
        view = browser.Browser(port, timeout=10)
        view.sub("eldennet", "named.list")
        out["list"] = view.wait("eldennet", "named.list", lambda b: len(b.get("rows", [])) > 0, timeout=60)
        view.sub("eldennet", "named/persona.kale")
        out["general"] = view.wait("eldennet", "named/persona.kale", lambda b: "items" in b, timeout=10)
        view.sub("eldennet", "profiles/persona.kale")
        out["doc0"] = view.wait("eldennet", "profiles/persona.kale", lambda b: "fields" in b, timeout=10)
        doc = {"instructions": "Never says the word quest, " + EDITOR_NOTES, "subjects": None, "register": None,
               "reply_words_max": None}
        out["check"] = view.command("eldennet", "profile.check", {"target": "persona.kale", "rev": 0, "doc": doc})
        doc["instructions"] = EDITOR_NOTES
        doc["subjects"] = ["the road east and its tolls", "rope, oil and good boots"]
        out["save"] = view.command("eldennet", "profile.save", {"target": "persona.kale", "rev": 0, "doc": doc})
        out["doc1"] = view.wait("eldennet", "profiles/persona.kale", lambda b: b.get("rev") == 1, timeout=10)
        out["stale"] = view.command("eldennet", "profile.save", {"target": "persona.kale", "rev": 0, "doc": doc})
        long_doc = dict(doc, reply_words_max=70)
        out["range"] = view.command("eldennet", "profile.save", {"target": "persona.kale", "rev": 1, "doc": long_doc})
        out["character"] = view.command("eldennet", "profile.save",
                                        {"target": "character." + EDITOR_CHARACTER, "rev": 0,
                                         "doc": dict(doc, instructions="Wipes a clean pane twice while talking.")})
        # A kind's notes, on Characters > NPC types: its card's own document, its layer, and the document after it.
        view.sub("eldennet", "types.notes/" + EDITOR_KIND)
        out["kind0"] = view.wait("eldennet", "types.notes/" + EDITOR_KIND, lambda b: b.get("fields"), timeout=10)
        out["kind"] = view.command("eldennet", "profile.save",
                                   {"target": EDITOR_KIND, "rev": 0,
                                    "doc": {"instructions": "Spits before every shout.", "register": None,
                                            "bark_words_max": 7}})
        out["kind1"] = view.wait("eldennet", "types.notes/" + EDITOR_KIND, lambda b: b.get("rev") == 1, timeout=10)
        # A draft waits for the document to offer it (draft_help, its provider named): until EldenNet may call a model
        # (the gate's hold, ARCH §5.1), the document has draft_blocked instead, and a draft asked for is refused.
        try:
            out["offered"] = view.wait("eldennet", "profiles/persona.kale", lambda b: "draft_help" in b, timeout=60)
        except browser.BrowserError as e:
            out["offered"] = {"error": str(e)}
        out["draft"] = view.command("eldennet", "profile.draft",
                                    {"target": "persona.kale", "notes": "a merchant who hums road songs and haggles"},
                                    timeout=95)
        # The menu's save, then the pairing sheet's code: a device at home.
        out["doc2"] = view.wait("eldennet", "profiles/persona.kale", lambda b: b.get("rev") == 2, timeout=120)
        code = pairing_code(paths, time.monotonic() + 120)
        if code is None:
            out["error"] = "no pairing code was reported"
            return
        cookie = browser.pair(port, code)
        phone = browser.Browser(port, timeout=10, address="127.0.0.2", cookie=cookie)
        phone.sub("eldennet", "named.list")
        out["phone_list"] = phone.wait("eldennet", "named.list", lambda b: len(b.get("rows", [])) > 0, timeout=10)
        out["phone_add"] = phone.command("eldennet", "providers.add",
                                         {"name": "phone-box", "base_url": "http://127.0.0.1:9/v1"})
        out["phone_remove"] = phone.command("eldennet", "providers.remove", {"id": "lantern-box", "confirm": True})
        out["phone_key"] = phone.command("eldennet", "providers.key", {"id": "lantern-box", "value": "fk-x"})
        out["phone_panel"] = phone.command("eldennet", "settings.set", {"key": "debug.panel", "value": True})
        out["phone_level"] = phone.command("eldennet", "settings.set", {"key": "debug.log_level", "value": "info"})
        out["phone_check"] = phone.command("eldennet", "profile.check",
                                           {"target": "persona.kale", "rev": 2, "doc": {"instructions": None}})
        # The player's notes are saved, reset and restored on this PC alone (the owner's O112 (b)).
        out["phone_save"] = phone.command("eldennet", "profile.save",
                                          {"target": "persona.kale", "rev": 2, "doc": {"instructions": None}})
        out["phone_reset"] = phone.command("eldennet", "profile.reset", {"target": "persona.kale", "rev": 2})
        # Tools › Workshop on this PC alone (GraceUI 0.2.57's pc_only, D264; O132): out of the device's page data, and
        # its watch of a Workshop topic refused; this PC's page data holds it.
        phone.sub("eldennet", "pages")
        out["phone_pages"] = phone.wait("eldennet", "pages", lambda b: bool(b.get("pages")), timeout=10)
        phone.sub("eldennet", "workshop.status")
        out["phone_workshop"] = phone.next(lambda f: (f.get("t") == "error" and "Only on the PC" in f.get("detail", ""))
                                           or (f.get("t") in ("state", "rows") and f.get("topic") == "workshop.status"),
                                           timeout=10)
        view.sub("eldennet", "pages")
        out["pc_pages"] = view.wait("eldennet", "pages", lambda b: bool(b.get("pages")), timeout=10)
    except (browser.BrowserError, OSError, ValueError, KeyError) as e:
        out["error"] = repr(e)
    finally:
        for v in (view, phone):
            if v is not None:
                v.close()


def check_graceui_editor(r):
    server = EDITOR_RUNS.pop(r.paths["case"], None)
    if server is not None:
        server.close()
    d = r.during
    failures = []
    if "error" in d:
        return ["the browser: %s" % d["error"]]
    field = lambda doc, fid: next((f for f in doc.get("fields", []) if f.get("id") == fid), {})
    body = lambda key: d.get(key, {}).get("body", {})
    # Named NPCs: the shipped pilot's row, its general profile (first-meeting fields alone, SP1), its document at 0.
    rows = d.get("list", {}).get("rows", [])
    need(any(row.get("id") == "persona.kale" and row.get("name") for row in rows), "the list: %s" % rows, failures)
    # The labels in general_body's order (characters.cpp), a field the profile lacks left out: none but these, in this
    # order, and the three every shipped persona has. A field the pilot gains (its "What they are", O193) moves none.
    labels = [i.get("label") for i in d.get("general", {}).get("items", [])]
    order = ["Title", "What they are", "What anyone sees of them", "What they do", "What they like to talk about",
             "How they speak", "News"]
    three = ["What anyone sees of them", "What they do", "What they like to talk about"]
    need(labels == [x for x in order if x in labels] and all(x in labels for x in three),
         "the general profile: %s" % labels, failures)
    doc0 = d.get("doc0", {})
    need(doc0.get("rev") == 0 and doc0.get("state", {}).get("word") == "Not written yet" and
         [f.get("id") for f in doc0.get("fields", [])] == ["instructions", "subjects", "register", "reply_words_max"] and
         field(doc0, "instructions").get("value") is None,
         "the document at 0: %s" % json.dumps(doc0)[:300], failures)
    # The draft offered, with its provider named, once EldenNet may call a model (the gate's hold, ARCH §5.1).
    need("lantern-box" in d.get("offered", {}).get("draft_help", ""), "the draft offered: %s" %
         json.dumps(d.get("offered", {}))[:400], failures)
    # The check: a banned word, one warning, for a note has room of its own beside block 4; the save, its row; the
    # document at 1.
    warned = [(m.get("field"), m.get("level")) for m in body("check").get("messages", [])]
    need(d.get("check", {}).get("ok") is True and warned == [("instructions", "warning")],
         "the check: %s" % d.get("check"), failures)
    need(d.get("save", {}).get("ok") is True and body("save").get("chosen") == "persona.kale",
         "the save: %s" % d.get("save"), failures)
    doc1 = d.get("doc1", {})
    need(field(doc1, "instructions").get("value") == EDITOR_NOTES and
         field(doc1, "subjects").get("value") == ["the road east and its tolls", "rope, oil and good boots"] and
         doc1.get("state", {}).get("word") == "Saved",
         "the document at 1: %s" % json.dumps(doc1)[:300], failures)
    need(d.get("stale", {}).get("error") == "conflict", "a stale save: %s" % d.get("stale"), failures)
    need(d.get("range", {}).get("error") == "invalid_value" and
         [m.get("field") for m in body("range").get("messages", [])] == ["reply_words_max"],
         "a length out of range: %s" % d.get("range"), failures)
    # The draft: the scripted reply's proposals, the sentence naming someone the notes do not left out.
    need(body("draft").get("draft") == {"instructions": "Hums a road song while he weighs out rope. Names a price, then waits.",
                                        "subjects": ["rope, oil and their prices", "the songs of the road"]},
         "the draft: %s" % d.get("draft"), failures)
    # In game: the notes typed and saved from the menu (the document at 2), drawn in the menu as typed.
    doc2 = d.get("doc2", {})
    need(field(doc2, "instructions").get("value") == EDITOR_NOTES + EDITOR_TYPED,
         "the document at 2: %s" % field(doc2, "instructions"), failures)
    failures += (want_grace(r, 960, menu_open=1, menu_page="characters.named",
                            menu_focused="item:named.journey/persona.kale", shows="100") +  # the first tab is Profile
                 want_grace(r, 1050, menu_focused="tab:notes", shows=lambda s: s.startswith("11")) +
                 want_grace(r, 1380, menu_focused="editor:yours/0/f/instructions") +
                 want_grace(r, 2130, menu_focused="editor:yours/0/save") +
                 want_grace(r, 2280, menu_page="characters.named", shows="111") +
                 want_grace(r, 3290, menu_page="graceui.browser", menu_focused="section-action:other-devices/pair"))
    # The player's layer, a file of its own beside the overrides; the version before the last kept as its .bak.
    layers = os.path.join(r.paths["appdata"], "EldenNet", "overrides", "layers")
    try:
        with open(os.path.join(layers, "persona-kale.toml"), encoding="utf-8") as f:
            layer = f.read()
        with open(os.path.join(layers, "persona-kale.toml.bak"), encoding="utf-8") as f:
            bak = f.read()
    except OSError as e:
        layer, bak = "", ""
        failures.append("the layer's files: %s" % e)
    need('target = "persona:kale"' in layer and "rev = 2" in layer and EDITOR_TYPED.strip() in layer and
         "base_hash = " in layer, "the layer: %r" % layer, failures)
    # A character's layer, saved from the browser: a file of its own kind.
    need(d.get("character", {}).get("ok") is True, "a character's save: %s" % d.get("character"), failures)
    try:
        with open(os.path.join(layers, "character-%s.toml" % EDITOR_CHARACTER), encoding="utf-8") as f:
            own = f.read()
    except OSError as e:
        own = ""
        failures.append("the character's layer: %s" % e)
    need('target = "character:%s"' % EDITOR_CHARACTER in own and "rev = 1" in own and "Wipes a clean pane" in own,
         "the character's layer: %r" % own, failures)
    # A kind's: its document holds its own four fields, and the save writes a card's layer.
    ids = [f.get("id") for f in (d.get("kind0") or {}).get("fields", [])]
    need(ids == ["instructions", "subjects", "register", "bark_words_max"], "a kind's document: %s" % ids, failures)
    need(d.get("kind", {}).get("ok") is True, "a kind's save: %s" % d.get("kind"), failures)
    need((d.get("kind1") or {}).get("state", {}).get("word") in ("Saved", "Saved, with warnings"),
         "a kind's document once saved: %s" % (d.get("kind1") or {}).get("state"), failures)
    try:
        with open(os.path.join(layers, EDITOR_KIND.replace(".", "-") + ".toml"), encoding="utf-8") as f:
            kind = f.read()
    except OSError as e:
        kind = ""
        failures.append("the kind's layer: %s" % e)
    need('target = "card:vulgar_militia"' in kind and "bark_words_max = 7" in kind and "Spits before" in kind,
         "the kind's layer: %r" % kind, failures)
    need("rev = 1" in bak and EDITOR_NOTES in bak and EDITOR_TYPED.strip() not in bak, "its .bak: %r" % bak, failures)
    # The device paired at home: refused EldenNet's sensitive commands and settings by GraceUI, before EldenNet sees
    # them; it reads the pages, sets an unmarked setting and checks a profile as this PC's browser does.
    need(len(d.get("phone_list", {}).get("rows", [])) >= 1, "the device's list: %s" % d.get("phone_list"), failures)
    for key in ("phone_add", "phone_remove", "phone_key", "phone_panel", "phone_save", "phone_reset"):
        need(d.get(key, {}).get("error") == "not_now" and d.get(key, {}).get("detail") == "Only on the PC the game runs on.",
             "%s from the device: %s" % (key, d.get(key)), failures)
    need(d.get("phone_level", {}).get("ok") is True, "an unmarked setting from the device: %s" % d.get("phone_level"),
         failures)
    need(d.get("phone_check", {}).get("ok") is True, "a check from the device: %s" % d.get("phone_check"), failures)
    # Tools › Workshop on this PC alone (pc_only, D264): not in the device's page data, nor its topics, nor a Related
    # link to it; its watch of workshop.status refused with GraceUI's words; this PC's page data holds the page.
    phone_pages = d.get("phone_pages") or {}
    ids = [p.get("id") for p in phone_pages.get("pages", [])]
    need(ids and "tools.workshop" not in ids and "tools.report" in ids and
         not any(str(t.get("id", "")).startswith("workshop.") for t in phone_pages.get("topics", [])) and
         "tools.workshop" not in json.dumps(phone_pages), "the device's page data: %s" % ids, failures)
    refused = d.get("phone_workshop") or {}
    need(refused.get("t") == "error" and refused.get("code") == "not_now" and
         refused.get("detail", "").endswith("Only on the PC the game runs on."),
         "the device's watch of workshop.status: %s" % refused, failures)
    need("tools.workshop" in [p.get("id") for p in (d.get("pc_pages") or {}).get("pages", [])],
         "this PC's page data: %s" % [p.get("id") for p in (d.get("pc_pages") or {}).get("pages", [])], failures)
    # The log: each command by its target, revision and code, the writes and the loads; never the player's text, notes or
    # the draft. Nothing of the refused commands reached EldenNet.
    for kv in ({"what": "check", "result": "ok"}, {"what": "save", "result": "ok"}, {"what": "save", "result": "conflict"},
               {"what": "save", "result": "invalid_value"}, {"what": "draft", "result": "ended"}):
        failures += any_line_kv(r, "ELDENNET", "profile", kv)
    failures += any_line(r, "ELDENNET", "content_load", why="profile", ok=1)
    text = "\n".join(l for l in r.lines if l.startswith("ELDENNET "))
    for secret in ("Hums", "road song", "Taps the scales", "haggles", "Ombrel", "clean pane"):
        need(secret not in text, "the log holds the player's text or the draft (%s)" % secret, failures)
    need(not any(e.get("name") in ("providers.add", "providers.remove", "providers.key") for e in
                 r.events("ELDENNET", "page")), "a device's sensitive command reached EldenNet", failures)
    need(not any(l.startswith("ELDENNET profile ") and "what=reset" in l for l in r.lines),
         "the device's reset reached EldenNet", failures)
    return failures + en_log_is_clean(r)


case("launcher-eldennet-graceui-editor", LGAME + ["--also", "{gracedll}", "--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--stay-title", "--grace-lan", "--press-keys", EDITOR_KEYS, "--type-at", "1560:" + EDITOR_TYPED,
          "--grace-report", EDITOR_REPORTS, frames=EDITOR_FRAMES),
     program="{launcher}", needs=GRACE_NEEDS, toolchains=("clang-cl",),
     env=dict(GRACE_ENV, FAKEGAME_SHOWS="{text_editor_shows}"), timeout=300,
     prepare=install_eldennet(EDITOR_SETTINGS, then=install_editor), during=browse_editor, check=check_graceui_editor,
     what="EldenNet's profile editor through GraceUI 0.2.126: Characters › Named NPCs read and the pilot's notes "
          "checked, saved as a layer of the player's own, a stale save and an out-of-range length refused, and a draft "
          "from a local model server; in game, the notes typed and saved from F5's menu; a device paired at home "
          "refused EldenNet's sensitive commands and settings")
# A character of the player's own (S15.1.c; NPC §4.5, §4.7), end to end, on a PC with no overrides folder and the
# shipped content alone. The fake game's row 81100, Brine Keeper by the game's own table, is nobody EldenNet has a
# profile for: the talk key says they have nothing to say (rule (e)), and Characters › Named NPCs lists them as somebody
# met. A browser of the tests' own then writes who they are (a document of the whole character; first refused, with
# nothing under Who they are), and the save makes characters/p81100.toml in the overrides folder, with this journey's
# sighting in it. The content loads again, the talk key opens the chat box, and the line typed is answered from a prompt
# that holds the player's words. No word of the character's, of the line or of the reply is in the log.
OWN_ID = "mine.p81100"
OWN_IDENTITY = "You boil brine at the grey pans, and you have never left them for long."
OWN_KNOWS = "The pans were deeper in your mother's day."
OWN_TYPED = "Who tends these pans"
OWN_KEYS = "1200:b,2700:b,2900:return,3600:escape"
OWN_REPORTS = "360,1140,1260,2640,2760,3660"
OWN_REPLY = ["I do. ", "Somebody has to keep the fires in."]


def install_own(paths):
    """The first conversation's set-up without its overrides folder: the save is what makes the player's."""
    install_talk(paths)
    shutil.rmtree(os.path.join(paths["appdata"], "EldenNet", "overrides"))
    TALK_RUNS[paths["case"]].scripted[:] = [list(OWN_REPLY)]


def key_downs(paths, key):
    """How often the fake game has pressed `key` so far."""
    try:
        with open(paths["status"], encoding="utf-8", errors="replace") as f:
            return len(re.findall(r"^FAKEGAME key_down .*key=%s\b" % key, f.read(), re.M))
    except OSError:
        return 0


def browse_own(paths, out):
    port = grace_port(paths, time.monotonic() + 120)
    if port is None:
        out["error"] = "no report named the server running"
        return
    view = None
    row = lambda b: next((x for x in b.get("rows", []) if x.get("id") == OWN_ID), None)
    try:
        view = browser.Browser(port, timeout=10)
        view.sub("eldennet", "named.list")
        out["met"] = row(view.wait("eldennet", "named.list", lambda b: row(b) is not None, timeout=90))
        view.sub("eldennet", "profiles/" + OWN_ID)
        out["doc0"] = view.wait("eldennet", "profiles/" + OWN_ID, lambda b: "fields" in b, timeout=10)
        # The first press of the talk key comes before anything is written.
        until = time.monotonic() + 90
        while key_downs(paths, "0x42") < 1 and time.monotonic() < until:
            time.sleep(0.1)
        time.sleep(1.5)
        doc = {f["id"]: None for f in out["doc0"]["fields"]}
        doc["identity"] = ""
        out["empty"] = view.command("eldennet", "profile.save", {"target": OWN_ID, "rev": 0, "doc": doc})
        doc["identity"] = OWN_IDENTITY
        doc["knows"] = [OWN_KNOWS]
        out["save"] = view.command("eldennet", "profile.save", {"target": OWN_ID, "rev": 0, "doc": doc})
        out["saved_before"] = key_downs(paths, "0x42")
        out["doc1"] = view.wait("eldennet", "profiles/" + OWN_ID, lambda b: b.get("rev") == 1, timeout=20)
        out["yours"] = row(view.wait("eldennet", "named.list", lambda b: (row(b) or {}) != out["met"], timeout=20))
        view.sub("eldennet", "types.list")
        out["types"] = view.wait("eldennet", "types.list", lambda b: any(
            x.get("id") == OWN_ID for x in b.get("rows", [])), timeout=20)
    except (browser.BrowserError, OSError, ValueError, KeyError) as e:
        out["error"] = repr(e)
    finally:
        if view is not None:
            view.close()


def check_graceui_own(r):
    server = TALK_RUNS.pop(r.paths["case"], None)
    prompts = server.prompts_seen() if server is not None else []
    if server is not None:
        server.close()
    d = r.during
    failures = []
    if "error" in d:
        failures.append("the browser: %s" % d["error"])
    field = lambda doc, fid: next((f for f in (doc or {}).get("fields", []) if f.get("id") == fid), {})
    # Met, under the game's own name for them; the document is a whole character's, and nothing is written yet.
    need("Brine Keeper" in json.dumps(d.get("met")), "the row of somebody met: %s" % d.get("met"), failures)
    ids = [f.get("id") for f in (d.get("doc0") or {}).get("fields", [])]
    need(len(ids) == 12 and ids[0] == "identity" and "diction" in ids and (d.get("doc0") or {}).get("rev") == 0,
         "the document of somebody met: %s" % ids, failures)
    need((d.get("empty") or {}).get("ok") is not True, "a character with nothing under Who they are was saved", failures)
    need((d.get("save") or {}).get("ok") is True, "the save: %s" % d.get("save"), failures)
    need(d.get("saved_before") == 1, "the save came after the second press: %s" % d.get("saved_before"), failures)
    need(field(d.get("doc1"), "identity").get("value") == OWN_IDENTITY, "the document at 1: %s" %
         json.dumps(d.get("doc1"))[:300], failures)
    need(d.get("yours") and d.get("yours") != d.get("met"), "the row once written: %s" % d.get("yours"), failures)
    path = os.path.join(r.paths["appdata"], "EldenNet", "overrides", "characters", "p81100.toml")
    try:
        with open(path, "rb") as f:
            own = tomllib.load(f)
    except (OSError, tomllib.TOMLDecodeError) as e:
        own = {}
        failures.append("the character's file: %s" % e)
    seen = own.get("seen", [])
    need(own.get("identity") == OWN_IDENTITY and own.get("knows") == [OWN_KNOWS] and own.get("rev") == 1 and
         len(seen) == 1 and seen[0].get("param") == 81100 and seen[0].get("name_id") == 1101,
         "the character's file: %s" % {k: own.get(k) for k in ("rev", "seen", "knows")}, failures)
    # The talk key: no box before, a notice in its place; a box after, and the line answered.
    keys = [int(e["qpc_ms"]) for e in r.events("FAKEGAME", "key_down") if e.get("key") == "0x42"]
    opened = [int(e["submitted_ms"]) for e in r.events("ELDENNET", "chat") if e.get("what") == "opened"]
    need(len(keys) == 2 and len(opened) == 1 and opened[0] >= keys[-1], "the talk key at %s, the box at %s" %
         (keys, opened), failures)
    count = {e.get("frame"): int(e.get("notices", "0")) for e in r.events("FAKEGAME", "grace")}
    need(count.get("1260", 0) > count.get("1140", 0), "no notice for the first press: %s" % count, failures)
    failures += any_line(r, "ELDENNET", "content_load", why="profile", ok=1)
    failures += any_line(r, "ELDENNET", "commit", kind="player_said", chars=len(OWN_TYPED))
    failures += any_line(r, "ELDENNET", "commit", kind="npc_said", page=0)
    need(any(OWN_IDENTITY in p and OWN_KNOWS in p for p in prompts), "no prompt held the player's words, of %d" %
         len(prompts), failures)
    need(not any("Brine Keeper" in p for p in prompts), "a prompt held the game's own name for them (NPC §2.7)", failures)
    failures += check_lines(("LAUNCHER", "end", {"kind": "clean"}))(r)
    text = "\n".join(l for l in r.lines if l.startswith("ELDENNET "))
    for words in (OWN_IDENTITY, OWN_KNOWS, OWN_TYPED, "Brine Keeper", OWN_REPLY[1].strip()):
        need(words not in text and words.replace(" ", "_") not in text, "the log holds %r" % words, failures)
    return failures + en_log_is_clean(r)


case("launcher-eldennet-graceui-own", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--press-keys", OWN_KEYS, "--type-at", "2760:" + OWN_TYPED,
          "--grace-report", OWN_REPORTS, frames=3900),
     program="{launcher}", needs=GRACE_NEEDS, toolchains=("clang-cl",), env=GRACE_ENV, timeout=300,
     prepare=install_eldennet(TALK_SETTINGS, then=install_own), during=browse_own, check=check_graceui_own,
     what="A character of the player's own for somebody met: the talk key says they have nothing to say; Characters › "
          "Named NPCs lists them under the game's name, and who they are, written in a browser, is saved as a file of "
          "the player's own, refused while empty; then the talk key opens the chat box and the line typed is answered "
          "from the player's words, with none of them in the log")
# The overrides folder edited by hand while the game runs (ARCH §11.6), on a PC that has none when it starts. After the
# first press of the talk key, which nobody answers, the tests write the same character's file as a person would, in a
# folder made then: Content packs says it is loaded. A slip in it (a key no such file has) is refused by name, and its
# version before stays in use; a persona index of nobody's refuses the whole load, and the content before stays; that
# one deleted, the folder loads again. The talk key then opens the chat box, and the prompt holds the words of the
# version that loaded.
HAND_KEYS = "1200:b,4500:b,4740:return,5400:escape"
HAND_REPORTS = "360,1140,1260,4440,4560,5460"
HAND_FILE = ('schema = 1\nid = "p81100"\nrev = 1\nseen = [ { param = 81100, name_id = 1101, entity = 0, bar = 0 } ]\n'
             'identity = "%s"\n' % OWN_IDENTITY)
HAND_KEPT = "Refused: the earlier version stays in use"


def browse_hand(paths, out):
    port = grace_port(paths, time.monotonic() + 120)
    if port is None:
        out["error"] = "no report named the server running"
        return
    folder = os.path.join(paths["appdata"], "EldenNet", "overrides")
    mine = os.path.join(folder, "characters", "p81100.toml")
    broken = os.path.join(folder, "identity", "personas.toml")

    def write(path, text):
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)

    states = lambda b: {r.get("file"): r.get("state") for r in b.get("overrides", {}).get("rows", [])}
    results = lambda b: [r.get("result") for r in b.get("reloads", {}).get("rows", [])]
    view = None
    try:
        view = browser.Browser(port, timeout=10)
        view.sub("eldennet", "content")
        out["start"] = view.wait("eldennet", "content", lambda b: results(b), timeout=60)
        until = time.monotonic() + 90
        while key_downs(paths, "0x42") < 1 and time.monotonic() < until:
            time.sleep(0.1)
        time.sleep(1.5)
        write(mine, HAND_FILE)
        out["written"] = view.wait("eldennet", "content",
                                   lambda b: states(b).get("characters/p81100.toml") == "Loaded", timeout=30)
        write(mine, HAND_FILE + "favourite_soup = 3\n")
        out["slip"] = view.wait("eldennet", "content",
                                lambda b: states(b).get("characters/p81100.toml") == HAND_KEPT, timeout=30)
        write(broken, "schema = 1\nfavourite_soup = 3\n")
        out["broken"] = view.wait("eldennet", "content",
                                  lambda b: states(b).get("identity/personas.toml") == "Refused", timeout=30)
        os.remove(broken)
        out["mended"] = view.wait("eldennet", "content", lambda b: "identity/personas.toml" not in states(b) and
                                  states(b).get("characters/p81100.toml") == HAND_KEPT, timeout=30)
        out["results"] = results(out["mended"])
        out["before"] = key_downs(paths, "0x42")
    except (browser.BrowserError, OSError, ValueError, KeyError) as e:
        out["error"] = repr(e)
    finally:
        if view is not None:
            view.close()


def check_graceui_hand(r):
    server = TALK_RUNS.pop(r.paths["case"], None)
    prompts = server.prompts_seen() if server is not None else []
    if server is not None:
        server.close()
    d = r.during
    failures = []
    if "error" in d:
        failures.append("the browser: %s" % d["error"])
    need(not (d.get("start") or {}).get("overrides", {}).get("rows"), "overrides at the start: %s" % d.get("start"),
         failures)
    problems = [x.get("problem", "") for x in (d.get("slip") or {}).get("overrides", {}).get("rows", [])]
    need(len(problems) == 1 and problems[0] and "soup" not in problems[0], "the slip's words: %s" % problems, failures)
    results = d.get("results") or []
    need(len(results) == 5 and results[0].startswith("Loaded, with ") and results[1].startswith("Refused for ") and
         results[1].endswith(": the content loaded before stays in use") and results[2].startswith("Loaded, with ") and
         results[3] == results[4] == "Loaded", "the loads, newest first: %s" % results, failures)
    need(d.get("before") == 1, "the folder was done after the second press: %s" % d.get("before"), failures)
    keys = [int(e["qpc_ms"]) for e in r.events("FAKEGAME", "key_down") if e.get("key") == "0x42"]
    opened = [int(e["submitted_ms"]) for e in r.events("ELDENNET", "chat") if e.get("what") == "opened"]
    need(len(keys) == 2 and len(opened) == 1 and opened[0] >= keys[-1], "the talk key at %s, the box at %s" %
         (keys, opened), failures)
    failures += any_line(r, "ELDENNET", "content_load", why="files", ok=1, held=0)
    failures += any_line(r, "ELDENNET", "content_load", why="files", ok=1, held=1)
    failures += any_line(r, "ELDENNET", "content_load", why="files", ok=0)
    failures += any_line(r, "ELDENNET", "commit", kind="npc_said", page=0)
    need(any(OWN_IDENTITY in p for p in prompts), "no prompt held the file's words, of %d" % len(prompts), failures)
    failures += check_lines(("LAUNCHER", "end", {"kind": "clean"}))(r)
    text = "\n".join(l for l in r.lines if l.startswith("ELDENNET "))
    for words in (OWN_IDENTITY, OWN_TYPED, "p81100", "favourite_soup"):
        need(words not in text and words.replace(" ", "_") not in text, "the log holds %r" % words, failures)
    return failures + en_log_is_clean(r)


case("launcher-eldennet-graceui-hand", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--calm", "--press-keys", HAND_KEYS, "--type-at", "4600:" + OWN_TYPED,
          "--grace-report", HAND_REPORTS, frames=5700),
     program="{launcher}", needs=GRACE_NEEDS, toolchains=("clang-cl",), env=GRACE_ENV, timeout=300,
     prepare=install_eldennet(TALK_SETTINGS, then=install_own), during=browse_hand, check=check_graceui_hand,
     what="The overrides folder edited by hand while the game runs: a character's file written into a folder made then is "
          "loaded, a slip in it leaves its version before in use, a file that refuses the load leaves the content before "
          "in use, and with that one gone the talk key opens the chat box and the prompt holds the file's words")
case("launcher-eldennet-graceui", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--press-f11-at", "420,600", "--press-pause-at", "540", "--grace-report", "360,480,660,900",
          "--grace-probe", VIEW_PROBE, frames=960),
     program="{launcher}", needs=GRACE_NEEDS, toolchains=("clang-cl",), env=GRACE_ENV, timeout=200,
     prepare=install_eldennet(EN_PANEL, then=install_graceui),
     check=check_graceui_main,
     what="GraceUI installed in the game's folder and loaded after EldenNet, by EldenNet's own look: the launcher's "
          "pre-flight, the connect on T1, the F11 view on Dear ImGui's core shown and hidden through GraceUI's hotkey "
          "and drawn on the game's frame, the world-state provider, and the Mark on GraceUI's hotkey once the "
          "launcher's console hands its ring over")
case("launcher-eldennet-graceui-carried", LGAME + ["--dll", "{eldennetdll}", "--carried", "{carried}"] +
     game("--d3d12", frames=420),
     program="{launcher}", needs=GRACE_NEEDS, toolchains=("clang-cl",), env=GRACE_ENV, timeout=200,
     prepare=install_eldennet(EN_PANEL, then=install_old_graceui),
     check=check_graceui_carried,
     what="An older GraceUI in the game's folder: the launcher puts the one EldenNet carries in its place, with the "
          "player's settings brought across and somebody's file kept beside it, then checks it, and EldenNet connects")
case("launcher-eldennet-graceui-events", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--press-f11-at", "720,840", "--grace-report", "660,780,900", "--grace-probe", VIEW_PROBE,
          "--grace-probe", WORLD_PROBE, "--grace-probe", LIFE_PROBE, frames=960),
     program="{launcher}", needs=GRACE_NEEDS, toolchains=("clang-cl",), env=GRACE_ENV, timeout=200,
     prepare=install_eldennet(EN_PANEL, then=install_graceui),
     check=check_graceui_events,
     what="Augur's events in F11's view: the fake game's world and the lifecycle raise Augur's events, and the view "
          "opened lists them, the newest first, each after a square of its source's colour, which two more probes "
          "count on the game's frame")
case("launcher-eldennet-graceui-before", LGAME + ["--also", "{gracedll}", "--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--press-f11-at", "360", "--grace-report", "300,460", "--grace-probe", VIEW_PROBE, frames=540),
     program="{launcher}", needs=GRACE_NEEDS, toolchains=("clang-cl",), env=GRACE_ENV, timeout=200,
     prepare=install_eldennet(EN_PANEL, gal_change=unknown_build_for_dll, then=install_graceui),
     check=check_graceui_before,
     what="GraceUI loaded before EldenNet (the launcher's --also), found by its name, on the banner path (a build the "
          "DLL's gal/ does not know): ConnectB, the banner as one notice under EldenNet's key, and F11's view")
case("launcher-eldennet-graceui-unbound", LGAME + ["--also", "{gracedll}", "--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--grace-take-pause", "--press-pause-at", "540", "--grace-report", "360", frames=720),
     program="{launcher}", needs=GRACE_NEEDS, toolchains=("clang-cl",), env=GRACE_ENV, timeout=200,
     prepare=install_eldennet(EN_PANEL, then=install_graceui),
     check=check_graceui_unbound,
     what="another mod holding Pause in GraceUI (the fake game, connected at boot to the GraceUI the launcher loaded): "
          "EldenNet's Mark registers unbound (GraceUI D164), the launcher is never asked for Pause and keeps it, and "
          "the Pause pressed is its own Mark")
case("launcher-eldennet-graceui-anticheat", LGAME + ["--also", "{easyanticheat_eos}", "--dll", "{eldennetdll}",
                                                     "--console"] +
     game("--d3d12", "--grace-report", "300", frames=420),
     program="{launcher}", needs=GRACE_NEEDS, toolchains=("clang-cl",), env=dict(GRACE_ENV, VEHPROBE_MODE="off"),
     timeout=200, prepare=install_eldennet(EN_PANEL, copies=(("EasyAntiCheat_EOS.dll", "vehprobe"),),
                                           then=install_graceui),
     check=check_graceui_anticheat,
     what="a simulated anti-cheat module with GraceUI installed: GraceUI's own check puts it in the notice-only mode, "
          "connect answers inactive (anti-cheat), and the banner goes through notice alone")


# v0.1's coexistence check (roadmap S10.3.d; GraceUI's invariant 18, its D72 and D83): a second copy of the same test
# build in another mod's folder beside the game (OtherMod\GraceUI\), loaded by the launcher's --also after the game's
# own GraceUI folder, and asked for its table by the fake game standing in for that mod (--grace-copy-at), which then
# connects to whichever GraceUI answers. The first GraceUI_RequestApi in the process takes GraceUI's mutex, so the copy
# asked second idles: it answers null every time, starts no thread and installs no hook, and the active copy names it
# once, in one notice of its own and one log line (at the active copy's first request where the other copy is loaded by
# then, else when that copy is first asked). Both orders: EldenNet first (the game's order: Game\GraceUI's copy active),
# and the other mod first (its copy active, Game\GraceUI's idle once EldenNet asks it). graceui-sys's way to the active
# copy is not checked: Wine answers GetModuleHandleW(L"graceui.dll") with one copy and Windows may answer with another,
# the scan then finding the active one; that EldenNet's table is the active copy's is told by the mods each copy holds.
# On the banner path (a build the DLL's gal/ does not know), as -before: EldenNet's banner and F11's view on the active
# copy. Each report adds a grace_copies line: every copy in load order (c1, c2), and the reported copy's notices and log
# lines naming another copy, and where each copy's hooks lead (GraceUI_Test_GetHookLead, GraceUI 0.2.35's D240, in
# GraceUI_Test_GetHookName's order): "one hook holder in the process" (GraceUI's invariant 16) at run time. Every
# hook of the active copy leads to its own detour in its own module, with MinHook's two jumps (its jump, then its
# relay's), the window procedure's filter with none (GetWindowLongPtr's answer): here "2,2,2,2,2,0" under Wine, the
# render half's five and the window procedure, since these runs' fake game loads neither DirectInput nor XInput (where
# a game does, GetDeviceState joins with two, and XInputGetState once for each XInput DLL loaded before the start). The
# idle copy answers no hook at index 0.
COPY_NAMES = ("GraceUI\\graceui.dll", "OtherMod\\GraceUI\\graceui.dll")
COPY_NOTICE = "A_second_copy_of_GraceUI_was_loaded_from_another_folder_and_is_idle:_"
# From GraceUI 0.2.38 (D244), when the copy that idles is GraceUI's own, its notice names the copy in use instead, the
# one to remove (the log line likewise); before it, the words above named GraceUI's own copy as the second one.
OWN_COPY_NOTICE = ("GraceUI's_own_copy_is_idle:_another_copy_was_started_first_and_is_in_use,_%s._Remove_that_copy_to_"
                   "use_GraceUI's_own.")


def copy_notice(r, active, idle):
    """The words of the active copy's notice of the idle one, as the GraceUI under test puts them."""
    version, _ = graceui_version(r)
    if COPY_NAMES[idle - 1] == "GraceUI\\graceui.dll" and tuple(int(n) for n in version.split(".")) >= (0, 2, 38):
        return OWN_COPY_NOTICE % COPY_NAMES[active - 1]
    return COPY_NOTICE + COPY_NAMES[idle - 1]


COPY_BANNER = "EldenNet_inactive:_game_build_3.14.15.0_not_supported_yet"


def check_hook_leads(line, active, idle):
    """One grace_copies line's hook leads: every hook of the active copy leading into its own detour and module, two
    jumps each but the window procedure's none; none answered by the idle copy (GraceUI D240, invariant 16)."""
    a, i = "c%d" % active, "c%d" % idle
    failures = []
    hooks = line.get(a + "_hooks", "")
    jumps = line.get(a + "_jumps", "none").split(",")
    at = int(line.get(a + "_window_procedure", "-1"))
    want = ["0" if k == at else "2" for k in range(len(jumps))]
    need(line.get(a + "_leads") == hooks and line.get(a + "_leads_here") == hooks and hooks not in ("", "0") and
         at >= 0 and jumps == want,
         "frame %s: the active copy's hooks do not each lead to its own detour (hooks %s, answered %s, leading here "
         "%s, jumps %s, the window procedure at %s)" %
         (line.get("frame"), hooks, line.get(a + "_leads"), line.get(a + "_leads_here"), ",".join(jumps), at),
         failures)
    need(line.get(i + "_leads") == "0" and line.get(i + "_leads_here") == "0",
         "frame %s: the idle copy answers %s hook leads (%s leading into it)" %
         (line.get("frame"), line.get(i + "_leads"), line.get(i + "_leads_here")), failures)
    return failures


def install_grace_copy(paths):
    """GraceUI's folder beside the fake game, and a second copy of the same build in another mod's folder there."""
    install_graceui(paths)
    folder = os.path.join(paths["gamedir"], "OtherMod", "GraceUI")
    shutil.copytree(os.path.dirname(paths["graceui"]), folder, symlinks=False)
    paths["gracecopy"] = os.path.join(folder, "graceui.dll")


def check_second_copy(active, asks, reports):
    """`active`: the copy that took the mutex, 1 (Game\\GraceUI's) or 2 (the other mod's), in load order; `asks`: the
    other mod's grace_copy lines, (table, the looks allowed) each; `reports`: the frames of the reports after the first
    ask, the last after F11 (shown)."""
    idle = 3 - active

    def check(r):
        a, i = "c%d" % active, "c%d" % idle
        failures = check_lines(("LAUNCHER", "preflight", {"graceui": "ok"}),
                               ("ELDENNET", "gate", {"result": "unknown_build"}),
                               ("ELDENNET", "connect", {"ok": 1, "outcome": "connected", "path": "banner",
                                                        "installed": 1, "view": "ready"}),
                               ("ELDENNET", "notice", {"what": "banner", "reason": "unknown_build", "status": 0}),
                               ("ELDENNET", "init", {"state": "banner"}),
                               ("LAUNCHER", "end", {"kind": "clean"}))(r)
        injected = [e for e in r.events("LAUNCHER", "inject") if e.get("dll") == "graceui.dll" and e.get("ok") == "1"]
        need(len(injected) == 2, "%d copies of graceui.dll injected, wanted 2" % len(injected), failures)
        hows = [e.get("how") for e in r.events("ELDENNET", "connect") if e.get("ok") == "1"]
        need(hows and hows[-1] in ("name", "scan"), "EldenNet found GraceUI by %s" % hows, failures)
        # The idle copy: asked (4), by the other mod or by EldenNet's look, which passed it over for the scan; or, where
        # Wine answered EldenNet's look by name with the active copy at once, the copy its loader was last asked about,
        # never asked by anyone (0).
        idle_host = 4 if any(t == 0 for t, _ in asks) or hows[-1:] != ["name"] else 0
        # The other mod: its own copy asked (null where it idles), then one connection, to the active copy.
        lines = r.events("FAKEGAME", "grace_copy")
        need(len(lines) == len(asks) and lines and lines[0].get("connect") == "0" and
             all(e.get("name") == COPY_NAMES[1] and e.get("table") == str(t) and e.get("look") in looks
                 for e, (t, looks) in zip(lines, asks)),
             "the other mod's asks: %s" % [(e.get("name"), e.get("table"), e.get("look"), e.get("connect"))
                                          for e in lines], failures)
        # Every report: both copies loaded, the active one reported, hooked once with its one init thread, both mods
        # connected to it and the other copy named once; the idle copy with no thread, no hook and no mod. The active
        # copy's hooks the same at every report, each leading into its own detour: no copy installed any later, and
        # nothing lies over them.
        hooks = set()
        for frame in reports:
            failures += want_grace(r, frame, "grace_copies", copies=2, reported=active,
                                   **{a: COPY_NAMES[active - 1], a + "_test": 1, a + "_host": 2, a + "_threads": 1,
                                      a + "_installs": 1, a + "_hooks": (1, 64), a + "_consumers": 2, a + "_named": 1,
                                      i: COPY_NAMES[idle - 1], i + "_test": 1, i + "_host": idle_host, i + "_threads": 0,
                                      i + "_installs": 0, i + "_hooks": 0, i + "_consumers": 0, i + "_named": 0},
                                   copy_notices=1, copy_logs=(1, 1), copy_tone=1,
                                   copy_notice=copy_notice(r, active, idle).replace(" ", "_"))
            line = next((e for e in r.events("FAKEGAME", "grace_copies") if e.get("frame") == str(frame)), {})
            hooks.add(line.get(a + "_hooks"))
            failures += check_hook_leads(line, active, idle)
            if frame == reports[-1]:
                print("hook leads at frame %d: %s hooks of %s, jumps %s" % (frame, line.get(a + "_leads"), a,
                                                                           line.get(a + "_jumps")))
        need(len(hooks) == 1, "the active copy's hooks changed between reports: %s" % sorted(map(str, hooks)), failures)
        # EldenNet on the active copy (its two mods above, and EldenNet among the reported copy's): its banner as one
        # notice under its key, and F11's view drawn on the game's frame.
        failures += want_grace(r, reports[0], found=1, host=2, eldennet=1, consumers=2, notice_only=0,
                               banner=COPY_BANNER, banner_tone=1, shown=0)
        failures += want_grace(r, reports[-1], shown=1, refused=0, panel_frames=(1, 1e9),
                               probe=(VIEW_AREA // 2, VIEW_AREA), banner=COPY_BANNER)
        failures += any_line(r, "ELDENNET", "view", presses=1, open=1)
        return failures + en_log_is_clean(r)
    return check


case("launcher-eldennet-graceui-second-copy",
     LGAME + ["--also", "{gracedll}", "--also", "{gracecopy}", "--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--grace-copy-at", "330,540", "--press-f11-at", "420", "--grace-report", "300,360,600",
          "--grace-probe", VIEW_PROBE, frames=660),
     program="{launcher}", needs=GRACE_NEEDS, toolchains=("clang-cl",), env=GRACE_ENV, timeout=200,
     prepare=install_eldennet(EN_PANEL, gal_change=unknown_build_for_dll, then=install_grace_copy),
     check=check_all(check_second_copy(1, [(0, ("name", "scan")), (0, ("none",))], [360, 600]),
                     # Before the other mod asked: its copy loaded and never asked (no thread, no hook).
                     lambda r: want_grace(r, 300, "grace_copies", copies=2, reported=1, c1_host=2, c2_host=0,
                                          c2_threads=0, c2_installs=0, c2_hooks=0)),
     what="A second copy of GraceUI in another mod's folder, asked after EldenNet (the game's order): it answers "
          "null each time, idles with no thread and no hook, and is named once in a notice and a log line, while "
          "EldenNet stays on Game\\GraceUI's copy with its banner and F11's view, and the other mod connects there "
          "too")
case("launcher-eldennet-graceui-second-copy-first",
     LGAME + ["--also", "{gracedll}", "--also", "{gracecopy}", "--dll", "{eldennetdll}", "--console"] +
     game("--d3d12", "--grace-copy-at", "0", "--press-f11-at", "420", "--grace-report", "360,600",
          "--grace-probe", VIEW_PROBE, frames=660),
     program="{launcher}", needs=GRACE_NEEDS, toolchains=("clang-cl",), env=GRACE_ENV, timeout=200,
     prepare=install_eldennet(EN_PANEL, gal_change=unknown_build_for_dll, then=install_grace_copy),
     check=check_second_copy(2, [(1, ("own",))], [360, 600]),
     what="A second copy of GraceUI in another mod's folder, asked at boot before EldenNet: that copy is active, "
          "Game\\GraceUI's idles once EldenNet asks it and is named once, and EldenNet's look finds the active copy, "
          "with its banner and F11's view there")
case("launcher-eldennet-graceui-spike-s0e", LGAME + ["--dll", "{eldennetdll}", "--console", "--spike", "s0e"] +
     game("--d3d12", "--press-f11-at", "480", "--press-pause-at", "540", "--grace-report", "420,600", "--grace-probe",
          VIEW_PROBE, frames=720),
     program="{launcher}", needs=GRACE_NEEDS, toolchains=("clang-cl",), env=GRACE_ENV, timeout=200,
     prepare=install_eldennet(EN_PANEL, then=install_graceui),
     check=lambda r: (check_en_spike("s0e", grace=True)(r) +
                      # The spike run's banner: one notice under EldenNet's key, a plain note (not a warning,
                      # boot.cpp's show_banner); F11's view on it.
                      want_grace(r, 420, found=1, eldennet=1, notice_only=0,
                                 banner="EldenNet_test_run:_it_makes_no_call_into_the_game", banner_tone=0, badge="none",
                                 shown=0) +
                      want_grace(r, 600, shown=1, refused=0, panel_frames=(1, 1e9), probe=(VIEW_AREA // 2, VIEW_AREA),
                                 banner="EldenNet_test_run:_it_makes_no_call_into_the_game") +
                      any_line(r, "ELDENNET", "view", presses=1, open=1) +
                      # The owner's Pause once EldenNet's own Mark holds the ring: the launcher has no key, and the
                      # Mark in the ring confirms the task under way.
                      ([] if any(e.get("released") == "1" and e.get("source") == "eldennet"
                                 for e in r.events("LAUNCHER", "mark")) else ["the launcher kept the ring"]) +
                      check_observer_panel("s0e", launcher_marks=False, by="mark")(r)),
     what="S0-E with GraceUI installed: the connect on T1, the spike_run banner as GraceUI's notice, F11's view, and "
          "still no call into the game; the owner's Pause, EldenNet's Mark in the ring, confirms the panel's task")


def drop_layout(gal):
    # The build's layout gone from gal/, as the owner's S0-E and S4 package lacks the reader's data for the real game:
    # the start stops before discovery for want of its files.
    os.remove(os.path.join(gal, "layouts", "fakegame.toml"))


def check_spike_stopped(r):
    """An observer run whose start stopped on the way (here for want of the layout): the log and the init keep the real
    reason, while the banner EldenNet shows is the test run's, a plain note (boot.cpp's show_banner); no call."""
    failures = check_spike_folder("s0e")(r) + check_lines(
        ("ELDENNET", "safety", {"spike": "s0e", "watched": 1}),
        ("ELDENNET", "banner", {"reason": "discovery_failed", "detail": "files"}),
        ("ELDENNET", "init", {"state": "banner"}),
        ("LAUNCHER", "run", {"outcome": "banner"}),
        ("LAUNCHER", "end", {"kind": "clean", "init": "banner"}))(r)
    failures += any_line(r, "ELDENNET", "change", what="banner", to="spike_run")
    failures += any_line(r, "ELDENNET", "notice", what="banner", reason="spike_run", status=0)
    failures += want(r, "ELDENNET", "connect", ok=1, outcome="connected")
    failures += want_grace(r, 420, found=1, eldennet=1, notice_only=0, banner=SPIKE_BANNER, banner_tone=0)
    need(not r.events("ELDENNET", "discovery"), "discovery ran without the layout", failures)
    return failures + no_call(r) + en_log_is_clean(r)


case("launcher-eldennet-graceui-spike-s0e-stopped", LGAME + ["--dll", "{eldennetdll}", "--console", "--spike", "s0e"] +
     game("--d3d12", "--grace-report", "420", frames=600),
     program="{launcher}", needs=GRACE_NEEDS, toolchains=("clang-cl",), env=GRACE_ENV, timeout=200,
     prepare=install_eldennet(EN_PANEL, gal_change=drop_layout, then=install_graceui),
     check=check_spike_stopped,
     what="S0-E with GraceUI installed and no layout in gal/ (the owner's package carries no reader data): the start "
          "stops before discovery, its log keeps the reason, and GraceUI shows the test run's banner as a plain note")


# --- The owner's package for S0-E and S4 (tools/spikepkg's s0e-s4 kind), each run as its .cmd file runs it -------------
# `--set pkg=<the unzipped EldenNet-Spikes folder>` (with `engine`, `leads` and `gallayout` for gal/; CMake never sets
# `pkg`, so these run by hand, before the package leaves). Each case copies the package into its own folder, with gal/
# made for the fake game in place of the package's (which is the owner's game's), installs the package's GraceUI folder
# beside the fake game and writes settings.toml, both as README-SPIKES.txt asks the owner to, adds invented saves for
# the backup, and runs the package's own launcher from the package's folder with the run's options exactly as its .cmd
# file holds them (checked against the file), and the tests' own (no dialogs, the case's %APPDATA%, the fake game, no
# Steam check). Each must end cleanly, make no call (the hub's live count, WHY§250), leave grace-spike's report in the
# run's folder, and, where EldenNet runs, its spike_run banner as GraceUI's notice.
PKG_RUNS = {
    "A1": ("s0e", "suspended", ["GraceUI\\graceui.dll", "grace-spike.dll"]),
    "A2": ("s0e", "window", ["GraceUI\\graceui.dll", "grace-spike.dll"]),
    "A3": ("s0e", "suspended", ["grace-spike.dll"]),
    "A4": ("s0e", "window", ["grace-spike.dll"]),
    "B": ("s4", "suspended", ["grace-spike.dll"]),
    "A5": ("s0e_alone", "suspended", ["GraceUI\\graceui.dll", "grace-spike.dll"]),
}
# README-SPIKES.txt's two PowerShell lines write this (Set-Content: one line each, CRLF): F11's view on.
OWNER_SETTINGS = "schema = 2\r\ndebug = { panel = true }\r\n"
PKG_NEEDS = ("engine", "leads", "gallayout", "pkg")
SPIKE_BANNER = "EldenNet_test_run:_it_makes_no_call_into_the_game"


def pkg_options(run):
    spike, at, also = PKG_RUNS[run]
    out = ["--console", "--expect-graceui", "GraceUI\\graceui.toml", "--spike", spike, "--inject-at", at]
    for dll in also:
        out += ["--also", dll]
    return out


def install_package(paths):
    """The unzipped package, copied into the case's folder with the fake game's gal/ and leads in place of its own; its
    GraceUI folder beside the fake game; settings.toml as the README writes it; invented saves."""
    pkg = os.path.join(paths["case"], "EldenNet-Spikes")
    shutil.copytree(paths["pkg"], pkg)
    shutil.rmtree(os.path.join(pkg, "gal"))
    shutil.copytree(paths["galdir"], os.path.join(pkg, "gal"))
    shutil.copy2(os.path.join(paths["case"], "gal-leads.toml"), os.path.join(pkg, "gal", "leads.toml"))
    shutil.copytree(os.path.join(pkg, "GraceUI"), os.path.join(paths["gamedir"], "GraceUI"))
    cfg = os.path.join(paths["appdata"], "EldenNet", "config")
    os.makedirs(cfg)
    with open(os.path.join(cfg, "settings.toml"), "w", newline="") as f:
        f.write(OWNER_SETTINGS)
    with_saves(paths)
    paths["pkgdir"] = pkg
    paths["pkglauncher"] = os.path.join(pkg, "eldennet-launcher.exe")


def check_pkg_cmd(run):
    """The run's .cmd file holds this case's options, from the package's own folder, and a pause at its end."""
    def check(r):
        with open(os.path.join(r.paths["pkg"], "run-%s.cmd" % run), "rb") as f:
            text = f.read().decode("utf-8")
        lines = text.split("\r\n")
        failures = []
        need(text.endswith("\r\n") and "\n" not in text.replace("\r\n", ""), "run-%s.cmd: not CRLF lines" % run,
             failures)
        need('cd /d "%~dp0"' in lines, "run-%s.cmd: no cd to its own folder" % run, failures)
        need("set GRACE_SPIKE_STATE_MS=200" in lines, "run-%s.cmd: no 200 ms state lines" % run, failures)
        need("eldennet-launcher.exe " + " ".join(pkg_options(run)) in lines,
             "run-%s.cmd: the launcher's line differs: %s" % (run, [l for l in lines if "launcher.exe" in l]), failures)
        need([l for l in lines if l.strip()][-1] == "pause", "run-%s.cmd: no pause at its end" % run, failures)
        need(":\\" not in text and "%APPDATA%" not in text, "run-%s.cmd names a path" % run, failures)
        return failures
    return check


def check_grace_report(word, standin):
    """grace-spike's report in the run's folder: schema 1 lines, the header naming the spike and its connect, state
    lines, GraceUI hooked once and drawing, the mods connected (EldenNet's among them where it runs), the stand-in
    patched and its Present called where it is loaded; nothing like a path in it. (The fake game's own GraceUI report
    reads GraceUI's test state with graceui_test.h as vendored; a package's GraceUI older than the vendored header
    refuses that size, so its counters then read 0: the observer's report has them, from GraceUI's own build.)"""
    def check(r):
        failures = []
        path = os.path.join(r.paths["appdata"], "EldenNet", "spikes", "%s-1" % word, "graceui-spike.jsonl")
        if not os.path.exists(path):
            return ["no graceui-spike.jsonl in %s-1" % word]
        with open(path, encoding="utf-8") as f:
            text = f.read()
        lines = [json.loads(l) for l in text.splitlines() if l.strip()]
        need(all(l.get("report") == "graceui_spike" and l.get("schema") == 1 for l in lines),
             "a line of the report is not graceui_spike schema 1", failures)
        headers = [l for l in lines if l.get("k") == "header"]
        states = [l for l in lines if l.get("k") == "state"]
        need(len(headers) == 1 and headers[0].get("spike") == word and headers[0].get("connect") == "ok",
             "the report's header: %s" % headers[:1], failures)
        need(len(states) >= 2, "%d state lines" % len(states), failures)
        if states:
            last = states[-1]
            need(last.get("host") == "hooked" and last.get("install_runs") == 1 and last.get("frames_drawn", 0) > 0
                 and not any(st.get("render_off") for st in states),
                 "GraceUI: %s" % {k: last.get(k) for k in ("host", "install_runs", "frames_drawn", "render_off")},
                 failures)
            mods = max(st.get("consumers", 0) for st in states)
            alone = word == "s0e_alone"
            need(mods == (1 if alone else 2), "%d mods connected at most" % mods, failures)
            need(any(st.get("eldennet") == "present" for st in states) != alone, "EldenNet's presence: %s" %
                 sorted(set(st.get("eldennet") for st in states)), failures)
            if standin:
                need(last.get("standin") == "patched" and last.get("standin_presents", 0) > 0,
                     "the stand-in: %s, %s presents" % (last.get("standin"), last.get("standin_presents")), failures)
        need(":\\" not in text and "\\\\" not in text and "/" not in text, "the report holds a path", failures)
        return failures
    return check


def check_pkg_run(run):
    word, at, also = PKG_RUNS[run]
    names = [d.split("\\")[-1] for d in also] + ([] if word == "s0e_alone" else ["eldennet.dll"])

    def check(r):
        failures = check_pkg_cmd(run)(r) + check_spike_folder(word)(r)
        # The panel lists the run's steps (paced here): shown, its first task done by time; where EldenNet loads it
        # takes the ring and the launcher stamps no Mark, where it does not (A0) the launcher stamps one for each task of
        # the tester's.
        failures += check_observer_panel(word, launcher_marks=word == "s0e_alone")(r)
        # GraceUI keeps its settings in its folder's user\ (its D179): in the case's copies, never in the package given.
        need(not os.path.exists(os.path.join(r.paths["pkg"], "GraceUI", "user")), "a user folder in the package's "
             "GraceUI folder", failures)
        failures += check_order(*["LAUNCHER inject dll=%s ok=1" % n for n in names])(r)
        failures += any_line(r, "LAUNCHER", "started", ok=1, mode=at, also=len(also),
                             eldennet=0 if word == "s0e_alone" else 1)
        failures += any_line(r, "LAUNCHER", "backup", folders=2, made=2)
        failures += any_line(r, "LAUNCHER", "expect_graceui", match=1)
        failures += any_line(r, "LAUNCHER", "preflight", graceui="ok") if word != "s0e_alone" else []
        failures += check_grace_report(word, "grace-standin.dll" in also)(r)
        if word == "s0e_alone":
            failures += (check_lines(("LAUNCHER", "preflight", {"dll": "none"}),
                                     ("LAUNCHER", "run", {"outcome": "game_ended"}),
                                     ("LAUNCHER", "end", {"kind": "clean", "init": "none"}))(r) +
                         (["an ELDENNET line"] if any(l.startswith("ELDENNET ") for l in r.lines) else []) +
                         no_call(r) + want_grace(r, 900, found=1, eldennet=0, banner="none"))
        else:
            failures += check_en_spike(word, grace=True)(r)
            how = "name" if "GraceUI\\graceui.dll" in also else "path"
            failures += want(r, "ELDENNET", "connect", ok=1, how=how)
            # The banner as GraceUI's notice under EldenNet's key, a plain note (the notices' export reads).
            failures += want_grace(r, 900, found=1, eldennet=1, banner=SPIKE_BANNER, banner_tone=0,
                                   probe=(0, VIEW_AREA // 100))
            if word == "s0e":
                # F11 (frames 960 and 1140), as the README's step 4: the view's ground read back from the game's frame
                # beside the stand-in, then gone.
                failures += want_grace(r, 1080, probe=(VIEW_AREA // 2, VIEW_AREA))
                failures += want_grace(r, 1260, probe=(0, VIEW_AREA // 100))
                failures += any_line(r, "ELDENNET", "view", presses=1, open=1)
                failures += any_line(r, "ELDENNET", "view", presses=1, open=0)
        return failures
    return check


PKG_WHAT = {
    "A1": "S0-E, GraceUI loaded by the launcher before EldenNet, early",
    "A2": "S0-E, GraceUI loaded by the launcher before EldenNet, late (once the window shows)",
    "A3": "S0-E, GraceUI loaded by EldenNet from the game's folder, early",
    "A4": "S0-E, GraceUI loaded by EldenNet from the game's folder, late",
    "B": "S4: the observer alone loaded by the launcher, GraceUI by EldenNet",
    "A5": "S0-E with GraceUI and the observer alone: no eldennet.dll",
}
for _run in PKG_RUNS:
    _extra = ["--press-f11-at", "960,1140"] if PKG_RUNS[_run][0] == "s0e" else []
    case("launcher-package-spikes-%s" % _run.lower(),
         ["--no-dialogs", "--appdata", "{appdata}", "--no-steam-check", "--game", "{game}", "--spike-pace-s", "2"] +
         pkg_options(_run) +
         game("--d3d12", *_extra, "--grace-report", "900,1080,1260", "--grace-probe", VIEW_PROBE, frames=1380),
         program="{pkglauncher}", cwd="{pkgdir}", needs=PKG_NEEDS, toolchains=("clang-cl",),
         env=dict(PKG_GRACE_ENV, GRACE_SPIKE_STATE_MS="1000"), timeout=240, prepare=install_package,
         check=check_pkg_run(_run),
         what="the owner's package, run %s (run-%s.cmd): %s" % (_run, _run, PKG_WHAT[_run]))




def install_package_other_grace(paths):
    """The package installed as for its runs, then the game's GraceUI folder made another version's: its graceui.toml
    names 0.2.1, as an older GraceUI left in the game's folder would (the owner's spikes.4 run B, WHY§528)."""
    install_package(paths)
    toml = os.path.join(paths["gamedir"], "GraceUI", "graceui.toml")
    with open(toml, encoding="utf-8", newline="") as f:
        text = f.read()
    with open(toml, "w", encoding="utf-8", newline="") as f:
        f.write(re.sub(r'(?m)^graceui = "[0-9.]+"', 'graceui = "0.2.1"', text, count=1))


def check_pkg_other_grace(r):
    """E13 before anything starts: the two versions named, the question answered no (--no-dialogs), no game started."""
    failures = check_lines(("LAUNCHER", "expect_graceui", {"match": 0, "have": "0.2.1"}),
                           ("LAUNCHER", "error", {"code": "E13", "exit": 23, "asked": 1, "answer": "no"}))(r)
    need(not any(l.startswith("LAUNCHER started") for l in r.lines), "the game was started", failures)
    need(not any(l.startswith("FAKEGAME ") for l in r.lines), "the fake game ran", failures)
    return failures


case("launcher-package-spikes-other-graceui",
     ["--no-dialogs", "--appdata", "{appdata}", "--no-steam-check", "--game", "{game}", "--spike-pace-s", "2"] +
     pkg_options("A5") + game("--d3d12", frames=60),
     program="{pkglauncher}", cwd="{pkgdir}", needs=PKG_NEEDS, toolchains=("clang-cl",), exit=23, timeout=60,
     prepare=install_package_other_grace, check=check_pkg_other_grace,
     what="the owner's package with another GraceUI in the game's folder: E13 asks, and no answer stops the run")


# --- The owner's S0 package (tools/spikepkg's s0 kind), each run as its .cmd file runs it -------------------------------
# `--set pkg=<the unzipped EldenNet-S0 folder>` (with `engine`, `leads` and `gallayout`; CMake never sets `pkg`, so these
# run by hand, before the package leaves). Each case copies the package into its own folder with the fake game's gal/
# in place of the package's (the owner's game's), given its build's table as s0_table writes it: lacking game_state, as
# the owner's table does today (WHY§459), and whole for one more S0-B run. It adds invented saves for the backup, writes
# no settings.toml (the README asks for none), and runs the package's own launcher from the package's folder with the
# run's options exactly as its .cmd file holds them (checked against the file) and the tests' own (no dialogs, the
# case's %APPDATA%, the fake game, no Steam check, the tasks' pace, and two runs where the file asks for twenty or
# five). Then the package's own eldennet-engine.exe runs spike-report as the .cmd file's next line does, over the case's
# %APPDATA% in place of the owner's (and --need 2 for the two runs), and its report must lint and say what the run
# allows: S0-A's table checked, S0-B and S0-C waiting for the layout, S0-D's forced faults caught, every crash recorded.
PKG_S0_RUNS = {
    "S0A-early": ("s0a", "s0a", ["--console", "--spike", "s0a", "--runs", "20", "--inject-at", "suspended"]),
    "S0A-late": ("s0a", "s0a", ["--console", "--spike", "s0a", "--runs", "20", "--inject-at", "title"]),
    "S0B": ("s0b", "s0b", ["--console", "--spike", "s0b"]),
    "S0C-file": ("s0c", "s0c", ["--console", "--spike", "s0c", "--appid-method", "file"]),
    "S0C-env": ("s0c", "s0c", ["--console", "--spike", "s0c", "--appid-method", "env"]),
    "S0D": ("s0d", "s0d", ["--console", "--spike", "s0d"]),
    "S0D-veh": ("s0d", "s0d", ["--console", "--spike", "s0d", "--also", "vehprobe.dll"]),
    "S0D-crash": ("s0d-crash", "s0d", ["--console", "--spike", "s0d-crash", "--runs", "5"]),
}
PKG_S0_REPORT = ('eldennet-engine.exe spike-report %s --spikes "%%APPDATA%%\\EldenNet\\spikes" --recordings '
                 '"%%APPDATA%%\\EldenNet\\recordings" --out "%%APPDATA%%\\EldenNet\\spikes\\report-%s.json"')


def install_s0_package(drop):
    def prepare(paths):
        pkg = os.path.join(paths["case"], "EldenNet-S0")
        shutil.copytree(paths["pkg"], pkg)
        shutil.rmtree(os.path.join(pkg, "gal"))
        shutil.copytree(paths["galdir"], os.path.join(pkg, "gal"))
        shutil.copy2(os.path.join(paths["case"], "gal-leads.toml"), os.path.join(pkg, "gal", "leads.toml"))
        paths["endir"] = pkg
        s0_table(drop)(paths)
        with_saves(paths)
        paths["pkgdir"] = pkg
        paths["pkglauncher"] = os.path.join(pkg, "eldennet-launcher.exe")
    return prepare


def check_s0_pkg(run, missing):
    word, report_spike, options = PKG_S0_RUNS[run]
    runs = 2 if "--runs" in options else 1

    def check(r):
        failures = []
        with open(os.path.join(r.paths["pkg"], "run-%s.cmd" % run), "rb") as f:
            text = f.read().decode("utf-8")
        lines = text.split("\r\n")
        need(text.endswith("\r\n") and "\n" not in text.replace("\r\n", ""), "run-%s.cmd: not CRLF lines" % run,
             failures)
        need('cd /d "%~dp0"' in lines, "run-%s.cmd: no cd to its own folder" % run, failures)
        need("eldennet-launcher.exe " + " ".join(options) in lines, "run-%s.cmd: the launcher's line differs: %s" % (
            run, [l for l in lines if "launcher.exe" in l]), failures)
        need(PKG_S0_REPORT % (report_spike, report_spike) in lines, "run-%s.cmd: the report's line differs: %s" % (
            run, [l for l in lines if "spike-report" in l]), failures)
        need([l for l in lines if l.strip()][-1] == "pause", "run-%s.cmd: no pause at its end" % run, failures)
        need(":\\" not in text, "run-%s.cmd names a path of a PC" % run, failures)
        failures += check_s0(word, runs=runs, missing=missing,
                             **({"crashes": 2, "records": 2} if word == "s0d-crash" else {}))(r)
        failures += any_line(r, "LAUNCHER", "backup", folders=2)
        if run == "S0C-env":
            failures += any_line(r, "LAUNCHER", "appid", method="env")
        if run == "S0D-veh":
            failures += any_line(r, "VEHPROBE", "installed", mode="pass")
            seen = [e for e in r.events("VEHPROBE", "saw") if e.get("code") == "0xC0000005"]
            need(len(seen) >= 20, "vehprobe saw %d of the trial's faults" % len(seen), failures)
        # The .cmd file's next line, with the package's own engine, over the case's %APPDATA%.
        en = os.path.join(r.paths["appdata"], "EldenNet")
        out = os.path.join(en, "spikes", "report-%s.json" % report_spike)
        argv = [os.path.join(r.paths["pkgdir"], "eldennet-engine.exe"), "spike-report", report_spike, "--spikes",
                r.as_win(os.path.join(en, "spikes")), "--recordings", r.as_win(os.path.join(en, "recordings")),
                "--out", r.as_win(out), "--need", "2"]
        if word == "s0b" and not missing:
            argv += ["--session-s", "8"]
        code, so, _, _ = launch(r.args, argv, r.env, 120)
        rep = None
        if os.path.exists(out):
            with open(out) as f:
                rep = json.load(f)
            lcode, ltext, _ = run_engine(r.args, r.env, ["lint", "--report", r.as_win(out)])
            need(lcode == 0, "report-%s.json does not lint: %s" % (report_spike, ltext[-200:]), failures)
        got = s0_rules(rep)
        want_rules = {
            "s0a": {("table_checked", None): "pass", ("table_unchanged", None): "pass", ("no_call", None): "pass",
                    ("ready_or_l1", "suspended" if run == "S0A-early" else "title"): "pass"},
            "s0b": ({("ready_start", None): "not_measured", ("no_crash", None): "pass"} if missing else
                    {("ready_start", None): "pass", ("session_length", None): "pass", ("no_crash", None): "pass"}),
            "s0c": {("gate_closed_unless_solo", None): "not_measured" if missing else "pass",
                    ("connections", None): "pass", ("no_crash", None): "pass"},
            "s0d": {("faults_caught", None): "pass", ("breaker_tripped", None): "not_measured",
                    ("no_crash", None): "pass"},
            "s0d-crash": {("crashes_recorded", None): "pass"},
        }[word]
        verdict = "pass" if word == "s0b" and not missing else "incomplete"
        if verdict == "pass" and [k for k, x in got.items() if x["status"] == "fail"] == [("task_p99_us", None)]:
            verdict = "fail"  # the task's p99 is Wine's on a shared machine here, as check_s0 allows
        need(rep is not None and rep["verdict"] == verdict, "spike-report %s: exit %s %s %s" % (
            report_spike, code, so[-400:], rep and rep["verdict"]), failures)
        for key, status in want_rules.items():
            need(got.get(key, {}).get("status") == status, "spike-report %s's %s: %s, wanted %s" % (
                report_spike, key[0], got.get(key), status), failures)
        return failures
    return check


for _run, (_word, _rs, _options) in PKG_S0_RUNS.items():
    for _whole in ((False, True) if _run == "S0B" else (False,)):
        _crash_or_a = _word in ("s0a", "s0d-crash")
        _test = ["--no-dialogs", "--appdata", "{appdata}", "--no-steam-check", "--game", "{game}"]
        # After the run's own options, so that two runs take the place of its twenty or five (the last --runs wins).
        _over = ["--runs", "2", "--run-timeout", "120"] if "--runs" in _options else ["--spike-pace-s", "2"]
        _fake = S0_GAME if _crash_or_a else game(frames=1500 if _whole else 3600)
        case("launcher-package-s0-%s%s" % (_run.lower(), "-whole" if _whole else ""), _test + _options + _over + _fake,
             program="{pkglauncher}", cwd="{pkgdir}", needs=PKG_NEEDS, toolchains=("clang-cl",),
             env=dict(EN_ENV, VEHPROBE_LOG="{status}"), timeout=480,
             prepare=install_s0_package(() if _whole else S0_MISSING),
             check=check_s0_pkg(_run, not _whole),
             what="the owner's S0 package, run %s (run-%s.cmd)%s" % (
                 _run, _run, " on the whole fake game" if _whole else ", the table lacking game_state as today"))


# The read-only round (Lodestar's step L5; proposal 0005 §6.2): a probe build with `probe = { round = "read" }` names the
# managers by their instances' classes, tries the reader on them from a thread of its own, and writes a report of
# numbers and a draft table. It calls nothing: the fake hub sees no task of ours. The round's leads go by the
# catalogue's labels, so the fake game's leads are relabelled for it, and gal/ gets the repository's ids.toml.
READ_LABELS = {"task_loom": "task_hub", "actor_roster": "characters", "lobby_warden": "session",
               "mark_ledger": "event_flags", "gauge_board": "hud", "menu_desk": "menus", "veil_keeper": "loading",
               "sky_clock": "world_clock", "eye_rig": "camera", "table_vault": "param_store",
               "phrase_book": "messages", "actor": "character", "player": "player_character"}
READ_SINGLETONS = {"TaskLoom": "task_hub", "ActorRoster": "characters", "LobbyWarden": "session",
                   "MarkLedger": "event_flags", "GaugeBoard": "hud", "MenuDesk": "menus", "VeilKeeper": "loading",
                   "SkyClock": "world_clock", "EyeRig": "camera", "TableVault": "param_store", "PhraseBook": "messages"}


# The save ledger is no lead: the round finds its static by what its object holds (the play time), as an invariant.
READ_SEARCHED = {"game_state": "RunWarden", "field_area": "FieldPlot"}


def read_round_gal(gal):
    path = os.path.join(gal, "leads.toml")
    with open(path) as f:
        text = f.read()
    for old, new in READ_LABELS.items():
        text = re.sub(r"(?m)^%s = " % old, "%s = " % new, text)
        text = text.replace('instance = "%s"' % old, 'instance = "%s"' % new)
    # Three managers that no static of the accessor's own shape holds (the fake game's statics with a class of their
    # own): two are reached by the accessor's other shapes (below), and the third the round finds by the search of
    # the data's slots for an object of its class, behind two slots that hold one address (--field-mirror).
    text = text.replace("[singletons]", "[singletons]\n" + "".join('%s = "%s"\n' % kv for kv in READ_SEARCHED.items()),
                        1)
    with open(path, "w") as f:
        f.write(text)
    shutil.copy2(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "gal", "ids.toml"),
                 os.path.join(gal, "ids.toml"))
    # Two more shapes of the accessor (Lodestar's variants): the fake game reaches its save ledger only through an
    # accessor with an instruction between the load and the test, and its run warden only through one that compares
    # the static where it lies. The round counts both beside the accessor's own and names over their statics too.
    with open(os.path.join(gal, "recipes.toml")) as f:
        suffix = re.search(r'path_suffix = "([^"]+)"', f.read()).group(1)
    with open(os.path.join(gal, "recipes.toml"), "a") as f:
        f.write('\n[[recipe]]\nid = "accessor_gap"\nkind = "accessor"\n'
                'steps = ["load_slot", "skip_one", "test_loaded", "branch_set_short", "address_arg1", '
                '"call_relative"]\ngives = { static = 0, class = 4, getter = 5 }\npath_suffix = "%s"\n%s\n'
                '\n[[recipe]]\nid = "accessor_compare"\nkind = "accessor"\n'
                'steps = ["compare_slot", "branch_set_short", "address_arg1", "call_relative"]\n'
                'gives = { static = 0, class = 2, getter = 3 }\npath_suffix = "%s"\n%s\n'
                % (suffix, GAL_PROVENANCE, suffix, GAL_PROVENANCE))


def check_read(result, by_flag=False, events=False, marks=False):
    """The read-only round's two files against --describe's truth, and that nothing was called. `by_flag`: the round
    was asked for by the launcher's --read, not by settings.toml. `events`: the fake game let time pass twice and set
    a flag (--pass-time, --flag-set), and the round is to have seen both. `marks`: the launcher's task list ran at
    the tests' pace (--read-pace-s) and the fake game set its flag: the round is to have kept the flip under a
    mark."""
    failures = [] if by_flag else want(result, "ELDENNET", "settings", probe="read")
    failures += check_lines(("ELDENNET", "reader", {"started": 1, "round": "read"}),
                           ("ELDENNET", "first_reading", {"state": "running"}),
                           ("ELDENNET", "init", {"state": "ready"}),
                           ("LAUNCHER", "end", {"kind": "clean"}))(result)
    failures += want(result, "ELDENNET", "read", stage="found", known_build=1, recipe=1, statics=(11, 64))
    # The first pass comes before the game has made its managers (--statics-delay-ms): it names none. A later pass
    # names every one, and the trial then reads them.
    failures += want(result, "ELDENNET", "read", which="first", stage="named", **{"pass": "1"}, named=0)
    # Thirteen managers by the passes: eleven behind the accessor's own statics and two behind statics only its
    # other shapes reach. The last by the search of the data's slots: two slots, one object.
    failures += want(result, "ELDENNET", "read", stage="variant", accepted=1, statics=1, known=0, new=1, shared=0)
    failures += want(result, "ELDENNET", "read", stage="named", named=(12, 13), of=13, ambiguous=0, unlisted=0)
    failures += want(result, "ELDENNET", "read", stage="in_data", tables=(1, 16), found=0)
    failures += want(result, "ELDENNET", "read", stage="search", found=2, objects=1, named=13)
    failures += want(result, "ELDENNET", "read", stage="trial", named=13, managers=13, readings=(20, 1e6),
                     same=(11 * 20, 1e9), other=0, fault=0, torn=0, faults=0)
    failures += want(result, "ELDENNET", "read", stage="table", entries=(16, 17), left_out=0, witnesses_dropped=0)
    failures += want(result, "ELDENNET", "read", stage="searches", wide_ways=(13, 64), rising_candidates=(1, 1e6),
                     pointer_like=(1, 1e9), live=(1, 1e9), member_tables=(1, 16))
    # The searches' faults are caught ones, by design: a candidate whose object is shorter than the copy, or gone.
    failures += want(result, "ELDENNET", "read", stage="held", watch_passes=(3, 1e6), wide_ways=(13, 64), rising_passes=(1, 1e6),
                     search_faults=(0, 1e9), asked=(1, 1e9), search_steps=(1, 1e9), member_passes=(1, 1e6))
    failures += want(result, "ELDENNET", "read", stage="watch", ways=(27, 320), play_time=1)
    failures += want(result, "ELDENNET", "read", stage="search", found=2, objects=1, most_refs=(1, 1e6))
    failures += ready_no_call(result)
    folder = os.path.join(result.paths["appdata"], "EldenNet", "probe")
    report, table = os.path.join(folder, "lodestar-found.json"), os.path.join(folder, "lodestar-table.toml")
    if not (os.path.exists(report) and os.path.exists(table)):
        return failures + ["no lodestar-found.json or lodestar-table.toml in the probe folder"]
    code, out, _ = run_engine(result.args, result.env, ["lint", "--report", result.as_win(report)])
    need(code == 0, "lint --report lodestar-found.json: exit %s %s" % (code, out[-400:]), failures)
    with open(report) as f:
        text = f.read()
    with open(table) as f:
        draft = f.read()
    d = json.loads(text)
    need(d["report"] == "lodestar" and d["schema"] == 47, "the report's kind: %s %s" % (d.get("report"), d.get("schema")),
         failures)
    # Numbers and the catalogue's labels: no name of the fake game's, in either file.
    for name in list(READ_SINGLETONS) + list(READ_SEARCHED.values()) + ["SaveLedger", "FG::", "Imp", "task_loom", "Fg_"]:
        need(name not in text and name not in draft, "a name of the game's in the round's files: %s" % name, failures)
    inst, trial = d.get("instances"), d.get("trial")
    if not inst or not trial:
        return failures + ["the report has no instances or no trial"]
    need(inst["named"] == 13 and inst["ambiguous"] == 0 and inst["passes"] >= 2 and inst["leads"] == 13,
         "instances: %s" % {k: inst[k] for k in ("named", "ambiguous", "passes", "leads", "unlisted")}, failures)
    truth = {READ_SINGLETONS[s["name"]]: s["static_rva"] for s in result.truth["fd4"]["singletons"]}
    aob = {a["role"]: a["target_rva"] for a in result.truth["aob"] if a["kind"] == "static"}
    searched = {"field_area": aob["FieldArea"]}
    by_variant = {"game_state": aob["GameMan"]}
    save_slot = aob["GameDataMan"]
    for m in inst["managers"]:
        if m["label"] in searched:
            # No accessor's static: found by the search behind two slots that hold one object (the static and its
            # mirror), named by the first, with no site and no witness, and so in the table by its instance's class
            # alone. The search's own numbers are in the report, kept through the passes that followed.
            # Of the two slots, the one the code refers to most is the manager's (the static, not its mirror), and
            # those references are its sites and witnesses.
            refs = m["search_refs"]
            need(m["status"] == "derived" and m["by_search"] and not m["variant"] and m["search_found"] == 2 and
                 m["search_objects"] == 1 and len(m["search_slots"]) == 2 and m["rva"] in m["search_slots"] and
                 m["rva"] == searched[m["label"]] and m["vtable"] != 0 and
                 m["search_runs"] >= 1 and m["search_candidates"] >= 2 and
                 m["search_checked"] == m["search_candidates"] and m["in_data"] == 0 and len(refs) == 2 and
                 refs[m["search_slots"].index(m["rva"])] == max(refs) and min(refs) >= 1 and m["sites"] == max(refs) and
                 1 <= len(m["witnesses"]) <= 8 and not m["by_related"],
                 "manager %s, by the search: %s" % (m["label"], m), failures)
        elif m["label"] in by_variant:
            # A static only another shape of the accessor reaches: named by a pass like any other, with that shape's
            # site as its witness, and marked.
            need(m["status"] == "derived" and m["variant"] and not m["by_search"] and
                 m["rva"] == by_variant[m["label"]] and m["pass"] >= 2 and m["sites"] == 1 and
                 len(m["witnesses"]) == 1 and m["vtable"] != 0 and m["search_runs"] == 0,
                 "manager %s, by a variant: %s" % (m["label"], m), failures)
        else:
            need(m["status"] == "derived" and not m["by_search"] and not m["variant"] and
                 m["rva"] == truth.get(m["label"]) and m["pass"] >= 2 and m["witnesses"] and m["vtable"] != 0,
                 "manager %s: %s" % (m["label"], m), failures)
        need(("[item.%s]" % m["label"]) in draft, "the draft table lacks %s" % m["label"], failures)
    # The variants, in the report: each stands at one place, accepted, with one static that is new and its own class
    # object; the accessor's own counts are untouched by them.
    variants = {v["label"]: v for v in d["accessor"].get("variants", [])}
    need(set(variants) == {"accessor_gap", "accessor_compare"}, "the variants: %s" % sorted(variants), failures)
    for label, rva in (("accessor_gap", save_slot), ("accessor_compare", by_variant["game_state"])):
        v = variants.get(label) or {}
        need(v.get("hits") == 1 and v.get("accepted") == 1 and v.get("statics_found") == 1 and v.get("known") == 0 and
             v.get("shared_class_objects") == 0 and [s["rva"] for s in v.get("statics", [])] == [rva] and
             v["statics"][0]["sites"] == 1 and v["statics"][0]["class_object"] != 0,
             "variant %s: %s" % (label, v), failures)
    need(inst["tried"] == d["accessor"]["statics_found"] + 2, "the statics the naming looked at: %s of %s" %
         (inst["tried"], d["accessor"]["statics_found"]), failures)
    # What the two new statics held at the fullest pass: each an object with a class; the run warden's a lead's, the
    # save ledger's no lead's.
    fresh = {x["rva"]: x for x in inst["new_statics"]}
    need(set(fresh) == {save_slot, by_variant["game_state"]} and
         all(x["holds"] == "classed" and x["vtable"] != 0 for x in fresh.values()) and
         fresh[by_variant["game_state"]]["lead"] and not fresh[save_slot]["lead"],
         "the new statics: %s" % inst["new_statics"], failures)
    # The save ledger's static, found by what its object holds: the slot behind which one field rose by the clock in
    # nearly every pass, with the code's references to it as its sites and witnesses; in the draft table by that
    # recipe alone.
    inv = d.get("invariants") or []
    saves = [v for v in inv if v["label"] == "save_data"]
    need(len(saves) == 1 and len(inv) == 1 and saves[0]["rva"] == save_slot and
         saves[0]["rose"] >= 10 and saves[0]["passes"] >= saves[0]["rose"] and saves[0]["sites"] >= 1 and
         1 <= len(saves[0]["witnesses"]) <= 8, "the invariant: %s" % inv, failures)
    at = draft.find("[item.save_data]")
    need(at >= 0 and 'found_by = ["invariant"]' in draft[at:at + 400] and "witnesses = [" in draft[at:at + 400],
         "the draft table's save_data: %s" % draft[at:at + 300], failures)
    # What every static held at the fullest pass: one entry a static, the managers' classed.
    need(len(inst["held_statics"]) == inst["tried"] and
         sum(1 for x in inst["held_statics"] if x["holds"] == "classed" and x["lead"]) >= 12,
         "what the statics held: %s" % [x for x in inst["held_statics"] if x["holds"] != "classed"][:4], failures)
    need("scan" not in d, "the round ran the object scan", failures)
    # The watch: each named manager's object followed once a second, its first word the class it was named by; and
    # the object whose field rose by the clock (the fake game's play time), where one half of a word keeps rising.
    watch = d.get("watch")
    if not watch:
        failures.append("the report has no watch")
    else:
        ways = {(o["label"], o["rva"], o["offset"], o["deref"], o["deeper"], o["via"], o["wide"]): o
                for o in watch["watched"]}
        managers = [o for o in watch["watched"] if o["id"] != 0 and o["offset"] == 0 and not o["deref"]]
        # One step on from the flags' store: the objects its first words point at, watched under its label.
        hops = [o for o in watch["watched"] if o["label"] == "event_flags" and o["deref"] and not o["deeper"]]
        need(1 <= len(hops) <= 8 and all(o["readings"] >= 2 and o["offset"] % 8 == 0 and o["offset"] > 0 for o in hops),
             "the flags' next step: %s" % [{k: o[k] for k in ("offset", "readings", "empty", "unreadable")}
                                           for o in hops], failures)
        need(not any(o["words_left_out"] for o in watch["watched"]), "an object's words were left out", failures)
        # The sweep: the stretches of memory those objects start, gone through for bits that flip once.
        sweep = d.get("sweep") or {"targets": [], "passes": 0}
        need(1 <= len([t for t in sweep["targets"] if not t["deeper"]]) <= 8 and
             all(t["id"] == 1008 and t["label"] == "event_flags" and t["offset"] % 8 == 0 for t in sweep["targets"]),
             "the sweep's targets: %s" % [{k: t[k] for k in ("offset", "deeper", "via", "bytes", "readings")}
                                          for t in sweep["targets"]], failures)
        if marks:
            # The tester's tasks, at the tests' pace: the two marked tasks confirmed themselves, the launcher
            # stamped a Mark for each, the round took both, and the flag's flip (flag 7123: the bit of value 16 in
            # byte 15 of the holder's fourth block) is kept under the mark it was seen around (the first or the
            # second, as the timing falls).
            holder = [t for t in sweep["targets"] if not t["deeper"] and t["offset"] == 0x20]
            marked = [e for e in holder[0]["mark_flips"] if e["offset"] == 375 + 15] if holder else []
            # (The marks come five seconds apart at the tests' pace, so the one flip lies around several of them and
            # is kept under each.)
            need(len(sweep["mark_seconds"]) >= 3 and sweep["mark_seconds"][0] <= sweep["mark_seconds"][1] and
                 1 <= len(marked) <= 8 and all(1 <= e["mark"] <= 8 and e["bit"] == 4 and e["set"] is True
                                               for e in marked) and len({e["mark"] for e in marked}) == len(marked),
                 "the sweep's marks: %s %s" % (sweep["mark_seconds"], holder[0]["mark_flips"] if holder else None),
                 failures)
            failures += want(result, "LAUNCHER", "tasks", which="first", count=14, panel=(0, 1), pace_s=5)
            failures += any_line(result, "LAUNCHER", "task", n=1, of=14, by="round", mark=0)
            failures += any_line(result, "LAUNCHER", "task", n=3, of=14, by="time", mark=1)
            failures += any_line(result, "LAUNCHER", "task", n=5, of=14, by="time", mark=1)
            failures += any_line(result, "LAUNCHER", "task", n=7, of=14, by="time", mark=1)
            failures += any_line(result, "LAUNCHER", "task", n=8, of=14, by="time", mark=1)  # a marked wait
            failures += any_line(result, "ELDENNET", "read", stage="mark", n=3)
            # The tree beside the flags: its head is the object the store's map points at (0x10 bytes in); the walk
            # read the head and the records of a tree of the game's size (--full-tree: 11,928 groups and the fake
            # game's two that are not among them, some thirteen steps down); the key is the field the tree is ordered by (0x18 bytes
            # into the fake game's record); and the flag's flip is joined to the record that names its block by the
            # block's index in the holder (3): group 7, mode 1; the reader's way down from the root by the key
            # arrives at the same record. The store keeps its divisor 8 bytes in.
            tree = d.get("tree") or {"joins": [], "records": 0, "done": False}
            joined = [j for j in tree["joins"] if j["flip"] == 375 + 15]
            need(tree["done"] and tree.get("offset") == 0x10 and tree["records"] == 11931 and tree["unreadable"] == 0 and
                 len(tree["fields"]) == 16 and tree["order"] == 1 and tree["key_field"] == 0x18 and
                 tree["divisor_at"] == [8] and 1 <= len(joined) <= 8 and
                 all(j["match"] == "index" and j["field"] == 0x20 and j["target"] == 0x20 and j["bit"] == 4 and
                     j["values"][6] == 7 and j["values"][7] == 1 and j["values"][8] == 3 and j["values"][0] == 0 and
                     j["reached"] is True and 1 <= j["depth"] <= 14 for j in joined),
                 "the tree: %s" % {k: v for k, v in tree.items() if k != "fields"}, failures)
            failures += want(result, "ELDENNET", "read", stage="tree_done", records=11931, unreadable=0, capped=0)
            # EldenNet's own reader on the flags: discovery through the build's layout (a partial pass), the backend
            # built on it, its flags group read alone on the round's thread. The flag that is set in every
            # playthrough (100) reads set; and the flag the fake game set (7123), which the round found as a bit
            # that flipped and gave its number by the tree, reads set through the backend's own way as well.
            backend = d.get("backend") or {}
            asked = {f["flag"]: f for f in backend.get("flags", [])}
            need(backend.get("discovered") is True and backend.get("flags_group") is True and
                 backend.get("calls", 0) >= 2 and backend.get("reads", 0) >= 2 and backend.get("known_read") is True and
                 backend.get("known_set") is True and backend.get("tripped") is False and
                 backend.get("reader_faults") == 0 and 100 in asked and asked[100]["always_set"] is True and
                 asked[100]["agrees"] is True and 7123 in asked and asked[7123]["expected"] is True and
                 asked[7123]["valid"] is True and asked[7123]["set"] is True and asked[7123]["agrees"] is True,
                 "the backend on the flags: %s" % backend, failures)
            failures += want(result, "ELDENNET", "read", stage="backend", discovered=1, flags_group=1)
        if events:
            # One step more: what the first step's objects point at, watched and swept too.
            deeper = [o for o in watch["watched"] if o["label"] == "event_flags" and o["deeper"]]
            need(1 <= len(deeper) <= 32 and all(o["deref"] and o["via"] % 8 == 0 for o in deeper) and
                 any(t["deeper"] for t in sweep["targets"]),
                 "the flags' second step: %s" % [{k: o[k] for k in ("offset", "via", "readings", "empty")}
                                                 for o in deeper], failures)
            # Time was let pass twice (--pass-time): the clock's hour of the day, a fraction 0x18 bytes into the sky
            # clock's object, rose at its pace and jumped twice, by five hours and by three.
            clock = [o for o in watch["watched"] if o["label"] == "world_clock" and not o["wide"] and not o["deref"]]
            hits = [h for h in clock[0]["rise_hits"] if not h["whole"]] if clock else []
            jumps = [e for e in clock[0]["jump_events"] if e["as"] == "fraction" and e["offset"] == 0x18] if clock else []
            need(len(hits) == 1 and hits[0]["offset"] == 0x18 and hits[0]["jumps"] == 2 and hits[0]["rises"] >= 10 and
                 10_000 <= hits[0]["rate_micro"] <= 25_000 and len(jumps) == 2 and
                 4_900 <= jumps[0]["to"] - jumps[0]["from"] <= 5_300 and
                 2_900 <= jumps[1]["to"] - jumps[1]["from"] <= 3_300 and jumps[0]["second"] < jumps[1]["second"],
                 "the clock's jumps: %s %s" % (hits, clock[0]["jump_events"] if clock else None), failures)
            # A flag was set (--flag-set): flag 7123, the bit of value 16 in byte 15 of the holder's fourth block of
            # 125 bytes. The sweep of the stretch the store's holder (0x20 bytes in) starts saw that bit go up.
            holder = [t for t in sweep["targets"] if not t["deeper"] and t["offset"] == 0x20]
            flips = [e for e in holder[0]["flip_events"] if e["offset"] == 375 + 15] if holder else []
            need(sweep["passes"] >= 2 and len(holder) == 1 and holder[0]["readings"] >= 2 and
                 holder[0]["bytes"] >= 250 and len(flips) == 1 and flips[0]["bit"] == 4 and flips[0]["set"] is True and
                 not holder[0]["retired"],
                 "the sweep's flag: passes %s, %s" % (sweep["passes"], [
                     {k: t[k] for k in ("offset", "bytes", "readings", "unreadable", "changed_words", "flip_events")}
                     for t in holder]), failures)
        need(watch["passes"] >= 5 and watch["wide_ways"] >= 13 and len(managers) == 13 and
             len(ways) == len(watch["watched"]) and all(o["for_clock"] for o in managers) and
             all(o["readings"] >= 5 and o["vtable_same"] >= o["readings"] - 1 and o["unreadable"] == 0 and
                 o["span"] >= 16 and o["words"] and o["words"][0]["offset"] == 0 and o["words"][0]["kind"] == "vtable"
                 for o in managers),
             "the watch's managers: %s" % [{k: o[k] for k in ("label", "readings", "vtable_same", "unreadable", "span")}
                                           for o in managers][:6], failures)
        # The play time's object: the one behind the slot the rising search singled out, watched under a label of
        # its own, where one half of a word keeps rising.
        best = (d.get("rising") or {}).get("rising_hits") or [{}]
        play = [o for o in watch["watched"] if o["label"] == "play_time"]
        need(len(play) == 1 and play[0]["rva"] == best[0].get("rva") == save_slot and play[0]["readings"] >= 5 and
             any(x["offset"] == best[0].get("offset") // 8 * 8 and
                 (x.get("rises_low", 0) >= 5 and x.get("rises_low") == x.get("changes_low") or
                  x.get("rises_high", 0) >= 5 and x.get("rises_high") == x.get("changes_high"))
                 for x in play[0]["words"]),
             "the watch's play time: %s" % [{k: o[k] for k in ("label", "rva", "readings", "span", "words")}
                                            for o in play], failures)
        # A word's count of nothing is not written.
        need(not any(v == 0 for o in watch["watched"] for x in o["words"] for k, v in x.items() if k != "offset"),
             "a word of the watch carries a count of nothing", failures)
    # What the searches had to go on, and what became of their reads: counted, with the reasons.
    search, members = d.get("search"), d.get("members")
    need(search is not None and search["pointer_like"] >= search["live"] >= 2 and
         search["pointer_like"] == search["live"] + search["not_committed"] + search["no_access"] and
         search["asked"] >= 1 and search["steps"] >= 1 and search["steps_cut"] <= search["steps"] and
         search["asked"] >= search["refused_gone"] + search["refused_access"] + search["copy_failed"],
         "the searches' counts: %s" % search, failures)
    need(members is not None and members["objects"] >= 10 and members["passes"] >= 1 and
         len(members["member_hits"]) <= 32, "the member search: %s" % members, failures)
    # Each lead has a class of its name; the hub's name is shared by a second class of the fake game's (its rack's),
    # and one static still names it.
    need(all(c["named"] + c["named_imp"] >= 1 and c["vtable_count"] >= 1 for c in d["lead_classes"]) and
         len(d["lead_classes"]) == 13, "the leads' classes: %s" %
         [c for c in d["lead_classes"] if c["named"] + c["named_imp"] < 1 or c["vtable_count"] < 1], failures)
    need(any(h["rose"] >= 5 and h["other"] == 0 for h in (d.get("rising") or {}).get("rising_hits", [])),
         "the rising search did not find the play time: %s" % (d.get("rising") or {}).get("rising_hits"), failures)
    # The rising-counter search ran, read-only, and finds the fake game's play time; the old clock search is gone
    # (the watch's wide ways took its place).
    rising = d.get("rising")
    need("clock" not in d, "the round ran the old clock search", failures)
    need(rising is not None and rising["candidates"] >= 1 and rising["passes"] >= 1 and rising["risen"] >= 1 and
         rising["candidates"] == min(search["live"] if search else 0, 1 << 14),
         "the rising search: %s" % ({k: v for k, v in rising.items() if k != "rising_hits"} if rising else None),
         failures)
    need(trial["world_readings"] >= 20, "the trial's world readings: %s" % trial["world_readings"], failures)
    need(len(trial["managers"]) == 13 and trial["readings"] >= 20 and trial["fault_copy"] == 0 and
         trial["fault_stack"] == 0 and trial["fault_thread"] == 0,
         "the trial: %s" % {k: trial[k] for k in trial if k != "managers"}, failures)
    for m in trial["managers"]:
        need(m["same"] >= 20 and m["other"] == 0 and m["fault"] == 0 and m["torn"] == 0, "trial of %s: %s" %
             (m["label"], m), failures)
    need("[item.character]" in draft and "[item.player_character]" in draft and 'status = "confirmed"' not in draft and
         draft.startswith("[provenance]"), "the draft table's classes, statuses or head", failures)
    return failures + en_log_is_clean(result)


case("launcher-eldennet-read", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--statics-delay-ms", "6000", "--field-mirror", "--pass-time", "--flag-set", frames=3900),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=240,
     prepare=install_eldennet('probe = { round = "read", settle_s = 1 }\n', probe=True, gal_change=read_round_gal),
     check=lambda r: check_read(r, events=True) + want(r, "LAUNCHER", "status", init="ready"),
     what="the read-only round in a probe build: a first pass before the game has made its managers, a later one that "
          "names all eleven by their instances' classes, the reader's trial on them from a thread of our own, a "
          "lint-clean report of numbers and a draft table, and no call into the game")


def read_new_build_gal(gal):
    """gal/ on the day of a patch: the build is in builds.toml, with a layout that holds its head and the task group
    alone, as nothing of the new build is known. What the game looked like before is kept beside gal/ as the last
    build's layout, which the drill carries over."""
    read_round_gal(gal)
    layout = os.path.join(gal, "layouts", "fakegame.toml")
    with open(layout) as f:
        text = f.read()
    old = re.sub(r'(?m)^build = "[^"]+"', 'build = "3.14.14.0-ww"', text)
    assert old != text and text.count("\n[class.task_hub]") == 1, "the layout's head or its first class was not found"
    with open(os.path.join(os.path.dirname(gal), "old-layout.toml"), "w") as f:
        f.write(old)
    with open(layout, "w") as f:
        f.write(text[:text.index("\n[class.task_hub]") + 1])


def between_new_build(paths, _):
    """What a maintainer does between the round and the new build's first start: the old layout carried over with the
    round's draft, linted, compared, and put in gal/. The next start is a player's: no round is asked for."""
    old, gal = os.path.join(paths["endir"], "old-layout.toml"), os.path.join(paths["endir"], "gal")
    draft = os.path.join(paths["appdata"], "EldenNet", "probe", "lodestar-table.toml")
    made = os.path.join(gal, "layouts", "fakegame.toml")
    win, tool = paths["as_win"], paths["run_engine"]
    with open(made) as f:
        build = re.search(r'(?m)^build = "([^"]+)"', f.read()).group(1)
    paths["drill"] = [tool(["lodestar", "carry", win(old), win(draft), "--build", build, "--out", win(made)])]
    with open(made) as f:
        text = f.read()
    # The one line left to the maintainer: the name of this build's own record. Without it the layout is refused.
    assert not re.search(r"(?m)^probe_record", text), "the old build's record was carried over"
    with open(made, "w") as f:
        f.write(re.sub(r'(?m)^(derived_from = .*)$', r'\1\nprobe_record = "docs/ops/probes/invented.md"', text, count=1))
    paths["drill"] += [tool(["lodestar", "diff", win(old), win(made)]),
                      tool(["lodestar", "diff", win(made), win(draft), "--same-build"]),
                      tool(["lint", "--gal", win(gal)])]
    with open(os.path.join(paths["appdata"], "EldenNet", "config", "settings.toml"), "w") as f:
        f.write(EN_RECORD + "[setup]\ndone = true\n")


def check_new_build(result):
    first = result.runs[0]
    # The round, with nothing known of the build but its fingerprint: every manager named, and the draft written.
    failures = want(first, "ELDENNET", "read", stage="found", known_build=1, recipe=1, statics=(11, 64))
    failures += want(first, "ELDENNET", "read", stage="named", named=(12, 13), of=13, ambiguous=0, unlisted=0)
    failures += want(first, "ELDENNET", "read", stage="table", entries=(16, 17), left_out=0, witnesses_dropped=0)
    failures += want(first, "LAUNCHER", "end", kind="clean") + ready_no_call(first)
    drill = result.paths.get("drill") or [(None, "", "the drill did not run")] * 4
    carried, against_old, against_draft, linted = drill
    need(carried[0] == 0, "lodestar carry: %s" % (carried,), failures)
    # The last build's layout had no table of places, so all of them are new; every other value is as it was.
    need(against_old[0] == 0 and "confirmed values: " in against_old[1] and " 0 changed, 0 lost" in
         against_old[1].split("confirmed values: ")[1], "the carried layout against the old: %s" % (against_old,), failures)
    need(against_draft[0] == 0 and "every place is found" in against_draft[1], "against the draft: %s" % (against_draft,),
         failures)
    # The tests' gal/ keeps no derivation notes (make_gal); the lint has nothing else to say, of the layout least of all.
    told = [l for l in linted[1].splitlines() if l.startswith("lint: ") and "derivation note" not in l]
    need(len(told) == 1 and "problems)" in told[0], "lint --gal: %s" % (linted,), failures)
    # The same places as the game itself gives them.
    with open(os.path.join(result.paths["endir"], "gal", "layouts", "fakegame.toml")) as f:
        items = tomllib.loads(f.read())["item"]
    truth = {READ_SINGLETONS[s["name"]]: s["static_rva"] for s in result.truth["fd4"]["singletons"]}
    need(truth and all(items.get(label, {}).get("rva") == rva for label, rva in truth.items()),
         "the places: %s of %s" % ({k: v.get("rva") for k, v in items.items()}, truth), failures)
    # Then a start on that table, as a player's: it takes the places from the table, reads, and comes into the world.
    return failures + check_en_ready("world")(result)


case("launcher-eldennet-read-new-build", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--statics-delay-ms", "6000", "--field-mirror", "--pass-time", "--flag-set", frames=3900),
     again=[LGAME + ["--dll", "{eldennetdll}", "--console"] + game("--press-pause-at", "300", frames=900)],
     between=between_new_build, program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV,
     timeout=300, settle=True,
     prepare=install_eldennet('probe = { round = "read", settle_s = 1 }\n', probe=True, gal_change=read_new_build_gal),
     check=check_new_build,
     what="the day of a patch, rehearsed (ARCH §12.5): of the new build only its fingerprint is known; the read round "
          "names every manager and drafts the places; the last build's layout is carried over with them, compared and "
          "linted; and the next start reads the game with it, into the world")


def read_clock_gal(gal):
    """The read round's gal/ with the world's clock asked for under a class the fake game does not have: as in the
    game, no static's object is of the clock's lead's class, and the round must find the clock by what an object
    holds."""
    read_round_gal(gal)
    path = os.path.join(gal, "leads.toml")
    with open(path) as f:
        text = f.read()
    changed = text.replace('world_clock = "SkyClock"', 'world_clock = "SkyClockOfNoStatic"')
    assert changed != text, "the leads' world_clock line was not found"
    with open(path, "w") as f:
        f.write(changed)
    # And the build's layout cut down to what the game's holds after step L6: the event flags' store and the tree's
    # records, no other class, and not the gear's places, which the layout refuses without the character sheet's array.
    # EldenNet's own discovery is then not ready to start, but finds the flags' group, and the backend reads the flags
    # alone.
    layouts = os.path.join(gal, "layouts")
    cut = 0
    for name in os.listdir(layouts):
        with open(os.path.join(layouts, name)) as f:
            lines = f.read().split("\n")
        keep, out = True, []
        for line in lines:
            if line.startswith("["):
                keep = (not line.startswith(("[class.", "[gear]")) or line.startswith("[class.event_flags") or
                        line.startswith("[class.flag_node"))
                cut += 0 if keep else 1
            if keep:
                out.append(line)
        with open(os.path.join(layouts, name), "w") as f:
            f.write("\n".join(out))
    assert cut >= 10, "the layout's classes were not found"


def check_read_clock(result):
    """The clock behind statics no lead names (--day-book; the sky clock's own lead taken away): a wide way saw its
    minutes go round twice with hours beside them, and the round named it the world's clock by what its object holds,
    in the report's invariants and in the draft table, with the code's references as witnesses."""
    failures = want(result, "ELDENNET", "read", stage="named", named=(11, 12), of=13, ambiguous=0, unlisted=0)
    failures += want(result, "ELDENNET", "read", stage="invariant", id=1012, offset=16, bit=16, hour_bit=32,
                     second_static=1, same_memory=0)
    folder = os.path.join(result.paths["appdata"], "EldenNet", "probe")
    report, table = os.path.join(folder, "lodestar-found.json"), os.path.join(folder, "lodestar-table.toml")
    if not (os.path.exists(report) and os.path.exists(table)):
        return failures + ["no lodestar-found.json or lodestar-table.toml in the probe folder"]
    code, out, _ = run_engine(result.args, result.env, ["lint", "--report", result.as_win(report)])
    need(code == 0, "lint --report lodestar-found.json: exit %s %s" % (code, out[-400:]), failures)
    with open(report) as f:
        d = json.load(f)
    with open(table) as f:
        draft = f.read()
    clocks = [v for v in d.get("invariants") or [] if v["label"] == "world_clock"]
    statics = {s["rva"] for s in d["accessor"]["statics"]}
    need(len(clocks) == 1 and clocks[0]["id"] == 1012 and clocks[0]["offset"] == 0x10 and clocks[0]["rose"] >= 30 and
         clocks[0]["rva"] in statics and clocks[0]["sites"] >= 1 and 1 <= len(clocks[0]["witnesses"]) <= 8,
         "the clock's invariant: %s" % clocks, failures)
    # The wide ways that are listed: the two statics whose objects hold the clock, and no other.
    wide = [o for o in d["watch"]["watched"] if o["wide"]]
    need(len(wide) == 2 and all(o["bit_hits"] and o["bit_hits"][0]["offset"] == 0x10 and o["bit_hits"][0]["bit"] == 16 and
                                o["bit_hits"][0]["wraps"] >= 2 and o["bit_hits"][0]["has_hour"] and
                                o["bit_hits"][0]["hour_bit"] == 32 for o in wide) and
         clocks and clocks[0]["rva"] in {o["rva"] for o in wide},
         "the wide ways listed: %s" % [{k: o[k] for k in ("rva", "readings", "bit_hits")} for o in wide], failures)
    at = draft.find("[item.world_clock]")
    need(at >= 0 and 'found_by = ["invariant"]' in draft[at:at + 400] and "witnesses = [" in draft[at:at + 400],
         "the draft table's world_clock: %s" % draft[at:at + 300], failures)
    # EldenNet's own reader through the cut-down layout: discovery made its pass and is not ready to start; the
    # flags' group is there; the flag that is set in every playthrough reads set, with no fault.
    backend = d.get("backend") or {}
    asked = {f["flag"]: f for f in backend.get("flags", [])}
    need(backend.get("discovered") is True and backend.get("flags_group") is True and backend.get("ready") is False and
         backend.get("calls", 0) >= 2 and backend.get("reads", 0) >= 2 and backend.get("known_read") is True and
         backend.get("known_set") is True and backend.get("tripped") is False and
         backend.get("reader_faults") == 0 and 100 in asked and asked[100]["agrees"] is True,
         "the backend on the flags, through a layout of the flags alone: %s" % backend, failures)
    failures += want(result, "ELDENNET", "read", stage="backend", discovered=1, flags_group=1, ready=0)
    failures += check_lines(("ELDENNET", "init", {"state": "ready"}), ("LAUNCHER", "end", {"kind": "clean"}))(result)
    return failures + ready_no_call(result) + no_store(result) + en_log_is_clean(result)


case("launcher-eldennet-read-clock", LGAME + ["--dll", "{eldennetdll}", "--console"] +
     game("--statics-delay-ms", "6000", "--field-mirror", "--clock-rate", "80", "--day-book", frames=7200),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=300,
     prepare=install_eldennet('probe = { round = "read", settle_s = 1 }\n', probe=True, gal_change=read_clock_gal),
     check=check_read_clock,
     what="the read-only round where no static's object is of the clock's lead's class (as in the game): the round "
          "finds the clock by what an object holds (minutes that go round twice with hours beside them), names its "
          "static the world's clock by the invariant recipe, and writes it into the draft table")


def read_state_gal(gal):
    """The read round's gal/ with no lead for the game's state: as in the game, no class names its static, and the
    round must find it by what its object holds in two states of the game."""
    read_round_gal(gal)
    path = os.path.join(gal, "leads.toml")
    with open(path) as f:
        text = f.read()
    changed = text.replace('game_state = "RunWarden"\n', "")
    assert changed != text, "the leads' game_state line was not found"
    # What the leads do hold for it: the class of its instance, under [statics], as the game's leads do. No static of
    # the accessor's holds it, so the class names nothing by itself; it tells the pair search's hits apart.
    lead = 'run_warden = { rtti = "FG::RunWardenImp" }'
    assert lead in changed, "the leads' run_warden line was not found"
    changed = changed.replace(lead, 'game_state = { rtti = "FG::RunWardenImp" }')
    with open(path, "w") as f:
        f.write(changed)
    # And the save's slot as a far field, as the game's layout has it (the object is large there): EldenNet's own
    # reader takes it by a copy of its own.
    layout = os.path.join(gal, "layouts", "fakegame.toml")
    with open(layout) as f:
        text = f.read()
    slot = 'save_slot = { off = 0x14, ty = "i32", group = "player", range = [0, 9] }'
    assert slot in text, "the layout's save_slot was not found"
    with open(layout, "w") as f:
        f.write(text.replace(slot, slot.replace('ty = "i32",', 'ty = "i32", far = true,')))


def check_read_state(result, first=6):
    """The save's slot by the two numbers it must read: the fake game keeps its save slot as the game might (-1
    outside the world, the slot's number in it: --slot-by-state), reads `first` in its first world and 2 in its second
    (--first-slot), and goes back to its title once (--retitle-at-s); the launcher's tasks, at the tests' pace, mark
    each change. The pair search, which is told the two numbers (6 and 2), finds the one 32-bit field that read
    them, names its slot the game's state by the invariant recipe, and the round writes it into the table. The state
    search lists the same field with both numbers and names nothing."""
    failures = any_line(result, "LAUNCHER", "task", n=3, of=14, by="time", mark=1)
    failures += any_line(result, "LAUNCHER", "task", n=5, of=14, by="time", mark=1)
    failures += any_line(result, "LAUNCHER", "task", n=7, of=14, by="time", mark=1)
    failures += want(result, "ELDENNET", "read", stage="state_done", slots=1, differ=1, title_clean=1, named=0, names=0)
    failures += want(result, "ELDENNET", "read", stage="pair_done", word_hits=3, overrun=0, names=1, leads=1,
                     lead_hits=1, offset=0x14, sites=(1, 1e6))
    folder = os.path.join(result.paths["appdata"], "EldenNet", "probe")
    report, table = os.path.join(folder, "lodestar-found.json"), os.path.join(folder, "lodestar-table.toml")
    if not (os.path.exists(report) and os.path.exists(table)):
        return failures + ["no lodestar-found.json or lodestar-table.toml in the probe folder"]
    code, out, _ = run_engine(result.args, result.env, ["lint", "--report", result.as_win(report)])
    need(code == 0, "lint --report lodestar-found.json: exit %s %s" % (code, out[-400:]), failures)
    with open(report) as f:
        d = json.load(f)
    with open(table) as f:
        draft = f.read()
    state = d.get("state") or {"state_hits": [], "alive": []}
    need(state.get("passes") == 4 and state.get("asked") == 4 and state.get("title_clean") is True and
         state.get("slots_hit") == 1 and len(state["state_hits"]) == 1 and state["state_hits"][0]["offset"] == 0x14 and
         state["state_hits"][0]["value"] == first and state["state_hits"][0]["again"] == 2 and
         state.get("slots_differ") == 1 and state.get("fields_differ") == 1,
         "the state search: %s" % state, failures)
    looks = state.get("looks") or []
    need(state.get("overrun") is False and len(looks) == 4 and
         all(l["through"] is True and l["overrun"] is False and l["took_ms"] < 8000 for l in looks),
         "the state search's looks, each through before the next confirmation: %s" % looks, failures)
    pair = d.get("pair") or {"pair_hits": []}
    words = [x for x in pair["pair_hits"] if x["width"] == 4]
    need(pair.get("first") == first and pair.get("second") == 2 and pair.get("asked") == 2 and
         pair.get("passes") == 2 and pair.get("overrun") is False and pair.get("candidates", 0) >= 4 and
         pair.get("objects_first", 0) >= 4 and pair.get("word_hits") == 3 and len(words) == 3 and
         pair.get("leads") == 1, "the pair search: %s" % {k: v for k, v in pair.items() if k != "pair_hits"} +
         " %s" % words, failures)
    # Three fields read both numbers (--slot-copy: the field plot's copy, behind its two slots); the one in an object
    # of the class the leads give for the game's state is the save's slot.
    copies = [x for x in words if not x["lead"]]
    words = [x for x in words if x["lead"]]
    need(len(words) == 1 and words[0]["offset"] == 0x14 and words[0]["sites"] >= 1 and
         state["state_hits"] and words[0]["rva"] == state["state_hits"][0]["rva"] and
         len(copies) == 2 and all(x["offset"] == 0x0C for x in copies) and copies[0]["rva"] != copies[1]["rva"],
         "the pair search's hits, the lead's and the copies: %s %s" % (words, copies), failures)
    games = [v for v in d.get("invariants") or [] if v["label"] == "game_state"]
    need(len(games) == 1 and games[0]["id"] == 1003 and games[0]["offset"] == 0x14 and
         words and games[0]["rva"] == words[0]["rva"] and games[0]["sites"] >= 1 and
         1 <= len(games[0]["witnesses"]) <= 8, "the game state's invariant: %s" % games, failures)
    at = draft.find("[item.game_state]")
    need(at >= 0 and 'found_by = ["invariant"]' in draft[at:at + 400] and "witnesses = [" in draft[at:at + 400],
         "the draft table's game_state: %s" % draft[at:at + 300], failures)
    # A read round never connects to GraceUI and never asks for the Marks, whether GraceUI is installed or not.
    failures += any_line(result, "ELDENNET", "connect", skipped=1, why="read_round") + no_store(result)
    need(not result.events("ELDENNET", "marks"), "EldenNet asked for the Marks: %s" % result.events("ELDENNET", "marks"),
         failures)
    failures += check_lines(("ELDENNET", "init", {"state": "ready"}), ("LAUNCHER", "end", {"kind": "clean"}))(result)
    return failures + ready_no_call(result) + en_log_is_clean(result)


def check_read_chars(result):
    """The character search and the parts watch, in the second world. The search's one look (asked for when the
    tester says the game is in the second world, never at the title) finds in the roster the word that holds the
    player's address, the near list (16-byte elements, the address first and a fraction beside it), the player set,
    and the holder of parts among what the player's object points at. The parts watch, made from that, reads the
    parts once a second through the tester's phases: the fake player stands, walks (--walk-from-s to --walk-to-s),
    stands, loses health (--hit-at-s) and has it back (--heal-at-s); the watch tells the position's fields by their
    moving only in the walk, and the health by its falling at the hit, with its maximum beside it."""
    failures = any_line(result, "LAUNCHER", "task", n=8, of=14, by="time", mark=1)
    failures += any_line(result, "LAUNCHER", "task", n=12, of=14, by="time", mark=1)
    failures += any_line(result, "ELDENNET", "read", stage="chars_look", n=1, mark=3, overrun=0, cut=0)
    failures += any_line(result, "ELDENNET", "read", stage="parts", made=1, player_word=0x40, holder_at=0x30)
    folder = os.path.join(result.paths["appdata"], "EldenNet", "probe")
    report = os.path.join(folder, "lodestar-found.json")
    if not os.path.exists(report):
        return failures + ["no lodestar-found.json in the probe folder"]
    code, out, _ = run_engine(result.args, result.env, ["lint", "--report", result.as_win(report)])
    need(code == 0, "lint --report lodestar-found.json: exit %s %s" % (code, out[-400:]), failures)
    with open(report) as f:
        d = json.load(f)
    chars = d.get("chars") or {"looks": []}
    looks = chars["looks"]
    need(chars.get("asked") == 1 and chars.get("passes") == 1 and chars.get("overrun") is False and len(looks) == 1 and
         looks[0]["mark"] == 3 and looks[0]["through"] and not looks[0]["cut"] and looks[0]["manager_bytes"] >= 0x48,
         "the character search's look: %s" % [{k: v for k, v in l.items() if not isinstance(v, list)} for l in looks],
         failures)
    if len(looks) == 1:
        l = looks[0]
        near = [x for x in l["lists"] if x["offset"] == 0x10]
        holder = [m for m in l["player_members"] if m["offset"] == 0x30]
        need(l["players"] == 1 and {"offset": 0x40, "player": True} in l["char_pointers"] and
             len(near) == 1 and near[0]["stride"] == 0x10 and near[0]["chr_at"] == 0 and
             near[0]["characters"] >= 1 and near[0]["characters"] == near[0]["elements"] and
             not near[0]["has_player"] and near[0]["has_fraction"] and near[0]["fraction_at"] == 8 and
             near[0]["expected"] and l["lists"][0] is near[0] and
             [s for s in l["sets"] if s["offset"] == 0x30 and s["chr_at"] == 0] and
             l["player_bytes"] >= 0x70 and len(holder) == 1 and holder[0]["classed"] == 11,
             "the look in the world: pointers %s lists %s sets %s members %s" %
             (l["char_pointers"][:6], l["lists"], l["sets"], l["player_members"][:8]), failures)
    parts = d.get("parts") or {"part_list": [], "moves": [], "falls": [], "phase_passes": []}
    listed = {p["index"]: p for p in parts["part_list"]}
    need(parts.get("player_word") == 0x40 and parts.get("holder_at") == 0x30 and parts.get("passes", 0) >= 20 and
         parts.get("restarts") == 0 and 0 in listed and 2 in listed and listed[0]["vtable"] == 0 and
         all(listed[i]["vtable"] != 0 for i in range(5, 16) if i in listed) and len(listed) >= 14,
         "the parts: %s %s" % ({k: v for k, v in parts.items() if not isinstance(v, list)}, parts["part_list"]),
         failures)
    passes = parts["phase_passes"]
    need(len(passes) == 6 and passes[0] >= 2 and passes[1] >= 4 and passes[2] >= 4 and passes[3] >= 4 and
         passes[4] >= 4, "the parts watch's phases: %s" % passes, failures)
    moves = {(m["part"], m["offset"]): m for m in parts["moves"]}
    need((2, 0x20) in moves and (2, 0x28) in moves and (2, 0x24) not in moves and moves[(2, 0x20)]["fraction"] and
         moves[(2, 0x20)]["changed"][0] == 0 and moves[(2, 0x20)]["changed"][2] == 0 and
         moves[(2, 0x20)]["changed"][1] >= 3 and moves[(2, 0x20)]["span"] >= 1,
         "the position by its moving in the walk alone: %s" % parts["moves"][:8], failures)
    falls = [x for x in parts["falls"] if x["part"] == 0 and x["offset"] == 4]
    need(len(falls) == 1 and falls[0]["fell"] >= 1 and falls[0]["rose"] >= 1 and falls[0]["has_max"] and
         falls[0]["max_at"] == 0 and parts["falls"][0] is falls[0],
         "the health by the hit and the heal: %s" % parts["falls"][:8], failures)
    # EldenNet's own reader on the world's leads, once a second through the fake game's layout: the save's slot in
    # each world and none at the title, the main player's health at the hit and after the heal, the position moving
    # in the walk alone, and the near list element by element.
    world = d.get("world") or {"at_marks": [], "pos_moved_by": [], "pos_frames_by": []}
    at = {a["mark"]: a for a in world["at_marks"]}
    need(world.get("lacks") == 0 and world.get("calls", 0) >= 30 and len(world["at_marks"]) == 9 and
         world.get("hp_over") == 0 and world.get("state_frames", 0) >= 30 and world.get("list_frames", 0) >= 20,
         "the world reader's frames: %s" % {k: v for k, v in world.items() if k != "at_marks"}, failures)
    need(len(at) == 9 and at[1]["loaded"] and at[1]["slot"] == 6 and at[1]["player"] and at[1]["has_hp"] and
         not at[2]["loaded"] and not at[2]["player"] and not at[2]["has_hp"] and
         at[3]["loaded"] and at[3]["slot"] == 2 and at[3]["player"] and at[3]["has_hp"] and
         200 < at[3]["hp"] <= at[3]["max_hp"] and at[3]["near"] >= 1 and at[6]["hp"] == at[3]["hp"] and
         at[7]["hp"] == at[3]["hp"] - 200 and at[7]["max_hp"] == at[3]["max_hp"] and at[8]["hp"] == at[3]["hp"],
         "the world reader at the marks: %s" % world["at_marks"], failures)
    moved, frames = world["pos_moved_by"], world["pos_frames_by"]
    need(len(moved) == 9 and moved[4] >= 3 and moved[3] == 0 and moved[5] == 0 and frames[3] >= 5 and frames[5] >= 5,
         "the position moved in the walk alone: moved %s of frames %s" % (moved, frames), failures)
    # (One frame's list may be read while the fake world is taken down: see the survey's case.)
    need(world.get("near_read", 0) >= 20 and
         world.get("near_read", 0) - 6 <= world.get("near_chr", 0) <= world.get("near_read", 0) and
         world.get("near_distance") == world.get("near_read"),
         "the near list, element by element: %s" % {k: v for k, v in world.items() if k.startswith("near")}, failures)
    failures += check_lines(("ELDENNET", "init", {"state": "ready"}), ("LAUNCHER", "end", {"kind": "clean"}))(result)
    return failures + ready_no_call(result) + no_store(result) + en_log_is_clean(result)


case("launcher-eldennet-read-state", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                              "--read", "--read-pace-s", "8"] + PACE_MS +
     game("--field-mirror", "--slot-by-state", "--slot-copy", "--first-slot", "6", "--title-frames", "840",
          "--retitle-at-s", "16", "--retitle-for-s", "18", frames=4020),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=240,
     # The state search's four looks against the fake game's states, in the launcher's seconds (the round is ready
     # some 10.5 s in, a little later in a Debug build): the first look, at the title, comes 2 s after that, and
     # the fake game leaves its title at 14.9 (it left at 12.9, 0.2 s after the look in a Release build and before
     # it in a Debug one: the pair search then found nothing, 2026-11-27). The second look, about 28.5, is in the
     # first world (14.9 to 30.9); the third, about 44.5, in the title again (to 48.9); the fourth, about 60.5, in
     # the second world. Two seconds or more either side of each.
     prepare=install_eldennet(None, probe=True, gal_change=read_state_gal, then=with_saves),
     check=check_read_state,
     what="the read-only round where no class names the game's state (as in the game): the fake game is taken from its "
          "title to the world (one save's slot), back to the title and to the world again (another's), each change "
          "marked by the launcher's tasks; the pair search finds the one field that read the two slots' numbers, and "
          "the round writes its slot into the draft table by the invariant recipe")


case("launcher-eldennet-read-chars", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                              "--read", "--read-pace-s", "12"] + PACE_MS +
     game("--field-mirror", "--slot-by-state", "--first-slot", "6", "--title-frames", "720", "--retitle-at-s", "30",
          "--retitle-for-s", "20", "--walk-from-s", "65", "--walk-to-s", "72", "--hit-at-s", "90", "--heal-at-s", "103",
          frames=10200),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=360,
     # The fake game's seconds of the world against the launcher's tasks at twelve seconds each (the round says to
     # load some 10 s in; the second world begins at 30 of the world's seconds, some 64 s in): the walk's task runs
     # from about 61 to 74, the hit's from 86 to 98, the heal's from 98 to 110. Each window leaves three seconds.
     prepare=install_eldennet(None, probe=True, gal_change=read_state_gal, then=with_saves),
     check=check_read_chars,
     what="the fourteenth round's second world: the character search's one look at the roster (the player's word, the "
          "near list, the player set, the holder of parts), and the parts watch through the tester's phases (the "
          "position told by its moving in the walk alone, the health by a hit and a heal)")


def check_read_survey(result):
    """The survey's plan (--read-plan 1; the eighteenth round): the launcher writes the plan, lists its seven tasks and
    stamps five marks; the round reads the plan, makes none of the earlier rounds' searches, and from the first mark
    surveys the roster's near characters and the player every two seconds. The fake characters pass on and off the
    screen while the tester looks around (--screen-from-s to --screen-to-s) and the first of them dies (--kill-at-s):
    the survey tells the on-screen bit by its flipping in the looking phase alone, the dead bit by the death, and
    lists the fields that keep still. EldenNet's own reader runs beside it."""
    failures = any_line(result, "LAUNCHER", "tasks", count=7, plan=1)
    failures += any_line(result, "LAUNCHER", "task", n=2, of=7, by="time", mark=1)
    failures += any_line(result, "LAUNCHER", "task", n=6, of=7, by="time", mark=1)
    failures += any_line(result, "ELDENNET", "read", stage="plan", plan=1, known=1)
    failures += any_line(result, "ELDENNET", "read", stage="survey", made=1, health=1, mark=1)
    for stage in ("state", "pair", "chars", "chars_look", "parts"):
        need(not [e for e in result.events("ELDENNET", "read") if e.get("stage") == stage],
             "the survey's plan ran the earlier rounds' %s" % stage, failures)
    folder = os.path.join(result.paths["appdata"], "EldenNet", "probe")
    report = os.path.join(folder, "lodestar-found.json")
    if not os.path.exists(report):
        return failures + ["no lodestar-found.json in the probe folder"]
    code, out, _ = run_engine(result.args, result.env, ["lint", "--report", result.as_win(report)])
    need(code == 0, "lint --report lodestar-found.json: exit %s %s" % (code, out[-400:]), failures)
    with open(report) as f:
        d = json.load(f)
    need(d["report"] == "lodestar" and d["schema"] == 47,
         "the report's kind: %s %s" % (d.get("report"), d.get("schema")), failures)
    need(all(k not in d for k in ("state", "pair", "chars", "parts")),
         "the survey's report holds an earlier round's section: %s" % sorted(d.keys()), failures)
    s = d.get("survey") or {"survey_fields": [], "dead_bits": [], "screen_bits": [], "phase_passes": [], "handles": []}
    passes = s.get("phase_passes") or [0, 0, 0, 0]
    # The last passes are at the title, with no character to read: what the survey told before is kept.
    need(s.get("absent", 0) >= 2 and s.get("fields_total", 0) >= 4 and len(s["survey_fields"]) == s.get("fields_total"),
         "the survey after the game went back to its title: absent %s, fields %s" %
         (s.get("absent"), s.get("fields_total")), failures)
    need(s.get("passes", 0) >= 20 and s.get("tracked") == 7 and s.get("most_listed") == 7 and s.get("deaths") == 1 and
         s.get("phase") == 3 and passes[0] >= 4 and passes[1] >= 4 and passes[2] >= 3 and passes[3] >= 3,
         "the survey's passes: %s" % {k: v for k, v in s.items() if not isinstance(v, list)} + " %s" % passes, failures)
    # The dead bit: bit 6 of the flags' byte, set as the first character died; the one dead from the start agrees. It
    # comes first and alone has nothing against it. The word that names who felled the first (felled_by, 0x38) is
    # written at its death too: its bits are listed after, each told apart by the one dead from the start, which names
    # no one.
    dead = s["dead_bits"]
    need(len(dead) >= 2 and dead[0]["offset"] == 0x25 and dead[0]["bit"] == 6 and dead[0]["set"] is True and
         dead[0]["against"] == 0 and dead[0]["agree_dead"] >= 4 and dead[0]["agree_alive"] >= 10 and
         all(0x38 <= r["offset"] < 0x40 and r["set"] is True and r["against"] >= 4 for r in dead[1:]),
         "the dead bit: %s" % dead, failures)
    # The on-screen bit: bit 2 of the same byte, flipping while the tester looked around and never while they stood.
    screen = s["screen_bits"]
    need(len(screen) == 1 and screen[0]["offset"] == 0x25 and screen[0]["bit"] == 2 and screen[0]["still"] == 0 and
         screen[0]["look"] >= 8 and screen[0]["passes"] >= 3 and screen[0]["flipped_in"] >= 4,
         "the on-screen bit: %s" % screen, failures)
    # The fields that keep still: the character's ids and its type; the handle is the one eight-byte field that
    # differs in every character and is no address. The word with the flags' byte changes, and is not listed. The two
    # halves of who felled it change once, for the one that died; the player's own place in its map (0x70, east and
    # north) changes as they walk; and nothing else listed does.
    fields = {r["offset"]: r for r in s["survey_fields"]}
    need(0x08 in fields and fields[0x08]["distinct"] == 7 and 0x18 in fields and fields[0x18]["player_alone"] and
         0x1C in fields and fields[0x1C]["player_alone"] and fields[0x1C]["small"] == 6 and 0x24 not in fields and
         0x30 not in fields and
         {o: r["changed_for"] for o, r in fields.items() if r["changed_for"] != 0} ==
         {0x38: 1, 0x3C: 1, 0x70: 1, 0x78: 1},
         "the survey's fields: %s" % sorted(fields.items())[:10], failures)
    # (The id and the model side by side read as eight bytes of the same kind: both places are listed.)
    need(0x10 in s["handles"] and len(s["handles"]) <= 2, "the handle: %s" % s["handles"], failures)
    # EldenNet's own reader beside it, through the fake game's layout.
    world = d.get("world") or {"at_marks": []}
    at = {a["mark"]: a for a in world["at_marks"]}
    # (Nearly every element read has a character behind its address: the reader's thread is not the game's, and a
    # frame read while the fake world is taken down, at the fake game's return to its title, may meet an element
    # whose character has just gone. One frame's list at most.)
    need(world.get("lacks") == 0 and world.get("calls", 0) >= 30 and len(at) == 6 and at[1]["player"] and
         at[1]["has_hp"] and at[1]["near"] == 6 and
         world.get("near_read", 0) - 6 <= world.get("near_chr", 0) <= world.get("near_read", 0),
         "the world reader beside the survey: %s" % world, failures)
    # The nineteenth round: every other frame of that reader also reads the near characters' other fields through the
    # layout. Six characters beside the player: each with a handle and an entity's id of its own, three teams of two,
    # no kind's number of an id's size (the fake game's are small), one dead from the start and one more from the
    # kill, all on screen but while the tester looks around; the player's own has a handle, no kind, and a team of
    # its own.
    wf = {k: world.get(k, -1) for k in (
        "fields_bound", "fields_frames", "chr_self", "chr_object", "chr_handle", "chr_param", "chr_kin", "chr_entity",
        "chr_dead", "chr_on_screen", "handles_shared", "objects_most", "handles_most", "kinds_most", "entities_most",
        "teams_most", "team_group_most", "self_frames", "self_handle_frames", "self_param_frames", "self_dead_frames",
        "self_team_alone_frames")}
    by = [world.get(k) or [] for k in ("chr_object_by", "chr_dead_by", "chr_on_screen_by")]
    need(wf["fields_bound"] == 511 and wf["fields_frames"] >= 12 and wf["fields_frames"] <= world.get("calls", 0) // 2 + 1
         and wf["chr_self"] == 0 and wf["chr_object"] >= 60 and wf["chr_handle"] == wf["chr_object"] and
         wf["chr_entity"] == wf["chr_object"] and wf["chr_param"] == 0 and wf["chr_kin"] == 0 and
         wf["handles_shared"] == 0 and wf["objects_most"] == 6 and wf["handles_most"] == 6 and
         wf["entities_most"] == 6 and wf["kinds_most"] == 0 and wf["teams_most"] == 3 and wf["team_group_most"] == 2,
         "the reader on the near characters' fields: %s" % wf, failures)
    need(wf["self_frames"] >= 12 and wf["self_handle_frames"] == wf["self_frames"] and wf["self_param_frames"] == 0 and
         wf["self_dead_frames"] == 0 and wf["self_team_alone_frames"] == wf["self_frames"],
         "the reader on the main player's own fields: %s" % wf, failures)
    need(all(len(b) == 6 for b in by) and sum(by[0]) == wf["chr_object"] and sum(by[1]) == wf["chr_dead"] and
         sum(by[2]) == wf["chr_on_screen"] and by[0][1] >= 6 and by[1][1] * 6 == by[0][1] and
         by[1][4] > by[0][4] // 6 and by[2][1] == by[0][1] and 0 < by[2][2] < by[0][2],
         "the fields by the tester's marks (objects, dead, on screen): %s" % by, failures)
    # The survey's checks of the open places: the round's twenty-one, each counted (the places are the game's, so in the
    # fake game they only have to be read and told).
    checks = s.get("checks") or []
    need(len(checks) == 21 and checks[0]["check"] == "is" and checks[0]["a"] == 0x68 and checks[0]["b"] == 0 and
         checks[1]["b"] == 5 and checks[-1]["check"] == "bits_equal" and
         {c["check"] for c in checks} == {"is", "equal", "with_player", "block", "bits_equal", "changed"} and
         all(c["holds_for"] <= c["of"] and c["player_holds"] <= c["player_of"] for c in checks) and
         any(c["of"] > 0 and c["player_of"] > 0 for c in checks),
         "the survey's checks: %s" % checks[:4], failures)
    failures += any_line(result, "ELDENNET", "connect", skipped=1, why="read_round") + no_store(result)
    failures += check_lines(("ELDENNET", "init", {"state": "ready"}), ("LAUNCHER", "end", {"kind": "clean"}))(result)
    return failures + ready_no_call(result) + en_log_is_clean(result)


case("launcher-eldennet-read-survey", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                               "--read", "--read-plan", "1", "--read-pace-s", "12"] + PACE_MS +
     game("--field-mirror", "--title-frames", "720", "--screen-from-s", "24", "--screen-to-s", "32",
          "--kill-at-s", "40", "--retitle-at-s", "56", "--retitle-for-s", "100", frames=4800),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=240,
     # The fake game's seconds of the world against the launcher's tasks at twelve seconds each: the world begins some
     # 12 s in and the round is ready some 10 s in, so the load's mark comes at about 10 of the world's seconds, the
     # standing task runs to 22, the looking task to 34 and the kill's to 46. At 56 the fake game goes back to its
     # title and stays there, as a tester who quits does: the survey's last passes find no character.
     prepare=install_eldennet(None, probe=True, gal_change=read_state_gal, then=with_saves),
     check=check_read_survey,
     what="the survey's plan (--read-plan 1): the plan read by the round, seven tasks and five marks, no search of the "
          "earlier rounds; the survey of the near characters tells the dead bit by a death, the on-screen bit by its "
          "flipping while the tester looks around, the handle and the fields that keep still")


def check_read_sheet(result):
    """The sheet's plan (--read-plan 2; the twentieth read-only round): seven tasks and five marks; the fake player
    stands, moves (--walk-from-s to --walk-to-s) and crosses into another block (--block-at-s), dies (--die-at-s:
    its health goes to nothing and its dead bit stays clear, the ledger's count, the sheet's runes; the world loads
    again three seconds on), and stands again. The sheet scan tells the ledger's and the sheet's numbers and never the name; EldenNet's own reader
    counts the block's change, the health at nothing with the dead bit clear, the clock and the play time; the parts watch
    tells the position beside it; and the round says of each task that it was gathered, which the launcher's panel
    and log carry."""
    failures = any_line(result, "LAUNCHER", "tasks", count=7, plan=2)
    failures += any_line(result, "LAUNCHER", "task", n=3, of=7, by="time", mark=1)
    failures += any_line(result, "LAUNCHER", "task", n=6, of=7, by="time", mark=1)
    failures += any_line(result, "ELDENNET", "read", stage="plan", plan=2, known=1)
    failures += any_line(result, "ELDENNET", "read", stage="survey", made=1, mark=1)
    failures += any_line(result, "ELDENNET", "read", stage="sheet", made=1, lacks=0, by_layout=1, mark=1)
    failures += any_line(result, "ELDENNET", "read", stage="parts", made=1, by_layout=1, mark=1)
    # What the round gathered: every one of the five tasks (two bits a mark, 01 each), told the launcher, which says
    # that the run is usable.
    failures += any_line(result, "ELDENNET", "read", stage="gathered", word=0x155, mark=5)
    failures += any_line(result, "LAUNCHER", "gathered", word=0x155)
    failures += any_line(result, "LAUNCHER", "gathered", line=1, usable=1, report_failed=0)
    for stage in ("state", "pair", "chars", "chars_look"):
        need(not [e for e in result.events("ELDENNET", "read") if e.get("stage") == stage],
             "the sheet's plan ran the earlier rounds' %s" % stage, failures)
    folder = os.path.join(result.paths["appdata"], "EldenNet", "probe")
    report = os.path.join(folder, "lodestar-found.json")
    if not os.path.exists(report):
        return failures + ["no lodestar-found.json in the probe folder"]
    code, out, _ = run_engine(result.args, result.env, ["lint", "--report", result.as_win(report)])
    need(code == 0, "lint --report lodestar-found.json: exit %s %s" % (code, out[-400:]), failures)
    with open(report) as f:
        d = json.load(f)
    need(d["report"] == "lodestar" and d["schema"] == 47,
         "the report's kind: %s %s" % (d.get("report"), d.get("schema")), failures)
    # The sheet scan. The ledger: the count of deaths rose by one, once, in the death's phase (the third); the play
    # time never keeps still and is left out; its two words to objects are addresses, and left out.
    sheet = d.get("sheet") or {"sheets": [], "phase_passes": []}
    objects = {o["sheet_of"]: o for o in sheet["sheets"]}
    passes = sheet.get("phase_passes") or [0] * 6
    need(sheet.get("passes", 0) >= 12 and sheet.get("sheet_classed") is True and sheet.get("sheet_is_first") is True and
         passes[0] >= 2 and passes[1] >= 2 and passes[2] >= 2 and passes[3] >= 2 and set(objects) == {"save_data", "sheet"},
         "the sheet scan's passes: %s %s" % ({k: v for k, v in sheet.items() if not isinstance(v, list)}, passes),
         failures)
    ledger = {n["offset"]: n for n in (objects.get("save_data") or {}).get("numbers", [])}
    need(0x18 in ledger and ledger[0x18]["last"] == ledger[0x18]["first"] + 1 and ledger[0x18]["changes"] == 1 and
         ledger[0x18]["phases"] == 4 and 0x20 not in ledger and 0x8 not in ledger and 0x10 not in ledger and
         objects.get("save_data", {}).get("restless", 0) >= 1 and objects.get("save_data", {}).get("moved") == 0,
         "the ledger's numbers: %s" % sorted(ledger.items())[:8], failures)
    # The sheet: the level as it stands, the runes lost at the death, and of the name (thirteen letters from 0x18
    # on: seven fields) not one number, only where the run of text lies.
    hero = objects.get("sheet") or {"numbers": [], "text_runs": []}
    numbers = {n["offset"]: n for n in hero["numbers"]}
    runs = {r["offset"]: r["run_fields"] for r in hero["text_runs"]}
    need(0x8 in numbers and numbers[0x8]["first"] == 12 and numbers[0x8]["last"] == 12 and
         numbers[0x8]["changes"] == 0 and 0xC in numbers and numbers[0xC]["first"] == 4321 and
         numbers[0xC]["last"] == 0 and numbers[0xC]["changes"] == 1 and numbers[0xC]["phases"] == 4,
         "the sheet's level and runes: %s" % sorted(numbers.items())[:6], failures)
    # At the game's sizes (--wide-sheet): each object is followed by 64 KiB of small numbers, so each tells its
    # 2,048 and counts some sixteen thousand, and the report is far larger than the 256 KiB other kinds may be. It
    # was written all the same, to the end: the twentieth round's two runs in the game lost theirs to that limit.
    size = os.path.getsize(report)
    need(all(len(o["numbers"]) == 2048 and o["fields_total"] > 10000 and o["bytes"] == 0x10000
             for o in objects.values()) and 256 * 1024 < size < 1024 * 1024,
         "the sheet scan at the game's sizes: %s, the report %d bytes" %
         ({k: (len(o["numbers"]), o["fields_total"], o["bytes"]) for k, o in objects.items()}, size), failures)
    failures += any_line(result, "LAUNCHER", "read", report="lodestar-found.json", lint="clean")
    need(not [e for e in result.events("ELDENNET", "read") if e.get("report") in ("refused", "lost")],
         "the round could not write its report at some time", failures)
    need(not [e for e in result.events("LAUNCHER", "gathered") if e.get("report_failed") == 1],
         "the launcher was told the report could not be written", failures)
    need(not [o for o in numbers if 0x18 <= o < 0x34] and runs.get(0x18) == 7 and hero.get("text_fields", 0) >= 7,
         "the name is never told, only where it lies: numbers %s runs %s" %
         ([hex(o) for o in numbers if 0x18 <= o < 0x34], sorted(runs.items())[:4]), failures)
    # EldenNet's own reader. By the marks (0 before the first; 1 the stand, 2 the ride, 3 the death, 4 the last
    # stand): the position moves in the ride alone; the block changes once in it (and once more as the new world's
    # player stands in the first block again); the health reads nothing in the death's span, with the dead bit clear
    # where the fields were read then (it is the world's characters' alone); the main player's type reads nothing; the clock steps a minute a frame and
    # the play time rises.
    world = d.get("world") or {}
    by = {k: world.get(k) or [0] * 6 for k in ("pos_moved_by", "pos_frames_by", "self_block_changes_by", "hp_zero_by",
                                               "self_dead_by", "self_frames_by", "player_by", "calls_by")}
    need(world.get("lacks") == 0 and world.get("fields_bound") == 511 and all(len(v) == 6 for v in by.values()) and
         by["pos_moved_by"][1] == 0 and by["pos_moved_by"][2] >= 5 and by["pos_moved_by"][4] == 0 and
         by["self_block_changes_by"][1] == 0 and by["self_block_changes_by"][2] == 1 and
         by["self_block_changes_by"][4] == 0 and by["hp_zero_by"][3] >= 2 and
         by["hp_zero_by"][1] + by["hp_zero_by"][2] + by["hp_zero_by"][4] == 0 and sum(by["self_dead_by"]) == 0 and
         world.get("zero_fields_frames", 0) >= 1 and world.get("dead_at_zero") == 0 and
         by["player_by"][4] == by["calls_by"][4],
         "the reader by the marks: %s" % by, failures)
    need(world.get("self_type_none_frames", 0) >= 12 and world.get("self_type_none_frames") == world.get("self_frames") and
         world.get("self_block_frames") == world.get("self_frames") and world.get("types_most", 0) >= 1 and
         world.get("chr_type_main", 0) >= world.get("chr_object", 1) // 2,
         "the reader on the type and the block: %s" %
         {k: world.get(k) for k in ("self_type_none_frames", "self_frames", "self_block_frames", "types_most",
                                    "chr_type_main", "chr_object", "chr_block", "chr_block_self")}, failures)
    need(world.get("clock_frames", 0) >= 40 and world.get("clock_steps", 0) >= world.get("clock_frames", 0) // 2 and
         world.get("clock_jumps", 99) <= 6 and world.get("play_frames", 0) >= 40 and
         world.get("play_rose", 0) >= world.get("play_frames", 0) - 20 and world.get("play_fell") == 0,
         "the reader on the clock and the play time: %s" %
         {k: world.get(k) for k in ("clock_frames", "clock_steps", "clock_same", "clock_jumps", "play_frames",
                                    "play_rose", "play_fell")}, failures)
    at = {a["mark"]: a for a in world.get("at_marks", [])}
    need(len(at) == 6 and at[1]["player"] and at[1]["has_hp"] and at[4]["player"] and at[4]["has_hp"] and
         at[4]["hp"] > 0, "the reader at the marks: %s" % sorted(at.items()), failures)
    # The parts watch beside it, through the stand and the ride and no further (the death makes a new player, at
    # which it would start over): the position by its moving in the ride alone.
    parts = d.get("parts") or {"moves": [], "falls": [], "phase_passes": [0] * 6}
    moves = {(m["part"], m["offset"]): m for m in parts["moves"]}
    passes = parts["phase_passes"]
    need(parts.get("restarts") == 0 and passes[0] >= 3 and passes[1] >= 3 and sum(passes[2:]) == 0 and
         (2, 0x20) in moves and (2, 0x28) in moves and moves[(2, 0x20)]["changed"][0] == 0 and
         moves[(2, 0x20)]["changed"][1] >= 3,
         "the parts watch on the position: %s passes %s moves %s" %
         ({k: v for k, v in parts.items() if not isinstance(v, list)}, passes, parts["moves"][:6]), failures)
    # The survey runs in this plan too, with its checks.
    survey = d.get("survey") or {}
    need(survey.get("passes", 0) >= 8 and len(survey.get("checks") or []) == 21,
         "the survey in the sheet's plan: %s" % {k: v for k, v in survey.items() if not isinstance(v, list)}, failures)
    failures += any_line(result, "ELDENNET", "connect", skipped=1, why="read_round") + no_store(result)
    failures += check_lines(("ELDENNET", "init", {"state": "ready"}), ("LAUNCHER", "end", {"kind": "clean"}))(result)
    return failures + ready_no_call(result) + en_log_is_clean(result)


case("launcher-eldennet-read-sheet", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                              "--read", "--read-plan", "2", "--read-pace-s", "12"] + PACE_MS +
     game("--field-mirror", "--title-frames", "720", "--walk-from-s", "25", "--walk-to-s", "32", "--block-at-s", "28",
          "--die-at-s", "38", "--wide-sheet", "--retitle-at-s", "63", "--retitle-for-s", "100", frames=5400),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=240,
     # The fake game's seconds of the world against the launcher's tasks at twelve seconds each, the load's mark at
     # about 10 of the world's seconds: the stand runs to 22, the ride to 34 (the player moves from 25 to 32 and
     # crosses at 28), the death's task to 46 (it dies at 38 and the world is back at 41), the last stand to 58. At
     # 63 the fake game goes back to its title and stays there, as a tester who quits does.
     prepare=install_eldennet(None, probe=True, gal_change=read_state_gal, then=with_saves),
     check=check_read_sheet,
     what="the twentieth round: the sheet's plan. The sheet scan tells the ledger's count of deaths and the sheet's "
          "level and runes and never the name; EldenNet's own reader counts the block's change in the ride, the "
          "health at nothing with the dead bit clear at the death, the clock and the play time; the parts watch tells "
          "the position beside it; and the round says of each task that it was gathered, for the launcher's panel")


def check_read_stay(result):
    """The stay's plan (--read-plan 3; the twenty-first read-only round): six tasks and four marks. The fake player
    stands, dies once (--die-at-s: its health goes to nothing, its dead bit stays clear, the ledger's count rises by
    one; the world loads again three seconds on) and stays in the world. EldenNet's own reader reads the sheet
    through the layout (the level, and of the name only that it is there); the sheet scan tells the count that rose
    by one once, and holds the main player's part of health against the sheet; the watch reads the clock's minutes
    and the play time's rise beside the reader, and the verdict on the stay rests on what the report as written
    holds of them; the survey is slowed twenty seconds after the death."""
    failures = any_line(result, "LAUNCHER", "tasks", count=6, plan=3)
    failures += any_line(result, "ELDENNET", "read", stage="plan", plan=3, known=1)
    failures += any_line(result, "ELDENNET", "read", stage="survey", made=1, mark=1)
    failures += any_line(result, "ELDENNET", "read", stage="sheet", made=1, lacks=0, by_layout=1, part_beside=1, mark=1)
    failures += any_line(result, "ELDENNET", "read", stage="stay_ways", lacking=0)
    failures += any_line(result, "ELDENNET", "read", stage="stay_written", clock=1, play=1)
    failures += any_line(result, "ELDENNET", "read", stage="stay_slowed")
    # Every one of the four tasks gathered (two bits a mark, 01 each), told the launcher, which says so.
    failures += any_line(result, "ELDENNET", "read", stage="gathered", word=0x55, mark=4)
    failures += any_line(result, "LAUNCHER", "gathered", word=0x55)
    failures += any_line(result, "LAUNCHER", "gathered", line=1, usable=1, report_failed=0)
    for stage in ("state", "pair", "chars", "chars_look", "parts"):
        need(not [e for e in result.events("ELDENNET", "read") if e.get("stage") == stage],
             "the stay's plan ran the earlier rounds' %s" % stage, failures)
    folder = os.path.join(result.paths["appdata"], "EldenNet", "probe")
    report = os.path.join(folder, "lodestar-found.json")
    if not os.path.exists(report):
        return failures + ["no lodestar-found.json in the probe folder"]
    code, out, _ = run_engine(result.args, result.env, ["lint", "--report", result.as_win(report)])
    need(code == 0, "lint --report lodestar-found.json: exit %s %s" % (code, out[-400:]), failures)
    with open(report) as f:
        d = json.load(f)
    need(d["report"] == "lodestar" and d["schema"] == 47,
         "the report's kind: %s %s" % (d.get("report"), d.get("schema")), failures)
    # EldenNet's own reader. The sheet through the layout in nearly every frame with a player: a level in its range
    # that never changes, a name that is there and keeps its length; neither is told. By the marks (1 the stand, 2
    # the death, 3 the stay): the health reads nothing in the death's span alone, and the dead bit is clear in
    # every frame, those with no health among them.
    world = d.get("world") or {}
    by = {k: world.get(k) or [0] * 5 for k in ("hp_zero_by", "self_dead_by", "player_by", "calls_by", "pos_moved_by")}
    need(world.get("lacks") == 0 and world.get("sheet_frames", 0) >= 30 and
         world.get("level_frames") == world.get("sheet_frames") and world.get("level_changes") == 0 and
         world.get("name_frames") == world.get("sheet_frames") and world.get("name_changes") == 0,
         "the reader on the sheet: %s" %
         {k: world.get(k) for k in ("lacks", "sheet_frames", "level_frames", "level_changes", "name_frames",
                                    "name_changes")}, failures)
    need(all(len(v) == 5 for v in by.values()) and by["hp_zero_by"][2] >= 2 and
         by["hp_zero_by"][1] + by["hp_zero_by"][3] == 0 and sum(by["self_dead_by"]) == 0 and
         world.get("zero_fields_frames", 0) >= 1 and world.get("dead_at_zero") == 0 and by["pos_moved_by"][1] == 0 and
         by["pos_moved_by"][3] >= 3 and by["player_by"][3] == by["calls_by"][3] and by["calls_by"][3] >= 8,
         "the reader by the marks: %s" % by, failures)
    need(world.get("clock_frames", 0) >= 30 and world.get("clock_steps", 0) >= world.get("clock_frames", 0) // 2 and
         world.get("play_frames", 0) >= 30 and world.get("play_fell") == 0,
         "the reader on the clock and the play time: %s" %
         {k: world.get(k) for k in ("clock_frames", "clock_steps", "clock_same", "clock_jumps", "play_frames",
                                    "play_rose", "play_fell")}, failures)
    # The sheet scan: the ledger's count of deaths is among the numbers that rose by one, once, in the death's
    # phase (the second); and the main player's part of health was read beside the sheet in its passes.
    sheet = d.get("sheet") or {"sheets": [], "phase_passes": []}
    objects = {o["sheet_of"]: o for o in sheet["sheets"]}
    passes = sheet.get("phase_passes") or [0] * 6
    rose = {r["offset"]: r for r in (objects.get("save_data") or {}).get("rose_only", [])}
    need(passes[0] >= 2 and passes[1] >= 2 and passes[2] >= 3 and 0x18 in rose and rose[0x18]["phases"] == 2 and
         rose[0x18]["from_nothing"] is True,  # the fake ledger's count starts at nothing
         "the sheet scan on the count of deaths: passes %s rose once %s" % (passes, sorted(rose.items())[:6]), failures)
    need(sheet.get("part_passes", 0) >= 8 and isinstance(sheet.get("matches"), list),
         "the part of health beside the sheet: %s" %
         {k: v for k, v in sheet.items() if not isinstance(v, list)}, failures)
    numbers = {n["offset"]: n for n in (objects.get("sheet") or {}).get("numbers", [])}
    need(not [o for o in numbers if 0x18 <= o < 0x34],
         "the name is never told: numbers %s" % [hex(o) for o in numbers if 0x18 <= o < 0x34], failures)
    # The watch beside the reader, as the report holds it: the clock's object with a run of bits where the layout
    # has the minute (0x12: the 8-byte word at 0x10, bit 16), and the ledger with a whole number that rises where
    # the layout has the play time (0x20).
    watched = (d.get("watch") or {}).get("watched") or []
    clock = [b for o in watched if o.get("label") == "world_clock" for b in o.get("bit_hits") or []
             if b["offset"] == 0x10 and b["bit"] == 16 and b["ticks"] >= 20]
    play = [r for o in watched if o.get("label") == "save_data" for r in o.get("rise_hits") or []
            if r["offset"] == 0x20 and r["whole"] is True and r["rises"] >= 20]
    need(bool(clock) and bool(play), "the watch on the clock and the play time: %s" %
         [(o.get("label"), o.get("readings"), o.get("bit_hits"), o.get("rise_hits")) for o in watched
          if o.get("label") in ("world_clock", "save_data")], failures)
    # The survey: its three checks of a bit at a health of nothing beside the twenty-one, and its count of the
    # characters by their sheet.
    survey = d.get("survey") or {}
    checks = survey.get("checks") or []
    need(survey.get("passes", 0) >= 6 and len(checks) == 24 and
         len([c for c in checks if c.get("check") == "bit_at_zero"]) == 3 and
         all(k in survey for k in ("sheet_same", "sheet_other", "sheet_none")),
         "the survey in the stay's plan: %s" % {k: v for k, v in survey.items() if not isinstance(v, list)}, failures)
    size = os.path.getsize(report)
    need(256 * 1024 < size < 1024 * 1024, "the report at the game's sizes: %d bytes" % size, failures)
    failures += any_line(result, "LAUNCHER", "read", report="lodestar-found.json", lint="clean")
    need(not [e for e in result.events("ELDENNET", "read") if e.get("report") in ("refused", "lost")],
         "the round could not write its report at some time", failures)
    failures += any_line(result, "ELDENNET", "connect", skipped=1, why="read_round") + no_store(result)
    failures += check_lines(("ELDENNET", "init", {"state": "ready"}), ("LAUNCHER", "end", {"kind": "clean"}))(result)
    return failures + ready_no_call(result) + en_log_is_clean(result)


case("launcher-eldennet-read-stay", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                             "--read", "--read-plan", "3", "--read-pace-s", "12"] + PACE_MS +
     game("--field-mirror", "--title-frames", "720", "--walk-from-s", "37", "--walk-to-s", "44", "--die-at-s", "27",
          "--wide-sheet", "--retitle-at-s", "70", "--retitle-for-s", "100", frames=5700),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=240,
     # The fake game's seconds of the world against the launcher's tasks at twelve seconds each, the load's mark at
     # about 10 of the world's seconds: the stand runs to 22, the death's task to 34 (the player dies at 27 and the
     # world is back at 30), the stay to 46 (the player walks from 37 to 44, and stands otherwise). Twenty seconds after the death's mark, at 54, the survey is slowed. At
     # 70 the fake game goes back to its title and stays there, as a tester who quits does.
     prepare=install_eldennet(None, probe=True, gal_change=read_state_gal, then=with_saves),
     check=check_read_stay,
     what="the twenty-first round: the stay's plan. EldenNet's own reader reads the sheet through the layout (the "
          "level, and of the name only that it is there) and the player's death by its health, the dead bit clear; "
          "the sheet scan tells the count that rose by one once and holds the part of health against the sheet; the "
          "watch reads the clock and the play time beside the reader, and the stay's verdict rests on the report as "
          "written")


def check_read_tour(result):
    """The tour's plan (--read-plan 4; the twenty-second read-only round): twenty-one tasks and twelve marks. The fake
    game's menu is open and closed, the player's focus and stamina go down and come back, it is mounted and on foot,
    at another place and back (a loading screen each way), locked on and released, dies once, and stays. The scan by
    phases tells where each state lies and never a value; EldenNet's own reader reads the focus, the stamina and the
    count of deaths through the layout; the survey counts the others' focus and stamina by their shape; the round
    says what it cost itself and how the game's window stands; and no verdict on a state is given before the next
    mark, or taken back."""
    failures = any_line(result, "LAUNCHER", "tasks", count=21, plan=4)
    failures += any_line(result, "ELDENNET", "read", stage="plan", plan=4, known=1)
    failures += any_line(result, "ELDENNET", "read", stage="phase_scan", made=1, player=1, mark=1)
    failures += any_line(result, "ELDENNET", "read", stage="sheet", made=1, lacks=0, by_layout=1, part_beside=1, mark=1)
    failures += any_line(result, "ELDENNET", "read", stage="stay_written", clock=1, play=1)
    failures += any_line(result, "ELDENNET", "read", stage="gathered", word=0x555555, mark=12)
    failures += any_line(result, "LAUNCHER", "gathered", word=0x555555)
    failures += any_line(result, "LAUNCHER", "gathered", line=1, usable=1, report_failed=0)
    # A mark's verdict, once given, stays (but the stay's, which may still mend): the twenty-first round's panel said
    # "Not gathered" and then "Got it".
    said = {}
    for e in result.events("ELDENNET", "read"):
        if e.get("stage") != "gathered":
            continue
        word = int(e.get("word", "0"))
        for mark in range(1, 12):
            verdict = (word >> (2 * (mark - 1))) & 3
            if verdict != 0:
                need(said.setdefault(mark, verdict) == verdict,
                     "the verdict on mark %d changed from %d to %d" % (mark, said.get(mark), verdict), failures)
    need(not [e for e in result.events("ELDENNET", "read") if e.get("stage") == "stay_slowed"],
         "the tour's plan slowed the survey", failures)
    # The flags' tree is long here (--big-tree), as the game's is: its walk takes some twenty seconds, and never under
    # ten (18.6 on a quick machine, 2026-12-24), and the watch goes on making its passes through it. In the
    # twenty-first round the walk took every step the scans left for five minutes, the watch made none, and the stay's
    # verdict came late.
    reads = result.events("ELDENNET", "read")
    began = [int(e.get("t", "0")) for e in reads if e.get("stage") == "tree"]
    ended = [int(e.get("t", "0")) for e in reads if e.get("stage") == "tree_done" and e.get("records") == "30004"]
    during = [int(e.get("watch_passes", "0")) for e in reads
              if e.get("stage") == "held" and began and ended and began[0] <= int(e.get("t", "0")) <= ended[0]]
    need(began and ended and ended[0] - began[0] >= 10000 and len(during) >= 2 and during[-1] - during[0] >= 8,
         "the watch through the tree's walk: began %s ended %s watch passes %s" % (began, ended, during), failures)
    folder = os.path.join(result.paths["appdata"], "EldenNet", "probe")
    report = os.path.join(folder, "lodestar-found.json")
    if not os.path.exists(report):
        return failures + ["no lodestar-found.json in the probe folder"]
    code, out, _ = run_engine(result.args, result.env, ["lint", "--report", result.as_win(report)])
    need(code == 0, "lint --report lodestar-found.json: exit %s %s" % (code, out[-400:]), failures)
    with open(report) as f:
        d = json.load(f)
    need(d["report"] == "lodestar" and d["schema"] == 47,
         "the report's kind: %s %s" % (d.get("report"), d.get("schema")), failures)
    # The scan by phases: each state where the fake game keeps it. The menu desk's screen state (0xC of the
    # catalogue's 1010); the player's mount state (0x68 of its object) and its lock (the handle's two halves from
    # 0x60); the veil keeper's count of loading screens (0x8 of 1011); the field plot's place id (0x1C, in a static's
    # object copied once in four phases).
    scan = d.get("phase_scan") or {"patterns": [], "phase_targets": [], "phase_copies": [], "phase_once": []}
    targets = scan["phase_targets"]
    patterns = {p["phase_pattern"]: p for p in scan["patterns"]}

    def rows(word):
        # A fit is one number: the notes (4 bits), the bit (5), the offset (17), and which target (the rest).
        out = []
        for r in (patterns.get(word) or {}).get("fit_rows", []):
            t = targets[r >> 26] if (r >> 26) < len(targets) else {}
            out.append({"target_is": t.get("target_is"), "id": t.get("id"), "offset": (r >> 9) & 0x1FFFF,
                        "bit": (r >> 4) & 31, "whole_field": bool(r & 1), "one_bit": bool(r & 2),
                        "off_zero": bool(r & 4), "on_small": bool(r & 8)})
        return out

    def fits(word, **want):
        return [row for row in rows(word) if all(row.get(k) == v for k, v in want.items())]
    copies, once = scan.get("phase_copies") or [0] * 16, scan.get("phase_once") or [0] * 16
    need(all(copies[p] >= 10 for p in (0, 1, 2, 4, 6, 7, 8)) and all(once[p] >= 1 for p in (0, 2, 6, 7)) and
         once[1] + once[4] + once[8] == 0,
         "the scan's copies by phase: %s once %s" % (copies, once), failures)
    need(fits("menu_open", id=1010, offset=0xC, whole_field=True),
         "the menu's state: %s" % rows("menu_open")[:8], failures)
    need(fits("mounted", target_is="player", offset=0x68, whole_field=True, off_zero=True, on_small=True),
         "the mount's state: %s" % rows("mounted")[:8], failures)
    need(fits("locked_on", target_is="player", offset=0x60, whole_field=True, off_zero=True) and
         fits("locked_on", target_is="player", offset=0x64, whole_field=True, off_zero=True),
         "the lock: %s" % rows("locked_on")[:8], failures)
    need(fits("loadings", id=1011, offset=0x8, whole_field=True),
         "the count of loading screens: %s" % rows("loadings")[:8], failures)
    # The place among all that differs with the place (--tour-noise: 1,792 fields behind the save ledger's static
    # read another number at the other place): every fit is told, and the list is not cut. In the game such fits
    # will be many; a list of 256 would have dropped the place's own.
    place = patterns.get("place") or {}
    need(fits("place", target_is="static", offset=0x1C, whole_field=True, off_zero=False) and
         place.get("bit_fits") == 0 and place.get("whole_fits", 0) >= 1793 and
         len(place.get("fit_rows", [])) == place.get("whole_fits") and place.get("fits_cut") is False and
         len(fits("place", id=1002)) >= 1792,
         "the place: %s fits, %s rows, cut %s, first %s" %
         (place.get("whole_fits"), len(place.get("fit_rows", [])), place.get("fits_cut"), rows("place")[:4]), failures)
    text = open(report).read()
    need("6100100" not in text and "6100200" not in text, "a place's id is written in the report", failures)
    # EldenNet's own reader: the focus and the stamina through the layout, changed in the sprints' span (3) and
    # never above their most; the count of deaths one more once, at the one fall of the health to nothing.
    world = d.get("world") or {}
    fp_by, st_by = world.get("fp_changes_by") or [0] * 13, world.get("stamina_changes_by") or [0] * 13
    need(world.get("lacks") == 0 and world.get("fp_frames", 0) >= 60 and world.get("fp_over") == 0 and
         world.get("stamina_frames") == world.get("fp_frames") and world.get("stamina_over") == 0 and
         len(fp_by) == 13 and fp_by[3] >= 2 and st_by[3] >= 2 and fp_by[1] == 0 and st_by[1] == 0,
         "the reader on the focus and the stamina: %s %s %s" %
         ({k: world.get(k) for k in ("lacks", "fp_frames", "fp_over", "stamina_frames", "stamina_over")}, fp_by, st_by),
         failures)
    need(world.get("deaths_frames", 0) >= 60 and world.get("deaths_rose") == 1 and world.get("deaths_other") == 0 and
         world.get("hp_falls") == 1,
         "the reader on the count of deaths: %s" %
         {k: world.get(k) for k in ("deaths_frames", "deaths_rose", "deaths_other", "hp_falls")}, failures)
    # The survey, at its full pace to the end: the others' focus and stamina read as pairs at every sighting.
    survey = d.get("survey") or {}
    need(survey.get("passes", 0) >= 40 and survey.get("vitals_seen", 0) >= 100 and
         survey.get("fp_ok") == survey.get("vitals_seen") and survey.get("stamina_ok") == survey.get("vitals_seen") and
         len(survey.get("checks") or []) == 24,
         "the survey in the tour's plan: %s" % {k: v for k, v in survey.items() if not isinstance(v, list)}, failures)
    # The sheet scan: the count that rose by one, with its times; its numbers kept short (they are not this round's).
    sheet = d.get("sheet") or {"sheets": []}
    objects = {o["sheet_of"]: o for o in sheet["sheets"]}
    rose = {r["offset"]: r for r in (objects.get("save_data") or {}).get("rose_only", [])}
    need(0x18 in rose and rose[0x18]["rose_times"] == 1 and sheet.get("part_passes", 0) >= 20 and
         all(len(o["numbers"]) <= 512 and o["numbers_cut"] is True for o in objects.values()),
         "the sheet scan in the tour's plan: %s rose %s" %
         ({k: v for k, v in sheet.items() if not isinstance(v, list)}, sorted(rose.items())[:4]), failures)
    # What the round cost itself: EldenNet's own megabytes, and its reader's time at work. And the game's window,
    # which the launcher asks Windows about from outside the game: two flags in its log, once, and no size.
    cost = d.get("cost") or {}
    need(1 <= cost.get("own_mb_start", 0) <= cost.get("own_mb_most", 0) < 512 and
         cost.get("own_mb_end", 0) <= cost.get("own_mb_most", 0) and cost.get("reader_busy_ms", 0) >= 100 and
         cost.get("session_s", 0) >= 120 and cost.get("reader_busy_ms", 0) < cost.get("session_s", 0) * 1000,
         "the round's own cost: %s" % cost, failures)
    windows = [e for e in result.events("LAUNCHER", "window") if "mode" in e]  # (not the "window shown" line)
    need(len(windows) == 1 and windows[0].get("mode") in ("0", "1", "2") and
         windows[0].get("dpi_scaled") in ("0", "1") and set(windows[0]) <= {"mode", "dpi_scaled", "t", "_rest"},
         "the launcher's line of the game's window: %s" % windows, failures)
    need("game_window" not in d, "the report holds the game's window", failures)
    size = os.path.getsize(report)
    need(size < 1024 * 1024, "the report: %d bytes" % size, failures)
    failures += any_line(result, "LAUNCHER", "read", report="lodestar-found.json", lint="clean")
    need(not [e for e in result.events("ELDENNET", "read") if e.get("report") in ("refused", "lost")],
         "the round could not write its report at some time", failures)
    failures += any_line(result, "ELDENNET", "connect", skipped=1, why="read_round") + no_store(result)
    failures += check_lines(("ELDENNET", "init", {"state": "ready"}), ("LAUNCHER", "end", {"kind": "clean"}))(result)
    return failures + ready_no_call(result) + en_log_is_clean(result)


case("launcher-eldennet-read-tour", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                             "--read", "--read-plan", "4", "--read-pace-s", "9"] + PACE_MS +
     game("--field-mirror", "--title-frames", "720", "--wide-sheet", "--big-tree", "30000", "--tour-noise",
          "--menu-from-s", "30", "--menu-to-s", "48", "--exert-from-s", "52", "--exert-to-s", "60",
          "--mount-from-s", "67", "--mount-to-s", "85", "--travel-at-s", "94", "--travel-back-at-s", "112",
          "--lock-from-s", "130", "--lock-to-s", "149", "--die-at-s", "155", "--retitle-at-s", "186",
          "--retitle-for-s", "100", frames=12700),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=420,
     # The fake game's seconds of the world against the launcher's tasks at 9.1 s each (PACE_MS). Nine, not eight
     # as in the other cases: the last task's verdict needs eight of the reader's once-a-second calls between its
     # two marks, and with marks 8.1 s apart the eighth came a few hundredths of a second before the mark, so that
     # a small hitch left seven (two runs in eighteen). The first mark comes about 7.6 s into the world (measured;
     # a second and a half either way from run to run), so the marks, in the world's seconds: the load 7.6; the
     # menu open 34.9 (open from 30 to 48) and closed 53.1; the sprints' end 62.2 (spent from 52 to 60); mounted
     # 71.3 (from 67 to 85) and on foot 89.5; the other place 98.6 (there from 94) and back 116.8 (from 112);
     # locked on 135.0 (from 130 to 149) and released 153.2; the death 162.3 (it dies at 155 and is back at 158);
     # the stay's end 171.4. Each state begins three seconds or more before its mark and holds for the nine
     # seconds after it in which the scan copies, with four to spare.
     prepare=install_eldennet(None, probe=True, gal_change=read_state_gal, then=with_saves),
     check=check_read_tour,
     what="the twenty-second round: the tour's plan. The scan by phases tells where the menu's state, the mount, the "
          "lock, the count of loading screens and the place lie, and never a value; the reader reads the focus, the "
          "stamina and the count of deaths through the layout; the survey counts the others' focus and stamina; the "
          "round says its own cost and the window's flags; and a state's verdict is given once and stays")


def check_read_twice(result):
    """The states twice (--read-plan 5; the twenty-third read-only round): thirty-four tasks and fifteen marks, with
    forty characters near so that the survey's and the sheet scan's passes are as long as the game's. The hero gains
    a level; the fake game's menu is open twice, the player mounted twice, at the other place twice, locked on twice
    (the second time spending its focus and stamina), and dies once. The scan by phases goes before the survey and
    the sheet scan and copies in every phase; each state is told where the fake game keeps it, with few other fits;
    the reader tells the level's change, the lock by the near characters' handles, and the focus and the stamina
    spent in the fight alone."""
    failures = any_line(result, "LAUNCHER", "tasks", count=34, plan=5)
    failures += any_line(result, "ELDENNET", "read", stage="plan", plan=5, known=1)
    failures += any_line(result, "ELDENNET", "read", stage="phase_scan", made=1, player=1, mark=1)
    failures += any_line(result, "ELDENNET", "read", stage="gathered", word=0x15555555, mark=15)
    failures += any_line(result, "LAUNCHER", "gathered", word=0x15555555)
    failures += any_line(result, "LAUNCHER", "gathered", line=1, usable=1, report_failed=0)
    said = {}
    for e in result.events("ELDENNET", "read"):
        if e.get("stage") != "gathered":
            continue
        word = int(e.get("word", "0"))
        for mark in range(1, 16):
            verdict = (word >> (2 * (mark - 1))) & 3
            if verdict != 0:
                need(said.setdefault(mark, verdict) == verdict,
                     "the verdict on mark %d changed from %d to %d" % (mark, said.get(mark), verdict), failures)
    folder = os.path.join(result.paths["appdata"], "EldenNet", "probe")
    report = os.path.join(folder, "lodestar-found.json")
    if not os.path.exists(report):
        return failures + ["no lodestar-found.json in the probe folder"]
    code, out, _ = run_engine(result.args, result.env, ["lint", "--report", result.as_win(report)])
    need(code == 0, "lint --report lodestar-found.json: exit %s %s" % (code, out[-400:]), failures)
    with open(report) as f:
        d = json.load(f)
    need(d["report"] == "lodestar" and d["schema"] == 47,
         "the report's kind: %s %s" % (d.get("report"), d.get("schema")), failures)
    scan = d.get("phase_scan") or {"patterns": [], "phase_targets": [], "phase_copies": []}
    targets = scan["phase_targets"]
    patterns = {p["phase_pattern"]: p for p in scan["patterns"]}

    def rows(word):
        out = []
        for r in (patterns.get(word) or {}).get("fit_rows", []):
            t = targets[r >> 26] if (r >> 26) < len(targets) else {}
            out.append({"target_is": t.get("target_is"), "id": t.get("id"), "offset": (r >> 9) & 0x1FFFF,
                        "bit": (r >> 4) & 31, "whole_field": bool(r & 1), "off_zero": bool(r & 4)})
        return out

    def fits(word, **want):
        return [row for row in rows(word) if all(row.get(k) == v for k, v in want.items())]
    # The scan went before the survey and the sheet scan, with forty characters near: two passes or more in each of
    # its fourteen phases, the menu's among them (in the twenty-second round, in the game, it made none there).
    copies = scan.get("phase_copies") or [0] * 16
    one = min(c for c in copies[:14]) if copies else 0
    survey = d.get("survey") or {}
    need(survey.get("most_listed", 0) >= 40 and all(c >= 30 for c in copies[:14]) and copies[2] >= 2 * copies[0] // 4 and
         one > 0 and copies[14] == 0,
         "the scan's copies by phase with a crowd near: %s (listed %s)" % (copies, survey.get("most_listed")), failures)
    need(fits("menu_open", id=1010, offset=0xC, whole_field=True) and patterns["menu_open"]["whole_fits"] <= 3,
         "the menu's state: %s" % rows("menu_open")[:8], failures)
    need(fits("mounted", target_is="player", offset=0x68, whole_field=True, off_zero=True) and
         patterns["mounted"]["whole_fits"] <= 3,
         "the mount's state: %s" % rows("mounted")[:8], failures)
    need(fits("locked_on", target_is="player", offset=0x60, whole_field=True, off_zero=True) and
         fits("locked_on", target_is="player", offset=0x64, whole_field=True, off_zero=True) and
         patterns["locked_on"]["whole_fits"] <= 6,
         "the lock: %s" % rows("locked_on")[:8], failures)
    need(fits("loadings", id=1011, offset=0x8, whole_field=True) and patterns["loadings"]["whole_fits"] <= 2,
         "the count of loading screens: %s" % rows("loadings")[:8], failures)
    need(fits("place", target_is="static", offset=0x1C, whole_field=True, off_zero=False) and
         patterns["place"]["whole_fits"] <= 3 and patterns["place"]["fits_cut"] is False,
         "the place: %s" % rows("place")[:8], failures)
    # The same two looked for in every static's object, copied in the menu's phases too.
    need(fits("menu_open_elsewhere", target_is="static", offset=0xC, whole_field=True) and
         (patterns.get("menu_open_elsewhere") or {}).get("whole_fits", 99) <= 3,
         "the menu's state among the statics: %s" % rows("menu_open_elsewhere")[:8], failures)
    need(fits("loadings_elsewhere", target_is="static", offset=0x8, whole_field=True) and
         (patterns.get("loadings_elsewhere") or {}).get("whole_fits", 99) <= 2,
         "the count of loading screens among the statics: %s" % rows("loadings_elsewhere")[:8], failures)
    text = open(report).read()
    need("6100100" not in text and "6100200" not in text, "a place's id is written in the report", failures)
    # EldenNet's own reader, by the marks' spans. The level one more once, in the span before the second mark, and
    # the focus's most with it (the health's and the stamina's not). The lock: a handle in the two locked spans
    # (13, 14) and in no other, and in every frame that read the near characters' fields one of their handles. The
    # focus and the stamina spent in the fight (14) and in no quiet span.
    world = d.get("world") or {}
    by = {k: world.get(k) or [0] * 16 for k in (
        "level_changes_by", "hp_most_changes_by", "fp_most_changes_by", "stamina_most_changes_by", "lock_set_by",
        "lock_fields_by", "lock_near_by", "fp_changes_by", "stamina_changes_by")}
    need(all(len(v) == 16 for v in by.values()) and sum(by["level_changes_by"]) == 1 and by["level_changes_by"][1] == 1 and
         sum(by["fp_most_changes_by"]) == 1 and by["fp_most_changes_by"][1] == 1 and
         sum(by["hp_most_changes_by"]) + sum(by["stamina_most_changes_by"]) == 0,
         "the reader on the level gained: %s" % {k: by[k] for k in ("level_changes_by", "fp_most_changes_by",
                                                                    "hp_most_changes_by", "stamina_most_changes_by")},
         failures)
    locked = by["lock_set_by"]
    need(world.get("lock_frames", 0) >= 100 and locked[13] >= 5 and locked[14] >= 5 and
         sum(locked) - locked[12] - locked[13] - locked[14] == 0 and by["lock_fields_by"][13] >= 2 and
         by["lock_near_by"] == by["lock_fields_by"] and sum(by["lock_near_by"]) >= 4,
         "the reader on the lock: frames %s set %s fields %s near %s" %
         (world.get("lock_frames"), locked, by["lock_fields_by"], by["lock_near_by"]), failures)
    need(by["stamina_changes_by"][14] >= 2 and by["fp_changes_by"][14] >= 2 and
         sum(by["stamina_changes_by"][2:13]) == 0 and sum(by["fp_changes_by"][2:13]) == 0,
         "the focus and the stamina, in the fight and in quiet: %s %s" % (by["fp_changes_by"], by["stamina_changes_by"]),
         failures)
    need(world.get("deaths_rose") == 1 and world.get("deaths_other") == 0 and world.get("hp_falls") == 1,
         "the reader on the death: %s" % {k: world.get(k) for k in ("deaths_rose", "deaths_other", "hp_falls")}, failures)
    size = os.path.getsize(report)
    need(size < 1024 * 1024, "the report: %d bytes" % size, failures)
    failures += any_line(result, "LAUNCHER", "read", report="lodestar-found.json", lint="clean")
    need(not [e for e in result.events("ELDENNET", "read") if e.get("report") in ("refused", "lost")],
         "the round could not write its report at some time", failures)
    failures += any_line(result, "ELDENNET", "connect", skipped=1, why="read_round") + no_store(result)
    failures += check_lines(("ELDENNET", "init", {"state": "ready"}), ("LAUNCHER", "end", {"kind": "clean"}))(result)
    return failures + ready_no_call(result) + en_log_is_clean(result)


case("launcher-eldennet-read-twice", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                              "--read", "--read-plan", "5", "--read-pace-s", "8"] + PACE_MS +
     game("--field-mirror", "--title-frames", "720", "--wide-sheet", "--big-tree", "30000", "--actors", "40",
          "--level-at-s", "14", "--menu-spans", "34,50,67,84", "--mount-spans", "89,107,123,140",
          "--travels", "146,164,180,197", "--lock-spans", "213,229,235,255", "--exert-spans", "242,249",
          "--die-at-s", "250", "--retitle-at-s", "272", "--retitle-for-s", "100", frames=17400),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=540,
     # The fake game's seconds of the world against the launcher's tasks. A paced task lasts 8.1 s here
     # (PACE_MS: the pace and a tenth), the same in every build, so the marks come, in the world's seconds,
     # at about 5.6, 21.7, 37.8, 54.4, 70.6, 94.8, 111.0, 127.2, 151.4, 167.5, 184.2, 200.4, 216.5, 240.8 and 256.9.
     # The scan copies a phase from 1.5 to 7.5 s after its mark, so each state changes in the middle of the time
     # between the last copy of one phase and the first of the next: the level at 14; the menu open at 34, closed
     # at 50, open at 67, closed at 84; mounted at 89, on foot at 107, mounted at 123, on foot at 140; the other
     # place at 146, the first at 164, the other at 180, the first at 197; locked on at 213, let go at 229, locked
     # on again from 235 with the focus and the stamina spent from 242 to 249; the death at 250, after the
     # fourteenth phase's last copy, and back some three seconds on, before the fifteenth mark.
     prepare=install_eldennet(None, probe=True, gal_change=read_state_gal, then=with_saves),
     check=check_read_twice,
     what="the twenty-third round: the states twice, with forty characters near. The scan by phases copies in every "
          "phase before the survey and the sheet scan; each state is told where the fake game keeps it, with few "
          "other fits; the reader tells the level gained, the lock by the near characters' handles, and the focus and "
          "the stamina spent in the fight alone")


def check_read_menus(result):
    """The menus (--read-plan 6; the twenty-fourth read-only round): thirty-two tasks and fifteen marks, with forty
    characters near. The hero gains two levels; three menus are open in turn, each with its own number where the
    game was seen to keep one; the player is mounted twice, travels and comes back, fights locked on, and dies.
    The watch of listed fields tells the menu's numbers and when they changed, the count of loading screens' rises
    and their times, and of the player's own fields counts alone. The reader tells the count and the ride state
    through the layout. The scan by phases sets each state against every other phase."""
    failures = any_line(result, "LAUNCHER", "tasks", count=32, plan=6)
    failures += any_line(result, "ELDENNET", "read", stage="plan", plan=6, known=1)
    failures += any_line(result, "ELDENNET", "read", stage="phase_scan", made=1, player=1, mark=1)
    failures += any_line(result, "ELDENNET", "read", stage="field_watch", made=1, fields=13, player=1)
    failures += any_line(result, "ELDENNET", "read", stage="gathered", word=0x15555555, mark=15)
    failures += any_line(result, "LAUNCHER", "gathered", word=0x15555555)
    failures += any_line(result, "LAUNCHER", "gathered", line=1, usable=1, report_failed=0)
    said = {}
    for e in result.events("ELDENNET", "read"):
        if e.get("stage") != "gathered":
            continue
        word = int(e.get("word", "0"))
        for mark in range(1, 16):
            verdict = (word >> (2 * (mark - 1))) & 3
            if verdict != 0:
                need(said.setdefault(mark, verdict) == verdict,
                     "the verdict on mark %d changed from %d to %d" % (mark, said.get(mark), verdict), failures)
    folder = os.path.join(result.paths["appdata"], "EldenNet", "probe")
    report = os.path.join(folder, "lodestar-found.json")
    if not os.path.exists(report):
        return failures + ["no lodestar-found.json in the probe folder"]
    code, out, _ = run_engine(result.args, result.env, ["lint", "--report", result.as_win(report)])
    need(code == 0, "lint --report lodestar-found.json: exit %s %s" % (code, out[-400:]), failures)
    with open(report) as f:
        d = json.load(f)
    need(d["report"] == "lodestar" and d["schema"] == 47,
         "the report's kind: %s %s" % (d.get("report"), d.get("schema")), failures)
    # The watch of listed fields.
    watch = d.get("field_watch") or {"watch_fields": [], "mark_ms": []}
    marks = watch.get("mark_ms") or []
    listed = {(w["target_is"], w["id"], w["offset"], w["bit_of"]): w for w in watch["watch_fields"]}
    need(len(listed) == 13 and len(marks) == 15 and watch.get("fast_passes", 0) >= 2000 and
         watch.get("slow_passes", 0) >= 200 and marks == sorted(marks),
         "the watch: %d fields, %d marks, %s fast and %s slow passes" %
         (len(listed), len(marks), watch.get("fast_passes"), watch.get("slow_passes")), failures)
    menu = listed.get(("static", 1010, 0x1C, 32)) or {}
    # The three menus: 1, 2 and 4 in turn, nothing between; each change told with its time, the first some four
    # seconds before the third mark (the fake game opens the menu at 34 s of its world, the mark comes at 38).
    times = menu.get("change_ms") or []
    need(menu.get("fast") is True and menu.get("values_told") == [0, 1, 2, 4] and
         menu.get("change_to") == [1, 0, 2, 0, 4, 0] and len(times) == 6 and times == sorted(times) and
         len(marks) == 15 and marks[2] - 6000 <= times[0] <= marks[2] - 2000 and
         15000 <= times[1] - times[0] <= 17000 and (menu.get("set_by") or [1])[0] == 0 and
         sum((menu.get("set_by") or [0] * 16)[8:]) == 0,
         "the menu's field: %s" % {k: menu.get(k) for k in ("fast", "values_told", "change_to", "change_ms",
                                                            "set_by")}, failures)
    quiet = listed.get(("static", 1010, 0xA4, 32)) or {}
    need(quiet.get("field_looks", 0) == menu.get("field_looks", -1) and quiet.get("changed_looks") == 0,
         "the menus' second field: %s looks, %s changes" % (quiet.get("field_looks"), quiet.get("changed_looks")),
         failures)
    count = listed.get(("static", 1011, 0x44, 32)) or {}
    by = count.get("changed_by") or [0] * 16
    need(count.get("values_told") == [] and count.get("change_to") == [] and count.get("rose_by_one", 0) >= 2 and
         by[11] == 1 and by[12] == 1 and sum(by[:11]) == 0 and len(count.get("change_ms") or []) >= 2,
         "the count of loading screens, watched: %s" % {k: count.get(k) for k in (
             "values_told", "change_to", "rose_by_one", "changed_by", "change_ms")}, failures)
    ride = listed.get(("player", 0, 0x790, 32)) or {}
    set_by = ride.get("set_by") or [0] * 16
    need(ride.get("fast") is False and ride.get("values_told") == [] and ride.get("change_ms") == [] and
         25 <= ride.get("set_looks", 0) <= 36 and sum(set_by[8:12]) == ride.get("set_looks") and
         ride.get("values_seen") == 2,
         "the ride's flag, watched: %s" % {k: ride.get(k) for k in ("fast", "set_looks", "set_by", "values_seen")},
         failures)
    dead = listed.get(("player", 0, 0x538, 28)) or {}
    world = d.get("world") or {}
    zero = sum(world.get("hp_zero_by") or [0])
    need(2 <= dead.get("set_looks", 0) <= 5 and abs(dead.get("set_looks", 0) - zero) <= 1 and
         (dead.get("set_by") or [0] * 16)[14] == dead.get("set_looks"),
         "the death's bit, watched: %s set, the health nothing in %s looks" % (dead.get("set_looks"), zero), failures)
    text = open(report).read()
    need("6100100" not in text and "6100200" not in text, "a place's id is written in the report", failures)
    # The reader through the layout. Two levels at once: one change of the level, and the focus's and the
    # stamina's most with it. The count of loading screens one more at each travel (the fake game's own loading
    # counts a frame at a time, at the first load and after the death: other changes, in those spans alone, where a
    # look between two of its frames may also see a rise of one, so neither span is held to the travels' count); the
    # ride state set in the mounted spans alone. The focus and the stamina below their most in the fight alone.
    spans = {k: world.get(k) or [0] * 16 for k in (
        "level_changes_by", "hp_most_changes_by", "fp_most_changes_by", "stamina_most_changes_by", "load_rose_by",
        "load_other_by", "ride_set_by", "fp_low_by", "stamina_low_by", "lock_set_by", "lock_near_by",
        "lock_fields_by")}
    need(all(len(v) == 16 for v in spans.values()) and spans["level_changes_by"][1] == 1 and
         sum(spans["level_changes_by"]) == 1 and spans["fp_most_changes_by"][1] == 1 and
         spans["stamina_most_changes_by"][1] == 1 and sum(spans["fp_most_changes_by"]) == 1 and
         sum(spans["stamina_most_changes_by"]) == 1 and sum(spans["hp_most_changes_by"]) == 0,
         "the reader on the levels gained: %s" % {k: spans[k] for k in (
             "level_changes_by", "fp_most_changes_by", "stamina_most_changes_by", "hp_most_changes_by")}, failures)
    need(world.get("load_frames", 0) >= 200 and spans["load_rose_by"][11] == 1 and spans["load_rose_by"][12] == 1 and
         sum(spans["load_rose_by"][1:14]) == 2 and sum(spans["load_other_by"][1:14]) == 0,
         "the reader on the count of loading screens: frames %s rose %s other %s" %
         (world.get("load_frames"), spans["load_rose_by"], spans["load_other_by"]), failures)
    need(world.get("ride_frames", 0) >= 200 and world.get("ride_values") == 2 and
         25 <= sum(spans["ride_set_by"]) <= 36 and sum(spans["ride_set_by"][8:12]) == sum(spans["ride_set_by"]),
         "the reader on the ride state: frames %s values %s set %s" %
         (world.get("ride_frames"), world.get("ride_values"), spans["ride_set_by"]), failures)
    need(spans["fp_low_by"][14] >= 2 and spans["stamina_low_by"][14] >= 2 and sum(spans["fp_low_by"][:14]) == 0 and
         sum(spans["stamina_low_by"][:14]) == 0,
         "the focus and the stamina below their most: %s %s" % (spans["fp_low_by"], spans["stamina_low_by"]), failures)
    need(spans["lock_set_by"][14] >= 5 and sum(spans["lock_set_by"][:13]) == 0 and
         spans["lock_near_by"] == spans["lock_fields_by"] and sum(spans["lock_near_by"]) >= 2,
         "the reader on the lock: set %s near %s" % (spans["lock_set_by"], spans["lock_near_by"]), failures)
    need(world.get("deaths_rose") == 1 and world.get("deaths_other") == 0 and world.get("hp_falls") == 1,
         "the reader on the death: %s" % {k: world.get(k) for k in ("deaths_rose", "deaths_other", "hp_falls")}, failures)
    # The scan by phases, each state against every other phase.
    scan = d.get("phase_scan") or {"patterns": [], "phase_targets": [], "phase_copies": []}
    targets = scan["phase_targets"]
    patterns = {p["phase_pattern"]: p for p in scan["patterns"]}

    def rows(word):
        out = []
        for r in (patterns.get(word) or {}).get("fit_rows", []):
            t = targets[r >> 26] if (r >> 26) < len(targets) else {}
            out.append({"target_is": t.get("target_is"), "id": t.get("id"), "offset": (r >> 9) & 0x1FFFF,
                        "bit": (r >> 4) & 31, "whole_field": bool(r & 1), "off_zero": bool(r & 4)})
        return out

    def fits(word, **want):
        return [row for row in rows(word) if all(row.get(k) == v for k, v in want.items())]
    copies = scan.get("phase_copies") or [0] * 16
    need(all(c >= 30 for c in copies[:14]) and copies[14] == 0,
         "the scan's copies by phase: %s" % copies, failures)
    # No pass was under way when a mark came, or eleven seconds after one: the fake game's passes are short.
    need(scan.get("phase_overtaken") == [0] * 16 and scan.get("phase_late") == [0] * 16,
         "the scan's passes cut short: overtaken %s late %s" % (scan.get("phase_overtaken"), scan.get("phase_late")),
         failures)
    # "A menu is open": the fake game's own state (0xC) reads one number in all three menus; the field at 0x1C
    # reads another in each, and is no fit.
    need(fits("menu_open", id=1010, offset=0xC, whole_field=True) and not fits("menu_open", id=1010, offset=0x1C) and
         patterns["menu_open"]["whole_fits"] <= 3 and
         fits("menu_open_elsewhere", target_is="static", offset=0xC, whole_field=True),
         "a menu open: %s; among the statics: %s" % (rows("menu_open")[:8], rows("menu_open_elsewhere")[:8]), failures)
    need(fits("mounted", target_is="player", offset=0x68, whole_field=True, off_zero=True) and
         fits("mounted", target_is="player", offset=0x790, whole_field=True, off_zero=True) and
         patterns["mounted"]["whole_fits"] <= 4,
         "the mount's state: %s" % rows("mounted")[:8], failures)
    need(fits("loadings", id=1011, offset=0x8, whole_field=True) and
         fits("loadings", id=1011, offset=0x44, whole_field=True) and patterns["loadings"]["whole_fits"] <= 3 and
         fits("loadings_elsewhere", target_is="static", offset=0x44, whole_field=True),
         "the count of loading screens: %s" % rows("loadings")[:8], failures)
    need(fits("locked_on", target_is="player", offset=0x60, whole_field=True, off_zero=True) and
         patterns["locked_on"]["whole_fits"] <= 6,
         "the lock: %s" % rows("locked_on")[:8], failures)
    need(patterns["place"]["tried_on"] == 0 and not rows("place"),
         "the place is tried: %s" % patterns["place"]["tried_on"], failures)
    size = os.path.getsize(report)
    need(size < 1024 * 1024, "the report: %d bytes" % size, failures)
    failures += any_line(result, "LAUNCHER", "read", report="lodestar-found.json", lint="clean")
    need(not [e for e in result.events("ELDENNET", "read") if e.get("report") in ("refused", "lost")],
         "the round could not write its report at some time", failures)
    failures += any_line(result, "ELDENNET", "connect", skipped=1, why="read_round") + no_store(result)
    failures += check_lines(("ELDENNET", "init", {"state": "ready"}), ("LAUNCHER", "end", {"kind": "clean"}))(result)
    return failures + ready_no_call(result) + en_log_is_clean(result)


case("launcher-eldennet-read-menus", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                              "--read", "--read-plan", "6", "--read-pace-s", "8"] + PACE_MS +
     game("--field-mirror", "--title-frames", "720", "--wide-sheet", "--big-tree", "30000", "--actors", "40",
          "--wide-leads", "--level-at-s", "14", "--level-both", "--menu-spans", "34,50,67,83,99,115",
          "--menu-kinds", "1,2,4", "--mount-spans", "132,148,164,181", "--travels", "186,205",
          "--lock-spans", "221,235", "--exert-spans", "227,234", "--die-at-s", "235",
          "--retitle-at-s", "256", "--retitle-for-s", "100", frames=16500),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=540,
     # A paced task lasts 8.1 s here (PACE_MS; see the states twice above), so the fifteen marks come,
     # in the fake game's seconds of the world, at about 5.6, 21.8, 38.0, 54.3, 70.5, 86.7, 102.9, 119.1, 135.4,
     # 151.6, 167.8, 192.1, 208.4, 224.6 and 240.8. A phase's last pass may begin nine seconds after its mark, so
     # each state holds ten seconds past its mark and changes before the next phase's first copy: the levels at
     # 14; the three menus open at 34, 67 and 99 and closed at 50, 83 and 115; mounted at 132, on foot at 148,
     # mounted at 164, on foot at 181; the other place at 186, the first at 205; locked on from 221, the focus and
     # the stamina spent from 227 to 234; the death at 235, after the fourteenth phase's last pass, and back some
     # three seconds on, before the fifteenth mark.
     prepare=install_eldennet(None, probe=True, gal_change=read_state_gal, then=with_saves),
     check=check_read_menus,
     what="the twenty-fourth round: three menus, two mounts, a travel and back, a fight and a death, with forty "
          "characters near. The watch of listed fields tells the menu's numbers and each change's time, the count "
          "of loading screens by its rises, and the player's own fields as counts; the reader tells the count and "
          "the ride state through the layout; the scan sets each state against every other phase")


def check_read_camera(result):
    """The camera (--read-plan 7; the twenty-fifth read-only round): twenty-eight tasks and thirteen marks, with
    forty characters near. Three menus open in turn, the player mounted twice; the camera stands still, turns once
    round, looks up and down, and follows the player's walk; one near character is a summon for a while and its
    handle stands in the roster's list; another is an invader. The reader tells the open kinds and the ride state
    through the layout; the search finds the camera's matrix and counts what it does; the near characters' types
    are counted by value; and the other search notes where the summon's handle is listed."""
    failures = any_line(result, "LAUNCHER", "tasks", count=28, plan=7)
    failures += any_line(result, "ELDENNET", "read", stage="plan", plan=7, known=1)
    failures += any_line(result, "ELDENNET", "read", stage="phase_scan", made=1, player=1, statics=0)
    failures += any_line(result, "ELDENNET", "read", stage="field_watch", made=1, fields=8)
    failures += any_line(result, "ELDENNET", "read", stage="seeks", camera=1, handles=1)
    failures += any_line(result, "ELDENNET", "read", stage="gathered", word=0x1555555, mark=13)
    failures += any_line(result, "LAUNCHER", "gathered", word=0x1555555)
    failures += any_line(result, "LAUNCHER", "gathered", line=1, usable=1, report_failed=0)
    said = {}
    for e in result.events("ELDENNET", "read"):
        if e.get("stage") != "gathered":
            continue
        word = int(e.get("word", "0"))
        for mark in range(1, 14):
            verdict = (word >> (2 * (mark - 1))) & 3
            if verdict != 0:
                need(said.setdefault(mark, verdict) == verdict,
                     "the verdict on mark %d changed from %d to %d" % (mark, said.get(mark), verdict), failures)
    folder = os.path.join(result.paths["appdata"], "EldenNet", "probe")
    report = os.path.join(folder, "lodestar-found.json")
    if not os.path.exists(report):
        return failures + ["no lodestar-found.json in the probe folder"]
    code, out, _ = run_engine(result.args, result.env, ["lint", "--report", result.as_win(report)])
    need(code == 0, "lint --report lodestar-found.json: exit %s %s" % (code, out[-400:]), failures)
    with open(report) as f:
        d = json.load(f)
    need(d["report"] == "lodestar" and d["schema"] == 47,
         "the report's kind: %s %s" % (d.get("report"), d.get("schema")), failures)
    world = d.get("world") or {}
    spans = {k: world.get(k) or [0] * 16 for k in ("open_set_by", "ride_set_by", "odd_kind_by")}
    # The reader through the layout: the open kinds something in the three menus' spans and in no span after
    # them; the ride state in the two mounts' spans; a character of another type near in the last two spans alone.
    need(world.get("open_frames", 0) >= 150 and all(spans["open_set_by"][k] >= 5 for k in (2, 3, 4)) and
         sum(spans["open_set_by"][5:]) == 0 and spans["open_set_by"][0] == 0,
         "the reader on the open kinds: frames %s set %s" % (world.get("open_frames"), spans["open_set_by"]), failures)
    need(world.get("ride_frames", 0) >= 150 and spans["ride_set_by"][5] >= 5 and spans["ride_set_by"][6] >= 5 and
         sum(spans["ride_set_by"][:4]) == 0 and sum(spans["ride_set_by"][7:]) == 0,
         "the reader on the ride state: frames %s set %s" % (world.get("ride_frames"), spans["ride_set_by"]), failures)
    need(spans["odd_kind_by"][12] >= 3 and spans["odd_kind_by"][13] >= 3 and sum(spans["odd_kind_by"][:11]) == 0,
         "the reader on a character of another type near: %s" % spans["odd_kind_by"], failures)
    # The watch, from the title screen on: the menus' number nothing there, then the three menus' own numbers.
    watch = d.get("field_watch") or {"watch_fields": [], "mark_ms": []}
    listed = {(w["target_is"], w["id"], w["offset"], w["bit_of"]): w for w in watch["watch_fields"]}
    menu = listed.get(("static", 1010, 0x1C, 32)) or {}
    need(len(listed) == 8 and menu.get("values_told") == [0, 16, 256, 80] and
         menu.get("change_to") == [16, 0, 256, 0, 80, 0] and (menu.get("field_looks_by") or [0])[0] >= 20 and
         (menu.get("set_by") or [1])[0] == 0,
         "the watch on the menus' number: %d fields, %s" % (len(listed), {k: menu.get(k) for k in (
             "values_told", "change_to", "field_looks_by", "set_by")}), failures)
    # The camera's matrix: one candidate, behind the eye rig's pointer, as rows; it looks at the player from
    # behind, turns once round to the right in the turn's span, swings up and down in the look's, and moves with
    # the player in the walk's. The field of view and the aspect just after it keep still.
    seek = d.get("camera_seek") or {"camera_candidates": []}
    rows = [c for c in seek["camera_candidates"] if not c["own"] and c["via_word"] == 0x8 and c["offset"] == 0 and
            not c["columns"] and not c["inverse"]]
    need(len(seek["camera_candidates"]) == 1 and len(rows) == 1 and seek.get("searches", 0) >= 2 and
         25 <= seek.get("seek_looks", 0) <= 40,
         "the camera's candidates: %s (searches %s, looks %s)" % (
             [(c["own"], c["via_word"], c["offset"], c["columns"]) for c in seek["camera_candidates"]],
             seek.get("searches"), seek.get("seek_looks")), failures)
    c = rows[0] if rows else {}
    by = {k: c.get(k) or [0] * 16 for k in ("seek_looks_by", "turn_plus_by", "turn_minus_by", "round_plus_by",
                                              "round_minus_by", "rose_by", "fell_by", "swung_by", "moved_by",
                                              "follows_by")}
    looks = c.get("seek_looks", 0)
    # (Looked at in the camera's four steps alone: some thirty-two seconds.)
    need(25 <= looks <= 40 and sum(by["seek_looks_by"][:7]) == 0 and sum(by["seek_looks_by"][11:]) == 0 and
         c.get("shaped") == looks and c.get("near_player") == looks and c.get("towards") == looks and
         c.get("away") == 0 and c.get("cross_plus") == looks and c.get("cross_minus") == 0 and
         c.get("up_level", 0) >= looks - 8 and c.get("still_fractions") == [0x40, 0x44] and
         c.get("still_classes") == [2, 3],
         "the camera's frame: %s" % {k: c.get(k) for k in ("seek_looks", "shaped", "near_player", "towards", "away",
                                                           "cross_plus", "cross_minus", "up_level",
                                                           "still_fractions")}, failures)
    need(by["turn_plus_by"][8] >= 4 and by["turn_minus_by"][8] == 0 and by["round_plus_by"][8] == 1 and
         sum(by["round_plus_by"]) == 1 and sum(by["round_minus_by"]) == 0 and by["turn_plus_by"][7] == 0,
         "the camera's turn: plus %s minus %s round %s" % (by["turn_plus_by"], by["turn_minus_by"], by["round_plus_by"]),
         failures)
    need(by["rose_by"][9] >= 1 and by["fell_by"][9] >= 2 and by["swung_by"][9] == 1 and sum(by["swung_by"]) == 1,
         "the camera's look up and down: rose %s fell %s swung %s" % (by["rose_by"], by["fell_by"], by["swung_by"]),
         failures)
    need(by["moved_by"][10] >= 3 and by["follows_by"][10] == by["moved_by"][10] and by["moved_by"][7] == 0 and
         by["moved_by"][9] == 0 and
         all(by["seek_looks_by"][k] >= 5 for k in (7, 8, 9, 10)),
         "the camera with the player's walk: moved %s follows %s looks %s" % (
             by["moved_by"], by["follows_by"], by["seek_looks_by"]), failures)
    # The near characters' types, by value: 5 all the run, 19 around the spirit's span, 8 around the invader's.
    handles = d.get("handle_seek") or {"handle_candidates": [], "near_kinds": []}
    kinds = {k["kind_value"]: k for k in handles["near_kinds"]}
    need(sorted(kinds) == [5, 8, 19] and kinds[5]["sightings"] >= 3000 and
         sum(kinds[19]["sightings_by"][:11]) == 0 and kinds[19]["sightings_by"][12] >= 3 and
         sum(kinds[8]["sightings_by"][:12]) == 0 and kinds[8]["sightings_by"][13] >= 3,
         "the near characters' types: %s" % {v: (k["sightings"], k["sightings_by"]) for v, k in kinds.items()}, failures)
    # Where the spirit is listed: its handle at the start of the list behind the roster's 0x48, in the spirit's
    # spans alone; and its address in the near list (behind 0x10), which lists every character near.
    listed_at = [t for t in handles["handle_candidates"] if not t["own"] and t["via_word"] == 0x48 and
                 t["offset"] == 0 and not t["holds_address"]]
    need(handles.get("seeks", 0) >= 6 and len(listed_at) == 1 and listed_at[0]["seek_hits"] >= 3 and
         sum(listed_at[0]["seek_hits_by"][:11]) == 0 and sum(listed_at[0]["seek_hits_by"][13:]) == 0 and
         any(t["via_word"] == 0x10 and t["holds_address"] for t in handles["handle_candidates"]),
         "where the spirit is listed: seeks %s, %s" % (handles.get("seeks"), [
             (t["own"], t["via_word"], t["offset"], t["holds_address"], t["seek_hits"])
             for t in handles["handle_candidates"]][:10]), failures)
    # The scan by phases, without the statics: mounted in the player's object; the summons' count in the roster.
    scan = d.get("phase_scan") or {"patterns": [], "phase_targets": [], "phase_copies": []}
    targets = scan["phase_targets"]
    patterns = {p["phase_pattern"]: p for p in scan["patterns"]}

    def fits(word, **want):
        out = []
        for r in (patterns.get(word) or {}).get("fit_rows", []):
            t = targets[r >> 26] if (r >> 26) < len(targets) else {}
            row = {"target_is": t.get("target_is"), "id": t.get("id"), "offset": (r >> 9) & 0x1FFFF,
                   "whole_field": bool(r & 1), "off_zero": bool(r & 4)}
            if all(row.get(k) == v for k, v in want.items()):
                out.append(row)
        return out
    copies = scan.get("phase_copies") or [0] * 16
    need(all(c >= 30 for c in copies[:13]) and scan.get("phase_late") == [0] * 16,
         "the scan's copies by phase: %s late %s" % (copies, scan.get("phase_late")), failures)
    need(fits("mounted", target_is="player", offset=0x68, whole_field=True, off_zero=True) and
         fits("menu_open", id=1010, offset=0xC, whole_field=True) and
         fits("summoned", id=1006, offset=0x50, whole_field=True, off_zero=True) and
         patterns["summoned"]["whole_fits"] <= 3 and patterns["place"]["tried_on"] == 0,
         "the scan's fits: mounted %s, summoned %s" % (fits("mounted")[:6], fits("summoned")[:6]), failures)
    text = open(report).read()
    need("6100100" not in text, "a place's id is written in the report", failures)
    size = os.path.getsize(report)
    need(size < 1024 * 1024, "the report: %d bytes" % size, failures)
    failures += any_line(result, "LAUNCHER", "read", report="lodestar-found.json", lint="clean")
    need(not [e for e in result.events("ELDENNET", "read") if e.get("report") in ("refused", "lost")],
         "the round could not write its report at some time", failures)
    failures += any_line(result, "ELDENNET", "connect", skipped=1, why="read_round") + no_store(result)
    failures += check_lines(("ELDENNET", "init", {"state": "ready"}), ("LAUNCHER", "end", {"kind": "clean"}))(result)
    return failures + ready_no_call(result) + en_log_is_clean(result)


case("launcher-eldennet-read-camera", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                               "--read", "--read-plan", "7", "--read-pace-s", "8"] + PACE_MS +
     game("--field-mirror", "--title-frames", "720", "--wide-sheet", "--big-tree", "30000", "--actors", "40",
          "--wide-leads", "--menu-spans", "18,34,42,58,66,82", "--menu-kinds", "16,256,80",
          "--mount-spans", "91,106,115,131", "--camera-follow", "--cam-turn", "154,159", "--cam-look", "162,167",
          "--walk-from-s", "171", "--walk-to-s", "175", "--summon-span", "181,198", "--invader-span", "196,214",
          "--retitle-at-s", "230", "--retitle-for-s", "100", frames=15000),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=540,
     # A paced task lasts 8.1 s here (PACE_MS), so the thirteen marks come, in the fake game's seconds
     # of the world, at about 5.6, 21.8, 46.2, 70.5, 94.8, 119.1, 143.5, 151.6, 159.7, 167.8, 175.9, 184.0 and
     # 200.3. The three menus are open from 18, 42 and 66 for sixteen seconds each; the player is mounted from 91
     # and from 115 for fifteen. The marks come up to a second and a half later than that from run to run (more in
     # a Debug build), so each of the camera's steps keeps clear of its span's two marks by that and more: the
     # camera turns from 154 to 159, looks up and down from 162 to 167, and the player walks from 171 to 175; the sixth character is a summon from 181 to 198 and the seventh an invader
     # from 196 to 214.
     prepare=install_eldennet(None, probe=True, gal_change=read_state_gal, then=with_saves),
     check=check_read_camera,
     what="the twenty-fifth round: three menus, two mounts, the camera's four steps, a spirit and an invader, with "
          "forty characters near. The reader tells the open kinds and the ride state through the layout; the search "
          "finds the camera's matrix and counts its turn, its look and its walk; the near characters' types are "
          "counted by value, and the spirit's handle is found in the roster's list")


def check_read_sets(result):
    """The sets (--read-plan 8; the twenty-sixth read-only round): twenty-four tasks and fifteen marks, with forty
    characters near. The camera's four steps, read through the layout; a summon for a while, counted in the
    roster; the player mounted once; two talks; an invader that stands in the roster's set of players. The reader
    tells the camera's frame and the ride state's values; the look at the set of players counts its characters
    and their types; the scan by phases copies the roster's whole object as windows and tells what the summon,
    the talks and the invader change."""
    failures = any_line(result, "LAUNCHER", "tasks", count=24, plan=8)
    failures += any_line(result, "ELDENNET", "read", stage="plan", plan=8, known=1)
    failures += any_line(result, "ELDENNET", "read", stage="phase_scan", made=1, player=1, statics=0)
    failures += any_line(result, "ELDENNET", "read", stage="field_watch", made=1, fields=8)
    failures += any_line(result, "ELDENNET", "read", stage="sets", camera=1, players=1)
    failures += any_line(result, "ELDENNET", "read", stage="gathered", word=0x15555555, mark=15)
    failures += any_line(result, "LAUNCHER", "gathered", word=0x15555555)
    failures += any_line(result, "LAUNCHER", "gathered", line=1, usable=1, report_failed=0)
    said = {}
    for e in result.events("ELDENNET", "read"):
        if e.get("stage") != "gathered":
            continue
        word = int(e.get("word", "0"))
        for mark in range(1, 16):
            verdict = (word >> (2 * (mark - 1))) & 3
            if verdict != 0:
                need(said.setdefault(mark, verdict) == verdict,
                     "the verdict on mark %d changed from %d to %d" % (mark, said.get(mark), verdict), failures)
    folder = os.path.join(result.paths["appdata"], "EldenNet", "probe")
    report = os.path.join(folder, "lodestar-found.json")
    if not os.path.exists(report):
        return failures + ["no lodestar-found.json in the probe folder"]
    code, out, _ = run_engine(result.args, result.env, ["lint", "--report", result.as_win(report)])
    need(code == 0, "lint --report lodestar-found.json: exit %s %s" % (code, out[-400:]), failures)
    with open(report) as f:
        d = json.load(f)
    need(d["report"] == "lodestar" and d["schema"] == 47,
         "the report's kind: %s %s" % (d.get("report"), d.get("schema")), failures)
    # The camera through the layout: looked at all the run long; it turns in the third span, looks up and down in
    # the fourth and follows the walk in the fifth; the field of view and the aspect keep still.
    cam = d.get("camera_read") or {}
    by = {k: cam.get(k) or [0] * 16 for k in ("seek_looks_by", "turn_plus_by", "turn_minus_by", "round_plus_by",
                                               "rose_by", "fell_by", "swung_by", "moved_by", "follows_by")}
    looks = cam.get("seek_looks", 0)
    need(looks >= 140 and cam.get("shaped") == looks and cam.get("near_player") == looks and
         cam.get("towards") == looks and cam.get("away") == 0 and cam.get("cross_plus") == looks and
         cam.get("fov_in_range") == looks and cam.get("fov_changes") == 0 and cam.get("aspect_in_range") == looks and
         cam.get("aspect_changes") == 0,
         "the camera through the layout: %s" % {k: cam.get(k) for k in (
             "seek_looks", "shaped", "near_player", "towards", "away", "cross_plus", "fov_in_range", "fov_changes",
             "aspect_in_range", "aspect_changes")}, failures)
    need(by["turn_plus_by"][3] >= 3 and by["turn_minus_by"][3] == 0 and by["round_plus_by"][3] == 1 and
         sum(by["round_plus_by"]) == 1 and by["turn_plus_by"][2] == 0 and by["rose_by"][4] >= 1 and
         by["fell_by"][4] >= 1 and by["swung_by"][4] == 1 and sum(by["swung_by"]) == 1 and by["moved_by"][5] >= 3 and
         by["follows_by"][5] == by["moved_by"][5] and by["moved_by"][2] == 0 and by["moved_by"][4] == 0,
         "the camera's steps: turn %s round %s rose %s fell %s swung %s moved %s follows %s" % (
             by["turn_plus_by"], by["round_plus_by"], by["rose_by"], by["fell_by"], by["swung_by"], by["moved_by"],
             by["follows_by"]), failures)
    # The set of players: the main player alone, and the invader with it over its span; a type of its own.
    players = d.get("player_set") or {}
    pby = {k: players.get(k) or [0] * 16 for k in ("listed_looks_by", "entries_by", "most_by", "self_by", "others_by",
                                                   "same_class_by")}
    kinds = {k["kind_value"]: k for k in players.get("set_kinds") or []}
    need(players.get("listed_looks", 0) >= 140 and all(pby["most_by"][k] == 1 for k in range(1, 13)) and
         pby["most_by"][14] == 2 and pby["others_by"][14] >= 5 and sum(pby["others_by"][:13]) == 0 and
         pby["self_by"][14] == pby["listed_looks_by"][14] and sum(pby["same_class_by"]) == 0 and
         sorted(kinds) == [8] and kinds[8]["sightings_by"][14] >= 5 and players.get("set_places") == [0, 16],
         "the set of players: looks %s most %s others %s self %s kinds %s places %s" % (
             players.get("listed_looks"), pby["most_by"], pby["others_by"], pby["self_by"],
             {v: k["sightings_by"] for v, k in kinds.items()}, players.get("set_places")), failures)
    # The reader: the ride state's two values, the mounted one in the mount's spans alone; the open kinds something
    # in the talks' spans.
    world = d.get("world") or {}
    rides = {k["kind_value"]: k for k in d.get("ride_states") or []}
    need(sorted(rides) == [0, 3] and sum(rides[3]["sightings_by"][:10]) == 0 and rides[3]["sightings_by"][11] >= 5 and
         sum(rides[3]["sightings_by"][12:]) == 0 and (world.get("ride_set_by") or [0] * 16)[11] >= 5,
         "the ride state's values: %s" % {v: k["sightings_by"] for v, k in rides.items()}, failures)
    opened = world.get("open_set_by") or [0] * 16
    need(opened[12] >= 8 and opened[13] >= 8 and sum(opened[:11]) == 0,
         "the reader on the open kinds through the talks: %s" % opened, failures)
    # The scan by phases: the roster's whole object as windows, copied once in each of eight phases; the summon's
    # count, the players' count with the invader, and the talk's number and id in the menu desk.
    scan = d.get("phase_scan") or {"patterns": [], "phase_targets": [], "phase_copies": [], "phase_once": []}
    targets = scan["phase_targets"]
    patterns = {p["phase_pattern"]: p for p in scan["patterns"]}

    def fits(word, **want):
        out = []
        for r in (patterns.get(word) or {}).get("fit_rows", []):
            t = targets[r >> 26] if (r >> 26) < len(targets) else {}
            row = {"target_is": t.get("target_is"), "id": t.get("id"), "window_at": t.get("window_at"),
                   "group": t.get("group"), "offset": (r >> 9) & 0x1FFFF, "whole_field": bool(r & 1),
                   "off_zero": bool(r & 4)}
            if all(row.get(k) == v for k, v in want.items()):
                out.append(row)
        return out
    copies = scan.get("phase_copies") or [0] * 16
    once = scan.get("phase_once") or [0] * 16
    far = [0, 1, 6, 8, 10, 11, 12, 13]
    need(all(c >= 30 for c in copies[:14]) and all(once[k] >= 1 for k in far) and
         all(once[k] == 0 for k in range(15) if k not in far) and scan.get("phase_late") == [0] * 16,
         "the scan's copies by phase: %s once %s late %s" % (copies, once, scan.get("phase_late")), failures)
    # (The fake game's roster is a small object: its later windows hold whatever lies after it, and are not asked
    # about. In the roster's own bytes one field fits each.)
    need(fits("summoned", id=1006, group=4, window_at=0, offset=0x50, whole_field=True, off_zero=True) and
         len([r for r in fits("summoned", window_at=0, whole_field=True) if r["offset"] < 0x58]) == 1,
         "the summon in the roster: %s" % fits("summoned", window_at=0)[:6], failures)
    need(fits("invaded", id=1006, group=4, window_at=0, offset=0x38, whole_field=True) and
         len([r for r in fits("invaded", window_at=0, whole_field=True) if r["offset"] < 0x58]) == 1,
         "the invader in the roster: %s" % fits("invaded", window_at=0)[:6], failures)
    need(fits("talking", id=1010, offset=0x1C, whole_field=True, off_zero=True) and
         fits("talking", id=1010, offset=0x30, whole_field=True, off_zero=True) and
         patterns["talking"]["whole_fits"] <= 4,
         "the talk in the menu desk: %s" % fits("talking")[:6], failures)
    need(fits("mounted", target_is="player", offset=0x68, whole_field=True, off_zero=True),
         "the mount's state: %s" % fits("mounted")[:6], failures)
    text = open(report).read()
    # (As a number of its own: a time or a count may hold the same digits among others.)
    need(re.search(r"(?<![0-9])4242(?![0-9])", text) is None, "the talk's id is written in the report", failures)
    size = os.path.getsize(report)
    need(size < 1024 * 1024, "the report: %d bytes" % size, failures)
    failures += any_line(result, "LAUNCHER", "read", report="lodestar-found.json", lint="clean")
    need(not [e for e in result.events("ELDENNET", "read") if e.get("report") in ("refused", "lost")],
         "the round could not write its report at some time", failures)
    failures += any_line(result, "ELDENNET", "connect", skipped=1, why="read_round") + no_store(result)
    failures += check_lines(("ELDENNET", "init", {"state": "ready"}), ("LAUNCHER", "end", {"kind": "clean"}))(result)
    return failures + ready_no_call(result) + en_log_is_clean(result)


case("launcher-eldennet-read-sets", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                             "--read", "--read-plan", "8", "--read-pace-s", "8"] + PACE_MS +
     game("--field-mirror", "--title-frames", "720", "--wide-sheet", "--big-tree", "30000", "--actors", "40",
          "--wide-leads", "--camera-follow", "--cam-turn", "32,37", "--cam-look", "41,45",
          "--walk-from-s", "49", "--walk-to-s", "53", "--summon-span", "58,75", "--mount-spans", "91,106",
          "--talk-spans", "115,131,139,155", "--invader-span", "164,182",
          "--retitle-at-s", "196", "--retitle-for-s", "100", frames=13000),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=540,
     # A paced task lasts 8.1 s here (PACE_MS), so the fifteen marks come, in the fake game's seconds
     # of the world, at about 5.6, 21.8, 29.9, 38.0, 46.2, 54.3, 62.4, 70.5, 78.6, 86.7, 94.8, 119.1, 143.5, 167.8
     # and 175.9, and up to a second and a half later. The camera turns from 32 to 37, looks up and down from 41
     # to 45, and the player walks from 49 to 53: each well inside its span. The sixth character is a summon from
     # 58 to 75 (through the seventh phase's copies, gone before the ninth's); the player is mounted from 91 to
     # 106; the talks run from 115 to 131 and from 139 to 155; the seventh character is an invader, and stands in
     # the set of players, from 164 to 182.
     prepare=install_eldennet(None, probe=True, gal_change=read_state_gal, then=with_saves),
     check=check_read_sets,
     what="the twenty-sixth round: the camera read through the layout over its four steps, a summon and an invader "
          "told by the roster's whole object copied as windows, the set of players looked at, two talks, with "
          "forty characters near")


def read_talk_gal(gal):
    """The talk's gal/: the read round's, with a table of names for the bits of the menus' open kinds, as the game's
    layout has one. The fake game's bit for a spoken line is another than the game's: the round is to take it from
    the table."""
    read_state_gal(gal)
    layout = os.path.join(gal, "layouts", "fakegame.toml")
    with open(layout) as f:
        text = f.read()
    kinds = 'open_kinds = { off = 0x1C, ty = "u32", group = "ui" }'
    assert kinds in text, "the layout's open_kinds was not found"
    text = text.replace(kinds, kinds.replace(' }', ', bits = "open_kinds" }'))
    with open(layout, "w") as f:
        f.write(text + '\n[bits.open_kinds.values]\n64 = "talk"\n512 = "subtitle"\n')


def check_read_talk(result):
    """The talk (--read-plan 9; the twenty-seventh read-only round): twenty-five tasks and twelve marks, with forty
    characters near. Three talks, the first and the third with one NPC and the second with another, the third with
    no text on screen; a summon for a while, listed behind a word of the roster; an invader. The talk's watch tells
    the number at the talk's place, matches it with a near character's entity id, and finds where the line's text
    lies and how long it is; the look at the roster's other lists finds the summon and the invader, and tells two
    words by their values; the scan by phases sets each state against the stands at its own spot."""
    failures = any_line(result, "LAUNCHER", "tasks", count=25, plan=9)
    failures += any_line(result, "ELDENNET", "read", stage="plan", plan=9, known=1)
    failures += any_line(result, "ELDENNET", "read", stage="phase_scan", made=1, player=1, statics=0)
    failures += any_line(result, "ELDENNET", "read", stage="field_watch", made=1, fields=9)
    failures += any_line(result, "ELDENNET", "read", stage="talk", made=1, line_bit=1)
    failures += any_line(result, "ELDENNET", "read", stage="sets", camera=1, players=1, lists=1, talk=1)
    failures += any_line(result, "ELDENNET", "read", stage="gathered", word=0x555555, mark=12)
    need(not [e for e in result.events("ELDENNET", "read") if e.get("stage") == "voice"],
         "the voice's parts were made in the talk's plan", failures)
    failures += any_line(result, "LAUNCHER", "gathered", word=0x555555)
    failures += any_line(result, "LAUNCHER", "gathered", line=1, usable=1, report_failed=0)
    said = {}
    for e in result.events("ELDENNET", "read"):
        if e.get("stage") != "gathered":
            continue
        word = int(e.get("word", "0"))
        for mark in range(1, 13):
            verdict = (word >> (2 * (mark - 1))) & 3
            if verdict != 0:
                need(said.setdefault(mark, verdict) == verdict,
                     "the verdict on mark %d changed from %d to %d" % (mark, said.get(mark), verdict), failures)
    folder = os.path.join(result.paths["appdata"], "EldenNet", "probe")
    report = os.path.join(folder, "lodestar-found.json")
    if not os.path.exists(report):
        return failures + ["no lodestar-found.json in the probe folder"]
    code, out, _ = run_engine(result.args, result.env, ["lint", "--report", result.as_win(report)])
    need(code == 0, "lint --report lodestar-found.json: exit %s %s" % (code, out[-400:]), failures)
    with open(report) as f:
        d = json.load(f)
    need(d["report"] == "lodestar" and d["schema"] == 47,
         "the report's kind: %s %s" % (d.get("report"), d.get("schema")), failures)
    zero = [0] * 16
    # The talk's number: two values, entity ids of near characters; the first in the first talk and the third,
    # the second in the second talk; nothing between the talks.
    talk = d.get("talk") or {}
    tby = {k: talk.get(k) or zero for k in ("talk_looks_by", "subtitle_by", "number_by", "near_known_by",
                                             "as_handle_by", "as_handle_half_by", "as_entity_by", "as_param_by",
                                             "text_searches_by")}
    numbers = talk.get("talk_numbers") or []
    need(len(numbers) == 2 and all(20000 < n["kind_value"] < 20100 for n in numbers) and
         numbers[0]["kind_value"] != numbers[1]["kind_value"] and talk.get("numbers_more") == 0,
         "the talk's numbers: %s" % [(n["kind_value"], n["sightings_by"]) for n in numbers], failures)
    if len(numbers) == 2:
        a, b = numbers[0]["sightings_by"], numbers[1]["sightings_by"]
        need(a[2] >= 30 and a[6] >= 30 and sum(a[3:5]) == 0 and b[4] >= 30 and b[2] == 0 and b[6] == 0 and
             sum(a[7:]) + sum(b[7:]) == 0 and a[0] + b[0] == 0,
             "the talk's numbers by span: %s, %s" % (a, b), failures)
    need(all(tby["as_entity_by"][k] == tby["near_known_by"][k] and tby["near_known_by"][k] >= 20 for k in (2, 4, 6)) and
         sum(tby["as_param_by"]) == 0 and sum(tby["as_handle_by"]) == 0 and sum(tby["as_handle_half_by"]) == 0,
         "the number against the near characters' ids: known %s entity %s param %s handle %s" % (
             tby["near_known_by"], tby["as_entity_by"], tby["as_param_by"], tby["as_handle_by"]), failures)
    # The line's bit, by the layout's own name for it: in the three talks' spans and never outside a talk; the
    # search for the text ran only then.
    need(tby["subtitle_by"][2] >= 25 and tby["subtitle_by"][4] >= 25 and tby["subtitle_by"][6] >= 25 and
         tby["subtitle_by"][0] == 0 and sum(tby["subtitle_by"][7:]) == 0 and tby["text_searches_by"][2] >= 4 and
         tby["text_searches_by"][4] >= 4 and tby["text_searches_by"][6] >= 4 and tby["text_searches_by"][0] == 0 and
         sum(tby["text_searches_by"][7:]) == 0 and sum(talk.get("text_searches_marked_by") or [1]) == 0 and
         talk.get("long_reads") == 0 and talk.get("objects_copied", 0) >= 1 and talk.get("deep_objects", 0) >= 1,
         "the line's bit %s and the searches %s (objects %s, deep %s)" % (
             tby["subtitle_by"], tby["text_searches_by"], talk.get("objects_copied"), talk.get("deep_objects")), failures)
    # The line's place: behind the pane's pointer, four lengths over the two talks with text, nothing in the third.
    need(talk.get("text_searches_held") == 0 and sum(talk.get("text_searches_held_by") or [1]) == 0,
         "the searches held back before the name's length was known: %s" % talk.get("text_searches_held"), failures)
    places = talk.get("text_places") or []
    spoken = [t for t in places if t["depth"] == 2 and t["via_word"] == 0xA0 and t["inner"] == 0x20 and t["offset"] == 0]
    need(len(spoken) == 1 and places and places[0] is spoken[0] and
         set(spoken[0]["lengths"]) >= {28, 27, 25, 16} and len(spoken[0]["lengths"]) <= 6 and
         spoken[0]["length_changes"] >= 3 and spoken[0]["sightings_by"][2] >= 3 and
         spoken[0]["sightings_by"][4] >= 3 and spoken[0]["sightings_by"][5] == 0 and
         spoken[0]["sightings_by"][6] == 0 and spoken[0]["length_by"][2] == 27 and spoken[0]["length_by"][4] == 16,
         "the line's place: %s" % (spoken or places[:3]), failures)
    label = [t for t in places if t["depth"] == 1 and t["via_word"] == 0xA0 and t["offset"] == 0x40]
    need(len(label) == 1 and label[0]["lengths"] == [] and sum(label[0]["length_by"]) == 0 and
         label[0]["length_changes"] == 0 and label[0]["sightings_by"][6] >= 4,
         "the pane's label: %s" % label, failures)
    # The roster's other lists: the list behind 0x58 holds the summon over its span and the invader over its own;
    # the main player's own word leads straight to a character; the two words by their values.
    lists = d.get("lists_seek") or {}
    by_word = {t["word"]: t for t in lists.get("other_lists") or []}
    held = by_word.get(0x58) or {}
    kinds = {k["kind_value"]: k["sightings_by"] for k in held.get("list_kinds") or []}
    need(lists.get("passes", 0) >= 60 and lists.get("absent") == 0 and sorted(kinds) == [8, 19] and
         kinds[19][8] >= 3 and sum(kinds[19][:7]) + sum(kinds[19][9:]) == 0 and
         kinds[8][11] >= 2 and sum(kinds[8][:10]) == 0 and held.get("list_places") == [0, 16] and
         sum(held.get("self_by") or zero) == 0 and sum(held.get("direct_by") or zero) == 0,
         "the list behind 0x58: kinds %s places %s" % (kinds, held.get("list_places")), failures)
    own = by_word.get(0x40) or {}
    need(own and own.get("direct_by") == own.get("listed_looks_by") and sum(own.get("entries_by") or zero) == 0 and
         (own.get("direct_by") or zero)[8] >= 3,
         "the main player's own word: %s" % own, failures)
    values = {v["word"]: {k["kind_value"]: k["sightings_by"] for k in v["value_kinds"]}
              for v in lists.get("word_values") or []}
    va, vb = values.get(0x100) or {}, values.get(0x118) or {}
    need(sorted(va) == [2, 64] and sorted(vb) == [4, 5] and va[2][8] >= 3 and vb[5][8] >= 3 and
         sum(va[2][:7]) + sum(va[2][9:]) == 0 and va[64][6] >= 2 and va[64][9] >= 2 and vb[4][9] >= 2,
         "the two words by their values: %s" % values, failures)
    # The reader: the camera's counts by span beside the totals; the near characters' types by value.
    cam = d.get("camera_read") or {}
    need(cam.get("seek_looks", 0) >= 140 and sum(cam.get("shaped_by") or zero) == cam.get("shaped") and
         sum(cam.get("near_player_by") or zero) == cam.get("near_player") and
         sum(cam.get("towards_by") or zero) == cam.get("towards") and sum(cam.get("fov_changes_by") or [1]) == 0,
         "the camera's counts by span: %s" % {k: cam.get(k) for k in (
             "seek_looks", "shaped", "shaped_by", "near_player_by", "towards_by", "fov_changes_by")}, failures)
    near = {k["kind_value"]: k["sightings_by"] for k in d.get("near_kinds") or []}
    need(sorted(near) == [5, 8, 19] and near[19][8] >= 2 and near[8][11] >= 1 and "handle_seek" not in d,
         "the near characters' types: %s" % near, failures)
    # The scan by phases: the named objects and the player in every phase; the roster's whole object as windows
    # from the spirit's spot on; each state against the stands at its own spot.
    scan = d.get("phase_scan") or {"patterns": [], "phase_targets": [], "phase_copies": [], "phase_once": []}
    targets = scan["phase_targets"]
    patterns = {p["phase_pattern"]: p for p in scan["patterns"]}

    def fits(word, **want):
        out = []
        for r in (patterns.get(word) or {}).get("fit_rows", []):
            t = targets[r >> 26] if (r >> 26) < len(targets) else {}
            row = {"target_is": t.get("target_is"), "id": t.get("id"), "window_at": t.get("window_at"),
                   "group": t.get("group"), "offset": (r >> 9) & 0x1FFFF, "whole_field": bool(r & 1),
                   "off_zero": bool(r & 4)}
            if all(row.get(k) == v for k, v in want.items()):
                out.append(row)
        return out
    copies = scan.get("phase_copies") or zero
    once = scan.get("phase_once") or zero
    far = [6, 7, 8, 9, 10]
    need(all(c >= 30 for c in copies[:11]) and all(once[k] >= 1 for k in far) and
         all(once[k] == 0 for k in range(16) if k not in far) and scan.get("phase_late") == zero,
         "the scan's copies by phase: %s once %s late %s" % (copies, once, scan.get("phase_late")), failures)
    need(all(fits("summoned", id=1006, group=4, window_at=0, offset=o, whole_field=True) for o in (0x50, 0x100, 0x118)),
         "the summon in the roster: %s" % fits("summoned", window_at=0)[:8], failures)
    need(fits("invaded", id=1006, group=4, window_at=0, offset=0x38, whole_field=True),
         "the invader in the roster: %s" % fits("invaded", window_at=0)[:8], failures)
    need(fits("talking", id=1010, offset=0x30, whole_field=True, off_zero=True) and fits("talking", id=1010, offset=0x1C),
         "the talk in the menu desk: %s" % fits("talking")[:8], failures)
    first = fits("talking_to_first", id=1010)
    need([r for r in first if r["offset"] == 0x90 and r["whole_field"]] and all(r["whole_field"] for r in first),
         "who is spoken to, in the menu desk: %s" % first[:8], failures)
    text = open(report).read()
    # (As a number of its own: a time or a count may hold the same digits among others.)
    need(re.search(r"(?<![0-9])4242(?![0-9])", text) is None, "the talk's id is written in the report", failures)
    # No word of the fake game's spoken lines, of its label or of its player's name: in the report, in the table,
    # or in anything the launcher, the DLL or the fake game's status said.
    said = text + "\n".join(result.lines)
    table = os.path.join(os.path.dirname(report), "lodestar-table.toml")
    if os.path.exists(table):
        said += open(table).read()
    for word in ("keeps well", "tonight", "excuses", "is it not", "stairs", "Wanderer"):
        need(word.lower() not in said.lower(), "a word of the game's text is written: %s" % word, failures)
    size = os.path.getsize(report)
    need(size < 1024 * 1024, "the report: %d bytes" % size, failures)
    failures += any_line(result, "LAUNCHER", "read", report="lodestar-found.json", lint="clean")
    need(not [e for e in result.events("ELDENNET", "read") if e.get("report") in ("refused", "lost")],
         "the round could not write its report at some time", failures)
    failures += any_line(result, "ELDENNET", "connect", skipped=1, why="read_round") + no_store(result)
    failures += check_lines(("ELDENNET", "init", {"state": "ready"}), ("LAUNCHER", "end", {"kind": "clean"}))(result)
    return failures + ready_no_call(result) + en_log_is_clean(result)


case("launcher-eldennet-read-talk", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                             "--read", "--read-plan", "9", "--read-pace-s", "8"] + PACE_MS +
     game("--field-mirror", "--title-frames", "720", "--wide-sheet", "--big-tree", "30000", "--actors", "40",
          "--wide-leads", "--camera-follow", "--talk-spans", "19,36,51,68,83,100", "--talk-lines", "--talk-mute", "3",
          "--far-lists", "--summon-span", "124,140", "--invader-span", "173,194",
          "--retitle-at-s", "204", "--retitle-for-s", "100", frames=13500),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=560,
     # A paced task lasts 8.1 s here (PACE_MS), so the twelve marks come, in the fake game's seconds of
     # the world, at about 5.6, 21.8, 38.0, 54.2, 70.4, 86.6, 110.9, 127.1, 143.3, 159.5, 175.7 and 183.8, and up to
     # a second and a half later. The talks run from 19 to 36, from 51 to 68 and from 83 to 100, a line spoken up
     # to two seconds before each one's end: each is on at its mark and through its phase's copies, and over
     # before the stand after it is copied. The sixth character is a summon from 124 to 140 (not yet at the sixth
     # phase's copies, through the seventh's, gone before the eighth's); the seventh is an invader from 173 to 194
     # (after the ninth phase's copies).
     prepare=install_eldennet(None, probe=True, gal_change=read_talk_gal, then=with_saves),
     check=check_read_talk,
     what="the twenty-seventh round: three talks with two NPCs, the talk's number told and matched with a near "
          "character's id, the spoken line's place and length found with no word of it kept, a summon and an "
          "invader found in the roster's other lists, each state set against the stands at its own spot")


def read_voice_gal(gal):
    """The voice's gal/: the talk's, with the hold's bit named beside the subtitle's, the subtitle's state placed in
    the menus' object, and the list of the summoned bound as the game's layout binds it, all at the fake game's own
    places (other ones than the game's: the round is to take them from the layout)."""
    read_talk_gal(gal)
    layout = os.path.join(gal, "layouts", "fakegame.toml")
    with open(layout) as f:
        text = f.read()

    def change(old, new):
        assert text.count(old) == 1, "the layout's %r was not found once" % old[:40]
        return text.replace(old, new)
    text = change('512 = "subtitle"\n', '512 = "subtitle"\n2048 = "held"\n')
    kinds = 'open_kinds = { off = 0x1C, ty = "u32", group = "ui", bits = "open_kinds" }'
    text = change(kinds, kinds + ', subtitle_talk = { off = 0x94, ty = "u8", group = "ui" }, '
                  'subtitle_event = { off = 0x95, ty = "u8", group = "ui" }')
    text = change('singleton = "MenuDesk"\ncopy_size = 0x20\n', 'singleton = "MenuDesk"\ncopy_size = 0x100\n')
    main = 'main_player = { off = 0x40, ty = "ptr", group = "world" }\n'
    text = change(main, main + 'summon_list = { off = 0x58, ty = "ptr", far = true, group = "world" }\n'
                  'summon_groups = { off = 0x100, ty = "u32", far = true, group = "world" }\n'
                  'summon_count = { off = 0x118, ty = "u32", far = true, group = "world" }\n')
    with open(layout, "w") as f:
        f.write(text + '\n[class.summons]\ncopy_size = 0x40\nstatus = "lead"\n[class.summons.fields]\n'
                'head = { off = 0x0, ty = "ptr", group = "world" }\n'
                'slots = { off = 0x10, ty = "array", elem = "summon_slot", len = 3, stride = 0x10, group = "world" }\n'
                '\n[class.summon_slot]\nstride = 0x10\n[class.summon_slot.fields]\n'
                'chr = { off = 0x0, ty = "ptr", group = "world" }\n')


VOICE_LONG = 159  # the fake game's long line, in characters (world.cpp)


def check_read_voice(result, plan=10):
    """The voice (--read-plan 10; the twenty-eighth read-only round): twenty-five tasks and fifteen marks, with forty
    characters near. Five talks, each between the tester's two marks: with one NPC, with another, with the first
    again, and then one with each with the subtitles off. The follow sorts its looks by the subtitle's state and by
    the marks: it finds the bit that stands while a line is spoken and counts it through the talks without
    subtitles, and finds who is spoken to as a near character's id. The talk's watch searches for text through the
    talks without subtitles too, and reads a text that ran past its copy once more. Then two spirits, read through
    the layout by EldenNet's reader. No survey, no scan by phases, no sheet scan."""
    failures = any_line(result, "LAUNCHER", "tasks", count=25, plan=plan)
    failures += any_line(result, "ELDENNET", "read", stage="plan", plan=plan, known=1)
    failures += any_line(result, "ELDENNET", "read", stage="field_watch", made=1, fields=3, player=0)
    failures += any_line(result, "ELDENNET", "read", stage="voice", talk=1, subtitle_bit=1, held_bit=1, follow=1)
    failures += any_line(result, "ELDENNET", "read", stage="gathered", word=0x15555555, mark=15)
    failures += any_line(result, "LAUNCHER", "gathered", word=0x15555555)
    failures += any_line(result, "LAUNCHER", "gathered", line=1, usable=1, report_failed=0)
    stages = {e.get("stage") for e in result.events("ELDENNET", "read")}
    need(not stages & {"phase_scan", "sets", "talk", "survey", "sheet", "seeks", "stay_ways"},
         "parts of other plans were made: %s" % sorted(stages), failures)
    said = {}
    for e in result.events("ELDENNET", "read"):
        if e.get("stage") != "gathered":
            continue
        word = int(e.get("word", "0"))
        for mark in range(1, 16):
            verdict = (word >> (2 * (mark - 1))) & 3
            if verdict != 0:
                need(said.setdefault(mark, verdict) == verdict,
                     "the verdict on mark %d changed from %d to %d" % (mark, said.get(mark), verdict), failures)
    folder = os.path.join(result.paths["appdata"], "EldenNet", "probe")
    report = os.path.join(folder, "lodestar-found.json")
    if not os.path.exists(report):
        return failures + ["no lodestar-found.json in the probe folder"]
    code, out, _ = run_engine(result.args, result.env, ["lint", "--report", result.as_win(report)])
    need(code == 0, "lint --report lodestar-found.json: exit %s %s" % (code, out[-400:]), failures)
    with open(report) as f:
        d = json.load(f)
    need(d["report"] == "lodestar" and d["schema"] == 47,
         "the report's kind: %s %s" % (d.get("report"), d.get("schema")), failures)
    need(not [k for k in ("phase_scan", "survey", "sheet", "lists_seek", "player_set", "camera_read", "ride_states")
              if k in d], "the report holds parts of other plans: %s" % sorted(d), failures)
    cost = d.get("cost") or {}
    need(cost.get("reader_busy_ms", 0) > 0 and cost.get("session_s", 0) >= 150, "the round's cost: %s" % cost, failures)
    zero = [0] * 16
    talks, stands, muted = (2, 4, 6, 8, 10), (3, 5, 7, 9, 11), (8, 10)
    # The talk's watch: the subtitle's bit in the three talks with subtitles and never in the two without; a search
    # for text in every talk, in the two without by the tester's marks alone.
    talk = d.get("talk") or {}
    tby = {k: talk.get(k) or zero for k in ("talk_looks_by", "subtitle_by", "text_searches_by",
                                             "text_searches_marked_by")}
    need(all(tby["subtitle_by"][k] >= 12 for k in (2, 4, 6)) and sum(tby["subtitle_by"][7:]) == 0 and
         tby["subtitle_by"][0] == 0, "the subtitle's bit by span: %s" % tby["subtitle_by"], failures)
    need(all(tby["text_searches_by"][k] >= 2 for k in talks) and
         all(tby["text_searches_marked_by"][k] >= 2 for k in muted) and
         sum(tby["text_searches_marked_by"][:8]) == 0 and sum(tby["text_searches_by"][11:]) == 0 and
         tby["text_searches_by"][0] == 0 and talk.get("text_searches_held") == 0,
         "the searches by span: %s, by the marks alone %s" % (tby["text_searches_by"], tby["text_searches_marked_by"]),
         failures)
    # The line's place, with the long line's length by the longer read; the words as spoken, behind the pane's second
    # pointer, in the talks without subtitles too.
    places = talk.get("text_places") or []

    def place(inner):
        found = [t for t in places if t["depth"] == 2 and t["via_word"] == 0xA0 and t["inner"] == inner and
                 t["offset"] == 0]
        return found[0] if len(found) == 1 else None
    shown, voiced = place(0x20), place(0x28)
    need(shown is not None and set(shown["lengths"]) >= {28, 27, VOICE_LONG} and shown["long_reads"] >= 1 and
         shown["long_cut"] == 0 and sum(shown["sightings_by"][7:]) == 0 and
         128 not in shown["lengths"] and shown["to_end"] >= 1,
         "the line's place: %s" % (shown or places[:3]), failures)
    need(voiced is not None and set(voiced["lengths"]) >= {28, 27, VOICE_LONG} and
         voiced["sightings_by"][8] >= 2 and voiced["sightings_by"][10] >= 2 and voiced["long_reads"] >= 1,
         "the words as spoken: %s" % (voiced or places[:3]), failures)
    need(talk.get("long_reads", 0) >= 2 and talk.get("long_cut") == 0 and talk.get("long_more") == 0,
         "the longer reads: %s cut %s more %s" % (talk.get("long_reads"), talk.get("long_cut"), talk.get("long_more")),
         failures)
    # The follow: its looks in every span from the first to the last stand; each talk's looks marked, each stand's
    # quiet ones; the subtitle's sides only before the first talk without subtitles.
    follow = d.get("follow") or {}
    fby = {k: follow.get(k) or zero for k in ("follow_looks_by", "subtitle_by", "talk_sign_by", "marked_by", "quiet_by")}
    need(follow.get("follow_looks", 0) >= 220 and all(fby["follow_looks_by"][k] >= 10 for k in range(1, 12)) and
         sum(fby["follow_looks_by"][12:]) == 0 and fby["follow_looks_by"][0] == 0 and
         follow.get("mixed", 99) <= 12 and follow.get("absent") == 0,
         "the follow's looks: %s mixed %s absent %s" % (fby["follow_looks_by"], follow.get("mixed"),
                                                         follow.get("absent")), failures)
    need(all(fby["marked_by"][k] >= 8 for k in talks) and sum(fby["marked_by"][k] for k in range(16) if k not in talks) == 0
         and all(fby["quiet_by"][k] >= 8 for k in stands) and sum(fby["quiet_by"][k] for k in talks) == 0 and
         sum(fby["subtitle_by"][8:]) == 0 and fby["subtitle_by"][2] >= 8 and
         all(fby["talk_sign_by"][k] >= 8 for k in talks),
         "the follow's sides: %s" % fby, failures)
    targets = follow.get("follow_targets") or []
    patterns = {p["follow_pattern"]: p for p in follow.get("follow_patterns") or []}

    def fits(word, **want):
        out = []
        for r in (patterns.get(word) or {}).get("fit_rows", []):
            t = targets[r >> 26] if (r >> 26) < len(targets) else {}
            row = {"target_is": t.get("target_is"), "id": t.get("id"), "offset": (r >> 9) & 0x1FFFF,
                   "bit": (r >> 4) & 31, "whole_field": bool(r & 1), "later": bool(r & 8)}
            if all(row.get(k) == v for k, v in want.items()):
                out.append(row)
        return out
    need(fits("subtitle", id=1010, offset=0x1C, bit=9, whole_field=False) and
         fits("subtitle", id=1010, offset=0x98, whole_field=True) and not fits("subtitle", id=1010, offset=0x90),
         "what goes with the subtitle, in the menu desk: %s" % fits("subtitle", id=1010)[:8], failures)
    need(fits("talk_sign", id=1010, offset=0x30, whole_field=True) and fits("marked", id=1010, offset=0x30),
         "what goes with the talk, in the menu desk: sign %s marked %s" % (
             fits("talk_sign", id=1010)[:8], fits("marked", id=1010)[:8]), failures)
    # Who is spoken to: the desk's number as a near character's entity id, the player's as half a handle, each with
    # the two talks without subtitles agreeing.
    partner = fits("partner")
    need([r for r in partner if r["id"] == 1010 and r["offset"] == 0x90 and r["bit"] == 2 and r["later"]] and
         [r for r in partner if r["target_is"] == "player" and r["offset"] == 0x7A0 and r["bit"] == 1 and r["later"]] and
         len(partner) <= 6 and follow.get("near_kept", 0) >= 4,
         "who is spoken to: %s (near kept %s)" % (partner[:8], follow.get("near_kept")), failures)
    # What went with the subtitle, counted through the talks without: the bit that stands while a line is spoken was
    # on in both; the subtitle's own bit never.
    cands = follow.get("follow_candidates") or []

    def cand(offset, bit):
        found = [c for c in cands if c["target"] < len(targets) and targets[c["target"]].get("id") == 1010 and
                 c["offset"] == offset and c["bit_of"] == bit]
        return found[0] if found else None
    spoken, own = cand(0x98, 32), cand(0x1C, 9)
    need(follow.get("learned") is True and spoken is not None and own is not None and
         all(spoken["on_by"][k] >= 6 for k in muted) and all(own["on_by"][k] == 0 and own["off_by"][k] >= 10 for k in muted)
         and follow.get("candidates_more") == 0,
         "the candidates through the talks without subtitles: spoken %s, the subtitle's bit %s (%d in all)" % (
             spoken, own, len(cands)), failures)
    # The summoned through the layout: the list in every look once the reader has it, a character at its start,
    # two in its slots over the summon's span and none after, the two counts by their values, the types.
    summons = d.get("summons") or {}
    sby = {k: summons.get(k) or zero for k in ("frames_by", "list_by", "head_by", "slots_by", "most_by", "not_chr_by",
                                                "refused_by", "near_by", "far_by")}
    # (Before the first mark and after the last the fake game is not in its world for a while: left out.)
    need(summons.get("frames", 0) >= 150 and sby["list_by"] == sby["frames_by"] and
         sby["head_by"][1:15] == sby["frames_by"][1:15] and
         sby["slots_by"][13] >= 8 and sby["most_by"][13] == 2 and sby["slots_by"][14] == 0 and sby["frames_by"][14] >= 5 and
         sum(sby["slots_by"][:12]) == 0 and sum(sby["not_chr_by"][:15]) == 0 and sum(sby["refused_by"]) == 0 and
         sby["near_by"][13] + sby["far_by"][13] >= 2 * sby["slots_by"][13] and "head_at_player_by" not in summons,
         "the summoned by span: %s" % sby, failures)
    groups = {k["kind_value"]: k["sightings_by"] for k in summons.get("summon_groups") or []}
    counts = {k["kind_value"]: k["sightings_by"] for k in summons.get("summon_counts") or []}
    heads = {k["kind_value"]: k["sightings_by"] for k in summons.get("head_kinds") or []}
    slots = {k["kind_value"]: k["sightings_by"] for k in summons.get("slot_kinds") or []}
    need(sorted(groups) == [0, 1, 2] and sorted(counts) == [0, 1, 3] and groups[2][13] >= 8 and counts[3][13] >= 8 and
         groups[2][14] == 0 and counts[1][14] >= 5 and sum(groups[0][1:15]) + sum(counts[0][1:15]) == 0 and
         sorted(heads) == [5] and sorted(slots) == [19] and slots[19][13] >= 16,
         "the summoned by value: groups %s counts %s heads %s slots %s" % (groups, counts, heads, slots), failures)
    # The subtitle's state through the layout: nothing, shown, shown before.
    states = {k["kind_value"]: k["sightings_by"] for k in d.get("subtitle_talk_states") or []}
    need(sorted(states) == [0, 1, 3] and states[3][2] >= 3 and sum(states[3][7:]) == 0 and states[1][8] >= 5 and
         states[0][1] >= 5 and sum(states[0][3:]) == 0,
         "the subtitle's states: %s" % states, failures)
    text = open(report).read()
    # (As a number of its own: a time or a count may hold the same digits among others.)
    need(re.search(r"(?<![0-9])4242(?![0-9])", text) is None, "the talk's id is written in the report", failures)
    said = text + "\n".join(result.lines)
    table = os.path.join(os.path.dirname(report), "lodestar-table.toml")
    if os.path.exists(table):
        said += open(table).read()
    for word in ("keeps well", "tonight", "excuses", "is it not", "stairs", "Wanderer", "lamp", "clerk", "dusk",
                 "squint"):
        need(word.lower() not in said.lower(), "a word of the game's text is written: %s" % word, failures)
    size = os.path.getsize(report)
    need(size < 1024 * 1024, "the report: %d bytes" % size, failures)
    failures += any_line(result, "LAUNCHER", "read", report="lodestar-found.json", lint="clean")
    need(not [e for e in result.events("ELDENNET", "read") if e.get("report") in ("refused", "lost")],
         "the round could not write its report at some time", failures)
    failures += any_line(result, "ELDENNET", "connect", skipped=1, why="read_round") + no_store(result)
    failures += check_lines(("ELDENNET", "init", {"state": "ready"}), ("LAUNCHER", "end", {"kind": "clean"}))(result)
    return failures + ready_no_call(result) + en_log_is_clean(result)


case("launcher-eldennet-read-voice", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                              "--read", "--read-plan", "10", "--read-pace-s", "8"] + PACE_MS +
     game("--field-mirror", "--title-frames", "720", "--wide-sheet", "--big-tree", "30000", "--actors", "40",
          "--wide-leads", "--camera-follow", "--talk-spans", "18,31,42,55,66,79,91,104,115,128", "--talk-lines",
          "--talk-who", "0,1,0,0,1", "--talk-mutes", "4,5", "--voice", "--summon-span", "155,172",
          "--retitle-at-s", "204", "--retitle-for-s", "100", frames=13500),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=560,
     # A paced task lasts 8.1 s here (PACE_MS), so the fifteen marks come, in the fake game's seconds of
     # the world, at about 5.6, 21.8, 29.9, 46.1, 54.2, 70.4, 78.5, 94.7, 102.8, 119.0, 127.1, 143.3, 159.5, 175.7
     # and 183.8, and up to a second and a half later. Each talk begins some four seconds before its first mark and
     # ends within the two seconds either side of its second: on through every look the follow counts as the
     # talk's, and over before the stand's looks begin, two seconds after that mark. The sixth and the eighth
     # characters are summons from 155 to 172: in the last seconds before the thirteenth mark, as the tester's
     # are, through most of its span, and gone before the fourteenth.
     prepare=install_eldennet(None, probe=True, gal_change=read_voice_gal, then=with_saves),
     check=check_read_voice,
     what="the twenty-eighth round: five talks between the tester's own marks, two of them without subtitles; what "
          "stands while a line is spoken found and counted through those two, who is spoken to found as a near "
          "character's id, a long line's length by a longer read with no word of it kept, and two spirits read "
          "through the layout")


def load_tape_tool():
    """tools/tape/tape.py, the tape's own reader and checker, as a module."""
    import importlib.util
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools", "tape", "tape.py")
    spec = importlib.util.spec_from_file_location("lodestar_tape_tool", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module, path


def check_read_tape(result):
    """The tape (--read-plan 11; the twenty-ninth read-only round): the voice's whole round, and beside it the tape:
    ten looks a second at the menus' object, the player's, its parts, the stretch of the characters manager around
    the summon fields and every static that holds an object, their pointers followed; what changed is written with
    its value to probe\\lodestar-tape.bin after every text, the name and the account id were taken out. The fake
    game holds an account id of its own invention, its lower half alone, digits as text, and an object that is
    there only while a talk goes on and holds who is spoken to: the tape must show the last and none of the rest."""
    failures = check_read_voice(result, plan=11)
    failures += any_line(result, "ELDENNET", "read", stage="tape", made=1)
    # The fake game's layout names no item for the four leads: each is a line in the log and nothing more.
    unplaced = sorted(e.get("label") for e in result.events("ELDENNET", "read")
                      if e.get("stage") == "tape_lead" and e.get("placed") == "0")
    need(unplaced == ["lips", "sound", "sound_world", "talk_world"], "the leads without a place: %s" % unplaced,
         failures)
    need(not [e for e in result.events("ELDENNET", "read") if e.get("tape") == "lost"],
         "the tape's file refused bytes", failures)
    folder = os.path.join(result.paths["appdata"], "EldenNet", "probe")
    report, path = os.path.join(folder, "lodestar-found.json"), os.path.join(folder, "lodestar-tape.bin")
    if not os.path.exists(report) or not os.path.exists(path):
        return failures + ["no report or no tape in the probe folder"]
    with open(report) as f:
        found = json.load(f).get("tape") or {}
    with open(path, "rb") as f:
        data = f.read()
    by = found.get("tape_looks_by") or [0] * 16
    need(found.get("tape_done") is True and found.get("tape_full") is False and found.get("tape_looks", 0) >= 600 and
         all(by[k] >= 20 for k in range(1, 15)) and by[0] >= 1 and found.get("tape_held") == 0 and
         found.get("roots", 0) >= 8 and found.get("tape_targets", 0) > found.get("roots", 0) and
         found.get("tape_bytes") == len(data) and found.get("name_hits", 0) >= 1 and
         found.get("account_hits", 0) >= 1 and found.get("account_low_hits", 0) >= 1 and found.get("accounts") == 1 and
         found.get("account_look", 0) >= 1 and found.get("first_again") is True and
         found.get("accounts_late") == 0 and found.get("tape_cut") == 0 and
         found.get("lean_look") == 0 and found.get("tape_skipped", 0) > found.get("tape_looks", 0) and
         found.get("targets_late", 0) >= 1 and
         found.get("wide_runs", 0) >= 1 and found.get("narrow_runs", 0) >= 1 and found.get("look_us_most", 0) > 0 and
         found.get("tape_copies", 0) > found.get("tape_looks", 0),
         "the report's tape: %s (the file %d bytes)" % ({k: v for k, v in found.items() if not k.endswith("_by")},
                                                        len(data)), failures)
    print("    the tape: %d looks, %d bytes; a look %d us at most, %d ms in all; %d copies (%d passed over), %d "
          "bytes read; %d targets (%d late)" % (
              found.get("tape_looks", 0), len(data), found.get("look_us_most", 0), found.get("look_ms_total", 0),
              found.get("tape_copies", 0), found.get("tape_skipped", 0), found.get("bytes_read", 0),
              found.get("tape_targets", 0), found.get("targets_late", 0)))
    print("    the tape's pace: %d readings in turn, %d us a reading; %d passes of the core ring, %d of the rest; "
          "looks by span %s" % (found.get("tape_readings", 0), found.get("read_us", 0), found.get("tape_passes", 0),
                                found.get("passes_rest", 0), by))
    # The tape's own checker, as the owner's upload is to be checked before anything else reads it.
    tool, tool_path = load_tape_tool()
    done = subprocess.run([sys.executable, "-I", tool_path, "check", path], capture_output=True, text=True)
    need(done.returncode == 0, "tape.py check: exit %d %s %s" % (done.returncode, done.stdout[-300:],
                                                                 done.stderr[-300:]), failures)
    # Nothing of the name, the lines, the account id or the digits anywhere in the file's bytes.
    low = (0x03C4B5A6).to_bytes(4, "little")
    for what, gone in (("the name", "Wanderer"), ("a line", "keeps well"), ("a line", "excuses"),
                       ("a line", "stairs"), ("the long line", "lamp on"), ("the pane's label", "Talk")):
        need(gone.encode("utf-16-le") not in data, "%s is on the tape" % what, failures)
    # (The prefix of an account id is left to the tape's checker: the records' own bytes may spell it by chance.)
    need(b"Wanderer" not in data and low not in data and b"12345678" not in data and
         "98765432".encode("utf-16-le") not in data,
         "the name, the account id or the digits are on the tape", failures)
    # A path's folder named in a script the rule knows only from four units on: gone with the whole run.
    need("\u0627\u0644\u0633".encode("utf-16-le") not in data and "\u0644\u0633".encode("utf-16-le") not in data,
         "a folder's name in another script is on the tape", failures)
    # What the tape is for, read back by its own reader: the object of each talk behind the desk's word 0xA8, with
    # who is spoken to in it as a near character's entity id and the lines counted; the lines' lengths as runs; the
    # near characters and the two summoned.
    try:
        tape = tool.Tape(data)
        desk = [i for i, r in enumerate(tape.roots) if r["kind"] == 0 and r["id"] == 1010]
        kinds = sorted({r["kind"] for r in tape.roots})
        talk_at, partners, line_counts, lengths, entities, listed = set(), set(), set(), set(), set(), set()
        paths = set()
        marks = looks = turns = 0
        ended = None
        child = None
        for record in tape.records():
            kind = record[0]
            if kind == tool.TARGET and desk and record[2] == desk[0] and record[3] == 0xA8 // 8:
                child = record[1]
            elif kind == tool.AT and record[1] == child and record[2] != 0:
                talk_at.add(record[2])
            elif kind == tool.CHANGES and record[1] == child:
                for field, value in record[2]:
                    if field == 2 and value != 0:
                        partners.add(value)
                    if field == 4:
                        line_counts.add(value)
            elif kind == tool.RUNS:
                lengths |= {length for offset, length, k in record[2] if k == 1 and offset == 0}
                paths |= {length for offset, length, k in record[2] if k == 1 and offset == 0x80}
            elif kind == tool.NEAR:
                entities |= {n[2] for n in record[1]}
            elif kind == tool.SUMMONS:
                listed.add(len(record[4]))
            elif kind in (tool.STILL, tool.STIRS):
                turns += 1
            elif kind == tool.MARK:
                marks += 1
            elif kind == tool.LOOK:
                looks += 1
            elif kind == tool.END:
                ended = record[2]
        need(len(desk) == 1 and kinds == [0, 1, 2, 3], "the tape's roots: the desk %s, kinds %s" % (desk, kinds),
             failures)
        need(child is not None and len(talk_at) == 5 and len(partners) == 2 and partners <= entities and
             line_counts >= {1, 2}, "the talk's own object: target %s at %d places, who %s (near %d ids), lines %s" % (
                 child, len(talk_at), sorted(partners), len(entities), sorted(line_counts)), failures)
        need(lengths >= {28, 27, VOICE_LONG}, "the lines' lengths on the tape: %s" % sorted(lengths), failures)
        need(15 in paths, "the path with a folder in another script, one run of 15 units from zero to zero: %s" %
             sorted(paths), failures)
        need(listed >= {0, 2} and marks == 15 and looks == found.get("tape_looks") and ended == 0 and not tape.cut,
             "the tape's marks %d, looks %d, summoned %s, end %s, cut %s" % (marks, looks, sorted(listed), ended,
                                                                           tape.cut), failures)
        need(turns == found.get("noise_turns"), "a noise field's stops and starts: %d on the tape, %s in the report" % (
            turns, found.get("noise_turns")), failures)
    except tool.TapeError as e:
        failures.append("the tape does not read: %s" % e)
    return failures


case("launcher-eldennet-read-tape", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                             "--read", "--read-plan", "11", "--read-pace-s", "8"] + PACE_MS +
     game("--field-mirror", "--title-frames", "720", "--wide-sheet", "--big-tree", "30000", "--actors", "40",
          "--wide-leads", "--camera-follow", "--talk-spans", "18,31,42,55,66,79,91,104,115,128", "--talk-lines",
          "--talk-who", "0,1,0,0,1", "--talk-mutes", "4,5", "--voice", "--tape", "--summon-span", "155,172",
          "--retitle-at-s", "204", "--retitle-for-s", "100", frames=13500),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=560,
     # The voice's case and its times, with the fake game's --tape beside it.
     prepare=install_eldennet(None, probe=True, gal_change=read_voice_gal, then=with_saves),
     check=check_read_tape,
     what="the twenty-ninth round: the voice's whole round again, and the tape beside it: what changed, look by "
          "look and with its values, in the menus' object, the player's and every static's, with every text, the "
          "name and an invented account id taken out; the tape's own checker passes it, and its reader finds the "
          "object of each talk and who is spoken to in it")


def narrow_leads(paths, more=()):
    """The narrow tape's leads in the fake game: the layout made a build's table (schema 2, as the game's own is)
    that names two of the catalogue's five lead statics, at two of the fake game's own statics (from --describe),
    so that the round places them, reads them at every look and follows a word of each. Everything else is found
    as before. `more`: further leads, as (label, id, the fake game's static)."""
    at = {e["name"]: e["static_rva"] for e in paths["truth"]["fd4"]["singletons"]}
    layout = os.path.join(paths["endir"], "gal", "layouts", "fakegame.toml")
    with open(layout) as f:
        body = f.read()
    assert body.count("schema = 1\n") == 1
    body = body.replace("schema = 1\n", "schema = 2\n", 1)
    body += ('\n[provenance]\nmethod = "own-derivation"\ntool = "0.1.0-test"\ntool_sha256 = "%s"\nround = "fakegame"'
             '\ndate = "2026-12-07"\n' % ("0" * 64))
    for label, ident, name in (("speech_a", 1020, "LobbyWarden"), ("speech_b", 1021, "GaugeBoard")) + tuple(more):
        body += ('\n[item.%s]\nid = %d\nkind = "static"\nrva = 0x%X\nfound_by = ["instance_class"]\n'
                 'status = "lead"\n' % (label, ident, at[name]))
    with open(layout, "w") as f:
        f.write(body)
    with_saves(paths)


def speaker_leads(paths):
    """The speaker's tape's leads: the narrow tape's two, and the static whose object held a summoned character's
    handle (handle_a), at a third of the fake game's statics."""
    narrow_leads(paths, more=(("handle_a", 1025, "VeilKeeper"),))


def lines_leads(paths):
    """The lines' leads: the speaker's tape's three, and the talk's static (talk_world) at the fake game's phrase
    book, whose word at 0x40 leads to the record of the talk under way (--talk-record)."""
    narrow_leads(paths, more=(("handle_a", 1025, "VeilKeeper"), ("talk_world", 1016, "PhraseBook")))


# The tape's plans by their shapes: the launcher's tasks, the marks, the lead statics the fake game's layout names,
# the mark of the spirits' spot (None: no spirits in the plan), and whether the whole round is played or a short run.
READ_SHAPES = {
    12: {"tasks": 26, "marks": 15, "leads": 2, "spot": 12, "short": False},
    13: {"tasks": 26, "marks": 15, "leads": 3, "spot": 12, "short": False},
    14: {"tasks": 22, "marks": 13, "leads": 4, "spot": 10, "short": False},
    15: {"tasks": 6, "marks": 4, "leads": 4, "spot": None, "short": True},
    16: {"tasks": 13, "marks": 8, "leads": 4, "spot": None, "short": True, "talks": 3},
    # "rests": the fake game's --offer, with which the record's line number reads all ones while no line is spoken.
    17: {"tasks": 13, "marks": 8, "leads": 4, "spot": None, "short": True, "talks": 3, "rests": True},
    # The families: one talk, then five kinds of menu held open; fifteen marks.
    18: {"tasks": 19, "marks": 15, "leads": 4, "spot": None, "short": True, "talks": 1, "rests": True},
}


def shape_talks(plan):
    """The talks a plan's case plays: four in a whole round, one in a short run, or what the shape says."""
    shape = READ_SHAPES[plan]
    return shape.get("talks", 1 if shape["short"] else 4)


def check_read_narrow(result, plan=12):
    """The narrow tape (--read-plan 12; the thirtieth read-only round): twenty-six tasks and fifteen marks. No follow
    and no talk's watch: the tape alone, twenty looks a second where the copies allow it, each look reading its hot
    roots whole: the menus' object, the stretch with the list of the summoned, the view, the main player's parts,
    the lead statics the layout names, and the four nearest characters with their motion parts. A word that is a
    pointer by Engine's rule (K81, K82) and a field the layout names stay on the tape as values; every text, the
    name and the account id are taken out as before. Guard words stand round the tape's own buffers."""
    shape = READ_SHAPES[plan]
    n_marks, spot, short = shape["marks"], shape["spot"], shape["short"]
    word = sum(1 << (2 * k) for k in range(n_marks))
    failures = any_line(result, "LAUNCHER", "tasks", count=shape["tasks"], plan=plan)
    failures += any_line(result, "ELDENNET", "read", stage="plan", plan=plan, known=1)
    failures += any_line(result, "ELDENNET", "read", stage="voice", talk=0, follow=0, narrow=1)
    failures += any_line(result, "ELDENNET", "read", stage="tape", made=1, narrow=1)
    failures += any_line(result, "ELDENNET", "read", stage="tape_narrow", leads=shape["leads"])
    failures += any_line(result, "ELDENNET", "read", stage="gathered", word=word, mark=n_marks)
    failures += any_line(result, "LAUNCHER", "gathered", word=word)
    failures += any_line(result, "LAUNCHER", "gathered", line=1, usable=1, report_failed=0)
    events = result.events("ELDENNET", "read")
    stages = {e.get("stage") for e in events}
    need(not stages & {"phase_scan", "sets", "talk", "survey", "sheet", "seeks", "stay_ways"},
         "parts of other plans were made: %s" % sorted(stages), failures)
    unplaced = sorted(e.get("label") for e in events if e.get("stage") == "tape_lead" and e.get("placed") == "0")
    without = ["lips", "sound", "sound_world", "speech_c", "speech_d", "speech_e"] + (
        ["talk_world"] if shape["leads"] < 4 else [])
    need(unplaced == without, "the leads without a place: %s" % unplaced, failures)
    need(not [e for e in events if e.get("tape") == "lost"], "the tape's file refused bytes", failures)
    folder = os.path.join(result.paths["appdata"], "EldenNet", "probe")
    report, path = os.path.join(folder, "lodestar-found.json"), os.path.join(folder, "lodestar-tape.bin")
    if not os.path.exists(report) or not os.path.exists(path):
        return failures + ["no report or no tape in the probe folder"]
    code, out, _ = run_engine(result.args, result.env, ["lint", "--report", result.as_win(report)])
    need(code == 0, "lint --report lodestar-found.json: exit %s %s" % (code, out[-400:]), failures)
    with open(report) as f:
        d = json.load(f)
    with open(path, "rb") as f:
        data = f.read()
    need(d["report"] == "lodestar" and d["schema"] == 47,
         "the report's kind: %s %s" % (d.get("report"), d.get("schema")), failures)
    need(not [k for k in ("phase_scan", "survey", "sheet", "lists_seek", "player_set", "camera_read", "ride_states",
                          "talk", "follow") if k in d], "the report holds parts of other plans: %s" % sorted(d), failures)
    # The round's cost, with the two halves of the searches' copies timed apart.
    cost = d.get("cost") or {}
    need(cost.get("reader_busy_ms", 0) > 0 and cost.get("session_s", 0) >= (40 if short else 150) and
         cost.get("asked", 0) > 0 and
         "ask_ms" in cost and "copy_ms" in cost and cost.get("ask_most_us", 0) > 0 and cost.get("copy_most_us", 0) > 0,
         "the round's cost: %s" % cost, failures)
    found = d.get("tape") or {}
    by = found.get("tape_looks_by") or [0] * 16
    looks = found.get("tape_looks", 0)
    need(found.get("tape_done") is True and found.get("tape_full") is False and looks >= (400 if short else 1800) and
         all(by[k] >= 80 for k in range(1, n_marks)) and by[0] >= 1 and found.get("tape_held") == 0 and
         found.get("roots", 0) >= 20 and found.get("tape_targets", 0) > 20 and
         found.get("tape_bytes") == len(data) and
         found.get("account_hits", 0) >= 1 and found.get("account_low_hits", 0) >= 1 and found.get("accounts") == 1 and
         found.get("accounts_late") == 0 and found.get("look_us_most", 0) > 0 and
         found.get("tape_copies", 0) > looks,
         "the report's tape: %s (the file %d bytes)" % ({k: v for k, v in found.items() if not k.endswith("_by")},
                                                        len(data)), failures)
    # (The name is on no object this tape reads: the save data's object is read alone, its pointers not followed.)
    # What is new with this round: the guard words whole, the named fields, the regions learnt, the hot roots read
    # at every look, the near slots filled, values kept of fields that change at nearly every look, and a word
    # spared as a pointer by the page it points into: the fake game's --tape-page keeps a block at an address whose
    # upper half reads as text, and the desk points to it twice, once straight after two far-eastern units.
    # (spare_waits is told and not asked for: a word waits only while the tape learns its page's region, exactly
    # once in a short run on a quiet machine and not at all on a loaded one, three times by now. The unit suite
    # holds the rule itself: test_lodestar_tape.cpp.)
    need(found.get("guard_words", 0) >= 2 * found.get("tape_targets", 0) and found.get("guards_broken") == 0 and
         found.get("guard_tests", 0) >= 2 and found.get("kept_fields", 0) >= 5 and found.get("spared_words", 0) >= 1 and
         found.get("spared_by_page", 0) >= 1 and "spare_waits" in found and
         found.get("arenas", 0) >= 2 and found.get("always_readings", 0) >= 8 * looks and
         found.get("slot_changes", 0) >= (1 if short else 4) and "tape_copy_ms" in found and "scrub_ms" in found and
         "spare_probes" in found and (short or (found.get("noise_sampled", 0) >= 1 and
                                                found.get("noise_rested", 0) >= 1)),
         "the tape's new numbers: %s" % {k: found.get(k) for k in (
             "guard_words", "guards_broken", "guard_tests", "kept_fields", "spared_words", "spare_probes",
             "spared_by_page", "spare_waits", "arenas", "always_readings", "slot_changes", "tape_copy_ms",
             "scrub_ms", "noise_sampled", "noise_rested")}, failures)
    print("    the narrow tape: %d looks, %d bytes; a look %d us at most, %d ms in all; %d copies, %d bytes read; "
          "%d targets; %d readings at every look; copies %s ms, the rule %s ms" % (
              looks, len(data), found.get("look_us_most", 0), found.get("look_ms_total", 0),
              found.get("tape_copies", 0), found.get("bytes_read", 0), found.get("tape_targets", 0),
              found.get("always_readings", 0), found.get("tape_copy_ms"), found.get("scrub_ms")))
    print("    spared %s words (%s probes, %s by a held page, %s waits), %s named fields, %s regions; guards %s, "
          "tested %s times; looks by span %s; the searches' copies: asked %s, %s ms asking, %s ms copying" % (
              found.get("spared_words"), found.get("spare_probes"), found.get("spared_by_page"),
              found.get("spare_waits"), found.get("kept_fields"), found.get("arenas"), found.get("guard_words"),
              found.get("guard_tests"), by, cost.get("asked"), cost.get("ask_ms"), cost.get("copy_ms")))
    # The tape's own checker, and its count of what was spared, target by target.
    tool, tool_path = load_tape_tool()
    for command in ("check", "spared"):
        done = subprocess.run([sys.executable, "-I", tool_path, command, path], capture_output=True, text=True)
        need(done.returncode == 0, "tape.py %s: exit %d %s %s" % (command, done.returncode, done.stdout[-300:],
                                                                  done.stderr[-300:]), failures)
        if command == "spared":
            rows = [line for line in done.stdout.splitlines() if "spared as pointers" in line]
            need(len(rows) >= 3, "tape.py spared told of %d targets" % len(rows), failures)
    low = (0x03C4B5A6).to_bytes(4, "little")
    for what, gone in (("the name", "Wanderer"), ("a line", "keeps well"), ("a line", "excuses"),
                       ("a line", "stairs"), ("the long line", "lamp on"), ("the pane's label", "Talk")):
        need(gone.encode("utf-16-le") not in data, "%s is on the tape" % what, failures)
    need(b"Wanderer" not in data and low not in data and b"12345678" not in data and
         "98765432".encode("utf-16-le") not in data,
         "the name, the account id or the digits are on the tape", failures)
    need("الس".encode("utf-16-le") not in data and "لس".encode("utf-16-le") not in data,
         "a folder's name in another script is on the tape", failures)
    # The tape read back: the talk's own object and who is spoken to; the near characters with their distances, the
    # summoned among them while they are out; the view's field of view as a value; the roots of every kind.
    try:
        tape = tool.Tape(data)
        desk = [i for i, r in enumerate(tape.roots) if r["kind"] == 0 and r["id"] == 1010]
        kinds = sorted({r["kind"] for r in tape.roots})
        hot = [r for r in tape.roots if r.get("hot")]
        talk_at, partners, entities, listed, summoned, near_most = set(), set(), set(), set(), set(), 0
        distances = flagged = marks = seen = 0
        ended = child = None
        spared_targets = set()
        for record in tape.records():
            kind = record[0]
            if kind == tool.TARGET and desk and record[2] == desk[0] and record[3] == 0xA8 // 8:
                child = record[1]
            elif kind == tool.AT and record[1] == child and record[2] != 0:
                talk_at.add(record[2])
            elif kind == tool.CHANGES and record[1] == child:
                partners |= {value for field, value in record[2] if field == 2 and value != 0}
            elif kind == tool.NEAR:
                entities |= {n[2] for n in record[1]}
                near_most = max(near_most, len(record[1]))
                distances += sum(1 for n in record[1] if n[4] >= 0)
                flagged += sum(1 for n in record[1] if n[5] & 1)
            elif kind == tool.SUMMONS:
                listed.add(len(record[4]))
                summoned = set(record[4])
            elif kind == tool.SPARED and record[2]:
                spared_targets.add(record[1])
            elif kind == tool.MARK:
                marks += 1
            elif kind == tool.LOOK:
                seen += 1
            elif kind == tool.END:
                ended = record[2]
        need(len(desk) == 1 and kinds == [0, 1, 2, 3, 4, 5, 6, 7] and len(hot) >= 10,
             "the tape's roots: the desk %s, kinds %s, %d read at every look" % (desk, kinds, len(hot)), failures)
        need(child is not None and len(talk_at) == shape_talks(plan) and
             len(partners) == min(shape_talks(plan), 2) and partners <= entities,
             "the talk's own object: target %s at %d places, who %s (near %d ids)" % (
                 child, len(talk_at), sorted(partners), len(entities)), failures)
        need(near_most >= 30 and distances >= near_most and flagged >= 1,
             "the near characters: %d at the most, %d with a distance, %d on screen" % (near_most, distances, flagged),
             failures)
        paged = 0x4E2D4E010000 + 0x4E08
        desk_now = tape.targets[desk[0]] if desk else None
        need(desk_now is not None and 0xD0 // 8 in desk_now.spared and
             struct.unpack_from("<IQ", desk_now.data, 0xCC) == (0x4E004E00, paged) and
             struct.unpack_from("<Q", desk_now.data, 0xC0) == (paged,),
             "the pointer after two far-eastern units, spared by its page: spared %s" % (
                 list(desk_now.spared) if desk_now is not None else None), failures)
        need((listed >= {0, 2} or spot is None) and marks == n_marks and seen == looks and ended == 0 and
             not tape.cut and
             len(spared_targets) >= 1 and len(tape.arenas) == found.get("arenas"),
             "the tape's marks %d, looks %d, summoned %s, end %s, cut %s, targets with spared words %d, regions %d" % (
                 marks, seen, sorted(listed), ended, tape.cut, len(spared_targets), len(tape.arenas)), failures)
    except tool.TapeError as e:
        failures.append("the tape does not read: %s" % e)
    # The summoned through the layout, by EldenNet's reader, as in the voice's round.
    zero = [0] * 16
    summons = d.get("summons") or {}
    sby = {k: summons.get(k) or zero for k in ("frames_by", "list_by", "head_by", "slots_by", "most_by", "not_chr_by",
                                                "refused_by")}
    if spot is not None:
        need(summons.get("frames", 0) >= (150 if n_marks == 15 else 120) and sby["list_by"] == sby["frames_by"] and
             sby["slots_by"][spot + 1] >= 8 and sby["most_by"][spot + 1] == 2 and sby["slots_by"][spot + 2] == 0 and
             sby["frames_by"][spot + 2] >= 5 and sum(sby["slots_by"][:spot]) == 0 and
             sum(sby["not_chr_by"][:spot + 3]) == 0 and sum(sby["refused_by"]) == 0,
             "the summoned by span: %s" % sby, failures)
    text = open(report).read()
    need(re.search(r"(?<![0-9])4242(?![0-9])", text) is None, "the talk's id is written in the report", failures)
    said = text + "\n".join(result.lines)
    table = os.path.join(os.path.dirname(report), "lodestar-table.toml")
    if os.path.exists(table):
        said += open(table).read()
    for word in ("keeps well", "tonight", "excuses", "is it not", "stairs", "Wanderer", "lamp", "clerk", "dusk",
                 "squint"):
        need(word.lower() not in said.lower(), "a word of the game's text is written: %s" % word, failures)
    size = os.path.getsize(report)
    need(size < 1024 * 1024, "the report: %d bytes" % size, failures)
    failures += any_line(result, "LAUNCHER", "read", report="lodestar-found.json", lint="clean")
    need(not [e for e in events if e.get("report") in ("refused", "lost")],
         "the round could not write its report at some time", failures)
    failures += any_line(result, "ELDENNET", "connect", skipped=1, why="read_round") + no_store(result)
    failures += check_lines(("ELDENNET", "init", {"state": "ready"}), ("LAUNCHER", "end", {"kind": "clean"}))(result)
    return failures + ready_no_call(result) + en_log_is_clean(result)


case("launcher-eldennet-read-narrow", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                               "--read", "--read-plan", "12", "--read-pace-s", "8"] + PACE_MS +
     game("--field-mirror", "--title-frames", "720", "--wide-sheet", "--big-tree", "30000", "--actors", "40",
          "--wide-leads", "--camera-follow", "--talk-spans", "18,31,42,55,66,79,91,104", "--talk-lines",
          "--talk-who", "0,1,0,1", "--talk-mutes", "3,4", "--voice", "--tape", "--tape-page", "--summon-span",
          "163,180",
          "--retitle-at-s", "204", "--retitle-for-s", "100", frames=13500),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=560,
     # The fifteen marks come, in the fake game's seconds of the world, at about 5.6, 21.8, 29.9, 46.1, 54.2, 70.4,
     # 78.5, 94.7, 102.8, 119.0, 135.2, 151.4, 167.6, 183.8 and 191.9, and up to a second and a half later. Four
     # talks, each beginning some four seconds before its first mark; the sixth and the eighth characters are
     # summons from 163 to 180: in the last seconds before the thirteenth mark, through most of its span, and gone
     # before the fourteenth.
     prepare=install_eldennet(None, probe=True, gal_change=read_voice_gal, then=narrow_leads),
     check=check_read_narrow,
     what="the thirtieth round: the narrow tape alone: few things read whole at every look, twenty looks a second: "
          "the menus' object, the stretch with the summoned, the view, the player's parts, the lead statics and the "
          "four nearest characters; pointers and the layout's named fields kept as values, every text, the name and "
          "an invented account id taken out; guard words round the tape's buffers; the tape's own checker passes it")


def check_read_speaker(result, plan=13):
    """The speaker's tape (--read-plan 13; the thirty-first read-only round): the narrow tape's round with three
    things more. The character at hand: the tape follows the pointer of the prompt to talk, seats the character it
    leads to in a slot of its own and holds it there through the talk, where the pointer reads nothing; and a
    character whose distance reads -1 in the near list has a near slot. The asking: Windows' answer about a
    region serves the copies of the same step, and for a second those of later steps; all of it is counted.
    The leaving: the fake game closes its window two seconds before it ends; the round writes its last files,
    says so in the block, and nothing of EldenNet's writes after."""
    failures = check_read_narrow(result, plan=plan)
    short = READ_SHAPES[plan]["short"]
    # The hand's changes: plan 13 has four talks and two prompts without a talk, with two characters in turn; plan
    # 14 the four talks alone; the body's run one talk. The first talk's prompt may come before the tape's first look.
    changes = {13: (5, 6), 14: (3, 4), 15: (0, 1), 16: (2, 3), 17: (2, 3), 18: (0, 1)}[plan]
    events = result.events("ELDENNET", "read")
    folder = os.path.join(result.paths["appdata"], "EldenNet", "probe")
    report, path = os.path.join(folder, "lodestar-found.json"), os.path.join(folder, "lodestar-tape.bin")
    if not os.path.exists(report) or not os.path.exists(path):
        return failures
    with open(report) as f:
        d = json.load(f)
    with open(path, "rb") as f:
        data = f.read()
    found, cost = d.get("tape") or {}, d.get("cost") or {}
    # The character at hand: four talks and two prompts without a talk, with two characters in turn (the first
    # talk's prompt may have come before the tape's first look).
    need(found.get("hand_changes", 0) in changes and found.get("hand_held", 0) >= (40 if short else 200) and
         found.get("hand_drops") == 0,
         "the character at hand: %s" % {k: found.get(k) for k in ("hand_changes", "hand_held", "hand_drops")},
         failures)
    # The asking, counted apart: fewer questions than copies, answers used again within a step and across steps.
    need(0 < cost.get("questions", 0) < cost.get("asked", 0) and cost.get("again_step", 0) > 0 and
         cost.get("again_across", 0) > 0 and "failed_again" in cost and
         cost.get("questions", 0) + cost.get("again_step", 0) + cost.get("again_across", 0) >= cost.get("asked", 0),
         "the asking: %s" % {k: cost.get(k) for k in ("asked", "questions", "again_step", "again_across",
                                                       "failed_again")}, failures)
    # The tape's thread and operator new: counted once the tape is warm; a count, no limit.
    need(cost.get("tape_warm_looks", 0) >= (200 if short else 1000) and "tape_news" in cost and
         cost.get("tape_news_looks", 0) <= cost.get("tape_warm_looks", 0),
         "the tape's calls of operator new: %s" % {k: cost.get(k) for k in ("tape_warm_looks", "tape_news",
                                                                             "tape_news_looks")}, failures)
    print("    the speaker's tape: at hand %s changes, %s looks held, %s drops; asked %s: %s questions, %s answered "
          "again in the step, %s across steps, %s failed after; operator new %s calls in %s of %s warm looks" % (
              found.get("hand_changes"), found.get("hand_held"), found.get("hand_drops"), cost.get("asked"),
              cost.get("questions"), cost.get("again_step"), cost.get("again_across"), cost.get("failed_again"),
              cost.get("tape_news"), cost.get("tape_news_looks"), cost.get("tape_warm_looks")))
    # The tape read back: the hand's root (a near slot's kind, the slot after the near slots) stood at the two
    # characters whose distance read -1, and each of those had a near slot too.
    tool, _ = load_tape_tool()
    try:
        tape = tool.Tape(data)
        hand = [i for i, r in enumerate(tape.roots) if r["kind"] == 5 and r["part"] == 4]
        slots = [i for i, r in enumerate(tape.roots) if r["kind"] == 5 and r["part"] < 4]
        hand_parts = [i for i, r in enumerate(tape.roots) if r["kind"] == 6 and r["part"] == 4]
        at_hand, seated, minus = set(), set(), set()
        for record in tape.records():
            if record[0] == tool.AT and record[2] != 0:
                if hand and record[1] == hand[0]:
                    at_hand.add(record[2])
                elif record[1] in slots:
                    seated.add(record[2])
            elif record[0] == tool.NEAR:
                minus |= {n[1] for n in record[1] if n[4] < 0}
        need(len(hand) == 1 and len(slots) == 4 and len(hand_parts) == 32,
             "the hand's roots: %s, the near slots %s, the hand's parts %d" % (hand, slots, len(hand_parts)), failures)
        need(len(at_hand) == min(shape_talks(plan), 2) and at_hand == minus and minus <= seated,
             "the character at hand stood at %d places; %d characters read a distance of -1, %d of them seated" % (
                 len(at_hand), len(minus), len(minus & seated)), failures)
    except tool.TapeError as e:
        failures.append("the tape does not read: %s" % e)
    # The leaving: the window closed, the round saw it, parked its reader, wrote its files and said so; the
    # launcher read the block's bit and never saw it go; and the log's last line is the round's last.
    failures += any_line(result, "FAKEGAME", "window")
    failures += any_line(result, "ELDENNET", "read", stage="leave")
    failures += any_line(result, "ELDENNET", "read", stage="left", reader_parked=1, tape_waiting=0)
    left = [e for e in events if e.get("stage") == "left"]
    ms = int(left[-1].get("ms", "999999")) if left else 999999
    need(len(left) == 1 and ms < 300, "the leaving took %s ms (window seen gone to the last line), %d times" % (
        ms, len(left)), failures)
    need(cost.get("left") is True and 0 <= cost.get("left_ms", -1) <= ms,
         "the report's leaving: left %s, %s ms" % (cost.get("left"), cost.get("left_ms")), failures)
    rounds = [e.get("_rest", "").split(" ")[0] for e in result.events("LAUNCHER", "round")]
    need(rounds == ["left"], "the launcher's lines of the leaving: %s" % rounds, failures)
    log = os.path.join(result.paths["appdata"], "EldenNet", "logs", "eldennet.log")
    # The round's last line says that the stage is left. The DLL's status line comes every ten seconds on a clock of
    # its own and may fall after it (seen once, 70 ms after: Lodestar's 217, Engine's K296); only lines of that kind
    # may follow, and nothing else.
    last, after = "", []
    if os.path.exists(log):
        with open(log, errors="replace") as f:
            lines = [line for line in f.read().splitlines() if line.strip()]
        reads = [i for i, line in enumerate(lines) if line.startswith("ELDENNET read ")]
        if reads:
            last = lines[reads[-1]]
            after = [line for line in lines[reads[-1] + 1:] if not line.startswith("ELDENNET status ")]
    need(" stage=left " in last + " ", "the log's last read line is not the round's last: %s" % last[:160], failures)
    need(not after, "after the round's last line the log has other lines than the status: %s" % [
        line[:80] for line in after[:3]], failures)
    return failures


case("launcher-eldennet-read-speaker", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                                "--read", "--read-plan", "13", "--read-pace-s", "8"] + PACE_MS +
     game("--field-mirror", "--title-frames", "720", "--wide-sheet", "--big-tree", "30000", "--actors", "40",
          "--wide-leads", "--camera-follow", "--talk-spans", "18,31,42,55,66,79,91,104", "--talk-lines",
          "--talk-who", "0,1,0,1", "--talk-mutes", "3,4", "--voice", "--tape", "--tape-page", "--summon-span",
          "163,180", "--prompt", "--prompt-spans", "112,128,130,146",
          "--retitle-at-s", "204", "--retitle-for-s", "100", "--close-window-at", "13380", frames=13500),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=560,
     # The marks as in the narrow tape's case. A prompt to talk shows from six seconds before each talk to three
     # after it, and over two spans without a talk (the tenth and the eleventh marks' tasks); the window closes
     # two seconds before the fake game's last frame.
     prepare=install_eldennet(None, probe=True, gal_change=read_voice_gal, then=speaker_leads),
     check=check_read_speaker,
     what="the thirty-first round: the speaker's tape: the narrow tape, with the character a talk is offered "
          "with held in a slot of its own through the talk, a character at distance -1 seated first, Windows' "
          "answers about memory used again and counted, operator new counted on the tape's thread, and the "
          "leaving: once the game's window has closed the round writes its last files, tells the launcher, and "
          "writes nothing after")


def check_read_lines(result, plan=14):
    """The lines (--read-plan 14; the thirty-second read-only round): the speaker's tape without its two prompts,
    and with the game's talk record: the tape reads what stands behind one pointer of the talk's static at every
    look, with the record's fields named; the watch of listed fields follows the same pointer ten times a second
    and tells who speaks, which line and who spoke last, with their values and times, and counts the looks in
    which the pointer led nowhere; and the characters within three metres are told one by one by span."""
    failures = check_read_speaker(result, plan=plan)
    short = READ_SHAPES[plan]["short"]
    talks = shape_talks(plan)
    folder = os.path.join(result.paths["appdata"], "EldenNet", "probe")
    report, path = os.path.join(folder, "lodestar-found.json"), os.path.join(folder, "lodestar-tape.bin")
    if not os.path.exists(report) or not os.path.exists(path):
        return failures
    with open(report) as f:
        d = json.load(f)
    with open(path, "rb") as f:
        data = f.read()
    # The watch: five fields behind the pointer at 0x40 of the talk's static, and six of the leads' own objects.
    watch = (d.get("field_watch") or {}).get("watch_fields") or []
    behind = {w["offset"]: w for w in watch if w.get("via_word") == 0x40 and w.get("id") == 1016}
    own = [w for w in watch if "via_word" not in w and w.get("id") in (1020, 1021, 1025)]
    need(sorted(behind) == [0x4C0, 0x4C4, 0x4C8, 0x4CC, 0x4D0] and len(own) == 6,
         "the watched fields: behind the pointer %s, of the leads' own %d" % (
             [hex(o) for o in sorted(behind)], len(own)), failures)
    if len(behind) == 5:
        who, last, line = behind[0x4C0], behind[0x4C8], behind[0x4D0]
        # Before the first talk the pointer leads nowhere: no value, each look counted; then every look has one.
        need(all(w.get("no_way_looks", 0) == who.get("no_way_looks") for w in behind.values()) and
             who.get("no_way_looks", 0) >= 20 and who.get("field_looks", 0) >= (300 if short else 1000),
             "the looks with and without a way: %s and %s" % (who.get("field_looks"), who.get("no_way_looks")),
             failures)
        # Who speaks: nobody (all ones), then a character, twice a talk; the record is first read during a talk.
        need(who.get("changed_looks") == 2 * talks - 1 and 0xFFFFFFFF in who.get("values_told", []) and
             len(who.get("values_told", [])) == 1 + min(talks, 2) and
             len(who.get("change_ms", [])) == who.get("changed_looks"),
             "who speaks: %s" % {k: who.get(k) for k in ("changed_looks", "values_seen", "change_ms")}, failures)
        # The line's number: up by one with each of a talk's two lines, and by nothing else. Where it rests
        # between the lines (plan 17's fake game), each line's number comes in turn with all ones after it.
        if READ_SHAPES[plan].get("rests"):
            told = line.get("change_to", [])
            named = [v for v in told if v != 0xFFFFFFFF]
            need(named[-(2 * talks - 1):] == list(range(7002, 7001 + 2 * talks)) and
                 len(told) == line.get("changed_looks") and
                 all((a == 0xFFFFFFFF) != (b == 0xFFFFFFFF) for a, b in zip(told, told[1:])),
                 "the line's number, which rests between the lines: %s" % {
                     k: line.get(k) for k in ("changed_looks", "rose_by_one", "change_to")}, failures)
        else:
            need(line.get("rose_by_one") == line.get("changed_looks") and
                 line.get("changed_looks") in (2 * talks - 1, 2 * talks) and
                 len(line.get("change_to", [])) == line.get("changed_looks"),
                 "the line's number: %s" % {k: line.get(k) for k in ("changed_looks", "rose_by_one", "change_to")},
                 failures)
        need(last.get("changed_looks") == talks,
             "who spoke last changed %s times" % last.get("changed_looks"), failures)
        print("    the talk record watched: %s looks with a way, %s without; who speaks changed %s times, the "
              "line's number rose %s times, who spoke last changed %s times" % (
                  who.get("field_looks"), who.get("no_way_looks"), who.get("changed_looks"),
                  line.get("rose_by_one"), last.get("changed_looks")))
    # The characters within three metres, one by one: rows by the marks passed, each with its counts.
    world = d.get("world") or {}
    close, more = world.get("close_by"), world.get("close_more_by")
    need(isinstance(close, list) and isinstance(more, list) and len(more) == READ_SHAPES[plan]["marks"] + 1 and
         all(c.get("close_looks", 0) >= 1 and c.get("dead_looks", 0) <= c["close_looks"] and
             c.get("on_screen_looks", 0) <= c["close_looks"] and (c.get("handle_word") or c.get("area_word")) and
             c.get("mark", 99) <= READ_SHAPES[plan]["marks"] for c in close or []) and
         all(sum(1 for c in close or [] if c.get("mark") == k) <= 4 for k in range(16)),
         "the characters within three metres: %s rows, more %s" % (len(close) if close is not None else None, more),
         failures)
    # The character at hand reads a distance of -1 in the fake game's list, as in the game's: it has a row in
    # every span of a talk, counted as at hand, with a handle that the tape's near list holds too.
    at_hand = [c for c in close or [] if c.get("at_hand_looks", 0) >= 1]
    need(len({c.get("mark") for c in at_hand}) >= 2 * talks and
         len({(c.get("handle_word"), c.get("area_word")) for c in at_hand}) == min(talks, 2) and
         all(c.get("entity_id") and c.get("kind_number") for c in at_hand),
         "the character at hand among them: %s" % [(c.get("mark"), c.get("at_hand_looks")) for c in at_hand],
         failures)
    print("    within three metres: %s rows over %s spans (%s of the character at hand), %s sightings without a "
          "row" % (len(close or []), len({c.get("mark") for c in close or []}), len(at_hand), sum(more or [])))
    # The tape: one root behind the pointer at 0x40 of the talk's static, read at every look, its four fields
    # named; no root behind the character at hand's pointer any more; and the record's last values as the fake
    # game left them: the line's number, and a last speaker that is a character's handle.
    tool, _ = load_tape_tool()
    try:
        tape = tool.Tape(data)
        for _ in tape.records():
            pass
        record = [i for i, r in enumerate(tape.roots) if r["kind"] == 4 and r["id"] == 1016 and r["offset"] == 0x40]
        hand_behind = [i for i, r in enumerate(tape.roots) if r["kind"] == 4 and r["id"] == 1021]
        need(len(record) == 1 and not hand_behind and tape.roots[record[0]].get("hot"),
             "the talk record's root: %s; behind the character at hand: %s" % (record, hand_behind), failures)
        if record:
            target = tape.targets[record[0]]
            keeps = sorted(target.keeps)
            number, = struct.unpack_from("<I", target.data, 0x4D0)
            who_now, who_last = struct.unpack_from("<QQ", target.data, 0x4C0)
            last_number = 0xFFFFFFFF if READ_SHAPES[plan].get("rests") else 7000 + 2 * talks
            need(keeps == [(0x4C0, 8), (0x4C8, 8), (0x4D0, 4), (0x4E0, 4)] and number == last_number and
                 who_now == 0xFFFFFFFFFFFFFFFF and who_last not in (0, 0xFFFFFFFFFFFFFFFF),
                 "the talk record on the tape: named %s, the line's number %d" % (keeps, number), failures)
        table = [i for i, r in enumerate(tape.roots) if r["kind"] == 0 and r["id"] == 1025]
        need(len(table) == 1 and len(tape.targets[table[0]].keeps) == 8,
             "the characters' table: roots %s" % table, failures)
    except tool.TapeError as e:
        failures.append("the tape does not read: %s" % e)
    return failures


def check_read_body(result):
    """The body's run (--read-plan 15): plan 14's reading over two stands of fifteen seconds, four marks."""
    return check_read_lines(result, plan=15)


case("launcher-eldennet-read-lines", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                              "--read", "--read-plan", "14", "--read-pace-s", "8"] + PACE_MS +
     game("--field-mirror", "--title-frames", "720", "--wide-sheet", "--big-tree", "30000", "--actors", "40",
          "--wide-leads", "--camera-follow", "--talk-spans", "18,31,42,55,66,79,91,104", "--talk-lines",
          "--talk-who", "0,1,0,1", "--talk-mutes", "3,4", "--voice", "--tape", "--tape-page", "--summon-span",
          "131,148", "--prompt", "--talk-record",
          "--retitle-at-s", "172", "--retitle-for-s", "100", "--close-window-at", "11460", frames=11580),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=560,
     # The thirteen marks come, in the fake game's seconds of the world, at about 5.6, 21.8, 29.9, 46.1, 54.2, 70.4,
     # 78.5, 94.7, 102.8, 119.0, 135.2, 151.4 and 159.5. The talks as in the speaker's case; the spirits stand
     # from 131 to 148: before the eleventh mark, through most of its span, and gone before the twelfth.
     prepare=install_eldennet(None, probe=True, gal_change=read_voice_gal, then=lines_leads),
     check=check_read_lines,
     what="the thirty-second round: the lines: the speaker's tape without its prompts, the game's talk record on "
          "the tape at every look with its fields named, the same fields watched ten times a second behind one "
          "pointer (who speaks, which line, who spoke last; a look without a way counted), and the characters "
          "within three metres told one by one by span")

case("launcher-eldennet-read-body", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                             "--read", "--read-plan", "15", "--read-pace-s", "8"] + PACE_MS +
     game("--field-mirror", "--title-frames", "720", "--wide-sheet", "--big-tree", "30000", "--actors", "40",
          "--wide-leads", "--camera-follow", "--talk-spans", "14,21", "--talk-lines", "--talk-who", "0", "--voice",
          "--tape", "--tape-page", "--prompt", "--talk-record",
          "--retitle-at-s", "66", "--retitle-for-s", "100", "--close-window-at", "4800", frames=4920),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=300,
     # The four marks come at about 5.6, 13.7, 21.8 and 29.9 of the fake game's seconds of the world; one talk
     # from 14 to 21, so that the record and the character at hand are read in the short run too.
     prepare=install_eldennet(None, probe=True, gal_change=read_voice_gal, then=lines_leads),
     check=check_read_body,
     what="the body's run beside the thirty-second round: plan 14's reading over two stands of fifteen seconds, "
          "four marks, the tape and the watch as in the lines")


def read_reader_gal(gal):
    """The reader's gal/: the voice's, with the talk's static's object and the talk record behind it bound as the
    game's layout binds them (leads), at the fake game's places."""
    read_voice_gal(gal)
    layout = os.path.join(gal, "layouts", "fakegame.toml")
    with open(layout, "a") as f:
        f.write('\n[class.talk_world]\ncopy_size = 0x48\nstatus = "lead"\n[class.talk_world.fields]\n'
                'record = { off = 0x40, ty = "ptr", group = "ui" }\n'
                '\n[class.talk_record]\ncopy_size = 0\nstatus = "lead"\n[class.talk_record.fields]\n'
                'speaker = { off = 0x4C0, ty = "handle", far = true, group = "ui" }\n'
                'last_speaker = { off = 0x4C8, ty = "handle", far = true, group = "ui" }\n'
                'player_struck_by = { off = 0x508, ty = "handle", far = true, group = "combat" }\n'
                'line = { off = 0x4D0, ty = "u32", far = true, group = "ui" }\n'
                'fade = { off = 0x4E0, ty = "f32", far = true, group = "ui" }\n')


def check_read_reader(result, plan=16):
    """The reader (--read-plan 16; the thirty-third read-only round): plan 14's reading over three talks, eight
    marks, and beside it EldenNet's own reader reads the game's talk record through the layout: ten times a second,
    each pair of line number and speaker told with the speaker's entity id and kind's number from the near list."""
    failures = check_read_lines(result, plan=plan)
    failures += any_line(result, "ELDENNET", "read", stage="talk_static", placed=1)
    report = os.path.join(result.paths["appdata"], "EldenNet", "probe", "lodestar-found.json")
    if not os.path.exists(report):
        return failures
    with open(report) as f:
        world = json.load(f).get("world") or {}
    lines = world.get("talk_lines") or []
    by = world.get("talk_way_by") or []
    none = 0xFFFFFFFF
    spoken = [l for l in lines if (l["speaker_word"], l["speaker_area"]) != (none, none)]
    if READ_SHAPES[plan].get("rests"):
        # The pairs of a speaker with no line (a talk's pause and its last half second) are no lines.
        spoken = [l for l in spoken if l["line_number"] != none]
    need(0 < world.get("frame_most_us", 0) <= world.get("frame_us", 0) and world.get("frame_copies", 0) > 0 and
         0 < world.get("frame_bytes_most", 0) <= world.get("frame_bytes", 0),
         "the frames' own cost: %s" % {k: world.get(k) for k in world if k.startswith("frame_")}, failures)
    need(world.get("talk_asked", 0) >= 400 and world.get("talk_failed") == 0 and world.get("talk_more") == 0 and
         0 < world.get("talk_way", 0) <= world["talk_asked"] and len(by) == 9 and sum(by) == world["talk_way"] and
         all(by[k] >= 30 for k in (2, 4, 6)),
         "the reader's frames: asked %s, with a way %s (by span %s), refused %s, without a row %s" % (
             world.get("talk_asked"), world.get("talk_way"), by, world.get("talk_failed"), world.get("talk_more")),
         failures)
    # Three talks of two lines each: the numbers 7001 to 7006, each with a speaker the near list knew, the two
    # characters in turn; a pair comes once; the last speaker is another while the first line of a later talk runs.
    numbers = sorted({l["line_number"] for l in spoken})
    kinds = [l["kind_number"] for l in sorted(spoken, key=lambda l: l["line_number"]) if l["line_number"] > 7000]
    need(numbers[-6:] == list(range(7001, 7007)) and all(l["kind_number"] and l["line_looks"] >= 1 and
                                                         l["first_mark"] <= l["last_mark"] <= 8 for l in spoken) and
         len(set(kinds)) == 2 and all(l["came"] == 1 for l in spoken),
         "the lines the reader read: %s" % [(l["line_number"], l["kind_number"], l["line_looks"], l["first_mark"],
                                               l["came"]) for l in lines], failures)
    print("    the reader: %s frames asked, %s with a way; %d pairs of line and speaker, %d with a speaker" % (
        world.get("talk_asked"), world.get("talk_way"), len(lines), len(spoken)))
    return failures


case("launcher-eldennet-read-reader", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                               "--read", "--read-plan", "16", "--read-pace-s", "8"] + PACE_MS +
     game("--field-mirror", "--title-frames", "720", "--wide-sheet", "--big-tree", "30000", "--actors", "40",
          "--wide-leads", "--camera-follow", "--talk-spans", "18,31,42,55,66,79", "--talk-lines",
          "--talk-who", "0,1,0", "--talk-mutes", "3", "--voice", "--tape", "--tape-page", "--prompt",
          "--talk-record",
          "--retitle-at-s", "100", "--retitle-for-s", "100", "--close-window-at", "7200", frames=7320),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=400,
     # The eight marks come at about 5.6, 21.8, 29.9, 46.1, 54.2, 70.4, 78.5 and 86.6 of the fake game's seconds of
     # the world; three talks, each from some four seconds before its first mark to just after its second, the
     # third without subtitles.
     prepare=install_eldennet(None, probe=True, gal_change=read_reader_gal, then=lines_leads),
     check=check_read_reader,
     what="the thirty-third round: the reader: plan 14's reading over three talks, and EldenNet's own reader "
          "reading the game's talk record through the layout's rows, the static's address from the layout's own "
          "item: each pair of line number and speaker told with the speaker's entity id and kind's number")


def read_events_gal(gal):
    """The events' gal/: the reader's, with the offer to talk and whom a character speaks to bound as the game's
    layout binds them (leads), at the fake game's places (--offer)."""
    read_reader_gal(gal)
    layout = os.path.join(gal, "layouts", "fakegame.toml")
    with open(layout) as f:
        body = f.read()
    # The parts' holder is copied as far as its speech part's word, which is bound beside the others.
    head = '[class.character_parts]\ncopy_size = 0x28\n'
    fields = '[class.character_parts.fields]\n'
    assert body.count(head) == 1 and body.count(fields) == 1
    body = body.replace(head, '[class.character_parts]\ncopy_size = 0x58\n', 1)
    body = body.replace(fields, fields + 'speech = { off = 0x50, ty = "ptr", group = "world", status = "lead" }\n', 1)
    body += ('\n[class.speech_a]\ncopy_size = 0x60\nstatus = "lead"\n[class.speech_a.fields]\n'
             'offer_kind = { off = 0x2C, ty = "u32", group = "ui" }\n'
             'offer_shown = { off = 0x5C, ty = "f32", group = "ui" }\n'
             '\n[class.speech_b]\ncopy_size = 0x150\nstatus = "lead"\n[class.speech_b.fields]\n'
             'at_hand = { off = 0x148, ty = "ptr", group = "ui" }\n'
             '\n[class.speech]\ncopy_size = 0x30\nstatus = "lead"\n[class.speech.fields]\n'
             'spoken_to = { off = 0x28, ty = "handle", group = "world" }\n')
    with open(layout, "w") as f:
        f.write(body)


def check_read_events(result):
    """The talk as events (--read-plan 17; the thirty-fourth read-only round): the reader's round, and beside it
    Augur, stepped on the reader's thread over each of its frames, tells each talk's start and end and each line's,
    against the marks; and the reader reads the leads beside the record (the fade, the offer, whom the speaker
    speaks to) through the layout, counted by span."""
    failures = check_read_reader(result, plan=17)
    failures += any_line(result, "ELDENNET", "read", stage="events", line_rule=1, offer_a=1, offer_b=1)
    report = os.path.join(result.paths["appdata"], "EldenNet", "probe", "lodestar-found.json")
    if not os.path.exists(report):
        return failures
    with open(report) as f:
        world = json.load(f).get("world") or {}
    ev = world.get("talk_events")
    need(isinstance(ev, dict), "the report has the talk as events", failures)
    if not isinstance(ev, dict):
        return failures
    rows = ev.get("event_rows") or []
    need(ev.get("rules", 0) > 1 and ev.get("line_rule") is True and ev.get("steps") == world.get("calls") and
         ev.get("more") == 0 and ev.get("payloads_refused") == 0 and ev.get("other_events") == 0 and
         0 < ev.get("augur_most_us", 0) <= ev.get("augur_us", 0),
         "Augur's steps: %s" % {k: ev.get(k) for k in ("rules", "line_rule", "steps", "more", "payloads_refused",
                                                        "other_events", "augur_us", "augur_most_us")}, failures)
    # Three talks of two lines each, thirteen seconds long. Each talk starts in the span before its first mark and
    # ends about its second; each line starts and ends once, in order, the two of a talk between the talk's start and end.
    kinds = [r["event"] for r in rows]
    of = lambda word: [r for r in rows if r["event"] == word]
    started, ended = of("talk_started"), of("talk_ended")
    line_on, line_off = of("line_started"), of("line_ended")
    need(len(rows) == 18 and len(started) == 3 and len(ended) == 3 and len(line_on) == 6 and len(line_off) == 6,
         "the events: %s" % kinds, failures)
    # (A talk ends within a second of the mark that follows its second press, on either side of it.)
    need([r["mark"] for r in started] == [1, 3, 5] and
         all(r["mark"] in (2 * n + 2, 2 * n + 3) for n, r in enumerate(ended)) and
         all(r.get("record") is True for r in started) and
         all(11000 <= r.get("held_ms", 0) <= 15000 for r in ended) and
         all(9000 <= r["since_mark_ms"] <= 13000 for r in started) and
         all(0 <= r["since_mark_ms"] <= 9000 for r in ended),
         "the talks' events against the marks: %s" % [(r["event"], r["mark"], r["since_mark_ms"], r.get("held_ms"))
                                                       for r in started + ended], failures)
    need([r["line_number"] for r in line_on] == list(range(7001, 7007)) and
         [r["line_number"] for r in line_off] == list(range(7001, 7007)) and
         all(r["kind_number"] and r["entity_id"] and (r["speaker_word"], r["speaker_area"]) != (0, 0)
             for r in line_on + line_off) and
         len({r["kind_number"] for r in line_on}) == 2 and
         all(a["kind_number"] == b["kind_number"] for a, b in zip(line_on, line_off)),
         "the lines' events: %s" % [(r["event"], r["line_number"], r["kind_number"], r["mark"]) for r in
                                     line_on + line_off], failures)
    order = []
    for n in range(3):
        order += ["talk_started", "line_started", "line_ended", "line_started", "line_ended", "talk_ended"]
    # Within one step a talk's start comes before its first line's, and a line's end before its talk's (Engine's
    # K211: opens outermost first, closes innermost first), by the priorities of the probe's two rules for a line.
    need(kinds == order, "the events' order: %s" % kinds, failures)
    # The leads by span (nine spans): span 2 lies wholly within the first talk, span 1 holds the offer before it.
    by = lambda key: ev.get(key) or []
    calls = world.get("calls_by") or []
    need(all(len(by(k)) == 9 for k in ("fade_read_by", "fade_full_by", "fade_part_by", "spoken_read_by",
                                       "spoken_self_by", "spoken_other_by", "offer_read_by", "offer_shown_by",
                                       "at_hand_by", "at_hand_spoken_by")),
         "the leads' counts by span: %s" % {k: len(v) for k, v in ev.items() if k.endswith("_by")}, failures)
    if failures:
        return failures
    # (The marks are the launcher's, by its own clock: each paced task lasts 8.1 s (PACE_MS), so the third mark
    # may land up to a second after the first talk's end. Span 2 is then the talk and, at its end, the offer come
    # back: every look of it has the full fade or the offer, and the offer in ten looks at the most.)
    edge = by("offer_shown_by")[2]
    need(by("fade_full_by")[2] >= 30 and by("fade_full_by")[2] + edge >= by("fade_read_by")[2] - 1 and edge <= 10 and
         by("fade_full_by")[0] == 0 and sum(by("fade_part_by")) == 0,
         "the fade: read %s, at one %s, the offer %s" % (by("fade_read_by"), by("fade_full_by"), by("offer_shown_by")),
         failures)
    need(by("spoken_read_by")[2] >= 10 and by("spoken_self_by") == by("spoken_read_by") and
         sum(by("spoken_other_by")) == 0,
         "whom the speaker speaks to: read %s, the main player %s, another %s" % (
             by("spoken_read_by"), by("spoken_self_by"), by("spoken_other_by")), failures)
    # (The reader looks while the fake game runs: a look that falls on a talk's first or last frame may read the
    # character at hand a frame before the offer, or its speech part a frame after: one look a talk at the most.)
    need(ev.get("offer_asked") == world.get("calls") and ev.get("offer_failed") == 0 and
         by("offer_read_by") == calls and by("offer_shown_by")[1] >= 20 and by("offer_shown_by")[2] <= 10 and
         by("at_hand_by")[1] >= 20 and by("at_hand_by")[2] <= 10 and sum(by("at_hand_spoken_by")) <= 3 and
         all(abs(a - b) <= 1 for a, b in zip(by("offer_shown_by"), by("at_hand_by"))),
         "the offer: asked %s of %s (refused %s), read %s of %s, shown %s, at hand %s, who speak to someone %s" % (
             ev.get("offer_asked"), world.get("calls"), ev.get("offer_failed"), by("offer_read_by"), calls,
             by("offer_shown_by"), by("at_hand_by"), by("at_hand_spoken_by")),
         failures)
    offered = ev.get("offer_kinds") or []
    hands = ev.get("hands") or []
    # (Nothing, 0, stands there before the fake game's world first sets the offer: in the first span alone.)
    need(offered and {k["value"] for k in offered if k["mark"] or k["value"]} == {3, 0xFFFFFFFF} and
         all(k["shown"] == (k["frames"] if k["value"] == 3 else 0) for k in offered) and ev.get("kinds_more") == 0,
         "the offer's kinds: %s" % offered, failures)
    need(len({(h["handle_word"], h["area_word"]) for h in hands}) == 2 and ev.get("hands_more") == 0 and
         all(h["kind_number"] and h["entity_id"] and h["frames"] for h in hands) and
         {h["kind_number"] for h in hands} == {r["kind_number"] for r in line_on},
         "the characters at hand: %s" % hands, failures)
    print("    the events: %d rows over %s steps (Augur %s us in all, %s at most); the offer shown %s, the fade at "
          "one %s" % (len(rows), ev.get("steps"), ev.get("augur_us"), ev.get("augur_most_us"),
                      by("offer_shown_by"), by("fade_full_by")))
    return failures


case("launcher-eldennet-read-events", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                               "--read", "--read-plan", "17", "--read-pace-s", "8"] + PACE_MS +
     game("--field-mirror", "--title-frames", "720", "--wide-sheet", "--big-tree", "30000", "--actors", "40",
          "--wide-leads", "--camera-follow", "--talk-spans", "18,31,42,55,66,79", "--talk-lines",
          "--talk-who", "0,1,0", "--talk-mutes", "3", "--voice", "--tape", "--tape-page", "--prompt",
          "--talk-record", "--offer",
          "--retitle-at-s", "100", "--retitle-for-s", "100", "--close-window-at", "7200", frames=7320),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=400,
     # The marks and the talks as in the reader's case; the offer stands from six seconds before each talk to its
     # start and for three seconds after it, with the character the talk is held with at hand.
     prepare=install_eldennet(None, probe=True, gal_change=read_events_gal, then=lines_leads),
     check=check_read_events,
     what="the thirty-fourth round: the talk as events: the reader's round, with Augur stepped on the reader's "
          "thread over each frame (each talk's start and end and each line's, against the marks) and the leads "
          "beside the talk record read through the layout: the fade, the offer and whom the speaker speaks to")


def read_families_gal(gal):
    """The families' gal/: the events', with the three leads for the menus that the thirty-fifth round kept bound
    at the fake game's places (--families): two numbers of the menu desk (one of them past its copy) and the gauge
    board's number in a class of its own."""
    read_events_gal(gal)
    layout = os.path.join(gal, "layouts", "fakegame.toml")
    with open(layout) as f:
        body = f.read()
    kinds = 'open_kinds = { off = 0x1C, ty = "u32", group = "ui", bits = "open_kinds" }'
    assert body.count(kinds) == 1, "the layout's open_kinds was not found"
    body = body.replace(kinds, kinds + ', '
                        'menu_up = { off = 0x4C, ty = "u32", group = "ui", status = "lead" }, '
                        'npc_menu = { off = 0x100, ty = "u32", far = true, group = "ui", status = "lead" }', 1)
    body += ('\n[class.hud_leads]\ncopy_size = 0x80\nstatus = "lead"\n[class.hud_leads.fields]\n'
             'hud_state = { off = 0x78, ty = "u32", group = "ui" }\n')
    with open(layout, "w") as f:
        f.write(body)


def read_foes_gal(gal):
    """The foes watch's gal/: the families', with our names for the open kinds' bits of the main menu's two pages that
    show the character's name, the system page (K279) and the status page, as the game's own layout names them: without
    both the launcher takes no picture at all."""
    read_families_gal(gal)
    layout = os.path.join(gal, "layouts", "fakegame.toml")
    with open(layout) as f:
        body = f.read()
    assert body.count('512 = "subtitle"\n') == 1, "the layout's bits of the open kinds were not found"
    with open(layout, "w") as f:
        f.write(body.replace('512 = "subtitle"\n', '512 = "subtitle"\n8192 = "status"\n32768 = "system"\n', 1) + PLACE_ROWS)


# The two tables of places (K439), for the round's looks: the stand-in's one sheet of resting places (world.cpp) serves
# as both. (A snapshot's cases keep the area's own number, which that sheet would replace.)
PLACE_ROWS = "".join('''
[place_rows.%s]
slot = 4
rows = 64
row_size = 0x30
type_mark = 0x3E4646D5
status = "confirmed"
fields = { flag = { off = 0x0, ty = "u32" }, map = { off = 0x10, ty = "u32" }, pos = { off = 0x14, ty = "vec3f" }, name = { off = 0x8, ty = "i32" }%s }
''' % (name, area) for name, area in (("points", ""), ("graces", ', area = { off = 0x20, ty = "i32" }')))


def check_read_families(result):
    """The menus by family (--read-plan 18; the thirty-fifth read-only round): one talk, then an NPC's own menu, a
    page of it, a shop, the main menu and the map, each held between two marks. The reader reads the leads for the
    menus through the layout and tells each value a lead took, span by span; the tape reads the objects behind the
    desk's words and the gauge board at every look; and the talk is told over twice: by Augur at the record's rest
    and by the round at the offer's return."""
    failures = check_read_lines(result, plan=18)
    failures += any_line(result, "ELDENNET", "read", stage="talk_static", placed=1)
    failures += any_line(result, "ELDENNET", "read", stage="events", line_rule=1, offer_a=1, offer_b=1)
    failures += any_line(result, "ELDENNET", "read", stage="families", leads_bound=3, leads=3)
    failures += any_line(result, "ELDENNET", "read", stage="tape_families", behind=6, hud=1)
    folder = os.path.join(result.paths["appdata"], "EldenNet", "probe")
    report, path = os.path.join(folder, "lodestar-found.json"), os.path.join(folder, "lodestar-tape.bin")
    if not os.path.exists(report) or not os.path.exists(path):
        return failures
    with open(report) as f:
        world = json.load(f).get("world") or {}
    ev = world.get("talk_events")
    need(isinstance(ev, dict), "the report has the talk as events", failures)
    if not isinstance(ev, dict):
        return failures
    # The talk, as Augur tells it, and its second end as the round does: the offer comes back when the NPC's menu
    # and its page are closed, thirty-one seconds after the record's rest, in the span after the sixth mark.
    rows = ev.get("event_rows") or []
    kinds = [r["event"] for r in rows]
    need(kinds == ["talk_started", "line_started", "line_ended", "line_started", "line_ended", "talk_ended",
                   "talk_free"], "the events' order: %s" % kinds, failures)
    need(ev.get("rules", 0) > 1 and ev.get("steps") == world.get("calls") and ev.get("more") == 0 and
         ev.get("payloads_refused") == 0 and ev.get("other_events") == 0,
         "Augur's steps: %s" % {k: ev.get(k) for k in ("rules", "steps", "more", "payloads_refused", "other_events")},
         failures)
    if len(rows) == 7:
        ended, free = rows[5], rows[6]
        need(rows[0]["mark"] == 1 and ended["mark"] in (2, 3) and 7000 <= ended.get("held_ms", 0) <= 11000 and
             free["mark"] == 6 and 29000 <= free.get("held_ms", 0) <= 33000 and
             2000 <= free["since_mark_ms"] <= 6000 and "held_ms" not in rows[0] and
             [r["line_number"] for r in rows[1:5]] == [7001, 7001, 7002, 7002],
             "the talk's two ends: %s" % [(r["event"], r["mark"], r["since_mark_ms"], r.get("held_ms")) for r in rows],
             failures)
    # The offer: on screen before the talk, never through the talk or a menu, and again once the page is closed.
    shown = ev.get("offer_shown_by") or []
    need(len(shown) == 16 and shown[1] >= 20 and shown[2] == 0 and shown[3] == 0 and shown[4] == 0 and
         shown[5] == 0 and shown[6] >= 10 and shown[7] >= 10,
         "the offer on screen by span: %s" % shown, failures)
    # The leads: every frame asked, none failed, every reading has a row; each lead was read.
    m = ev.get("menu_leads")
    need(isinstance(m, dict), "the report has the leads for the menus", failures)
    if not isinstance(m, dict):
        return failures
    read = m.get("leads_read") or []
    need(m.get("leads_asked") == world.get("calls") and m.get("leads_failed") == 0 and m.get("leads_more") == 0 and
         len(read) == 4 and all(10 * n > 9 * m["leads_asked"] for n in read),
         "the leads' counts: asked %s of %s, failed %s, without a row %s, read %s" % (
             m.get("leads_asked"), world.get("calls"), m.get("leads_failed"), m.get("leads_more"), read), failures)
    took = {}
    for r in m.get("lead_rows") or []:
        took.setdefault((r["menu_lead"], r["mark"]), set()).add(r["value"] | (r["value_high"] << 32))
        need(r["frames"] >= 1 and r["first_ms"] <= r["last_ms"], "a lead's row: %s" % r, failures)
    ones = 0xFFFFFFFF
    # What each lead reads in a span that lies wholly within one family's hold (the spans after the marks 3, 5, 8,
    # 11 and 13), and in the span before the talk (after the first mark, up to the talk: no menu).
    want = {
        # span: (menu_up, npc_menu, hud_state)
        3: (0x02000000, ones, 0x40),
        5: (0x02000000, 1, 0x40),
        8: (0x02000000, 0, 0x40),
        11: (0x02000001, 0, 0x41),
        13: (0x02000001, 0, 0x40),
        0: (0x01000000, 0, 0x43),
    }
    labels = ("menus.menu_up", "menus.npc_menu", "hud_leads.hud_state")
    wrong = []
    for span, values in want.items():
        for label, value in zip(labels, values):
            got = took.get((label, span))
            # (Before the first mark the fake game's world has not yet set its places in the first frames: nothing
            # may stand there beside the usual value.)
            if span == 0:
                if got is None or not {value} <= got <= {value, 0}:
                    wrong.append((label, span, sorted(got or [])))
            elif got != {value}:
                wrong.append((label, span, sorted(got or [])))
    need(not wrong, "the leads' values by span: %s" % wrong[:8], failures)
    # The menus' open kinds beside them, as the last lead: a row in every span.
    need(all(("menus.open_kinds", k) in took for k in range(16)),
         "the open kinds by span: %s" % sorted(k for l, k in took if l == "menus.open_kinds"), failures)
    # The tape: six roots behind words of the menus' static (the round's own list), and the gauge board's object,
    # each read at every look; the block behind the desk's word at 0x80 was read.
    tool, _ = load_tape_tool()
    with open(path, "rb") as f:
        data = f.read()
    try:
        tape = tool.Tape(data)
        for _ in tape.records():
            pass
        behind = {r["offset"]: i for i, r in enumerate(tape.roots) if r["kind"] == 4 and r["id"] == 1010}
        # (In the fake game the gauge board is also the lead speech_b's static: the lead's root stands for it.)
        board = [i for i, r in enumerate(tape.roots) if r["kind"] == 0 and r["id"] in (1009, 1021)]
        need(sorted(behind) == [0x80, 0x88, 0x708, 0x31E8, 0x3C88, 0x3CA8] and
             all(tape.roots[i].get("hot") for i in behind.values()) and len(board) == 1 and
             tape.roots[board[0]].get("hot"),
             "the tape's roots for the families: behind %s, the board %s" % ([hex(o) for o in sorted(behind)], board),
             failures)
        if 0x80 in behind:
            need(tape.targets[behind[0x80]].got >= 0x60,
                 "the block behind the desk's first word on the tape: %d bytes" % tape.targets[behind[0x80]].got,
                 failures)
    except tool.TapeError as e:
        failures.append("the tape does not read: %s" % e)
    print("    the families: %d rows of leads over %s frames; the talk free %s ms after its end" % (
        len(m.get("lead_rows") or []), m.get("leads_asked"), rows[6].get("held_ms") if len(rows) == 7 else None))
    return failures


case("launcher-eldennet-read-families", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                                 "--read", "--read-plan", "18", "--read-pace-s", "8"] + PACE_MS +
     game("--field-mirror", "--title-frames", "720", "--wide-sheet", "--big-tree", "30000", "--actors", "40",
          "--wide-leads", "--camera-follow", "--talk-spans", "18,27", "--talk-lines", "--talk-who", "0", "--voice",
          "--tape", "--tape-page", "--prompt", "--prompt-spans", "27,66", "--talk-record", "--offer",
          "--families", "1,27,42,2,42,58,3,74,90,4,99,114,5,116,131",
          "--retitle-at-s", "148", "--retitle-for-s", "100", "--close-window-at", "10020", frames=10140),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=520,
     # The fifteen marks come at about 5.6, 21.8, 29.9, 38.0, 46.1, 54.2, 62.3, 78.5, 86.6, 94.7, 102.8, 110.9,
     # 119.0, 127.1 and 135.2 of the fake game's seconds of the world. One talk from 18 to 27; then the NPC's own
     # menu to 42 and a page of it to 58, with the character still at hand to 66; the shop from 74 to 90, the main
     # menu from 99 to 114, the map from 116 to 131: each hold's span lies wholly within its family.
     prepare=install_eldennet(None, probe=True, gal_change=read_families_gal, then=lines_leads),
     check=check_read_families,
     what="the thirty-fifth round: the menus by family: one talk, then an NPC's menu, a page of it, a shop, the "
          "main menu and the map held between marks; the leads for the menus read through the layout and told "
          "value by value and span by span, the objects behind the desk's words and the gauge board on the tape "
          "at every look, and the talk told over twice (the record's rest, the offer's return)")


def jpeg_size(data):
    """The width and the height of a JPEG, from its first frame header; None where the bytes are no JPEG that ends
    as one."""
    if data[:3] != b"\xff\xd8\xff" or data[-2:] != b"\xff\xd9":
        return None
    at = 2
    while at + 9 < len(data):
        if data[at] != 0xFF:
            return None
        marker = data[at + 1]
        if marker in (0xC0, 0xC1, 0xC2):
            return int.from_bytes(data[at + 7:at + 9], "big"), int.from_bytes(data[at + 5:at + 7], "big")
        at += 2 + int.from_bytes(data[at + 2:at + 4], "big")
    return None


def check_foes_pictures(result, foes, folder):
    """The foes watch's menus, moments and pictures. The fake game opens its main menu from the world's 35th second
    to its 45th and its map from the 62nd to the 68th; two places open and close three episodes each; one flag is
    set and cleared; and the main player dies once. Every moment the round told the launcher has its answer in the
    launcher's counts, and every picture is a JPEG of the fake game's window named by a moment's time and label.
    Since K279: the main menu's system page is up from the world's 84th second to its 90th, and no picture is of
    that time; a flag's change and an episode's end are each followed two seconds on by an "after" moment; half a
    minute after the last picture comes a "steady" one; the window is wider than sixteen to nine, and a picture is
    of its middle alone; and the report has what each picture cost the launcher."""
    failures = []
    # The menus by value: every look asked, each of the four read in nearly all of them.
    menus = foes.get("foe_menus")
    need(isinstance(menus, dict), "the report has the menus beside the foes", failures)
    if not isinstance(menus, dict):
        return failures
    looks = foes.get("foe_looks", 0)
    read = menus.get("menus_read") or []
    need(menus.get("menus_asked") == looks and menus.get("menus_failed") == 0 and
         menus.get("menu_rows_more") == 0 and menus.get("menu_states_more") == 0 and len(read) == 4 and
         all(10 * n > 8 * looks for n in read),
         "the menus' counts: %s of %s looks, read %s" % (menus.get("menus_asked"), looks, read), failures)
    took = {}
    for r in menus.get("menu_rows") or []:
        took.setdefault(r["menu_lead"], set()).add(r["value"] | (r["value_high"] << 32))
        need(r["looks_found"] >= 1 and r["first_ms"] <= r["last_ms"], "a row of the menus: %s" % r, failures)
    # (Before the world begins the fake game has not yet set its places: nothing may stand there besides.)
    need(took.get("menus.menu_up", set()) - {0} == {0x01000000, 0x02000001} and
         took.get("menus.npc_menu") == {0} and
         took.get("hud_leads.hud_state", set()) - {0} == {0x43, 0x41, 0x40} and
         {0, 16, 256} <= took.get("menus.open_kinds", set()),
         "the menus by value: %s" % {k: sorted(v) for k, v in took.items()}, failures)
    states = menus.get("menu_states") or []
    by_state = {(r["kinds_kept"], r["menu_up_byte"], r["npc_menu"], r["hud_bits"]): r for r in states}
    need({(0, 1, 0, 3), (16, 2, 0, 1), (256, 2, 0, 0)} <= set(by_state) and
         all(r["first_ms"] <= r["last_ms"] and r["told_n"] <= min(r["stood"], 3) for r in states),
         "the menus' states: %s" % states, failures)
    if {(0, 1, 0, 3), (16, 2, 0, 1), (256, 2, 0, 0)} <= set(by_state):
        # The main menu and the map each came once and stood, and the plain state came back after each.
        need(by_state[(16, 2, 0, 1)]["told_n"] == 1 and by_state[(256, 2, 0, 0)]["told_n"] == 1 and
             by_state[(0, 1, 0, 3)]["told_n"] >= 2 and
             8500 <= by_state[(16, 2, 0, 1)]["last_ms"] - by_state[(16, 2, 0, 1)]["first_ms"] <= 11000 and
             4500 <= by_state[(256, 2, 0, 0)]["last_ms"] - by_state[(256, 2, 0, 0)]["first_ms"] <= 7000,
             "the main menu and the map as states: %s" % states, failures)
    # The moments, in the order they came: a row for each, one told for each look that had any.
    kinds = ("moment", "test", "flag", "episode_open", "episode_close", "health_zero", "episode", "menu", "lead",
             "after", "steady")
    moments = foes.get("foe_moments") or []
    by = dict(zip(kinds, foes.get("moments_by") or []))
    told = dict(zip(kinds, foes.get("moments_told") or []))
    held = dict(zip(kinds, foes.get("moments_held") or []))
    # (Held: the plain state of the menus comes a fourth time after the system page, past its allowance of three,
    # where the title's state was told too.)
    need(len(by) == 11 and len(told) == 11 and len(held) == 11 and foes.get("moments_more") == 0 and
         sum(held.values()) == held.get("menu", 0) + held.get("lead", 0) <= 1 and
         sum(by.values()) == len(moments) and
         all(by[k] == len([m for m in moments if m["moment"] == k]) for k in kinds) and
         all(told[k] == len([m for m in moments if m["moment"] == k and m["told"]]) for k in kinds) and
         [m["at_ms"] for m in moments] == sorted(m["at_ms"] for m in moments),
         "the moments' counts: by %s, told %s, held %s, more %s, %d rows" % (
             by, told, held, foes.get("moments_more"), len(moments)), failures)
    # Two flags' changes; six starts and six ends (two places, three episodes each; the two places' share a look,
    # so three of each are told, or a start more where a look fell between the fake game's writes of the two:
    # Quarry's tree saw that, 2026-12-22); the main player's health at nothing once; the menus four times or a few more
    # (the title's state before the world's); and the wait of ten seconds in an episode of falling health at most
    # once (the first character dies ten seconds before its bar lets go of it: the two may fall in one look).
    need(by.get("flag") == 2 and told.get("flag") == 2 and by.get("episode_open") == 6 and
         by.get("episode_close") == 6 and told.get("episode_open") in (3, 4) and told.get("episode_close") >= 2 and
         by.get("health_zero") == 1 and told.get("health_zero") == 1 and by.get("episode", 0) <= 1 and
         by.get("menu", 0) >= 5 and 5 <= by.get("menu", 0) + by.get("lead", 0) <= 8 and
         by.get("test") == 0 and by.get("moment") == 0,
         "the moments by kind: %s, told %s" % (by, told), failures)
    # K279's two kinds. Two seconds on from a flag's change or an episode's end, told by a look that tells nothing
    # else, and naming the row it follows: the two changes of the flag and the three looks that ended episodes
    # ask five, fewer where two came within the two seconds. And half a minute after the last picture, at the end
    # of the run, a steady one, once or twice.
    after = [m for m in moments if m["moment"] == "after"]
    need(3 <= len(after) <= 6 and all(m["told"] for m in after) and
         all("of_row" in m and m["of_row"] < len(moments) and
             moments[m["of_row"]]["moment"] in ("flag", "episode_close") and
             2000 <= m["at_ms"] - moments[m["of_row"]]["at_ms"] <= 3200 for m in after),
         "the moments two seconds on: %s" % [(m["at_ms"], m.get("of_row")) for m in after], failures)
    steady = [m for m in moments if m["moment"] == "steady"]
    need(1 <= len(steady) <= 2 and all(m["told"] and "self_hp" in m for m in steady),
         "the steady moments: %s" % steady, failures)
    places = len(foes.get("foe_places") or [])
    flags = {r["flag"] for r in foes.get("flag_rows") or []}
    need(all((m["moment"] == "flag") == ("flag" in m) and
             (m["moment"] in ("menu", "lead")) == ("state_row" in m) and
             ("of_row" not in m or m["moment"] == "after") and
             (m["moment"] in ("episode_open", "episode_close", "episode")) == ("place" in m) and
             m.get("place", 0) < max(places, 1) and m.get("state_row", 0) < max(len(states), 1) and
             m.get("flag", 9290) in flags for m in moments),
         "what each moment is about: %s" % moments, failures)
    # Each moment's reference (the owner, 2026-12-19): where and when it was and who was near. The nearest
    # characters, six at most and nearest first, by the game's two numbers, with the distance in tenths of a metre
    # and the two bits; never a place, a handle or an address.
    def reference(m):
        e, k, d = m.get("near_entities"), m.get("near_kind_ids"), m.get("near_dm")
        if not (isinstance(e, list) and isinstance(k, list) and isinstance(d, list)):
            return False
        if not (len(e) == len(k) == len(d) <= 6 and d == sorted(d)):
            return False
        return (m.get("near_on_screen", -1) in range(1 << len(e)) and m.get("near_dead", -1) in range(1 << len(e))
                and set(m) <= {"at_ms", "moment", "flag", "state_row", "place", "told", "block_id", "hour", "minute",
                               "self_hp", "near_entities", "near_kind_ids", "near_dm", "near_on_screen", "near_dead",
                               "named_places", "named_entities", "of_row", "copy_us", "encode_us"})
    need(all(reference(m) for m in moments), "each moment's reference: %s" % moments, failures)
    # Whom the display's own places name at that moment, whether near or not (Engine's K300, schema 40): the place's
    # row and the character's entity number, one for one. The fake game's bar names its three characters in turn, at
    # both places alike. A row names the places whose episodes are open at its look, in any order, and the turn's own
    # character at each, up to the row that ends them; no other row names anyone. A turn's two episodes begin and end within half a second of each
    # other, not always in one look: the game may draw the bar in the middle of one, which then has one place of the
    # two (seen once, on 2026-12-22).
    episodes = foes.get("foe_episodes") or []
    turns = [[e for e in episodes if e.get("entity_id") == who] for who in (20001, 20002, 20003)]
    apart = [[max(e[k] for e in t) - min(e[k] for e in t) for k in ("first_ms", "gone_ms")] for t in turns if t]
    need(len(episodes) == 6 and [sorted(e["place"] for e in t) for t in turns] == [[0, 1]] * 3 and
         all(ms < 500 for pair in apart for ms in pair), "the bar's three turns at both places: %s" % apart, failures)
    ended = -1
    for m in moments:
        at = m["at_ms"]
        ended = at if m["moment"] == "episode_close" else ended
        named = sorted(zip(m.get("named_places", []), m.get("named_entities", [])))
        want = sorted((e["place"], e["entity_id"]) for e in episodes
                      if e["first_ms"] <= at and (at < e["gone_ms"] or at == e["gone_ms"] != ended))
        need(len(m.get("named_places", [])) == len(m.get("named_entities", [])) and named == want,
             "whom the display names at %s (%s): %s, not %s" % (at, m["moment"], named, want), failures)
    # The fake world's characters stand on rings round the main player, the i-th at 4 m and 3 m more each, with the
    # entity number 20001 + i and the kind number 81100 + 100 i (world.cpp); the fourth is dead from the start. A
    # look that opened an episode, or saw the main player's health at nothing, read all of that; the look that ends
    # the last episode, after the fall, may have read no frame, and its row then says nothing of it.
    in_world = [m for m in moments if m["moment"] in ("episode_open", "health_zero")]
    need(bool(in_world) and all(
        m.get("block_id", 0) != 0 and "self_hp" in m and m.get("hour") in range(24) and m.get("minute") in range(60) and
        m["near_entities"] == [20001 + i for i in range(6)] and
        m["near_kind_ids"] == [81100 + 100 * i for i in range(6)] and
        m["near_dm"] == [40 + 30 * i for i in range(6)] and m["near_dead"] & 8 and m["near_on_screen"] < 64
        for m in in_world),
         "a moment in the world names its block, the clock, the health and who is near: %s" % in_world, failures)
    need(all(("block_id" in m) == (len(m["near_entities"]) > 0) for m in moments if m["moment"] == "episode_close"),
         "a close's reference is whole or bare: %s" % [m for m in moments if m["moment"] == "episode_close"],
         failures)
    need(all(m["self_hp"] == 0 for m in moments if m["moment"] == "health_zero"),
         "the main player's health at its fall: %s" % in_world, failures)
    zero = [m for m in moments if m["moment"] == "health_zero"]
    eps = foes.get("foe_episodes") or []
    if len(zero) == 1 and len(eps) == 6:
        # The main player dies four seconds into the third episode.
        need(2500 <= zero[0]["at_ms"] - eps[4]["first_ms"] <= 5500,
             "the main player's fall against the third episode: %s and %s" % (zero[0]["at_ms"], eps[4]["first_ms"]),
             failures)
    # The pictures. The launcher's log: the folder cleared, the test picture by the first way, a line a picture
    # (no path in any), and the counts at the end; the round's report holds the same counts.
    failures += any_line(result, "LAUNCHER", "shots", on=1, cleared=2, most=1200, side=1920, floor_ms=100)
    # The two pictures of an earlier run (with_old_pictures) went, and the console said so; the tester's own file
    # beside them stayed.
    need(any(l.startswith("EldenNet read: 2 pictures of an earlier run deleted") for l in result.lines),
         "the console says that the earlier run's pictures were deleted", failures)
    # The launcher's own panel is asked out of the pictures, each time it opens a window (whether the system knows
    # how is its own word).
    out = [e for e in result.events("LAUNCHER", "shots") if "panel_out" in e]
    need(1 <= len(out) <= 4 and all(e.get("panel_out") in ("0", "1") for e in out),
         "the panel asked out of the pictures: %s" % out, failures)
    tests = result.events("LAUNCHER", "shot")
    # The test picture (K268): the fake game's window lies under the launcher's panel at first (--window-under),
    # and Wine does not know how to leave the panel out of a copy of the screen, so the launcher says once that the
    # window is covered and takes nothing; once the window lies clear, the test picture is taken by the copy.
    test = [e for e in tests if "test" in e]
    need(len(test) == 2 and test[0].get("test") == "0" and test[0].get("covered") == "1" and
         test[1].get("test") == "1" and test[1].get("way") == "copy" and test[1].get("layered") == "0" and
         test[1].get("cut") == "1",
         "the test picture, first covered and then taken, and cut to the middle: %s" % test, failures)
    need(all(e.get("panel_out") == "0" for e in out), "Wine leaves the panel in a copy of the screen: %s" % out,
         failures)
    lines = [e for e in tests if "n" in e]
    pictures = foes.get("pictures")
    need(isinstance(pictures, dict), "the report has the pictures' counts: %s" % sorted(foes), failures)
    if not isinstance(pictures, dict):
        return failures
    total = sum(told.values())
    answered = (pictures.get("taken", 0) - 1 + pictures.get("no_rate", 0) + pictures.get("no_cap", 0) +
                pictures.get("no_front", 0) + pictures.get("no_capture", 0) + pictures.get("no_cover", 0) +
                pictures.get("no_system", 0))
    # A picture taken and deleted again for the system page has its line all the same.
    removed = len([e for e in tests if "removed" in e])
    # Covered: the map's coming and its going (the window lies under the panel from the world's 61st second to its
    # 69th), and what the menus did before the test picture (the title's state and the world's first, at most).
    need(pictures.get("pictures_by") == "copy" and "printed" not in pictures and pictures.get("no_cap") == 0 and
         pictures.get("no_capture") == 0 and pictures.get("no_front") == 0 and answered == total and
         2 <= pictures.get("no_cover", 0) <= 7 and
         pictures.get("taken", 0) - 1 == len(lines) - removed and
         pictures.get("taken", 0) >= total - 3 - pictures.get("no_cover", 0) - pictures.get("no_system", 0) and
         pictures.get("kib", 0) >= 1,
         "the pictures' counts: %s against %d moments told and %d lines of the launcher's" % (
             pictures, total, len(lines)), failures)
    # No picture is of a moment at which the window was covered: the map's state came and went unpictured.
    if (256, 2, 0, 0) in by_state:
        span = by_state[(256, 2, 0, 0)]
        inside = [e for e in lines if re.fullmatch(r"\d+", e.get("ms", "")) and
                  span["first_ms"] - 300 <= int(e["ms"]) <= span["last_ms"] + 300]
        need(not inside, "a picture while the window was covered: %s" % inside, failures)
    # K279: no picture while the round reads the system page. The page's coming is a moment, and the launcher
    # counts it by that reason and says so once; no picture is of a time inside the page's span; and one taken
    # just before it and deleted again is counted with them.
    system = [r for r in states if r["kinds_kept"] & 0x8000]
    said = [e for e in tests if e.get("kept_back") == "1" and "said" in e]
    need(len(system) == 1 and system[0]["told_n"] == 1 and 1 <= pictures.get("no_system", 0) <= 3 + removed and
         len(said) == 1 and said[0].get("blind") == "0" and all(e.get("removed") == "1" for e in tests if "removed" in e) and
         any(l.startswith("EldenNet read: No picture is taken while the main menu's system page is up")
             for l in result.lines),
         "the system page: %s, %s kept back, %d deleted again, said %s" % (
             system, pictures.get("no_system"), removed, said), failures)
    if len(system) == 1:
        span = system[0]
        need(4500 <= span["last_ms"] - span["first_ms"] <= 7000, "the system page's span: %s" % span, failures)
        inside = [m for m in moments if span["first_ms"] <= m["at_ms"] <= span["last_ms"] and "copy_us" in m]
        need(not inside or removed >= len(inside), "a picture while the system page was up: %s" % inside, failures)
        names_now = os.listdir(os.path.join(folder, "shots")) if os.path.isdir(os.path.join(folder, "shots")) else []
        on_disk = [n for n in names_now if re.fullmatch(r"shot-(\d{9})-([a-z_]+)\.jpg", n) and
                   span["first_ms"] <= int(n[5:14]) <= span["last_ms"]]
        need(not on_disk, "a picture file of the system page's span: %s" % on_disk, failures)
    # What the pictures cost the launcher: each one timed, the means and the longest in the summary, and each
    # picture's own two times in its moment's row (the last picture's may come after the round's last look).
    costed = [m for m in moments if "copy_us" in m]
    need(pictures.get("timed") == len(lines) and pictures.get("copy_us_mean", 0) > 0 and
         pictures.get("copy_us_mean", 0) <= pictures.get("copy_us_most", 0) and
         pictures.get("encode_us_mean", 0) > 0 and
         pictures.get("encode_us_mean", 0) <= pictures.get("encode_us_most", 0) and
         len(lines) - 2 <= len(costed) <= len(lines) and
         all(m["told"] and "encode_us" in m and m["copy_us"] <= pictures.get("copy_us_most", 0) and
             m["encode_us"] <= pictures.get("encode_us_most", 0) for m in costed) and
         all(re.fullmatch(r"\d+", e.get("copy_us", "")) and re.fullmatch(r"\d+", e.get("encode_us", ""))
             for e in lines),
         "the pictures' cost: %s, %d rows with a cost against %d lines" % (pictures, len(costed), len(lines)),
         failures)
    line_at = {(int(e["ms"]), e.get("kind")) for e in lines if re.fullmatch(r"\d+", e.get("ms", ""))}
    need(all((m["at_ms"], m["moment"]) in line_at for m in costed),
         "a row's cost is of the launcher's picture of that moment: %s" % costed[:4], failures)
    # The steady moment and an "after" each got a picture.
    need(any(m["moment"] == "steady" for m in costed) and any(m["moment"] == "after" for m in costed),
         "a steady picture and one two seconds on: %s" % sorted({m["moment"] for m in costed}), failures)
    shots = os.path.join(folder, "shots")
    names = sorted(os.listdir(shots)) if os.path.isdir(shots) else []
    need("notes.txt" in names, "a file that is not a picture of ours stays in the folder: %s" % names, failures)
    names = [n for n in names if n != "notes.txt"]
    need(len(names) == pictures.get("taken") and "shot-000000000-test.jpg" in names,
         "the pictures' folder: %s" % names, failures)
    told_at = {(m["at_ms"], m["moment"]) for m in moments if m["told"]}
    size = 0
    for name in names:
        with open(os.path.join(shots, name), "rb") as f:
            data = f.read()
        size += len(data)
        dims = jpeg_size(data)
        fit = re.fullmatch(r"shot-(\d{9})-([a-z_]+)\.jpg", name)
        # The fake game's window is 700 by 320 with its frame (--window-width), wider than sixteen to nine: the
        # picture is of the middle of its inside, sixteen to nine, not enlarged (K279: the game's drawn image).
        need(dims is not None and 200 <= dims[1] <= 320 and dims[0] == (dims[1] * 16 + 4) // 9 and len(data) >= 600,
             "the picture %s: %s, %d bytes" % (name, dims, len(data)), failures)
        need(fit is not None and (name == "shot-000000000-test.jpg" or (int(fit.group(1)), fit.group(2)) in told_at),
             "the picture %s is of no moment the round told" % name, failures)
    need(abs(size // 1024 - pictures.get("kib", 0)) <= 1, "the pictures' size: %d bytes against %s KiB" % (
        size, pictures.get("kib")), failures)
    need(all(re.fullmatch(r"\d+", e.get("ms", "")) and e.get("kind") in kinds and e.get("blank") == "0" and
             e.get("layered") == "0" for e in lines), "the launcher's lines of its pictures: %s" % lines[:4], failures)
    end = [e for e in result.events("LAUNCHER", "shots") if "taken" in e]
    need(len(end) == 1 and int(end[0]["taken"]) == pictures.get("taken") and int(end[0]["moments"]) == total and
         int(end[0].get("kept_back", -1)) == pictures.get("no_system") and
         int(end[0].get("costs", -1)) == pictures.get("timed"),
         "the launcher's last count: %s" % end, failures)
    print("    the pictures: %d moments (%d told), %d pictures in %d KiB, %s within the floor, %s covered, %s kept "
          "back (%d deleted again); a picture's copy %s us on average and %s at most, its encode %s and %s" % (
              len(moments), total, pictures.get("taken", 0), pictures.get("kib", 0), pictures.get("no_rate"),
              pictures.get("no_cover"), pictures.get("no_system"), removed, pictures.get("copy_us_mean"),
              pictures.get("copy_us_most"), pictures.get("encode_us_mean"), pictures.get("encode_us_most")))
    return failures


def check_foes_sheet(result, foes, folder):
    """The contact sheet (K289): the tool's foes-sheet command, as read.cmd runs it after the launcher has ended,
    writes one page beside the report from the report's moment rows and the names in the pictures' folder. Every
    told row whose picture is there has it beside it; the file that is no picture of ours is nowhere on the page;
    the page has no script and names nothing outside the shots folder. A tool built without the probe option has
    no such command."""
    failures = []
    code, out, err = run_engine(result.args, result.env, [])
    has = "foes-sheet" in out + err
    page = os.path.join(folder, "foes-sheet.html")
    if not has:
        code, out, err = run_engine(result.args, result.env, ["foes-sheet", "--folder", result.as_win(folder)])
        need(code == 2 and not os.path.exists(page), "a tool without the probe option ran foes-sheet: exit %s" % code,
             failures)
        return failures
    with open(page, "w") as f:
        f.write("the page of a run before")
    code, out, err = run_engine(result.args, result.env, ["foes-sheet", "--folder", result.as_win(folder)])
    line = [l for l in out.splitlines() if l.startswith("foes-sheet: ")]
    need(code == 0 and len(line) == 1 and "page=foes-sheet.html " in line[0],
         "foes-sheet: exit %s %s %s" % (code, out[-300:], err[-300:]), failures)
    if failures:
        return failures
    counts = {k: int(v) for k, v in (w.split("=") for w in line[0].split()[2:])}
    with open(page, encoding="utf-8") as f:
        html = f.read()
    moments = foes.get("foe_moments") or []
    names = sorted(os.listdir(os.path.join(folder, "shots")))
    ours = [n for n in names if re.fullmatch(r"shot-\d{9,19}-[a-z_]+\.jpg", n)]
    row_names = {"shot-%09d-%s.jpg" % (m["at_ms"], m["moment"]) for m in moments if m.get("told")}
    linked = sorted(n for n in ours if n in row_names)
    need(counts.get("rows") == len(moments) and counts.get("told") == sum(1 for m in moments if m.get("told")) and
         counts.get("linked") == len(linked) and counts.get("names") == len(names) and
         counts.get("refused") == len(names) - len(ours) and counts.get("loose") == len(ours) - len(linked) and
         counts.get("bare") == counts.get("told", 0) - len(linked) and counts.get("more") == 0 and
         counts.get("bytes") == len(html.encode("utf-8")),
         "the sheet's counts %s against %d rows, %d names, %d of ours, %d linked" % (
             counts, len(moments), len(names), len(ours), len(linked)), failures)
    need(len(linked) >= 10 and "shot-000000000-test.jpg" in ours and "shot-000000000-test.jpg" not in linked,
         "the sheet's pictures: %d linked of %s" % (len(linked), ours), failures)
    hrefs = re.findall(r'(?:href|src)="([^"]*)"', html)
    pictures = [h for h in hrefs if not h.startswith("#r")]
    need(sorted(set(pictures)) == ["shots/" + n for n in ours] and len(pictures) == 2 * len(ours),
         "the sheet's links: %s" % sorted(set(pictures))[:6], failures)
    need(all(re.fullmatch(r"#r\d+", h) and int(h[2:]) < len(moments) for h in hrefs if h.startswith("#r")),
         "the sheet's links to rows", failures)
    low = html.lower()
    need("notes" not in low and "<script" not in low and "http:" not in low and "https:" not in low and "javascript" not in low and
         " on" + "error" not in low and "default-src 'none'" in html,
         "the sheet names something it may not", failures)
    need(os.path.basename(os.path.dirname(page)) == "probe" and not os.path.exists(
        os.path.join(folder, "shots", "foes-sheet.html")), "the sheet's place", failures)
    # The same again gives the same page; and as read.cmd runs it, with no folder named, it finds the round's own
    # folder by the system (the Wine prefix's, where no run of ours wrote) and says there is no report.
    code, out, _ = run_engine(result.args, result.env, ["foes-sheet", "--folder", result.as_win(folder)])
    with open(page, encoding="utf-8") as f:
        need(code == 0 and f.read() == html, "foes-sheet twice: exit %s" % code, failures)
    code, out, _ = run_engine(result.args, result.env, ["foes-sheet"])
    need(code == 1 and "page=none reason=no_report" in out, "foes-sheet with no folder: exit %s %s" % (code, out[-200:]),
         failures)
    print("    the sheet: %d rows, %d with their picture, %d names of which %d left out, %d bytes" % (
        counts.get("rows", 0), counts.get("linked", 0), counts.get("names", 0), counts.get("refused", 0),
        counts.get("bytes", 0)))
    return failures


def check_read_foes_held(result):
    """K279, 5, end to end (Engine's K296): a picture taken just before the system page came up is deleted again.
    The fake game's first bar names a character three times, and one watched flag is set and cleared: eight moments
    five seconds apart or more, each with its picture. The fake game raises the main menu's system page for three
    seconds whenever a new picture of the launcher's is there (--system-on-file), so that the round's next look
    after a picture reads the page's bit. The launcher then deletes the picture it took since the look before,
    says so, and counts it with the moments held back. Whether the page is up by the very next look is a race of
    some tens of milliseconds under Wine, so the case asks for one such picture at least, of eight; a picture that
    stayed was taken before the page came up, as the rule allows."""
    failures = []
    failures += any_line(result, "ELDENNET", "read", stage="foes_menus", system_bit=1, pictures=1)
    failures += any_line(result, "ELDENNET", "read", stage="left", reader_parked=1, tape_waiting=0)
    folder = os.path.join(result.paths["appdata"], "EldenNet", "probe")
    report = os.path.join(folder, "lodestar-found.json")
    if not os.path.exists(report):
        return failures + ["no report in the probe folder"]
    code, out, _ = run_engine(result.args, result.env, ["lint", "--report", result.as_win(report)])
    need(code == 0, "lint --report lodestar-found.json: exit %s %s" % (code, out[-400:]), failures)
    with open(report) as f:
        d = json.load(f)
    foes = d.get("foes")
    need(isinstance(foes, dict) and isinstance(foes.get("pictures"), dict), "the report has the pictures' counts",
         failures)
    if failures:
        return failures
    pictures, moments = foes["pictures"], foes.get("foe_moments") or []
    shots = result.events("LAUNCHER", "shot")
    taken = [e for e in shots if "n" in e and re.fullmatch(r"\d+", e.get("ms", ""))]
    removed = [e for e in shots if "removed" in e]
    names = sorted(os.listdir(os.path.join(folder, "shots")))
    ours = [n for n in names if re.fullmatch(r"shot-(\d{9})-([a-z_]+)\.jpg", n)]
    gone = [e for e in taken if "shot-%09d-%s.jpg" % (int(e["ms"]), e.get("kind")) not in ours]
    need(len(taken) >= 5, "the launcher's pictures of the round's moments: %s" % [
        (e.get("kind"), e.get("ms")) for e in taken], failures)
    need(len(removed) >= 1 and all(e.get("kept_back") == "1" and e.get("removed") == "1" for e in removed) and
         len(gone) == len(removed),
         "the launcher deleted a picture again when the next look read the system page: %d lines, %s gone of %s" % (
             len(removed), [(e.get("kind"), e.get("ms")) for e in gone], [(e.get("kind"), e.get("ms")) for e in taken]),
         failures)
    need(any(l.startswith("EldenNet read: No picture is taken while the main menu's system page is up")
             for l in result.lines), "the console says why", failures)
    # The counts: a deleted picture is counted with the moments held back and not with the pictures taken, and
    # the folder holds what the counts say.
    need(pictures.get("no_system", 0) >= len(removed) + 1 and
         pictures.get("taken", 0) - 1 == len(taken) - len(removed) and
         len(ours) == pictures.get("taken") and "shot-000000000-test.jpg" in ours,
         "the counts: %s against %d lines, %d deleted, and the folder %s" % (
             pictures, len(taken), len(removed), names), failures)
    # Each deleted picture's moment has its row, told; and the page was read: one state of the menus with its bit.
    told_at = {(m["at_ms"], m["moment"]) for m in moments if m["told"]}
    need(all((int(e["ms"]), e.get("kind")) in told_at for e in gone), "the deleted pictures' rows", failures)
    system = [r for r in (foes.get("foe_menus") or {}).get("menu_states", []) if r["kinds_kept"] & 0x8000]
    need(len(system) == 1 and system[0]["looks_found"] >= 10, "the system page's state: %s" % system, failures)
    # The sheet of such a run: a deleted picture is not linked, and its row says that it has none.
    code, out, err = run_engine(result.args, result.env, [])
    if "foes-sheet" in out + err:
        code, out, _ = run_engine(result.args, result.env, ["foes-sheet", "--folder", result.as_win(folder)])
        page = os.path.join(folder, "foes-sheet.html")
        html = ""
        if os.path.exists(page):
            with open(page, encoding="utf-8") as f:
                html = f.read()
        need(code == 0 and html and "no picture: not taken" in html and
             not [e for e in gone if "shot-%09d-%s.jpg" % (int(e["ms"]), e.get("kind")) in html] and
             all(("shots/" + n) in html for n in ours),
             "the sheet of a run with a deleted picture: exit %s" % code, failures)
    print("    held back: %d pictures of moments, %d deleted again at the next look (%s); %s moments held back, %s "
          "pictures kept" % (len(taken), len(removed), ", ".join("%s at %s ms" % (e.get("kind"), e.get("ms"))
                                                                 for e in gone), pictures.get("no_system"),
                             pictures.get("taken")))
    return failures


case("launcher-eldennet-read-foes-held", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                                  "--read", "--read-plan", "19"] +
     game("--field-mirror", "--title-frames", "720", "--wide-sheet", "--actors", "8", "--wide-leads",
          "--camera-follow", "--bar-span", "15,25,0,35,45,1,55,60,2", "--foe-flag", "9290,20,40",
          "--paint-window", "--window-under", "500,501",
          "--system-on-file", "{appdata}\\EldenNet\\probe\\shots\\shot-*.jpg",
          "--close-window-at", "4680", frames=4800),
     program="{launcher}", needs=EN_PICTURE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=240,
     # The fake game's world begins twelve seconds in. Its first bar names a character from the world's 15th second
     # to its 25th, from the 35th to the 45th and from the 55th to the 60th; its one watched flag is set in the 20th
     # and cleared in the 40th (the round first answers the flags about eight seconds into the world, and a first
     # answer is no change): eight moments five seconds apart or more. The system page comes up as soon as a new
     # picture is there and stays three seconds; the window closes at the world's 66th second.
     prepare=install_eldennet(None, probe=True, gal_change=read_foes_gal, then=with_saves_and_old_pictures),
     check=check_read_foes_held,
     what="the foes watch's pictures: one taken just before the main menu's system page came up is deleted again "
          "by the launcher at the round's next look (K279, 5), end to end")


def check_read_foes(result):
    """The foes watch (--read-plan 19; the thirty-sixth read-only round): no tasks of the tester's and no marks. The
    reader looks at the HUD's object five times a second and notes where it names a character near by; the round
    tells each stretch a place named one character as an episode, with the outcome it saw (felled, the main player
    died, or the foe left), and how the flags of the great foes' sheet moved. The fake game's first bar names three
    characters in turn (--bar-span): the first dies while it is named, the second is let go, and the main player
    dies while the third is named; one flag of the sheet is set and cleared (--foe-flag); and the board is as wide
    as a look reads, with more objects behind it than a look takes (--wide-hud), one of which names the bar's
    character too. Since the pictures (O221, K264): the main menu and the map are opened once each (--families,
    --menu-spans), the three kept leads for the menus are read in every look and tallied by value, the round tells
    its moments, and the launcher takes a picture of the fake game's window (--paint-window) at each, after its
    test picture."""
    failures = any_line(result, "LAUNCHER", "tasks", count=2, plan=19)
    failures += any_line(result, "ELDENNET", "read", stage="foes_menus", leads_bound=3, leads=3, subtitle_bit=1,
                         system_bit=1, pictures=1)
    failures += any_line(result, "ELDENNET", "read", stage="plan", plan=19, known=1)
    failures += any_line(result, "ELDENNET", "read", stage="searches", foes=1)
    failures += any_line(result, "ELDENNET", "read", stage="foes", places=2, episodes=6, changes=2, dropped=0)
    failures += any_line(result, "ELDENNET", "read", stage="left", reader_parked=1, tape_waiting=0)
    events = result.events("ELDENNET", "read")
    stages = {e.get("stage") for e in events}
    need(not stages & {"phase_scan", "sets", "talk", "survey", "sheet", "seeks", "stay_ways", "tape", "voice",
                       "watch_ways", "tree", "sweep", "events", "families"},
         "parts of other plans were made: %s" % sorted(stages), failures)
    need(not [e for e in events if "mark" in e and e.get("stage") != "gathered"],
         "the round took a mark: %s" % [e for e in events if "mark" in e][:3], failures)
    need(not [e for e in events if e.get("report") in ("refused", "lost", "foes_words_cut")],
         "the report was refused or cut", failures)
    folder = os.path.join(result.paths["appdata"], "EldenNet", "probe")
    report = os.path.join(folder, "lodestar-found.json")
    need(not os.path.exists(os.path.join(folder, "lodestar-tape.bin")), "the round made a tape", failures)
    if not os.path.exists(report):
        return failures + ["no report in the probe folder"]
    code, out, _ = run_engine(result.args, result.env, ["lint", "--report", result.as_win(report)])
    need(code == 0, "lint --report lodestar-found.json: exit %s %s" % (code, out[-400:]), failures)
    with open(report) as f:
        d = json.load(f)
    need(d["report"] == "lodestar" and d["schema"] == 47,
         "the report's kind: %s %s" % (d.get("report"), d.get("schema")), failures)
    need(not [k for k in ("watch", "sweep", "tree", "tape", "phase_scan", "survey", "sheet", "lists_seek",
                          "player_set", "camera_read", "ride_states", "talk", "follow", "field_watch") if k in d],
         "the report holds parts of other plans: %s" % sorted(d), failures)
    cost = d.get("cost") or {}
    need(cost.get("left") is True and cost.get("session_s", 0) >= 90,
         "the report's leaving: left %s after %s s" % (cost.get("left"), cost.get("session_s")), failures)
    foes = d.get("foes")
    need(isinstance(foes, dict), "the report has the foes watch: %s" % sorted(d), failures)
    if not isinstance(foes, dict):
        return failures
    # The looks: five a second for the hundred seconds or so the round was ready, nearly all of them read. The fake
    # game's board lies in a block of 64 KiB, which is read whole, and 1,100 of its words point to blocks of 1 KiB:
    # 1,024 of them are read at each look, and 76 are left.
    looks = foes.get("foe_looks", 0)
    need(looks >= 350 and foes.get("foe_looks_read", 0) >= looks - 60 and
         foes.get("head_most") == 0x10000 and foes.get("children_most") == 1024 and
         foes.get("children_more_most") == 76 and foes.get("places_dropped") == 0 and
         foes.get("episodes_dropped") == 0 and foes.get("hits_more") == 0 and foes.get("words_cut") is False and
         foes.get("words_unguarded") == 0 and foes.get("name_hits") == 0 and foes.get("account_hits") == 0,
         "the looks: %s" % {k: v for k, v in foes.items() if not isinstance(v, list)}, failures)
    # What a look costs: the head and the 1,024 blocks behind it in 1,040 copies or a few more, a little over a
    # megabyte, within the look's own budget (8,192 copies, 4 MiB).
    whole = 0x10000 + 1024 * 0x400
    need(whole <= foes.get("look_bytes_most", 0) <= whole + 0x4000 and
         1040 * (looks - 60) <= foes.get("look_copies", 0) <= 1100 * looks and
         0 < foes.get("look_us", 0) and foes.get("look_most_us", 0) >= foes.get("look_us", 0) // max(looks, 1),
         "a look's cost: %s" % {k: foes.get(k) for k in ("look_us", "look_most_us", "look_bytes", "look_bytes_most",
                                                         "look_copies")}, failures)
    # The time between two looks: one is due every 200 ms; the run stays in the world, so none is a stretch away.
    need(180 <= foes.get("gap_most_ms", 0) <= 5000 and foes.get("gaps_away") == 0 and
         foes.get("gaps_one_s", -1) <= foes.get("gaps_half_s", -2) <= looks,
         "the time between two looks: %s" % {k: foes.get(k) for k in ("gap_most_ms", "gaps_half_s", "gaps_one_s",
                                                                      "gaps_away")}, failures)
    # Every near character's dead bit beside its health: the one that fell has both. (Its fall may lie between the two
    # readings of one look: then its health is nothing and its bit not yet seen, once.)
    both = foes.get("dead_health") or []
    need(len(both) == 4 and both[0] <= 1 and both[1] > 0 and both[2] > 0 and both[3] == 0 and
         all(o["dead_bit"] is False for o in foes.get("odd_dead") or []) and foes.get("odd_dead_more") == 0,
         "the dead bit beside the health: %s, %s" % (both, foes.get("odd_dead")), failures)
    places, eps = foes.get("foe_places") or [], foes.get("foe_episodes") or []
    # Two places name the bar's character: the board's own first bar, and the block behind the board's word at
    # 0x1028, 0x48 in. Three episodes at each, the same three.
    spots = sorted((p.get("behind", -1), p.get("at"), p.get("named_by"), p.get("episodes_kept"), p.get("dropped"))
                   for p in places)
    need(spots == [(-1, 0x10, "handle", 3, 0), (0x1028, 0x48, "handle", 3, 0)] and
         all(p.get("in_head") is ("behind" not in p) for p in places), "the places: %s" % places, failures)
    need(len(eps) == 6, "six episodes: %s" % [{k: v for k, v in e.items() if k != "near_words"} for e in eps],
         failures)
    for at in range(len(places) if len(eps) == 6 and len(places) == 2 else 0):
        mine = [e for e in eps if e["place"] == at]
        if len(mine) != 3:
            failures.append("the episodes at place %d: %d" % (at, len(mine)))
            continue
        felled, left, died = mine
        span = [e["last_ms"] - e["first_ms"] for e in mine]
        need([e["outcome"] for e in mine] == ["felled", "left", "died"],
             "the outcomes at place %d: %s" % (at, [e["outcome"] for e in mine]), failures)
        # The first is named from the world's 20th second to its 40th and dies at the 30th: its health reads
        # nothing at the end and its dead bit was seen. The second is named for ten seconds and keeps its health.
        # The third is named from the 70th; the main player dies at the 74th and the world goes at the 77th.
        need(18000 <= span[0] <= 21500 and felled.get("dead_seen") is True and felled.get("hp_last") == 0 and
             felled.get("hp_least") == 0 and felled.get("hp_first", 0) > 0 and
             felled.get("hp_most", 0) >= felled.get("hp_first", 0) and "self_zero_seen" not in felled,
             "the felled one: %s over %s ms" % ({k: v for k, v in felled.items() if k != "near_words"}, span[0]),
             failures)
        need(8500 <= span[1] <= 11000 and "dead_seen" not in left and left.get("hp_first", 0) > 0 and
             left.get("hp_last") == left.get("hp_first") and left.get("hp_gone") == left.get("hp_first") and
             "self_zero_seen" not in left and left.get("self_hp_gone", 0) > 0,
             "the one let go: %s over %s ms" % ({k: v for k, v in left.items() if k != "near_words"}, span[1]),
             failures)
        need(5000 <= span[2] <= 8000 and "dead_seen" not in died and died.get("self_zero_seen") is True and
             died.get("hp_last", 0) > 0,
             "the one that won: %s over %s ms" % ({k: v for k, v in died.items() if k != "near_words"}, span[2]),
             failures)
        need(28500 <= left["first_ms"] - felled["first_ms"] <= 31500 and
             48500 <= died["first_ms"] - felled["first_ms"] <= 51500 and
             all(e.get("gone_ms", 0) >= e["last_ms"] for e in mine),
             "the episodes' times: %s" % [(e["first_ms"], e["last_ms"], e.get("gone_ms")) for e in mine], failures)
        need(len({e["entity_id"] for e in mine}) == 3 and
             all(e["looks_found"] >= s // 250 for e, s in zip(mine, span)),
             "the three characters, look by look: %s" % [(e["entity_id"], e["looks_found"]) for e in mine], failures)
        # The words round the spot, after the text rule, which took none out: the name's number stands two words
        # after the handle's first.
        need(all(len(e.get("near_words") or []) == 32 and e.get("words_have", 0) > 0 and e.get("words_out") == 0 and
                 9100 <= e["near_words"][18] <= 9102 for e in mine),
             "the words around the place: %s" % [(e.get("words_have"), e.get("words_out"), e.get("near_words"))
                                                 for e in mine], failures)
    # The flags: the sheet's 104 and the world's 104 (110 to 112, 118, 300 to 399). The fake game has the sheet's
    # group of the flags from 9000 to 9999 (9290 and 9291 among them) and the group of the flags below 1000, where
    # the world's lie, and the many of its full tree (--full-tree: every 89th group, all clear), and answers for no
    # other; 9290 is set at the world's 25th second and cleared at its 45th, and
    # the round tells both, twenty seconds apart, and counts them with the flag.
    rows = {r["flag"]: r for r in foes.get("flag_rows") or []}
    answered = sorted(f for f, r in rows.items() if r.get("answered"))
    world = sorted(f for f, r in rows.items() if r.get("flag_kind") == "world")
    need(foes.get("flags_asked") == 208 and len(rows) == 208 and foes.get("flag_reads", 0) >= 60 and
         9290 in answered and 9291 in answered and answered == sorted(f for f in rows if f // 1000 == 9 or f // 1000 % 89 == 0) and
         world == [110, 111, 112, 118] + list(range(300, 400)) and all(f in answered for f in world) and
         all(rows[f].get("flag_kind") == "bar_in_use" for f in (9290, 9291)) and
         rows[9290].get("changes_seen") == 2 and
         all(rows[f].get("changes_seen") == 0 for f in answered if f != 9290) and
         all(rows[f].get("set_first") is False and rows[f].get("set_now") is False for f in answered),
         "the flags: asked %s, read %s times, answered %s" % (
             foes.get("flags_asked"), foes.get("flag_reads"), [(f, rows[f].get("set_now")) for f in answered]),
         failures)
    changes = foes.get("flag_changes") or []
    need([(c["flag"], c["set"]) for c in changes] == [(9290, True), (9290, False)] and
         not [c for c in changes if c.get("first_answer")] and
         18000 <= changes[1]["at_ms"] - changes[0]["at_ms"] <= 22000 and foes.get("changes_dropped") == 0,
         "the flag's two changes: %s" % changes, failures)
    if len(eps) == 6 and len(changes) == 2:
        # The flag is set five seconds after the first bar names its character.
        need(3500 <= changes[0]["at_ms"] - eps[0]["first_ms"] <= 6500,
             "the flag against the first episode: %s and %s" % (changes[0]["at_ms"], eps[0]["first_ms"]), failures)
    failures += check_foes_pictures(result, foes, folder)
    failures += check_foes_sheet(result, foes, folder)
    print("    the foes: %s looks (%s read), %d places, %d episodes, %d changes; a look %d us on average and %s at "
          "most, %s bytes at most, %d copies on average; the reader busy %s ms of %s s; the report %d bytes" % (
              looks, foes.get("foe_looks_read"), len(places), len(eps), len(changes),
              foes.get("look_us", 0) // max(looks, 1), foes.get("look_most_us"), foes.get("look_bytes_most"),
              foes.get("look_copies", 0) // max(looks, 1), cost.get("reader_busy_ms"), cost.get("session_s"),
              os.path.getsize(report)))
    failures += check_lines(("ELDENNET", "init", {"state": "ready"}), ("LAUNCHER", "end", {"kind": "clean"}))(result)
    return failures + ready_no_call(result) + no_store(result) + en_log_is_clean(result)


case("launcher-eldennet-read-foes", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                             "--read", "--read-plan", "19"] +
     game("--field-mirror", "--title-frames", "720", "--wide-sheet", "--actors", "8", "--wide-leads",
          "--camera-follow", "--bar-span", "20,40,0,50,60,1,70,77,2", "--kill-at-s", "30", "--die-at-s", "74",
          "--foe-flag", "9290,25,45", "--wide-hud", "1100", "--families", "4,35,45,5,62,68",
          "--menu-spans", "35,45,62,68,84,90", "--menu-kinds", "16,256,32784", "--paint-window",
          "--window-under", "0,8,61,69", "--window-width", "700", "--close-window-at", "8220", frames=8340),
     program="{launcher}", needs=EN_PICTURE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=300,
     # No marks. The fake game's world begins twelve seconds in; its first bar names the first character from the
     # world's 20th second to its 40th (it dies at the 30th), the second from the 50th to the 60th, and the third
     # from the 70th, with the main player dying at the 74th and the world loading again at the 77th. The main
     # menu is up from the 35th second to the 45th and the map from the 62nd to the 68th. Since K279 the main
     # menu's system page (the kinds 0x8010) is up from the 84th second to the 90th, and the run goes on to about
     # the world's 124th second, for the half minute with no picture that a steady one takes.
     prepare=install_eldennet(None, probe=True, gal_change=read_foes_gal, then=with_saves_and_old_pictures),
     check=check_read_foes,
     what="the thirty-sixth round: the foes watch: no tasks and no marks; the reader looks at the HUD's object five "
          "times a second (64 KiB of it and 1,024 objects behind it), finds the two places that name a character "
          "near by, and tells three episodes at each with their outcomes (felled, let go, the main player died), "
          "and the set and the clearing of one flag of the great foes' sheet; with the three kept leads for the "
          "menus tallied by value, the round's moments, and the launcher's pictures of the game's window")


def report_in_the_way(paths):
    # Where the round writes its report there is a folder of that name: the file can never be written.
    with_saves(paths)
    os.makedirs(os.path.join(paths["appdata"], "EldenNet", "probe", "lodestar-found.json"))


def check_read_report_lost(result):
    """A round that cannot write its report (a folder stands where the file goes): the round says so in its log, sets
    the word's highest bit for the launcher, and the launcher says at once that the files will not hold this run,
    whatever the tasks gathered. (The twentieth round's two runs in the game lost their report and the panel said
    the run was usable.)"""
    failures = any_line(result, "ELDENNET", "read", stage="plan", plan=3, known=1)
    failures += any_line(result, "ELDENNET", "read", report="lost", written=1)
    lost = [e for e in result.events("ELDENNET", "read")
            if e.get("stage") == "gathered" and int(e.get("word", "0")) & (1 << 31)]
    need(lost, "the round never set the word's highest bit: %s" %
         [e.get("word") for e in result.events("ELDENNET", "read") if e.get("stage") == "gathered"], failures)
    failures += any_line(result, "LAUNCHER", "gathered", line=1, usable=0, report_failed=1)
    need(not [e for e in result.events("LAUNCHER", "gathered") if e.get("usable") == "1"],
         "the launcher said the run was usable", failures)
    need(not [e for e in result.events("ELDENNET", "read") if e.get("report") == "back"],
         "the round said its report was back", failures)
    failures += check_lines(("ELDENNET", "init", {"state": "ready"}))(result)
    return failures + no_store(result) + en_log_is_clean(result)


case("launcher-eldennet-read-report-lost", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                                    "--read", "--read-plan", "3", "--read-pace-s", "6"] + PACE_MS +
     game("--field-mirror", "--title-frames", "720", "--retitle-at-s", "30", "--retitle-for-s", "100", frames=3000),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=240,
     prepare=install_eldennet(None, probe=True, gal_change=read_state_gal, then=report_in_the_way),
     check=check_read_report_lost,
     what="a read round that cannot write its report: the round sets the word's highest bit and the launcher says "
          "the files will not hold this run, whatever the tasks gathered")


def check_read_graceui(result):
    """A read round with GraceUI installed in the game's folder (as after a spike run): the round does not connect
    to it. EldenNet says it skipped the connection and never asks for the Marks; the launcher says GraceUI is not
    used, keeps its Pause hotkey, and stamps the tasks' Marks itself; GraceUI is never loaded; and the round's
    marks are the tasks' (the state search's four looks are through, none overrun)."""
    failures = check_lines(("LAUNCHER", "preflight", {"graceui": "ok"}),
                           ("LAUNCHER", "read", {"graceui": "installed", "used": 0}),
                           ("ELDENNET", "connect", {"skipped": 1, "why": "read_round"}))(result)
    need(not [e for e in result.events("ELDENNET", "connect") if "outcome" in e],
         "EldenNet connected to GraceUI in a read round", failures)
    need(not result.events("ELDENNET", "marks"), "EldenNet asked for the Marks: %s" % result.events("ELDENNET", "marks"),
         failures)
    need(not [e for e in result.events("LAUNCHER", "mark") if e.get("released") == "1" or e.get("source") == "eldennet"],
         "the launcher gave up its Pause hotkey or the ring", failures)
    need(not [l for l in result.lines if "graceui.dll" in l.lower() and "inject" in l.lower()],
         "graceui.dll was loaded", failures)
    need(any(l.startswith("EldenNet read: GraceUI is installed, but the read-only round does not load it")
             for l in result.lines), "the console does not say that GraceUI is not used", failures)
    failures += any_line(result, "LAUNCHER", "task", n=3, of=14, by="time", mark=1)
    failures += any_line(result, "LAUNCHER", "task", n=7, of=14, by="time", mark=1)
    failures += any_line(result, "ELDENNET", "read", stage="mark", n=3)
    failures += want(result, "ELDENNET", "read", stage="state_done", title_clean=1, overrun=0)
    failures += check_lines(("ELDENNET", "init", {"state": "ready"}), ("LAUNCHER", "end", {"kind": "clean"}))(result)
    return failures + ready_no_call(result) + no_store(result) + en_log_is_clean(result)


case("launcher-eldennet-read-graceui", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                                "--read", "--read-pace-s", "8"] + PACE_MS +
     game("--field-mirror", "--slot-by-state", "--first-slot", "6", "--title-frames", "840", "--retitle-at-s", "16",
          "--retitle-for-s", "18", frames=4020),
     program="{launcher}", needs=EN_PROBE_NEEDS + ("graceui",), toolchains=("clang-cl",), env=EN_ENV, timeout=240,
     # Its check rests on the state search's four looks (state_done, title clean, none overrun): the fake game's
     # states as read-state's, two seconds or more either side of each look (see there).
     prepare=install_eldennet(None, probe=True, gal_change=read_state_gal,
                              then=lambda paths: (with_saves(paths), install_graceui(paths))),
     check=check_read_graceui,
     what="a read round with GraceUI installed in the game's folder: EldenNet does not connect to it, the launcher "
          "keeps the Pause key and stamps the tasks' Marks, and the round's looks follow the tasks (the fourteenth "
          "round ran with GraceUI loaded and lost its marks)")


# The read-only round as the owner runs it (README-READ.txt): `eldennet-launcher --read`, with no settings.toml and the
# save backup made first; the console's steps in plain words and no key to press; a first pass before the game has made
# its managers ("Now load your save."), a later one that names them all ("All 13 managers are named."); the game ends
# and the launcher
# checks both files.
def read_steps(result):
    return [e.get("step") for e in result.events("LAUNCHER", "read") if "step" in e]


def check_read_owner(result):
    failures = check_read(result, by_flag=True, marks=True)
    steps = read_steps(result)
    # The console polls the block every 200 ms, so "reading" may pass unseen; the others are always told, in order.
    essential = [x for x in steps if x != "reading"]
    need(essential == ["asked", "load_save", "done", "reports_clean"] and
         steps == [x for x in ("asked", "reading", "load_save", "done", "reports_clean") if x in steps],
         "the console's steps: %s" % steps, failures)
    said = [l for l in result.lines if l.startswith("EldenNet read: ")]
    plain = [l for l in said if not l.startswith("EldenNet read: Task ")]
    need(len(plain) == len(steps) and any(l.startswith("EldenNet read: Now load your save. 0 of 13") for l in plain) and
         any(l.startswith("EldenNet read: All 13 managers are named.") for l in plain),
         "the console's plain lines: %s" % plain[:8], failures)
    # The tester's tasks, told on the console too as each begins: the second when the round says to load the save,
    # the last when the list is through.
    tasks = [l for l in said if l.startswith("EldenNet read: Task ")]
    need(len(tasks) == 13 and tasks[0].startswith("EldenNet read: Task 2 of 14: Stay at the title screen.") and
         tasks[-1].startswith("EldenNet read: Task 14 of 14: Quit the game."), "the console's tasks: %s" % tasks,
         failures)
    failures += want(result, "LAUNCHER", "tasks", done=14, of=14, finished=1)
    for name in ("lodestar-found.json", "lodestar-table.toml"):
        failures += any_line(result, "LAUNCHER", "read", report=name, lint="clean")
    failures += want(result, "ELDENNET", "probe", asked="read", accepted=1, probe_build=1)
    failures += want(result, "ELDENNET", "settings", file=0)
    failures += want(result, "LAUNCHER", "backup", folders=2, made=2)
    return failures


case("launcher-eldennet-read-owner", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                              "--read", "--read-pace-s", "5"] + PACE_MS +
     game("--statics-delay-ms", "20000", "--field-mirror", "--flag-set", frames=7200),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=300,
     prepare=install_eldennet(None, probe=True, gal_change=read_round_gal, then=with_saves),
     check=check_read_owner,
     what="the read-only round as the owner runs it: --read (no settings.toml), the backup first, the console's steps "
          "in plain words with no key to press, the managers named once the game has made them, the trial, no call, "
          "and both files checked clean by the launcher when the game ends")
case("launcher-eldennet-read-release", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                                "--read"] + game("--stay-title", frames=600),
     program="{launcher}", needs=EN_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=120,
     prepare=install_eldennet(None),
     check=lambda r: (want(r, "ELDENNET", "probe", asked="read", accepted=0, probe_build=0) +
                      want(r, "LAUNCHER", "init", state="exit") +
                      ([] if read_steps(r) == ["asked", "refused", "reports_missing"] else
                       ["the console's steps: %s" % read_steps(r)]) +
                      any_line(r, "LAUNCHER", "read", report="lodestar-found.json", lint="missing") +
                      ["the release DLL went on: %s" % e for e in r.events("ELDENNET", "init")
                       if e.get("state") in ("discover", "reader", "first_reading", "ready")] +
                      (["the fake game's registration was called"] if r.events("FAKEGAME", "register") else [])),
     what="--read with the release DLL: refused at Settings, nothing read and nothing called, and the console says so")


# Spike.10 (WHY§290): a launcher whose console's output was suspended (a click inside a classic console window, LIKELY)
# stopped logging, and its watch loop with it. Here the launcher's console writer blocks for good after a few lines (its
# test hook ELDENNET_TEST_CONSOLE, with a queue of a few lines): launcher.log still carries every line and the end; the
# console's dropped lines are counted there.
def launcher_log_lines(result):
    path = os.path.join(result.paths["appdata"], "EldenNet", "logs", "launcher.log")
    if not os.path.exists(path):
        return []
    with open(path, encoding="utf-8", errors="replace") as f:
        return [l.rstrip("\r\n") for l in f]


def check_console_blocked(*events, statuses=5):
    """The console blocked (stdout held its first few lines): each event in launcher.log and not on the console, status
    lines on after the block (with the console's status lines on), the first dropped line noted, and the totals at the
    end with lines dropped."""
    def check(result):
        failures = []
        log = launcher_log_lines(result)
        out = [l.rstrip("\r") for l in result.out.splitlines() if l.startswith("LAUNCHER ")]
        need(0 < len(out) <= 4, "%d LAUNCHER lines on the console, wanted 1 to 4" % len(out), failures)
        need(all(l in log for l in out), "the console's lines, not all in the log", failures)
        for prefix in events:
            need(any(l.startswith(prefix) for l in log) and not any(l.startswith(prefix) for l in out),
                 "%r: in the log %s, on the console %s" % (prefix, any(l.startswith(prefix) for l in log),
                                                            any(l.startswith(prefix) for l in out)), failures)
        status = [l for l in log if l.startswith("LAUNCHER status ")]
        need(len(status) >= statuses, "%d status lines in the log" % len(status), failures)
        need(any(l.startswith("LAUNCHER console dropped=1 queue_full=1") for l in log), "no first drop noted", failures)
        totals = [l for l in log if l.startswith("LAUNCHER console lines=")]
        kv = dict(x.split("=", 1) for x in totals[-1].split()[2:]) if totals else {}
        need(totals and int(kv.get("dropped", 0)) > 0 and kv.get("drained") == "0",
             "the console's totals: %s" % totals, failures)
        return failures
    return check


case("launcher-eldennet-read-console", LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}",
                                                "--read"] + game("--statics-delay-ms", "20000", "--field-mirror",
                                                                 frames=3900),
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), timeout=240, settle=True,
     env=dict(EN_ENV, ELDENNET_TEST_CONSOLE="block_after=3,queue=6"),
     prepare=install_eldennet(None, probe=True, gal_change=read_round_gal, then=with_saves),
     check=lambda r: check_read(r, by_flag=True) + check_console_blocked(
         "LAUNCHER read report=lodestar-found.json lint=clean", "LAUNCHER read step=reports_clean", "LAUNCHER end ",
         "LAUNCHER finish ")(r),
     what="the read-only round with the launcher's console blocked after three lines: the watch loop, the status "
          "lines, the round's steps, the lint of both files and the end go on in launcher.log, the console's dropped "
          "lines counted there (the long watch with a blocked console, which R1's case covered until O106)")
case("launcher-crash-console", LGAME + ["--dll", "{galtest}"] + game("--crash", "av-read", "--crash-at", "400",
                                                                      frames=720),
     program="{launcher}", needs=LGAL_NEEDS, toolchains=("clang-cl",), timeout=180, settle=True,
     env=dict(GALTEST_ENV, ELDENNET_TEST_CONSOLE="block_after=2,queue=4"),
     check=lambda r: check_crash("game")(r) + check_console_blocked("LAUNCHER crash ", "LAUNCHER end ", statuses=0)(r),
     what="the game crashes while the launcher's console is blocked after two lines: the crash watcher still lists the "
          "modules, keeps its record and logs the crash and the end")


# --- A small PE reader of our own, for the checks from outside ------------------------------------------------------------

class PE:
    def __init__(self, data):
        self.data = data
        lfanew = struct.unpack_from("<I", data, 0x3C)[0]
        if data[lfanew:lfanew + 4] != b"PE\0\0":
            raise ValueError("not a PE file")
        coff = lfanew + 4
        _, nsec, self.time_date_stamp, _, _, opt_size, _ = struct.unpack_from("<HHIIIHH", data, coff)
        opt = coff + 20
        if struct.unpack_from("<H", data, opt)[0] != 0x20B:
            raise ValueError("not PE32+")
        self.image_base = struct.unpack_from("<Q", data, opt + 24)[0]
        self.size_of_image = struct.unpack_from("<I", data, opt + 56)[0]
        ndirs = struct.unpack_from("<I", data, opt + 108)[0]
        self.dirs = [struct.unpack_from("<II", data, opt + 112 + 8 * i) for i in range(ndirs)]
        self.sections = []
        for i in range(nsec):
            name, vsize, va, rawsize, rawptr = struct.unpack_from("<8sIIII", data, opt + opt_size + 40 * i)
            self.sections.append((name.rstrip(b"\0").decode("ascii"), va, vsize, rawptr, rawsize))
        self.pdata = []
        rva, size = self.dirs[3]
        for off in range(0, size, 12):
            self.pdata.append(struct.unpack_from("<III", self.read(rva + off, 12)))

    def section(self, name):
        return next(s for s in self.sections if s[0] == name)

    def section_of(self, rva):
        for name, va, vsize, _, _ in self.sections:
            if va <= rva < va + vsize:
                return name
        return None

    def read(self, rva, n):
        for _, va, vsize, rawptr, rawsize in self.sections:
            if va <= rva < va + vsize:
                off = rva - va
                chunk = self.data[rawptr + off:rawptr + min(off + n, rawsize)]
                return chunk + b"\0" * (n - len(chunk))
        raise ValueError("rva 0x%X is in no section" % rva)

    def u32(self, rva):
        return struct.unpack("<I", self.read(rva, 4))[0]

    def u64(self, rva):
        return struct.unpack("<Q", self.read(rva, 8))[0]

    def cstr(self, rva, limit=260):
        raw = self.read(rva, limit + 1)
        return raw[:raw.index(b"\0")].decode("ascii") if b"\0" in raw else None

    def section_bytes(self, name):
        _, va, vsize, _, _ = self.section(name)
        return va, self.read(va, vsize)

    def function_of(self, rva):
        for begin, end, _ in self.pdata:
            if begin <= rva < end:
                return begin, end
        return None

    def version(self):
        """FileVersion, ProductName and the translation, from the version resource (type 16, id 1)."""
        rsrc, _ = self.dirs[2]

        def entries(dir_rva):
            named, ids = struct.unpack_from("<HH", self.read(dir_rva + 12, 4))
            for i in range(named + ids):
                name, target = struct.unpack("<II", self.read(dir_rva + 16 + 8 * i, 8))
                yield name, target

        def child(dir_rva, wanted=None):
            for name, target in entries(dir_rva):
                if wanted is None or name == wanted:
                    return target
            raise ValueError("no resource %s" % wanted)

        t = child(rsrc, 16)
        n = child(rsrc + (t & 0x7FFFFFFF), 1)
        lang = child(rsrc + (n & 0x7FFFFFFF))
        data_rva, size = struct.unpack("<II", self.read(rsrc + lang, 8))
        blob = self.read(data_rva, size)
        out = {}

        def node(off):
            length, vlen, kind = struct.unpack_from("<HHH", blob, off)
            k = off + 6
            end = k
            while blob[end:end + 2] != b"\0\0":
                end += 2
            key = blob[k:end].decode("utf-16-le")
            val = (end + 2 + 3) & ~3
            vbytes = vlen * 2 if kind == 1 else vlen
            return key, val, vbytes, kind, length

        def walk(off, limit, depth):
            while off < limit:
                key, val, vbytes, kind, length = node(off)
                if length == 0:
                    break
                if key == "VS_VERSION_INFO":
                    ms, ls = struct.unpack_from("<II", blob, val + 8)
                    out["file_version"] = "%d.%d.%d.%d" % (ms >> 16, ms & 0xFFFF, ls >> 16, ls & 0xFFFF)
                elif key == "Translation":
                    out["translation"] = list(struct.unpack_from("<HH", blob, val))
                elif key == "ProductName":
                    out["product_name"] = blob[val:val + vbytes].decode("utf-16-le").rstrip("\0")
                walk((val + vbytes + 3) & ~3, off + length, depth + 1)
                off = (off + length + 3) & ~3

        walk(0, len(blob), 0)
        return out


def pattern_regex(pattern):
    parts = []
    for tok in pattern.split():
        parts.append(b"." if tok == "??" else re.escape(bytes([int(tok, 16)])))
    return re.compile(b"".join(parts), re.DOTALL)


def disp32(blob, off):
    return struct.unpack_from("<i", blob, off)[0]


def check_file(pe, d, toolchain):
    """Checks every claim of --describe against the file, from outside, as discovery would (ARCH §6.2)."""
    failures = []
    img = d["image"]
    need(img["time_date_stamp"] == pe.time_date_stamp, "TimeDateStamp differs", failures)
    need(img["size_of_image"] == pe.size_of_image, "SizeOfImage differs", failures)
    ver = pe.version()
    need(ver.get("file_version") == "3.14.15.0" == img.get("file_version"), "file version %s" % ver, failures)
    need(ver.get("product_name") == PRODUCT_NAME == img.get("product_name"), "product name %s" % ver, failures)
    need(ver.get("translation") == [0x0809, 1200] == img.get("translation"), "translation %s" % ver, failures)
    need(img.get("region") == "ww", "region %s" % img.get("region"), failures)
    need([s["name"] for s in img["sections"]] == [s[0] for s in pe.sections], "sections differ", failures)

    text_va, text = pe.section_bytes(".text")
    func_starts = {b for b, _, _ in pe.pdata}

    # AOB items: one match each, inside a .pdata function at entry + 5 or later, the capture in .data.
    for item in d["aob"]:
        hits = [text_va + m.start() for m in pattern_regex(item["pattern"]).finditer(text)]
        role = item["role"]
        need(hits == [item["hit_rva"]], "%s: pattern hits %s, wanted [%s]" % (role, hits, item["hit_rva"]), failures)
        if not hits:
            continue
        fn = pe.function_of(hits[0])
        need(fn is not None and fn[0] == item["fn_rva"], "%s: .pdata function %s" % (role, fn), failures)
        if fn is not None:
            need(hits[0] - fn[0] >= 5, "%s: anchor %d below 5" % (role, hits[0] - fn[0]), failures)
            prologue = bytes(int(t, 16) for t in item["prologue"].split())
            need(pe.read(fn[0], len(prologue)) == prologue, "%s: prologue" % role, failures)
        if item["kind"] == "static":
            cap = item["capture"]
            target = hits[0] + cap["insn_end"] + disp32(pe.read(hits[0], 64), cap["at"])
            need(target == item["target_rva"], "%s: capture 0x%X" % (role, target), failures)
            need(pe.section_of(target) == ".data" and target % 8 == 0, "%s: target placement" % role, failures)

    # The FD4 finder (ARCH §6.2): every site the idiom matches, its shape and placement checks, its path's load as
    # --describe gives it (after the head in rcx or rdx, after a format string, through a pointer, by its absolute
    # address, or hoisted before the head), and naming by the class object.
    fd4 = d["fd4"]
    listed = {s["site"]: s for e in fd4["singletons"] + fd4["decoys"] for s in e["sites"]}
    hits = sorted(text_va + m.start() for m in pattern_regex(fd4["idiom"]).finditer(text))
    need(hits == sorted(listed), "fd4 idiom hits %s, listed %s" % (hits, sorted(listed)), failures)
    found = {}
    refused = []
    for hit in hits:
        b = pe.read(hit, 24)
        rip_static = (b[2] & 0xC7) == 0x05  # mod 00, r/m 101: RIP-relative
        static = hit + 7 + disp32(b, 3)
        cls = hit + 19 + disp32(b, 15)
        getter = hit + 24 + disp32(b, 20)
        load = listed.get(hit, {}).get("path_load", {})
        insn = load.get("insn", 0)
        if load.get("form") == "pointer":
            path = pe.u64(insn + 7 + disp32(pe.read(insn, 7), 3)) - pe.image_base
        elif load.get("form") == "absolute":
            path = pe.u64(insn + 2) - pe.image_base
        else:
            path = insn + 7 + disp32(pe.read(insn, 7), 3)
        path_text = pe.cstr(path) or ""
        ok = (rip_static and pe.section_of(static) == ".data" and static % 8 == 0 and pe.section_of(cls) == ".data"
              and pe.section_of(getter) == ".text" and getter in func_starts and pe.section_of(path) == ".rdata"
              and path_text.endswith(fd4["path_suffix"]))
        need(getter == fd4["getter_rva"], "fd4 site 0x%X: getter 0x%X" % (hit, getter), failures)
        name = pe.cstr(pe.u64(cls + fd4["name_ptr_off"]) - pe.image_base, 128)
        if ok:
            found.setdefault(name, set()).add(static)
        else:
            refused.append(name)
    resolved = {n: s.pop() for n, s in found.items() if len(s) == 1}
    ambiguous = sorted(n for n, s in found.items() if len(s) > 1)
    want = {e["name"]: e["static_rva"] for e in fd4["singletons"]}
    need(resolved == want, "fd4 resolved %s, wanted %s" % (resolved, want), failures)
    need(ambiguous == ["Duplicata"], "fd4 ambiguous %s" % ambiguous, failures)
    need(sorted(refused) == ["Mimicry", "Rockbound", "Strayling"], "fd4 refused %s" % refused, failures)
    need(len(want) == 11, "%d singletons, wanted 11" % len(want), failures)
    kinds = sorted({s["path_load"]["kind"] for s in listed.values()})
    need(kinds == [1, 2, 3, 4, 5, 6, 7], "fd4 path kinds %s" % kinds, failures)

    # The registration's call sites: each a call to the function, after the hub's static was loaded into rdx.
    task = d["task"]
    hub_static = want.get("TaskLoom")
    for site in task["register_call_sites"]:
        b = pe.read(site, 5)
        need(b[0] == 0xE8 and site + 5 + disp32(b, 1) == task["register_rva"], "call site 0x%X" % site, failures)
    loads = [text_va + m.start() for m in re.finditer(rb"\x48\x8B\x15", text)
             if text_va + m.start() + 7 + disp32(text, m.start() + 3) == hub_static]
    need(len(loads) >= 4, "%d loads of the hub's static into rdx" % len(loads), failures)

    if toolchain == "clang-cl":
        failures += check_rtti(pe, d)
    return failures


def check_rtti(pe, d):
    """MSVC RTTI (ARCH §6.2's walk): each class's type descriptor in .data, its locator in .rdata (signature 1, the
    self RVA), the vtable one pointer after the locator's slot, and the actor set from the hierarchy."""
    failures = []
    data_va, data = pe.section_bytes(".data")
    rdata_va, rdata = pe.section_bytes(".rdata")
    tds = {}
    for c in d["rtti"]["classes"]:
        i = data.find(c["mangled"].encode("ascii") + b"\0")
        need(i >= 16, "%s: no type descriptor in .data" % c["mangled"], failures)
        tds[c["mangled"]] = data_va + i - 16
    actor_td = data.find(b".?AVActor@FG@@\0")
    actor_td = data_va + actor_td - 16 if actor_td >= 0 else None
    for c in d["rtti"]["classes"]:
        name = c["name"]
        col_va = pe.u64(c["vtable_rva"] - 8)
        col = col_va - pe.image_base
        need(pe.section_of(col) == ".rdata", "%s: locator not in .rdata" % name, failures)
        sig, offset, _, td, chd, self_rva = struct.unpack("<IIIIII", pe.read(col, 24))
        need(sig == 1 and self_rva == col, "%s: locator signature %d self 0x%X" % (name, sig, self_rva), failures)
        need(td == tds.get(c["mangled"]), "%s: locator's type descriptor" % name, failures)
        need(offset == c["subobject_offset"], "%s: locator offset %d" % (name, offset), failures)
        _, _, nbases, bca = struct.unpack("<IIII", pe.read(chd, 16))
        bases = [pe.u32(pe.u32(bca + 4 * i)) for i in range(nbases)]
        need((actor_td in bases) == c["actor"], "%s: actor set membership" % name, failures)
    # The walk's own search: every locator in .rdata that names an actor class.
    cols = 0
    for off in range(0, len(rdata) - 24, 4):
        sig, _, _, td, chd, self_rva = struct.unpack_from("<IIIIII", rdata, off)
        if sig == 1 and self_rva == rdata_va + off and pe.section_of(td) == ".data":
            cols += 1
    need(cols >= len(d["rtti"]["classes"]), "only %d locators in .rdata" % cols, failures)
    return failures


# --- Running -------------------------------------------------------------------------------------------------------------

class Result:
    def __init__(self, code, out, err, killed, status_text=""):
        self.code = code
        self.out = out
        self.err = err
        self.killed = killed
        self.lines = [l.rstrip("\r") for l in out.splitlines()]
        # Lines the program wrote to its status file and not to standard output (a program started by another).
        self.status_lines = [l.rstrip("\r") for l in status_text.splitlines()]
        seen = set(self.lines)
        self.lines += [l for l in self.status_lines if l not in seen]

    def events(self, source, event, first_key=None):
        found = []
        for line in self.lines:
            parts = line.split(" ")
            if len(parts) < 2 or parts[0] != source or parts[1] != event:
                continue
            kv = {"_rest": " ".join(parts[2:])}
            for p in parts[2:]:
                k, sep, v = p.partition("=")
                if sep:
                    kv[k] = v
            if first_key is None or first_key in kv:
                found.append(kv)
        return found

    def last(self, source, event, first_key=None):
        found = self.events(source, event, first_key)
        return found[-1] if found else None

    def time_between(self, a, b):
        ta = next((float(e["t"]) for e in self.events("FAKEGAME", a) if "t" in e), None)
        tb = next((float(e["t"]) for e in self.events("FAKEGAME", b) if "t" in e), None)
        return -1 if ta is None or tb is None else tb - ta


def windows_path(path, native):
    if native:
        return path
    return "Z:" + os.path.abspath(path).replace("/", "\\")


def wine_env(args):
    env = dict(os.environ)
    if not args.native:
        env["WINEPREFIX"] = args.prefix
        env["WINEDEBUG"] = "-all"
        env["WINEDLLOVERRIDES"] = "mscoree,mshtml="
        env.pop("DISPLAY", None)
        # Wine 9.0 frees the TMPDIR variable's own string while it starts and aborts ("free(): invalid pointer") when
        # TMPDIR is set, as the cloud environment has set it since 2026-11-20 (WHY§210); Wine uses /tmp without it.
        env.pop("TMPDIR", None)
    return env


def wineserver(args):
    server = os.path.join(os.path.dirname(args.wine), "wineserver")
    return server if os.path.exists(server) else "wineserver"


def stop_wineserver(args, env):
    """Ends the prefix's wineserver and every program in it, and waits until the server has gone (`-k` asks it to
    end; `-w` waits for that), so that no run meets an earlier run's server, or its programs, while it shuts down."""
    subprocess.run([wineserver(args), "-k"], env=env, check=False, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL, timeout=60)
    try:
        subprocess.run([wineserver(args), "-w"], env=env, check=False, timeout=60)
    except subprocess.TimeoutExpired:
        raise RuntimeError("the wineserver did not end within 60 s of wineserver -k")


def launch(args, argv, env, timeout, kill_after=None, settle=False, cwd=None, during=None):
    if args.native:
        cmd = argv
    else:
        stop_wineserver(args, env)  # whatever an earlier run left: each run starts with a server of its own
        cmd = [args.xvfb_run, "-a", "-s", "-screen 0 1024x768x24", args.wine] + argv
    proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env, cwd=cwd,
                            start_new_session=not args.native)
    beside = None
    if during is not None:
        beside = threading.Thread(target=during, daemon=True)
        beside.start()
    killed = False
    try:
        out, err = proc.communicate(timeout=kill_after or timeout)
    except subprocess.TimeoutExpired:
        killed = True
        if args.native:
            proc.kill()
        else:
            os.killpg(proc.pid, signal.SIGKILL)
            stop_wineserver(args, env)
        out, err = proc.communicate()
    if settle and not args.native and not killed:
        # Processes the case's program started (a watcher) end by themselves: wait for them, and the server, first.
        try:
            subprocess.run([wineserver(args), "-w"], env=env, check=False, timeout=60)
        except subprocess.TimeoutExpired:
            pass
    if not args.native:
        stop_wineserver(args, env)
    if beside is not None:
        beside.join(timeout=30)
    return proc.returncode, out.decode("utf-8", "replace"), err.decode("utf-8", "replace"), killed


# The prefix's settings for unhandled exceptions. When no filter of the program's own ends one (MinGW's runtime
# filter passes an access violation on, MSVC's every exception but C++'s), Wine starts the JIT debugger that AeDebug
# names, `winedbg --auto` by default, which attaches, prints a backtrace and detaches; the fault is raised again, and
# the process ended with exit status 0 instead of the exception's code in 14 of 140 such runs. With a debugger that
# cannot start, Wine ends the process with the exception's code every time, as Windows does on a PC with no JIT
# debugger. `Auto` 1, or Wine would ask in a message box; and no crash dialog, which on Xvfb would wait for ever.
AEDEBUG = "HKLM\\Software\\Microsoft\\Windows NT\\CurrentVersion\\AeDebug"
SETUP_STEPS = (
    ["wineboot", "--init"],
    ["reg", "add", "HKCU\\Software\\Wine\\WineDbg", "/v", "ShowCrashDialog", "/t", "REG_DWORD", "/d", "0", "/f"],
    ["reg", "add", AEDEBUG, "/v", "Debugger", "/t", "REG_SZ", "/d", "no-jit-debugger-in-tests", "/f"],
    ["reg", "add", AEDEBUG, "/v", "Auto", "/t", "REG_SZ", "/d", "1", "/f"],
    # Wine's DXGI factory starts wined3d, whose OpenGL renderer hung on Xvfb in GraceUI's harness; with its Vulkan
    # renderer (Mesa's lavapipe, as Direct3D 12 uses) it did not (GraceUI's BUILD.md). Only the GraceUI cases' fake game
    # (--d3d12) makes a DXGI factory.
    ["reg", "add", "HKCU\\Software\\Wine\\Direct3D", "/v", "renderer", "/t", "REG_SZ", "/d", "vulkan", "/f"],
)


# MEM §8.2: a PC with the game installed has its save folder, %APPDATA%\EldenRing\<SteamID64>\. The prefix's own holds
# one invented account folder with a sparse save file of the size that counts (10 × 0x280000 bytes, nothing in it), so
# that every case with a playthrough opens its file as a player's game would; the store's cases name folders of their
# own (ELDENNET_TEST_SAVES, a probe build's switch).
PREFIX_ACCOUNT = "76561190000000017"
SAVE_FILE_BYTES = 10 * 0x280000


def make_account(folder, account=PREFIX_ACCOUNT, name="ER0000.sl2", mtime=None):
    """An invented account folder under `folder` (standing for %APPDATA%\\EldenRing) with a sparse save file."""
    path = os.path.join(folder, account)
    os.makedirs(path, exist_ok=True)
    save = os.path.join(path, name)
    with open(save, "wb") as f:
        f.truncate(SAVE_FILE_BYTES)
    if mtime is not None:
        os.utime(save, (mtime, mtime))
    return path


def prefix_account(args):
    users = os.path.join(args.prefix, "drive_c", "users")
    made = 0
    for user in sorted(os.listdir(users)) if os.path.isdir(users) else []:
        roaming = os.path.join(users, user, "AppData", "Roaming")
        if user != "Public" and os.path.isdir(roaming):
            make_account(os.path.join(roaming, "EldenRing"))
            made += 1
    return made


def cmd_setup(args):
    env = wine_env(args)
    if args.native:
        return 0
    os.makedirs(os.path.dirname(os.path.abspath(args.prefix)), exist_ok=True)
    for argv in SETUP_STEPS:
        code, out, err, _ = launch(args, argv, env, timeout=240)
        if code != 0:
            print("setup step %s failed with %s\n%s\n%s" % (" ".join(argv[:3]), code, out, err))
            return 1
    if prefix_account(args) == 0:
        print("setup: the prefix has no user's AppData\\Roaming for the invented account folder")
        return 1
    print("prefix ready: no crash dialog, no JIT debugger, an invented account folder")
    return 0


# --- probe-exe: the derivation against --describe ------------------------------------------------------------------

def read_leads(path):
    """The leads file as {table: {key: value}}: its simple form only (key = "string", key = { k = "v" or true }),
    read here with no TOML library (CMake may find a Python older than 3.11, which has no tomllib)."""
    leads = {"": {}}
    table = ""
    with open(path, encoding="utf-8") as f:
        for raw in f:
            line = raw.split("#", 1)[0].strip()
            if not line:
                continue
            m = re.match(r"^\[([a-z_0-9]+)\]$", line)
            if m:
                table = m.group(1)
                leads.setdefault(table, {})
                continue
            key, _, value = (x.strip() for x in line.partition("="))
            if value.startswith("{"):
                inner = {}
                for part in value.strip("{} ").split(","):
                    k, _, v = (x.strip() for x in part.partition("="))
                    inner[k] = v.strip('"') if v.startswith('"') else v == "true"
                leads[table][key] = inner
            else:
                leads[table][key] = value.strip('"')
    return leads


def describe_truth(args, env):
    code, out, err, killed = launch(args, [args.exe, "--describe"], env, 60)
    lines = [l for l in out.splitlines() if l.startswith("{")]
    if code != 0 or killed or not lines:
        raise ValueError("--describe failed: exit %s" % code)
    return json.loads(lines[0])


def run_engine(args, env, argv):
    """Runs eldennet-engine with paths given as Windows sees them; answers its exit code and output."""
    code, out, err, killed = launch(args, [args.set_paths["engine"]] + argv, env, 120)
    if killed:
        raise ValueError("eldennet-engine timed out")
    want_bits = 0xFF if not args.native else 0xFFFFFFFF
    return code & want_bits, out, err


PRODUCT_NAME = "EldenNet Fake Game\u2122"   # fakegame.rc's, with its trademark sign


def check_fd4_diagnostics(d, truth):
    """derive.json's FD4 diagnostics (stats.fd4) against --describe: what the site search found at each reference to
    the path, where the finder found each accepted site's path, and R0's rule over the same hits."""
    failures = []
    tfd4 = truth["fd4"]
    g = d["stats"]["fd4"]
    accepted_names = {e["name"] for e in tfd4["singletons"]} | {"Duplicata"}
    sites = [(e["name"], s) for e in tfd4["singletons"] + tfd4["decoys"] for s in e["sites"]]
    # Each reference to the path: a site where the path follows the head in code (the first two kinds and rdx), none
    # where it is hoisted or the "static" is no RIP-relative load; the pointer and the absolute address are no
    # RIP-relative references to the path. The program's own C++ also names the suffix in a few string literals, which
    # end with it too: their references find no site either.
    refs = [s for _, s in sites if s["path_ok"] and s["path_load"]["form"] == "address"]
    outcome = {c["index"]: c["references"] for c in g.get("candidates", [])}
    want_sites = sum(1 for s in refs if s["path_load"]["kind"] in (1, 2, 3))
    total = g.get("path_references", 0)
    need(total >= len(refs) and outcome.get(0) == want_sites and sum(outcome.values()) == total and
         outcome.get(5, 0) >= len(refs) - want_sites, "fd4 references %s, outcomes %s" % (total, outcome), failures)
    # The accepted sites' path loads, bucket by bucket.
    want = {}
    for name, s in sites:
        if name not in accepted_names:
            continue
        p = s["path_load"]
        key = (("anchor", p["before"]),) if p["hoisted"] else (("at", p["at"]), ("insn_end", p["insn_end"]))
        key += (("length", p["length"]), ("index", p["ordinal"]), ("slot", p["reg"]), ("value", p["opcode"]))
        want[key] = want.get(key, 0) + 1
    got = {}
    for b in g.get("idiom", {}).get("captures", []):
        key = tuple((k, b[k]) for k in ("anchor", "at", "insn_end", "length", "index", "slot", "value") if k in b)
        got[key] = b.get("hits")
    need(got == want, "fd4 path loads %s, wanted %s" % (sorted(got.items()), sorted(want.items())), failures)
    # R0's rule: the first reference into .rdata taken for the path, and no decoding of the hit.
    r0 = g.get("refused", {})
    kinds = [s["path_load"]["kind"] for name, s in sites if name in accepted_names]
    need(g.get("accepted") == sum(1 for k in kinds if k in (1, 3)) and r0.get("path_text") == 1 + kinds.count(2) +
         kinds.count(4) and r0.get("no_path") == kinds.count(5) + kinds.count(6) and r0.get("static_section") == 1
         and r0.get("unreadable") == 1,
         "fd4 under R0's rule: %s accepted, %s" % (g.get("accepted"), r0), failures)
    need(d["fd4"]["refused"].get("unreadable") == 1, "fd4 refused %s: the decoy is no idiom" % d["fd4"]["refused"],
         failures)
    return failures


def check_derive(d, truth, leads, toolchain, failures):
    """Every claim of derive.json against --describe."""
    img, timg = d["image"], truth["image"]
    need(img["time_date_stamp"] == timg["time_date_stamp"], "TimeDateStamp", failures)
    need(img["size_of_image"] == timg["size_of_image"], "SizeOfImage", failures)
    need(".".join(str(v) for v in img.get("file_version", [])) == timg["file_version"], "file version", failures)
    need(img["region"] == timg["region"] == "ww", "region %s" % img["region"], failures)
    need(img["product_name"] == "matches", "product name %s" % img["product_name"], failures)
    # It matched once its trademark sign was removed: one character fewer.
    need(img.get("names") == {"of": len(PRODUCT_NAME), "agree": len(PRODUCT_NAME) - 1}, "product name's characters %s"
         % img.get("names"), failures)
    need(img.get("translation") == timg["translation"], "translation", failures)

    fd4, tfd4 = d["fd4"], truth["fd4"]
    need(fd4["status"] == "derived", "fd4 status %s" % fd4["status"], failures)
    idiom = fd4.get("idiom", {})
    need(idiom.get("bytes") == tfd4["idiom"], "fd4 idiom %s, wanted %s" % (idiom.get("bytes"), tfd4["idiom"]), failures)
    caps = {c["capture"]: (c["at"], c["insn_end"]) for c in idiom.get("captures", [])}
    for name in ("static", "class", "getter"):
        want = tfd4["operands"][name]
        need(caps.get(name) == (want["at"], want["insn_end"]), "fd4 capture %s %s" % (name, caps.get(name)), failures)
    need("path" not in caps, "fd4 path capture %s: the sites load their paths otherwise" % caps.get("path"), failures)
    need(idiom.get("scan_resolved") is True, "fd4 idiom not resolved by the scan", failures)
    names = fd4.get("names", {})
    need(names.get("offset") == tfd4["name_ptr_off"] and names.get("encoding") == tfd4["name_encoding"],
         "name layout %s" % names, failures)
    label_of = {name: label for label, name in leads["singletons"].items()}
    got = {s["label"]: s for s in fd4["singletons"]}
    for single in tfd4["singletons"]:
        s = got.get(label_of.get(single["name"]), {})
        need(s.get("status") == "derived" and s.get("static") == single["static_rva"] and
             s.get("class") == single["class_rva"] and s.get("sites") == len(single["sites"]) and
             s.get("getter") == tfd4["getter_rva"],
             "singleton %s: %s" % (single["name"], s), failures)
    want_decoys = {"Duplicata": ("ambiguous", None), "Strayling": ("refused", "path_text"),
                   "Rockbound": ("refused", "static_section")}
    for name, (status, refusal) in want_decoys.items():
        s = got.get(label_of.get(name), {})
        need(s.get("status") == status and s.get("refusal") == refusal, "decoy %s: %s" % (name, s), failures)
    failures += check_fd4_diagnostics(d, truth)

    reg, task = d["register"], truth["task"]
    need(reg["status"] == "derived", "register status %s" % reg["status"], failures)
    best = reg["candidates"][0] if reg.get("candidates") else {}
    abi = task["register_abi"]
    need(best.get("callee") == task["register_rva"], "register callee %s" % best.get("callee"), failures)
    need((best.get("instance_register"), best.get("task_register"), best.get("group_register")) ==
         (abi["instance"], abi["task"], abi["group"]), "register ABI %s" % best, failures)
    need(best.get("callers") == task["register_call_sites"], "register call sites %s" % best.get("callers"), failures)
    pat = reg.get("pattern", {})
    need(pat.get("matches") == 1 and pat.get("scan_resolved") is True and pat.get("entry") == task["register_rva"] and
         pat.get("anchor", 0) >= 5, "register pattern %s" % pat, failures)

    groups = [c["index"] for c in d["group"].get("candidates", [])]
    need(task["standin"]["index"] in groups[:1], "group index %s, wanted %s first" % (groups, task["standin"]["index"]),
         failures)
    # The group table's entries are 16 bytes ({ index, flags, name }): found at that stride, with its ten entries and
    # the index the entry holds.
    first = (d["group"].get("candidates") or [{}])[0]
    need((first.get("length"), first.get("entries"), first.get("value"), first.get("encoding")) ==
         (16, 10, task["standin"]["index"], "utf16"), "group table %s" % first, failures)

    rtti = d["rtti"]
    if toolchain != "clang-cl":
        need(rtti["locators"] == 0, "MSVC locators in GCC's build: %s" % rtti["locators"], failures)
        return
    classes = truth["rtti"]["classes"]
    sets = {s["label"]: s for s in rtti["sets"]}
    actors = sorted(c["vtable_rva"] for c in classes if c["actor"] and c["subobject_offset"] == 0)
    sub = sorted(c["vtable_rva"] for c in classes if c["actor"] and c["subobject_offset"] != 0)
    need(sets.get("actor", {}).get("primary") == actors and sets["actor"].get("subobject") == sub,
         "actor set %s, wanted %s and %s" % (sets.get("actor"), actors, sub), failures)
    player = [c["vtable_rva"] for c in classes if c["name"] == truth["rtti"]["player"]]
    need(sets.get("player", {}).get("primary") == player, "player set %s" % sets.get("player"), failures)
    tasks = sorted(c["vtable_rva"] for c in classes if c["bases"] == leads["task"]["base"])
    t = rtti["task"]
    need(t.get("vtables") == tasks and t.get("slots_min") == task["vtable_slots"] and t.get("run_slot") ==
         task["run_slot"], "task classes %s, wanted %s" % (t, tasks), failures)
    vt = {c["name"]: c["vtable_rva"] for c in classes}
    for st in d["statics"]:
        lead = leads["statics"][st["label"]]
        if "rtti" in lead:
            need(st.get("vtable") == vt.get(lead["rtti"]), "static %s: vtable %s" % (st["label"], st.get("vtable")),
                 failures)


def probe_exe(args, c, env):
    failures = []
    truth = describe_truth(args, env)
    leads = read_leads(args.set_paths["leads"])
    as_win = lambda p: windows_path(p, args.native)
    # Each case's own file: two of them may run side by side in one work folder.
    out = os.path.join(args.work, "derive-%s-%s.json" % (args.toolchain, c.name))
    base = ["probe-exe", as_win(args.exe), "--derive", "--out", as_win(out)]
    if c.name == "probe-exe":
        code, stdout, stderr = run_engine(args, env, base + ["--leads", as_win(args.set_paths["leads"])])
        need(code == 1, "exit %s, wanted 1 (the decoys are listed, so it is incomplete)" % code, failures)
        if os.path.exists(out):
            with open(out) as f:
                check_derive(json.load(f), truth, leads, args.toolchain, failures)
        else:
            failures.append("no derive.json")
        lcode, lout, _ = run_engine(args, env, ["lint", "--report", as_win(out)])
        need(lcode == 0 and "clean" in lout, "lint exit %s: %s" % (lcode, lout.strip()), failures)
        return failures, stdout + stderr
    if c.name == "probe-exe-slots":
        # The leads without the decoys, and the AOB statics' slots as an in-game round finds them.
        clean = os.path.join(args.work, "derive-leads-clean-%s.toml" % args.toolchain)
        with open(args.set_paths["leads"]) as f:
            text = "".join(l for l in f if not re.match(r"^(duplicata|strayling|rockbound) ", l))
        with open(clean, "w") as f:
            f.write(text)
        # --describe lists the four AOB statics in this order (describe.cpp's items); the leads' labels follow it.
        statics = [a for a in truth["aob"] if a["kind"] == "static"]
        labels = ["hinstance", "save_ledger", "run_warden", "field_plot"]
        if len(statics) != len(labels):
            raise ValueError("--describe lists %d AOB statics, not 4" % len(statics))
        slots = dict(zip(labels, statics))
        argv = base + ["--leads", as_win(clean)]
        for label, a in sorted(slots.items()):
            argv += ["--static", "%s=0x%X" % (label, a["target_rva"])]
        code, stdout, stderr = run_engine(args, env, argv)
        want = 0 if args.toolchain == "clang-cl" else 1  # GCC's build has no MSVC RTTI, so its classes stay missing
        need(code == want, "exit %s, wanted %s" % (code, want), failures)
        with open(out) as f:
            d = json.load(f)
        for st in d["statics"]:
            a = slots[st["label"]]
            p = st.get("pattern", {})
            need(st["status"] == "derived" and st.get("slot") == a["target_rva"] and p.get("target") == a["target_rva"]
                 and p.get("matches") == 1 and p.get("scan_resolved") is True and p.get("anchor", 0) >= 5,
                 "static %s: %s" % (st["label"], st), failures)
            print("static %s: %s at entry + %s (the AOB function's own: %s)" %
                  (st["label"], p.get("bytes"), p.get("anchor"), p.get("entry") == a["fn_rva"]))
        lcode, lout, _ = run_engine(args, env, ["lint", "--report", as_win(out)])
        need(lcode == 0, "lint exit %s: %s" % (lcode, lout.strip()), failures)
        return failures, stdout + stderr
    if c.name == "probe-exe-sections":
        return probe_exe_sections(args, env, as_win)
    if c.name == "probe-exe-loose":
        return probe_exe_loose(args, env, as_win, base, out)
    # probe-exe-lint: a report the tool wrote, then the same with a path, a free string and a long byte run.
    code, stdout, stderr = run_engine(args, env, base + ["--leads", as_win(args.set_paths["leads"])])
    with open(out) as f:
        text = f.read()
    run = " ".join(["90"] * 80)
    doctored = {
        "path": text.replace('"label": "task_loom"', '"label": "C:\\\\Games\\\\game.exe"', 1),
        "free-string": text.replace('"region": "ww"', '"region": "somewhere else"', 1),
        "byte-run": re.sub(r'"bytes": "[^"]*"', '"bytes": "%s"' % run, text, count=1),
        "unknown-key": text.replace('"complete":', '"name": "TaskLoom",\n  "complete":', 1),
    }
    for kind, bad in doctored.items():
        need(bad != text, "%s: the doctoring changed nothing" % kind, failures)
        path = os.path.join(args.work, "derive-%s-%s.json" % (args.toolchain, kind))
        with open(path, "w") as f:
            f.write(bad)
        lcode, lout, _ = run_engine(args, env, ["lint", "--report", as_win(path)])
        need(lcode == 1 and "refused" in lout, "lint on %s: exit %s: %s" % (kind, lcode, lout.strip()), failures)
        need("C:" not in lout and "somewhere" not in lout and "TaskLoom" not in lout,
             "lint on %s quoted a value: %s" % (kind, lout.strip()), failures)
    ucode, _, uerr = run_engine(args, env, ["probe-exe", as_win(args.exe), "--derive"])
    need(ucode == 2, "probe-exe without --leads and --out: exit %s, wanted 2" % ucode, failures)
    mcode, _, merr = run_engine(args, env, base + ["--leads", as_win(os.path.join(args.work, "absent.toml"))])
    need(mcode == 4 and "absent" not in merr, "a missing leads file: exit %s: %s" % (mcode, merr.strip()), failures)
    ncode, _, nerr = run_engine(args, env, ["probe-exe", as_win(args.set_paths["leads"]), "--derive", "--out",
                                            as_win(out + ".x"), "--leads", as_win(args.set_paths["leads"])])
    need(ncode == 3 and "toml" not in nerr, "a file that is no executable: exit %s: %s" % (ncode, nerr.strip()),
         failures)
    return failures, stdout + stderr


# DataPiler's shape for a line of the tool's that its job's log shows (its devkit.py), and --sections' two shapes.
SHOWN_LINE = re.compile(r"(?:probe-exe|lint): [ -~]{1,240}")
HEX = r"0x[0-9a-f]+"
SECTIONS_HEAD = re.compile(r"probe-exe: image size (%s) file size (%s) section alignment (%s)" % (HEX, HEX, HEX))
SECTION_LINE = re.compile(r"probe-exe: section (\d+) va (%s) vsize (%s) raw (%s) rawsize (%s) flags (%s)" %
                          (HEX, HEX, HEX, HEX, HEX))


def section_table(data):
    """(the table's offset, the optional header's offset, each section's (va, vsize, raw, rawsize, flags))."""
    nt = struct.unpack_from("<I", data, 0x3C)[0]
    count, opt_size = struct.unpack_from("<H", data, nt + 6)[0], struct.unpack_from("<H", data, nt + 20)[0]
    at = nt + 24 + opt_size
    rows = []
    for i in range(count):
        vsize, va, rawsize, raw = struct.unpack_from("<IIII", data, at + 40 * i + 8)
        rows.append((va, vsize, raw, rawsize, struct.unpack_from("<I", data, at + 40 * i + 36)[0]))
    return at, nt + 24, rows


def clean_line(line):
    return SHOWN_LINE.fullmatch(line) is not None and "/" not in line and "\\" not in line


def tool_lines(*outputs):
    """The tool's own lines: xvfb-run sends a program's standard error to its standard output, with Wine's and X's
    lines between them."""
    return [l for o in outputs for l in o.splitlines() if l.startswith("probe-exe: ")]


def probe_exe_sections(args, env, as_win):
    """--sections on fakegame.exe against the file read here; then on a copy whose second section starts inside the
    first: --derive refuses it with one line naming the rule, the section and its numbers, and --sections still reads."""
    failures = []
    with open(args.exe, "rb") as f:
        data = f.read()
    at, opt, rows = section_table(data)
    code, out, err = run_engine(args, env, ["probe-exe", as_win(args.exe), "--sections"])
    lines = tool_lines(out, err)
    head = SECTIONS_HEAD.fullmatch(lines[0]) if lines else None
    need(code == 0 and head is not None and int(head.group(1), 16) == struct.unpack_from("<I", data, opt + 56)[0] and
         int(head.group(2), 16) == len(data) and int(head.group(3), 16) == struct.unpack_from("<I", data, opt + 32)[0],
         "--sections: exit %s, head %r" % (code, lines[:1]), failures)
    need(len(lines) == 1 + len(rows), "--sections: %d lines for %d sections" % (len(lines), len(rows)), failures)
    for i, (line, row) in enumerate(zip(lines[1:], rows)):
        m = SECTION_LINE.fullmatch(line)
        need(m is not None and int(m.group(1)) == i and tuple(int(g, 16) for g in m.groups()[1:]) == row,
             "--sections: section %d: %r" % (i, line), failures)
    need(all(clean_line(l) for l in lines), "--sections: a line DataPiler's log would not show", failures)
    bad = bytearray(data)
    struct.pack_into("<I", bad, at + 40 + 12, rows[0][0])
    path = os.path.join(args.work, "overlap-%s.exe" % args.toolchain)
    with open(path, "wb") as f:
        f.write(bad)
    dcode, dout, derr = run_engine(args, env, ["probe-exe", as_win(path), "--derive", "--leads",
                                               as_win(args.set_paths["leads"]), "--out", as_win(path + ".json")])
    errs = tool_lines(dout, derr)
    m = re.fullmatch(r"probe-exe: the executable is not a PE32\+ image for x64: a section is misplaced: section 1 "
                     r"starts below the end of section 0, (%s); va (%s) vsize (%s) raw (%s) rawsize (%s) flags (%s) "
                     r"\(at (%s)\)" % ((HEX,) * 7), errs[0] if errs else "")
    need(dcode == 3 and len(errs) == 1 and m is not None and clean_line(errs[0]) and
         tuple(int(g, 16) for g in m.groups()[1:6]) == (rows[0][0],) + rows[1][1:] and int(m.group(7), 16) == at + 40,
         "the overlap: exit %s: %r" % (dcode, errs), failures)
    scode, sout, serr = run_engine(args, env, ["probe-exe", as_win(path), "--sections"])
    need(scode == 0 and len(tool_lines(sout, serr)) == 1 + len(rows), "--sections on the overlap: exit %s" % scode,
         failures)
    return failures, out + err + dout + derr


def probe_exe_loose(args, env, as_win, base, out):
    """fakegame.exe with its last section's SizeOfRawData running 64 KiB past the end of the file and SizeOfImage
    0x10 short of the last section's alignment, as the loader lets them be: --derive answers as on the file itself,
    and derive.json differs in those two numbers only."""
    failures = []
    with open(args.exe, "rb") as f:
        data = f.read()
    at, opt, rows = section_table(data)
    last = len(rows) - 1
    loose = bytearray(data)
    struct.pack_into("<I", loose, at + 40 * last + 16, rows[last][3] + 0x10000)
    size_of_image = struct.unpack_from("<I", data, opt + 56)[0]
    struct.pack_into("<I", loose, opt + 56, size_of_image - 0x10)
    path = os.path.join(args.work, "loose-%s.exe" % args.toolchain)
    with open(path, "wb") as f:
        f.write(loose)
    leads = ["--leads", as_win(args.set_paths["leads"])]
    tcode, tout, terr = run_engine(args, env, base + leads)
    loose_out = os.path.join(args.work, "derive-loose-%s.json" % args.toolchain)
    lcode, lout, lerr = run_engine(args, env, ["probe-exe", as_win(path), "--derive", "--out", as_win(loose_out)] + leads)
    need(tcode == 1 and lcode == tcode, "exit %s on the loose copy, %s on the file" % (lcode, tcode), failures)
    if os.path.exists(out) and os.path.exists(loose_out):
        with open(out) as f:
            tidy = json.load(f)
        with open(loose_out) as f:
            loosed = json.load(f)
        need(loosed["image"]["size_of_image"] == size_of_image - 0x10 and
             loosed["image"]["sections"][last]["raw_size"] == rows[last][3] + 0x10000, "the loose copy's image",
             failures)
        for d in (tidy, loosed):
            d["image"].pop("size_of_image")
            d["image"]["sections"][last].pop("raw_size")
        need(tidy == loosed, "the loose copy derives other than the file", failures)
    else:
        failures.append("no derive.json")
    kcode, kout, _ = run_engine(args, env, ["lint", "--report", as_win(loose_out)])
    need(kcode == 0 and "clean" in kout, "lint on the loose copy's report: exit %s" % kcode, failures)
    return failures, tout + terr + lout + lerr


# --- The GAL in game: gal/ from the derivation, and the checks of GALTEST lines -----------------------------------------

STATIC_ITEMS = (("hinstance", "module_handle"), ("save_ledger", "save_data"), ("run_warden", "game_state"),
                ("field_plot", "field_area"))
WIDE = {"rcx": "rcx", "ecx": "rcx", "rdx": "rdx", "edx": "rdx", "r8": "r8", "r8d": "r8", "r9": "r9", "r9d": "r9"}
GAL_PROVENANCE = ('provenance = { method = "own-derivation", leads = ["the fake game\'s own leads"], '
                  'evidence = "docs/ops/probes/fakegame.json", date = "2026-11-16" }')

# The layout template's offsets against --describe's: (class.field of the template, a function of describe's layout).
def _off(cls, field):
    return lambda L: L[cls][field]["off"]

TEMPLATE_TRUTH = {
    "fmg.size": lambda L, T: L["PhraseTable"]["length"]["off"],
    "task_hub.group_count": lambda L, T: T["group_table"]["count_off"],
    "task_hub.groups": lambda L, T: T["group_table"]["ptr_off"],
    "task_group.name": lambda L, T: T["group_table"]["name_off"],
    "characters.by_distance": lambda L, T: L["ActorRosterImp"]["near_begin"]["off"],
    "characters.player_set": lambda L, T: L["ActorRosterImp"]["players"]["off"],
    "characters.player_set_len": lambda L, T: L["ActorRosterImp"]["player_count"]["off"],
    "characters.main_player": lambda L, T: L["ActorRosterImp"]["main_player"]["off"],
    "near_entry.chr": lambda L, T: L["ActorRosterImp"]["near_entry"]["actor"],
    "near_entry.distance": lambda L, T: L["ActorRosterImp"]["near_entry"]["distance"],
    "character.on_screen": lambda L, T: L["Actor"]["flags"]["off"],
    "character.dead": lambda L, T: L["Actor"]["flags"]["off"],
    "player_character.locked_on": lambda L, T: L["PlayerActor"]["locked_on"]["off"],
    "player_character.ride_state": lambda L, T: L["PlayerActor"]["mount_state"]["off"],
    "character_parts.reaction": lambda L, T: L["ActorParts"]["react"]["off"],
    "reaction.recv_dmg_type": lambda L, T: L["ReactPart"]["recv_dmg_type"]["off"],
    "reaction.reels": lambda L, T: L["ReactPart"]["recv_dmg_type"]["off"],
    "grip_node.throw_state": lambda L, T: L["GripNode"]["throw_state"]["off"],
    "grip.node": lambda L, T: L["GripPart"]["node"]["off"],
    "player_character.map_pos": lambda L, T: L["PlayerActor"]["map_pos"]["off"],
    "player_character.map_id": lambda L, T: L["PlayerActor"]["map_id"]["off"],
    "motion.pos": lambda L, T: L["MotionPart"]["pos"]["off"],
    "save_data.player_data": lambda L, T: L["SaveLedgerImp"]["hero"]["off"],
    "save_data.play_time": lambda L, T: L["SaveLedgerImp"]["play_time_ms"]["off"],
    "settings.show_subtitles": lambda L, T: L["SaveLedgerImp"]["settings_show_subtitles"]["off"],
    "game_state.talk_cam_id": lambda L, T: L["RunWardenImp"]["talk_cam_param_id"]["off"],
    "hud.boss_bars": lambda L, T: L["GaugeBoardImp"]["bars"]["off"],
    "popup.talk_id": lambda L, T: L["MenuDeskImp"]["popup_talk_id"]["off"],
    "world_clock.minute": lambda L, T: L["SkyClockImp"]["clock"]["off"] + 2,
    "world_clock.hour": lambda L, T: L["SkyClockImp"]["clock"]["off"] + 4,
    "view.matrix": lambda L, T: L["EyeRigImp"]["view_matrix"]["off"],
    "view.fov": lambda L, T: L["EyeRigImp"]["view_fov"]["off"],
    "view.aspect": lambda L, T: L["EyeRigImp"]["view_aspect"]["off"],
    "event_flags.map": lambda L, T: L["MarkLedgerImp"]["map_head"]["off"],
    "event_flags.holder_base": lambda L, T: L["MarkLedgerImp"]["holder"]["off"],
}
# Fields whose names the template and --describe share, by class: template class -> describe class.
SAME_NAMES = {"character": "Actor", "character_parts": "ActorParts", "vitals": "VitalsPart",
              "save_data": "SaveLedgerImp", "player_data": "HeroSheet", "game_state": "RunWardenImp",
              "field_area": "FieldPlotImp", "session": "LobbyWardenImp", "hud": "GaugeBoardImp", "menus": "MenuDeskImp",
              "loading": "VeilKeeperImp", "camera": "EyeRigImp", "event_flags": "MarkLedgerImp",
              "flag_node": "FlagNode", "messages": "PhraseBookImp", "fmg": "PhraseTable", "fmg_group": "PhraseGroup",
              "param_store": "TableVaultImp", "param_table": "ParamSheet", "param_row": "ParamRowRef"}


def template_offsets(text):
    """{"class.field": off} from the layout template: its [class.X] and [class.X.fields] tables, inline or not."""
    out = {}
    cls = None
    for raw in text.splitlines():
        line = raw.split("#", 1)[0].strip()
        m = re.match(r"^\[class\.(\w+)(?:\.fields)?\]$", line)
        if m:
            cls = m.group(1)
            continue
        if line.startswith("["):
            cls = None
            continue
        if cls is None:
            continue
        for name, off in re.findall(r"(\w+) = \{ off = (0x[0-9A-Fa-f]+)", line):
            out["%s.%s" % (cls, name)] = int(off, 16)
    return out


def check_template(text, truth):
    failures = []
    offs = template_offsets(text)
    L, T = truth["layout"], truth["task"]
    checked = 0
    for key, off in sorted(offs.items()):
        cls, field = key.split(".")
        want = None
        if key in TEMPLATE_TRUTH:
            want = TEMPLATE_TRUTH[key](L, T)
        elif cls in SAME_NAMES and field in L.get(SAME_NAMES[cls], {}):
            want = L[SAME_NAMES[cls]][field]["off"]
        if want is None:
            continue
        checked += 1
        need(off == want, "template %s at 0x%X, the fake game's at 0x%X" % (key, off, want), failures)
    need(checked >= 70, "the template's offsets checked: only %d" % checked, failures)
    return failures


def as_table(text, table):
    """The layout template's text without the fields, and the classes, that `table` (the game's own) lacks. A class of
    the task hub stays: the reader on a thread of its own asks for none."""
    have = set(template_offsets(table))
    keep = {"task_hub", "task_group"}
    fields = {k.split(".")[0] for k in have}
    out, cls = [], None
    for raw in text.splitlines():
        m = re.match(r"^\[class\.(\w+)(?:\.fields)?\]", raw)
        if m or raw.startswith("["):
            cls = m.group(1) if m else None
        if cls is None or cls in keep or raw.startswith("#"):
            out.append(raw)
            continue
        if cls not in fields and not (cls == "param_store" and "[param_list]" in table):
            continue
        one = r"(\w+) = (\{ off = [^{}]*\})"
        if raw.startswith("fields = {"):
            kept = ["%s = %s" % f for f in re.findall(one, raw) if "%s.%s" % (cls, f[0]) in have]
            out.append("fields = { %s }" % ", ".join(kept) if kept else "fields = {}")
        elif re.match(one, raw):
            if "%s.%s" % (cls, re.match(one, raw).group(1)) in have:
                out.append(raw)
        else:
            out.append(raw)
    return "\n".join(out) + "\n"


def make_gal(args, env, folder, real=False):
    """gal/ for fakegame.exe as the derivation round gives it: probe-exe --derive with the leads (decoys left out) and
    the AOB statics' slots (from --describe, standing in for the in-game round), then builds.toml, patterns.toml,
    recipes.toml (the accessor as a shape) and layouts/fakegame.toml from derive.json and the template. Answers the
    folder of gal/ and --describe's truth. All of it goes into the case's own `folder`: lanes that share one work folder
    must not read each other's table. `real`: the table without what the shipped layout lacks (as_table)."""
    truth = describe_truth(args, env)
    leads = read_leads(args.set_paths["leads"])
    as_win = lambda p: windows_path(p, args.native)
    clean = os.path.join(folder, "gal-leads.toml")
    with open(args.set_paths["leads"]) as f:
        text = "".join(l for l in f if not re.match(r"^(duplicata|strayling|rockbound) ", l))
    with open(clean, "w") as f:
        f.write(text)
    out = os.path.join(folder, "gal-derive.json")
    statics = [a for a in truth["aob"] if a["kind"] == "static"]
    argv = ["probe-exe", as_win(args.exe), "--derive", "--out", as_win(out), "--leads", as_win(clean)]
    for (label, _), a in zip(STATIC_ITEMS, statics):
        argv += ["--static", "%s=0x%X" % (label, a["target_rva"])]
    code, _, _ = run_engine(args, env, argv)
    if code != 0:
        raise ValueError("probe-exe --derive: exit %s" % code)
    with open(out) as f:
        d = json.load(f)
    gal = os.path.join(folder, "gal")
    os.makedirs(os.path.join(gal, "layouts"), exist_ok=True)
    img = d["image"]
    version = ".".join(str(v) for v in img["file_version"])
    key = "%s-%s" % (version, img["region"])
    with open(os.path.join(gal, "builds.toml"), "w") as f:
        f.write('schema = 1\n[[build]]\nkey = "%s"\napp = "%s"\nfile_version = "%s"\nproduct_name = "%s"\n'
                'region = "%s"\ntime_date_stamp = 0x%X\nsize_of_image = 0x%X\nlayout = "layouts/fakegame.toml"\n'
                'dlrf_name_layout = true\nstatus = "supported"\n'
                % (key, version, version, leads[""]["product_name"], img["region"], img["time_date_stamp"],
                   img["size_of_image"]))
    reg = d["register"]["pattern"]
    pats = ['schema = 1']
    pats.append('[[pattern]]\nid = "register_task"\nkind = "function"\nsection = ".text"\nbytes = "%s"\nanchor_min = %d\n'
                'fn_len = [%d, %d]\n%s' % (reg["bytes"], reg["anchor"], reg["fn_length"], reg["fn_length"],
                                           GAL_PROVENANCE))
    for st in d["statics"]:
        item = dict(STATIC_ITEMS)[st["label"]]
        p = st["pattern"]
        pats.append('[[pattern]]\nid = "%s"\nkind = "static"\nsection = ".text"\nbytes = "%s"\n'
                    'capture = { at = %d, kind = "rip_rel32", insn_end = %d }\ntarget_section = ".data"\n%s'
                    % (item, p["bytes"], p["capture_at"], p["capture_insn_end"], GAL_PROVENANCE))
    with open(os.path.join(gal, "patterns.toml"), "w") as f:
        f.write("\n".join(pats) + "\n")
    # Lodestar's recipe for the accessors, as a shape with no bytes (proposal 0005 §6; O102): discovery finds the
    # singletons by it, and patterns.toml holds no idiom.
    with open(os.path.join(gal, "recipes.toml"), "w") as f:
        f.write('schema = 1\n[[recipe]]\nid = "accessor"\nkind = "accessor"\n'
                'steps = ["load_slot", "test_loaded", "branch_set_short", "address_arg1", "call_relative"]\n'
                'gives = { static = 0, class = 3, getter = 4 }\npath_suffix = "%s"\n%s\n'
                % (leads["fd4"]["path_suffix"], GAL_PROVENANCE))
    best = d["register"]["candidates"][0]
    with open(args.set_paths["gallayout"]) as f:
        template = f.read()
    layout = (template.replace("@BUILD@", key)
              .replace("@GROUP_INDEX@", str(d["group"]["candidates"][0]["index"]))
              .replace("@ABI_TASK@", WIDE[best["task_register"]])
              .replace("@ABI_INSTANCE@", WIDE[best["instance_register"]])
              .replace("@ABI_GROUP@", WIDE[best["group_register"]])
              .replace("@SLOTS@", str(d["rtti"]["task"]["slots_min"]))
              .replace("@RUN_SLOT@", str(d["rtti"]["task"]["run_slot"]))
              .replace("@OBJECT_SIZE@", "0x%X" % truth["task"]["object_size"])
              .replace("@NAME_OFF@", "0x%X" % d["fd4"]["names"]["offset"]))
    if real:
        with open(source_path("gal", "layouts", "2.7.2.0-ww.toml")) as f:
            layout = as_table(layout, f.read())
    with open(os.path.join(gal, "layouts", "fakegame.toml"), "w") as f:
        f.write(layout)
    failures = check_template(template, truth)
    if failures:
        raise ValueError("the layout template disagrees with --describe: %s" % "; ".join(failures[:5]))
    return gal, truth


def write_builds(folder, exe):
    """builds.toml for the fake game's own fingerprint (its invented version resource; the rest from the file)."""
    with open(exe, "rb") as f:
        pe = PE(f.read())
    os.makedirs(os.path.join(folder, "layouts"), exist_ok=True)
    with open(os.path.join(folder, "builds.toml"), "w") as f:
        f.write('schema = 1\n[[build]]\nkey = "3.14.15.0-ww"\napp = "3.14.15.0"\nfile_version = "3.14.15.0"\n'
                'product_name = "EldenNet Fake Game"\nregion = "ww"\ntime_date_stamp = 0x%X\nsize_of_image = 0x%X\n'
                'layout = "layouts/fakegame.toml"\ndlrf_name_layout = true\nstatus = "supported"\n'
                % (pe.time_date_stamp, pe.size_of_image))
    return folder


def launcher_setup(args, env, c, paths):
    """A launcher case's folder: a copy of the fake game in game/ and its own %APPDATA% (or in the case's `places`),
    gal/ (the derivation's for the cases with galtest, else builds.toml alone), then the case's own files. Answers
    --describe's truth, or None."""
    case_dir = os.path.join(args.work, "%s-%s" % (args.toolchain, c.name))
    shutil.rmtree(case_dir, ignore_errors=True)
    # FAKEGAME_LETTERS=1 gives any case the folders of -graceui-letters, for a look at what else reads a path.
    places = LETTERS if os.environ.get("FAKEGAME_LETTERS") == "1" else c.places
    if places is LETTERS:
        env["LC_ALL"] = "C.UTF-8"  # how Wine reads the names on this machine's disk
    game_dir = os.path.join(case_dir, *places[0].split("/"))
    os.makedirs(game_dir)
    game_exe = os.path.join(game_dir, "fakegame.exe")
    shutil.copy2(args.exe, game_exe)
    appdata = os.path.join(case_dir, *places[1].split("/"))
    os.makedirs(appdata)
    paths.update(case=case_dir, home=os.path.dirname(game_dir), game=game_exe, gamedir=game_dir, appdata=appdata)
    truth = None
    if "gallayout" in c.needs:
        # FAKEGAME_AS_TABLE=1 cuts the table of any case so, for a look at what the game's own table still lacks.
        real = c.name.endswith(("-as-table", "-real-start")) or os.environ.get("FAKEGAME_AS_TABLE") == "1"
        paths["galdir"], truth = make_gal(args, env, case_dir, real)
        paths["truth"] = truth  # for a prepare that writes the build's table (s0_table)
    else:
        paths["galdir"] = write_builds(os.path.join(case_dir, "gal"), args.exe)
    if c.prepare is not None:
        c.prepare(paths)
    return truth


SCREEN = {"InGame": 1, "Loading": 2, "Title": 3}
LOBBY = {"None": 1, "Hosting": 2, "Joined": 3}


def check_gal(r, kind, own=False):
    """The GALTEST lines of one run against --describe's truth (r.truth). `own`: the run reads on a thread of the
    DLL's own (EN_GALTEST_FRAME=own), so nothing is registered with the fake game and its hub runs no task of ours."""
    failures = []
    truth = r.truth
    disc = r.last("GALTEST", "discovery")
    status = r.last("GALTEST", "status")
    world = r.last("GALTEST", "world")
    stores = r.last("GALTEST", "stores")
    if not (disc and status and world and stores):
        return ["no GALTEST discovery, status, world or stores line"]
    need(r.last("GALTEST", "gate") and r.last("GALTEST", "gate").get("key") == "3.14.15.0-ww", "gate", failures)
    # Sixteen of the catalogue's nineteen items: the talks' static and the offer's two are optional and placed by a
    # build's table alone (WHY§1309; Engine's K211), and the fake game's layout places none.
    # (With the game's own table's fields alone the lobby's object has no class to be found by, and is not needed.)
    lobby = kind != "as-table"
    need(disc["ready"] == "1" and disc["items"] == ("16/19" if lobby else "15/19") and disc["passes"] == "1", "discovery %s" % disc, failures)
    need(disc["getter_calls"] == "0" and disc["rtti_missing"] == "0" and int(disc["fd4_names"]) >= 11,
         "discovery's names and RTTI %s" % disc, failures)
    need(all(g.endswith(":none") for g in disc["groups"].split(",") if not g.startswith("status:")),
         "discovery's groups %s" % disc["groups"], failures)
    # Every item where --describe says it is.
    rva = {e["label"]: int(e["rva"], 16) for e in r.events("GALTEST", "item")}
    roles = {"TaskLoom": "task_hub", "ActorRoster": "characters", "LobbyWarden": "session", "MarkLedger": "event_flags",
             "GaugeBoard": "hud", "MenuDesk": "menus", "VeilKeeper": "loading", "SkyClock": "world_clock",
             "EyeRig": "camera", "TableVault": "param_store", "PhraseBook": "messages"}
    for single in truth["fd4"]["singletons"]:
        if not lobby and roles[single["name"]] == "session":
            continue
        need(rva.get(roles[single["name"]]) == single["static_rva"], "item %s" % roles[single["name"]], failures)
    aob = {a["role"]: a for a in truth["aob"]}
    for role, item in (("global_hinstance", "module_handle"), ("GameDataMan", "save_data"), ("GameMan", "game_state"),
                       ("FieldArea", "field_area")):
        need(rva.get(item) == aob[role]["target_rva"], "item %s" % item, failures)
    need(rva.get("register_task") == aob["register_task"]["fn_rva"], "item register_task", failures)
    reg = r.last("GALTEST", "registered")
    end = end_of(r)
    frame = r.last("GALTEST", "frame")
    need(frame is not None and frame.get("provider") == ("own_thread" if own else "game_task"), "frame %s" % frame,
         failures)
    if own:
        # No call into the game: nothing registered, the hub's tasks the program's own, none of its slots ever called.
        started = r.last("GALTEST", "reader")
        need(started is not None and started.get("started") == "1" and reg is None, "reader %s, registered %s" %
             (started, reg), failures)
        need(not r.events("FAKEGAME", "register") and not r.events("FAKEGAME", "task-active", "foreign"),
             "the fake game's registration was called", failures)
        need(end is not None and end.get("foreign_tasks") == "0" and end.get("foreign_runs") == "0",
             "foreign tasks %s" % (end or {}), failures)
        need(status["slot_calls"] == "0,0,0", "the game called our slots %s" % status["slot_calls"], failures)
    else:
        need(reg is not None and reg.get("ok") == "1", "registered %s" % reg, failures)
        need(len(r.events("FAKEGAME", "register", "group")) == 1, "registered other than once", failures)
        need(end is not None and end.get("foreign_tasks") == "1", "foreign tasks %s" % (end or {}).get("foreign_tasks"),
             failures)
    groups = dict(g.lower().split(":") for g in status["groups"].split(","))
    inv = int(status["invocations"])
    snaps = int(status["snapshots"])
    slots = [int(x) for x in status["slot_calls"].split(",")]
    # The hub runs our task once a frame, from the frame it activated it to the last: counted in frames, so that a slow
    # machine or a slow first frame changes nothing; and registration came in the run's first half.
    active = r.last("FAKEGAME", "task-active", "frame")
    if own:
        pass
    elif end is not None and active is not None:
        frames, first = int(end["frames"]), int(active["frame"])
        need(first <= frames // 2 and int(end["foreign_runs"]) == frames - first + 1,
             "our task ran %s times from frame %d to %d" % (end["foreign_runs"], first, frames), failures)
    else:
        failures.append("no task-active or end line")
    if kind == "group-shift":
        need(status["state"] == "inert" and status["inert_why"] == "group_mismatch" and status["group_found_at"] == "6",
             "group check %s" % status, failures)
        need(snaps == 0, "snapshots when inert: %d" % snaps, failures)
        need(any(re.search(r"^FAKEGAME task-active group=5 name=Fg_ActorMove foreign=1", l) for l in r.lines),
             "the task joined another group", failures)
        return failures
    if kind == "fault-world":
        need(status["state"] == "inert" and status["inert_why"] == "structural", "inert %s" % status, failures)
        need(groups["world"] == "tripped" and int(status["fault_copy"]) >= 3, "world's breaker %s" % status, failures)
        need(int(stores["trip_groups"], 16) & (1 << 1), "a GroupTripped for world", failures)
        return failures
    need(status["state"] == "running" and (own or status["group_ok"] == "1"), "task %s" % status, failures)
    # 4 Hz by the clock since the first tick (R10), never more, whatever the frame rate a loaded machine gives. Under
    # Wine each ReadProcessMemory goes through the server: the builds pass 0.5 ms and the task throttles to 2 Hz, which
    # the rpm case allows (WHY§161).
    elapsed = int(status["elapsed_ms"]) / 1000.0
    built = snaps + int(status["abandoned"])
    # On a thread of our own: 10 Hz, and a reading out of step with the frame (torn, or a change of lifecycle held
    # for its second sighting) is dropped and counted, not published.
    rate = 10 if own else 4
    dropped = int(status["torn"]) + int(status["held"])
    need(own or dropped == 0, "readings dropped on the game's thread: %s" % dropped, failures)
    floor = 0.85 * (2 if kind == "rpm" else rate / 2 if own else rate) * elapsed - 3
    need(elapsed >= 4 and floor <= built + dropped and built <= rate * elapsed + 2,
         "%d snapshots (and %d dropped) in %.1f s" % (built, dropped, elapsed), failures)
    # The run slot every frame since registration; the hub's attach once; its query every 64th frame.
    # (The status line reads its counters one by one while the game runs: they may differ by a frame or two.)
    need(own or (abs(slots[1] - inv) <= 2 and slots[0] == 1 and inv // 64 - 1 <= slots[2] <= inv // 64 + 2),
         "slot calls %s for %d invocations" % (slots, inv), failures)
    need(status["allocs"] == "0" and status["frees"] == "0", "allocations on the game thread %s/%s" %
         (status["allocs"], status["frees"]), failures)
    need(int(status["task_p99"]) < 20000, "task p99 %s us" % status["task_p99"], failures)
    need(stores["data_ready"] == "1", "DataReady %s" % stores["data_ready"], failures)
    want_trips = {"fault-camera": 1, "rpm": 1}.get(kind, 0)
    need(int(stores["trips"]) == want_trips, "trips %s" % stores["trips"], failures)
    for g, state in groups.items():
        want = "tripped" if g == "status" or (g == "camera" and want_trips) else "ok"
        need(state == want, "group %s %s" % (g, state), failures)
    if want_trips:
        need(int(stores["trip_groups"], 16) == 1 << 8, "tripped groups 0x%s" % stores["trip_groups"], failures)
    if kind == "online":
        need(world["lobby"] == str(LOBBY["Joined"]) and status["mode"] == "dormant" and int(status["dormant"]) >= 4,
             "online: %s %s" % (world["lobby"], status["mode"]), failures)
        return failures
    full = snaps - int(status["loading_only"]) - int(status["dormant"])  # flag frames ride on full snapshots only
    need(int(status["flag_frames"]) >= full // 4 - 2, "flag frames %s of %d" % (status["flag_frames"], full), failures)
    # The world's values, as the fake game holds them.
    want = {"screen": SCREEN["InGame"], "lobby": LOBBY["None"], "role": 1, "player_set": 1, "chars": 6, "dead": 1,
            "level": 12, "runes": 4321, "slot": 2, "place": 6100100, "hud": 4, "subtitles": 1, "boss_bars": 1}
    if kind == "reload":
        # The run ends on a loading screen (frame 871 on), where a snapshot reads the lifecycle subset only (R11): the
        # last screen may be either, and the session and the world are those the last snapshots that read them saw.
        want["screen"] = None
        need(end is not None and end.get("phase") == "loading", "the run ended in %s" % (end or {}).get("phase"),
             failures)
        need(world["screen"] in (str(SCREEN["InGame"]), str(SCREEN["Loading"])), "screen %s" % world["screen"],
             failures)
    if kind == "as-table":
        want.update({"lobby": 0, "role": 0, "place": -1, "subtitles": 0})  # no field, so nothing read
    for k, v in want.items():
        if v is not None:
            need(world[k] == str(v), "world %s=%s, wanted %s" % (k, world[k], v), failures)
    need(world["hp"] == "1100/1200", "hp %s" % world["hp"], failures)
    need(int(world["hour"]) == 9 and int(world["play_ms"]) > 3000, "clock %s:%s, play %s" %
         (world["hour"], world["minute"], world["play_ms"]), failures)
    need(int(world["near_param"]) in range(81100, 81700, 100), "near param %s" % world["near_param"], failures)
    # The stores: the watch list 100, 7005, 4321010 and 999000; the texts and the rows asked for.
    need(stores["flag_version"] == "9" and stores["flag_valid"] == "0x7", "flags %s" % stores, failures)
    need(stores["flag_bits"] in ("0x7", "0x5"), "flag bits %s" % stores["flag_bits"], failures)
    need(stores["texts"] == "3" and stores["text_named"] == "2" and stores["text_empty"] == "1", "texts %s" % stores,
         failures)
    need(stores["params"] == "2" and stores["param_name_id"] == "1101", "params %s" % stores, failures)
    need(int(stores["playthroughs"]) >= (2 if kind == "reload" else 1) and stores["name_len"] == "13",
         "playthroughs %s, name %s" % (stores["playthroughs"], stores["name_len"]), failures)
    need(int(status["renders"]) > 100 and int(status["render_present"]) > 100, "render feed %s/%s" %
         (status["renders"], status["render_present"]), failures)
    # The probe's slot searches found each AOB static's slot.
    found = {}
    for part in stores["slots"].split(","):
        label, progress, slot = part.split(":")
        found[label] = int(slot, 16)
    for role, item in (("GameDataMan", "save_data"), ("GameMan", "game_state"), ("FieldArea", "field_area")):
        if kind == "as-table" and item == "field_area":
            continue  # the search knows that object by the place's number, which this table has not
        need(found.get(item) == aob[role]["target_rva"], "slot search %s: 0x%X" % (item, found.get(item, 0)), failures)
    if kind == "reload":
        need(int(status["loading_only"]) >= 4, "loading snapshots %s" % status["loading_only"], failures)
    if kind == "moves":
        need(end is not None and int(end.get("moves", 0)) >= 6, "moves %s" % (end or {}).get("moves"), failures)
    if kind == "rpm":
        need(r.last("GALTEST", "boot").get("copy") == "rpm" and int(status["fault_injected"]) >= 3,
             "rpm %s" % status, failures)
    return failures


def cmd_run(args, rerun=False):
    c = next((c for c in CASES if c.name == args.case), None)
    if c is None:
        print("no case %s" % args.case)
        return 1
    os.makedirs(args.work, exist_ok=True)
    paths = {"exe": args.exe, "vehprobe": args.vehprobe, "work": args.work,
             "status": os.path.join(args.work, "%s-%s.status" % (args.toolchain, c.name))}
    paths.update(dict(kv.split("=", 1) for kv in args.set))
    if os.path.exists(paths["status"]):
        os.remove(paths["status"])
    as_windows = lambda m: windows_path(paths[m.group(1)], args.native)
    if not c.name.startswith(("launcher-", "gal-")):  # those cases make their paths first
        argv = [re.sub(r"\{(\w+)\}", lambda m: paths[m.group(1)], c.program)]
        argv += [re.sub(r"\{(\w+)\}", as_windows, a) for a in c.args]
    env = wine_env(args)
    truth = None
    if c.name.startswith("launcher-"):
        args.set_paths = paths
        paths["as_windows"] = lambda p: windows_path(p, args.native)
        try:
            truth = launcher_setup(args, env, c, paths)
        except (OSError, ValueError, KeyError, IndexError) as e:
            print("case %s: its setup failed: %r" % (c.name, e))
            print("FAILED")
            return 1
        argv = [re.sub(r"\{(\w+)\}", lambda m: paths[m.group(1)], c.program)]
        argv += [re.sub(r"\{(\w+)\}", as_windows, a) for a in c.args]
        # EldenNet meets the flags' tree in the game's own size: with three records in it, a reader that could not
        # afford the game's walks passed every case and would never have woken in the game (WHY§1733).
        if "gallayout" in c.needs and "{eldennetdll}" in c.args and "--big-tree" not in c.args and "--" in argv:
            argv.append("--full-tree")
    if c.name.startswith("gal-"):
        args.set_paths = paths
        try:
            folder = os.path.join(args.work, "%s-%s" % (args.toolchain, c.name))
            shutil.rmtree(folder, ignore_errors=True)
            os.makedirs(folder)
            paths["galdir"], truth = make_gal(args, env, folder, c.name.endswith("-as-table"))
        except (OSError, ValueError, KeyError, IndexError) as e:
            print("case %s: making gal/ failed: %r" % (c.name, e))
            print("FAILED")
            return 1
        argv = [re.sub(r"\{(\w+)\}", lambda m: paths[m.group(1)], c.program)]
        argv += [re.sub(r"\{(\w+)\}", as_windows, a) for a in c.args]
    # A `{text_...}` name stands for a value of the case's own (no path): it is put in as it is.
    env.update({k: re.sub(r"\{(\w+)\}", lambda m: paths[m.group(1)] if m.group(1).startswith("text_") else
                          as_windows(m), v) for k, v in c.env.items()})
    if c.name.startswith("probe-exe"):
        args.set_paths = paths
        start = time.monotonic()
        try:
            failures, output = probe_exe(args, c, env)
        except (OSError, ValueError, KeyError, IndexError) as e:
            failures, output = ["probe-exe: %r" % e], ""
        print("case %s (%s)" % (c.name, c.what))
        print("in %.1f s" % (time.monotonic() - start))
        if failures or args.verbose:
            print("--- output\n%s" % output[-6000:])
        for f in failures:
            print("FAIL: %s" % f)
        print("PASS" if not failures else "FAILED")
        return 0 if not failures else 1
    start = time.monotonic()
    cwd = re.sub(r"\{(\w+)\}", lambda m: paths[m.group(1)], c.cwd) if c.cwd else None  # Wine maps it to its drive
    during = {}
    beside = (lambda: c.during(paths, during)) if c.during is not None else None
    logs_at = {}  # each log's size before a session: a later session reads its own lines alone

    def read_from(path):
        if not os.path.exists(path):
            return ""
        with open(path, encoding="utf-8", errors="replace") as f:
            f.seek(logs_at.get(path, 0))
            text = f.read()
        logs_at[path] = os.path.getsize(path)
        return text

    def session(argv_n, beside_n):
        if os.path.exists(paths["status"]):
            os.remove(paths["status"])
        code_n, out_n, err_n, killed_n = launch(args, argv_n, env, c.timeout, c.kill_after, c.settle, cwd, beside_n)
        status_text = ""
        if os.path.exists(paths["status"]):
            with open(paths["status"], encoding="utf-8", errors="replace") as f:
                status_text = f.read()
        if "case" in paths:  # a watcher started by the case writes its lines to its log only
            log = os.path.join(paths["appdata"], "EldenNet", "logs", "launcher.log")
            if c.settle:
                status_text += read_from(log)
            # eldennet.dll's (part 6)
            status_text += read_from(os.path.join(paths["appdata"], "EldenNet", "logs", "eldennet.log"))
        r_n = Result(code_n, out_n, err_n, killed_n, status_text)
        r_n.during = during
        r_n.truth = truth
        r_n.paths = paths
        r_n.args = args
        r_n.env = env
        r_n.as_win = lambda p: windows_path(p, args.native)
        return r_n

    runs = [session(argv, beside)]
    paths["run_engine"] = lambda argv: run_engine(args, env, argv)  # for a `between` that uses the tool
    paths["as_win"] = lambda p: windows_path(p, args.native)
    for n, more in enumerate(c.again, 1):
        if c.between is not None:
            c.between(paths, n)
        runs.append(session([argv[0]] + [re.sub(r"\{(\w+)\}", as_windows, a) for a in more], None))
    elapsed = time.monotonic() - start
    result = runs[-1]
    result.runs = runs
    code, out, err, killed = result.code, result.out, result.err, result.killed
    failures = []
    for n, earlier in enumerate(runs[:-1], 1):
        need(not earlier.killed, "session %d timed out" % n, failures)
        if c.first_exit is not None:
            want_n = c.first_exit if args.native else c.first_exit & 0xFF
            need(earlier.code == want_n, "session %d exit %s, wanted %s" % (n, earlier.code, want_n), failures)
    if c.kill_after is not None:
        need(killed, "it ended by itself; it should have hung", failures)
    elif killed:
        failures.append("timed out after %d s" % c.timeout)
    if c.exit is not None:
        want = c.exit if args.native else c.exit & 0xFF
        need(code == want, "exit %s, wanted %s (0x%X)" % (code, want, c.exit), failures)
    for pattern in c.expect:
        need(any(re.search(pattern, l) for l in result.lines), "no line matches %r" % pattern, failures)
    for pattern in c.forbid:
        need(not any(re.search(pattern, l) for l in result.lines), "a line matches %r" % pattern, failures)
    if c.check is not None:
        failures += c.check(result)
    if c.name == "describe":
        try:
            d = json.loads(next(l for l in result.lines if l.startswith("{")))
            need(d["self_check"]["ok"], "self_check: %s" % d["self_check"]["failures"], failures)
            need(d["fakegame"]["toolchain"] == args.toolchain, "toolchain %s" % d["fakegame"]["toolchain"], failures)
            with open(args.exe, "rb") as f:
                failures += check_file(PE(f.read()), d, args.toolchain)
            with open(os.path.join(args.work, "describe-%s.json" % args.toolchain), "w") as f:
                json.dump(d, f, indent=1, sort_keys=True)
        except (StopIteration, ValueError, KeyError) as e:
            failures.append("describe: %r" % e)
    # A stall of this machine (the reader late by one period under load) closes EldenNet's gate on a gap, as it must
    # (ARCH §5.1), and can end a talk the case was holding (GraceUI's GR61). A case that failed with such a closure
    # in any of its sessions runs once more, from its own setup, and the output names the rerun; a second failure
    # stands (S14.1.r; WHY§1352).
    gaps = sum(1 for r_n in runs for e in r_n.events("ELDENNET", "change")
               if e.get("what") == "gate_closed" and e.get("to") == "gap")
    if failures and gaps and not rerun:
        print("case %s (%s): failed with EldenNet's gate closed on a gap %d time(s), a stall of this machine"
              % (c.name, c.what, gaps))
        for f in failures:
            print("  first try: %s" % f)
        print("RERUN: the case runs once more")
        return cmd_run(args, rerun=True)
    print("case %s (%s): %s" % (c.name, c.what, " ".join(c.args)))
    print("exit %s%s in %.1f s" % (code, " (killed)" if killed else "", elapsed))
    if rerun:
        print("rerun: the first try failed with EldenNet's gate closed on a gap")
    if failures or args.verbose:
        print("--- stdout\n%s\n--- stderr\n%s" % (out[-6000:], err[-3000:]))
    for f in failures:
        print("FAIL: %s" % f)
    print("PASS" if not failures else "FAILED")
    return 0 if not failures else 1


# ---- the package of focused jobs, each a file (plan 24; Engine's K303, K306, K315) ----

def read_package():
    """The package builder (tools/spikepkg/build.py), for the jobs and their start files as the package holds them."""
    path = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "tools", "spikepkg",
                        "build.py")
    spec = importlib.util.spec_from_file_location("spikepkg_build", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


PACKAGE = read_package()
# (Package 50's four after the package's own: the proof that a job file does what the compiled job did.)
READ_JOBS = {job: PACKAGE.read_cmd("0.1.0-test", name, job, word).decode()
             for name, job, word in PACKAGE.READ_JOBS + PACKAGE.PROOF_JOBS}


def start_file_line(job, program):
    """The arguments a job's start file gives one of the package's programs: the text the owner runs, not a copy."""
    lines = [l.strip() for l in READ_JOBS[job].splitlines() if l.strip().startswith(program + " ")]
    assert len(lines) == 1, "the start file of %s runs %s %d times" % (job, program, len(lines))
    return lines[0].split(" > ")[0].split()[1:]  # (where it sends what the program prints is the command window's)


def job_leads(paths):
    lines_leads(paths)
    with_old_pictures(paths)


def with_job_file(job):
    """The leads and pictures a job's case starts with, and the job's file where the start file names it: in the jobs
    folder beside it (the case's own folder stands for the package's)."""
    def then(paths):
        job_leads(paths)
        os.makedirs(os.path.join(paths["case"], "jobs"))
        with open(os.path.join(paths["case"], "jobs", job + ".toml"), "wb") as f:
            f.write(PACKAGE.read_job(job)[0])
    return then


# The objects a job file may watch whose address is one of the fake game's own statics: the item's id and the static's
# name in the fake game's account of itself.
JOB_STATICS = {"menus": (1010, "MenuDesk"), "hud": (1009, "GaugeBoard"), "loading": (1011, "VeilKeeper"),
               "game_state": (1003, "GameMan"), "world_clock": (1012, "SkyClock"), "talk_record": (1016, "PhraseBook"),
               "save_data": (1002, "GameDataMan"), "sheet": (1002, "GameDataMan")}


def watched_roots(text, truth):
    """The tape's roots a job file asks for, worked out here from the file and the fake game's own account of where
    its objects lie, with nothing of the program's: what the tape's head must begin with, in the file's order."""
    at = {s["name"]: s["static_rva"] for s in truth["fd4"]["singletons"]}
    at.update({a["role"]: a["target_rva"] for a in truth["aob"] if a["kind"] == "static"})
    roots = []
    for w in tomllib.loads(text).get("watch", []):
        name, first, span = w["object"], w.get("from", 0), w["span"]
        ident, rva = (JOB_STATICS[name][0], at[JOB_STATICS[name][1]]) if name in JOB_STATICS else (0, 0)
        # With `behind`: a step further, in turn (the root itself at every look), or for one part alone at every look.
        depth = 1 if w.get("behind") else 0
        turn = 0x10000 if depth else 0xFFFF
        if name == "player":
            roots.append((1, 0, 0, 0, 0, span, depth, turn))
        elif name == "parts" and "part" in w:
            roots.append((2, 0, 0, w["part"], 0, span, depth, 0xFFFF))
        elif name == "parts":
            alone = {o["part"] for o in tomllib.loads(text)["watch"] if o["object"] == "parts" and "part" in o}
            roots += [(2, 0, 0, p, 0, span, depth, turn) for p in range(32) if p not in alone]
        elif name == "near_parts" and "part" in w:
            roots += [(6, 0, 0, slot, w["part"], span, depth, 0xFFFF) for slot in range(4)]
        elif name == "near_parts":
            alone = {o["part"] for o in tomllib.loads(text)["watch"] if o["object"] == "near_parts" and "part" in o}
            roots += [(6, 0, 0, slot, p, span, depth, turn) for slot in range(4) for p in range(32) if p not in alone]
        elif name == "near":
            roots += [(5, 0, 0, slot, 0, span, depth, turn) for slot in range(4)]
        elif name == "talk_record":
            roots.append((4, ident, rva, 0, 0x40, span, 0, 0xFFFF))
        elif name == "sheet":
            roots.append((4, ident, rva, 0, truth["layout"]["SaveLedgerImp"]["hero"]["off"], span, 0, 0xFFFF))
        elif name == "save_data":
            roots.append((0, ident, rva, 0, 0, span, 2, 0))
        else:
            roots += [(3, ident, rva, 0, first + o, min(span - o, 0x4000), 0, 0xFFFF) for o in range(0, span, 0x4000)]
    return roots


def names_left(path):
    """The fake game's own character name (world.cpp), or most of it, in a file of the job's: as it lies in memory and
    as plain letters. None may be there."""
    with open(path, "rb") as f:
        data = f.read()
    return [w for w in ("Test Wanderer", "Test Wand", "Wanderer") if w.encode("utf-16-le") in data or w.encode() in data]


def tape_roots(path):
    """What a tape's head says it reads: each root without its share of the ring, which the program gives."""
    tool, _ = load_tape_tool()
    with open(path, "rb") as f:
        return [(r["kind"], r["id"], r["rva"], r["part"], r["offset"], r["span"], r["depth"], r["hot"])
                for r in tool.Tape(f.read()).roots]


# What the round says of each step of the files in the fake game: 1 gathered, 2 not gathered. A 2 is right too: the
# step asks for a change of an object that the fake game never changes (its game state, its settings, what its hero
# wears, the HUD's number while the world stands), and the round must say so and go on.
JOB_GATHERED = {"p57-blows": [1] * 7, "p57-doll": [1] * 7, "p57-bag": [1] * 5, "p57-church": [1] * 7,
                "p57-tower": [1] * 10,
                "p56-items": [1] * 12 + [2, 2],
                "p55-journey": [1] * 4,
                "p54-names": [1] * 8, "p54-journey": [1, 2, 2],
                "p53-places": [1, 1, 1, 1, 1, 2, 2, 2, 1], "p53-holds": [1] * 8,
                "p52-names": [1, 1, 2, 2, 1, 1, 1], "p52-fight": [1] * 8,
                "p51-names": [1, 1, 1, 1, 2, 2, 1, 1], "p51-character": [1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 1, 2, 1],
                "p51-great": [1, 2, 2, 2, 1, 1, 1],
                "p50-tables": [1, 1, 1, 1], "p50-place": [1, 2, 2, 2] + [1] * 7, "p50-great": [1] * 5,
                "p50-settings": [1, 2, 2, 2, 2, 2, 1]}


def check_job_run(result, folder, text, gathered):
    """What any job file's run must leave (JOB-FILES.md, section 6): the file itself beside its data, each step's
    answer as the fake game plays it, the tape's roots the file's own watches first, the tape's checker clean, and
    no name of the character's in any file."""
    failures = []
    with open(os.path.join(folder, "job.toml"), encoding="utf-8") as f:
        need(f.read() == text, "the job's copy is not the file", failures)
    said = [int(e["word"]) for e in result.events("LAUNCHER", "gathered") if "word" in e]
    got = [(said[-1] >> 2 * m) & 3 for m in range(len(gathered))] if said else None
    need(got == gathered, "gathered: %s, wanted %s" % (got, gathered), failures)
    want = watched_roots(text, result.paths["truth"])
    tape = os.path.join(folder, "lodestar-tape.bin")
    need(os.path.exists(tape) == bool(want), "a tape: %s, watches %d" % (os.path.exists(tape), len(want)), failures)
    if want and os.path.exists(tape):
        got = tape_roots(tape)
        need(got[:len(want)] == want, "the tape's roots: %s, wanted %s" % (got[:len(want)], want), failures)
        done = subprocess.run([sys.executable, "-I", load_tape_tool()[1], "check", tape], capture_output=True, text=True)
        need(done.returncode == 0, "tape.py check: exit %d %s" % (done.returncode, done.stdout[-300:]), failures)
        with open(os.path.join(folder, "lodestar-found.json")) as f:
            cut = json.load(f).get("tape") or {}
        # Where the character's sheet is read, the name's place is cut out of every copy that covers it.
        sheet = any(w["object"] == "sheet" for w in tomllib.loads(text).get("watch", []))
        need(not sheet or cut.get("name_cuts", 0) >= 1, "the name's cuts: %s" % cut.get("name_cuts"), failures)
    for name in sorted(os.listdir(folder)):
        path = os.path.join(folder, name)
        if os.path.isfile(path):
            need(not names_left(path), "the character's name in %s: %s" % (name, names_left(path)), failures)
    return failures


def check_read_job(file, more):
    """A focused job, run with its start file's own arguments from a folder laid out as the package's: read by the
    launcher and again by the DLL, from the copy in the run's folder; its tasks, marks and answers; its report (clean
    by lint), its tape (none for a job that watches nothing), its pictures and its logs in the job's own folder and
    nothing of it in the probe's; a moment for each press, with a picture of it where the system page was not up; and
    the contact sheet by the start file's own second command. `more`: the job's own checks."""
    def check(result):
        text, sha, parsed = PACKAGE.read_job(file)
        job = "job-" + file
        marks = len(JOB_GATHERED[file])
        failures = any_line(result, "ELDENNET", "read", stage="plan", plan=24, known=1)
        failures += any_line(result, "LAUNCHER", "job", ok=1, id=file, marks=marks)
        failures += any_line(result, "LAUNCHER", "job", folder=1, id=file, again=0)
        failures += any_line(result, "ELDENNET", "read", stage="job", read=1, why="none", again=0, marks=marks, sha=sha[:8])
        failures += any_line(result, "LAUNCHER", "read", job_summary=1)
        failures += any_line(result, "ELDENNET", "read", stage="searches", foes=1)
        failures += any_line(result, "ELDENNET", "read", stage="mark", n=marks)
        failures += any_line(result, "ELDENNET", "read", stage="left", reader_parked=1, tape_waiting=0)
        events = result.events("ELDENNET", "read")
        stages = {e.get("stage") for e in events}
        need(not stages & {"phase_scan", "sets", "talk", "survey", "sheet", "seeks", "stay_ways", "voice", "watch_ways",
                           "tree", "sweep", "events", "families"},
             "parts of other plans were made: %s" % sorted(filter(None, stages)), failures)
        need(not [e for e in events if e.get("report") in ("refused", "lost", "foes_words_cut")],
             "the report was refused or cut", failures)
        probe = os.path.join(result.paths["appdata"], "EldenNet", "probe")
        folder = os.path.join(probe, job)
        # Nothing of the job's in the probe's folder itself but the launcher's own last log; what an older round left there
        # stays.
        need(sorted(os.listdir(probe)) == sorted([job, "launcher-last.log", "shots"]) and
             sorted(os.listdir(os.path.join(probe, "shots"))) ==
             ["notes.txt", "shot-000000000-test.jpg", "shot-000123456-menu.jpg"],
             "the probe's folder: %s" % sorted(os.listdir(probe)), failures)
        report = os.path.join(folder, "lodestar-found.json")
        if not os.path.exists(report):
            return failures + ["no report in the job's folder: %s" % (os.listdir(folder) if os.path.isdir(folder) else "none")]
        want_files = {"job.toml", "job-runs.json", "lodestar-found.json", "lodestar-table.toml", "eldennet.log",
                      "launcher.log", "shots"}
        taped = bool(parsed.get("watch"))
        if taped:
            want_files.add("lodestar-tape.bin")
        # A step that was not gathered is asked about; with nobody to answer, the notes' file names it.
        if 2 in JOB_GATHERED[file]:
            want_files.add("notes.txt")
        need(set(os.listdir(folder)) == want_files, "the job's folder: %s" % sorted(os.listdir(folder)), failures)
        code, out, _ = run_engine(result.args, result.env, ["lint", "--report", result.as_win(report)])
        need(code == 0, "lint --report: exit %s %s" % (code, out[-400:]), failures)
        with open(report) as f:
            d = json.load(f)
        need(d["report"] == "lodestar" and d["schema"] == 47, "the report's kind", failures)
        need((d.get("cost") or {}).get("left") is True, "the round left: %s" % d.get("cost"), failures)
        foes = d.get("foes") or {}
        need(foes.get("foe_looks_read", 0) >= 100, "the foes watch's looks: %s" % foes.get("foe_looks_read"), failures)
        # A moment for each press, in order, each told or sharing its look's; and its picture.
        presses = [m for m in foes.get("foe_moments") or [] if m.get("moment") == "press"]
        need([m.get("press") for m in presses] == list(range(1, marks + 1)),
             "the presses' moments: %s" % [(m.get("press"), m.get("at_ms")) for m in presses], failures)
        shots = sorted(os.listdir(os.path.join(folder, "shots")))
        pictured = [m["press"] for m in presses if "shot-%09d-press.jpg" % m["at_ms"] in shots]
        need("shot-000000000-test.jpg" in shots and
             all(re.fullmatch(r"shot-\d{9,19}-[a-z_]+\.jpg", n) for n in shots), "the pictures: %s" % shots[:8], failures)
        if not taped:
            need("tape" not in d and "tape" not in stages, "the tables' job made a tape", failures)
        else:
            tape = d.get("tape") or {}
            by = tape.get("tape_looks_by") or []
            need(len(by) > marks - 1 and all(n > 0 for n in by[1:marks]) and tape.get("tape_held") == 0 and
                 tape.get("tape_full") is False and tape.get("tape_done") is True and tape.get("guards_broken") == 0,
                 "the tape: looks %s held %s done %s" % (by, tape.get("tape_held"), tape.get("tape_done")), failures)
        failures += check_job_run(result, folder, text.decode(), JOB_GATHERED[file])
        # The contact sheet, by the start file's second command: the job's folder by its id. (Here the folder of
        # the probe is named: the launcher's is the case's own, not the prefix's.)
        code, out, err = run_engine(result.args, result.env,
                                    start_file_line(file, "eldennet-engine.exe") + ["--folder", result.as_win(probe)])
        page = os.path.join(folder, "foes-sheet.html")
        html = ""
        if os.path.exists(page):
            with open(page, encoding="utf-8") as f:
                html = f.read()
        need(code == 0 and "page=foes-sheet.html" in out and
             all("shots/shot-%09d-press.jpg" % m["at_ms"] in html for m in presses if m["press"] in pictured),
             "the job's sheet: exit %s %s %s" % (code, out[-200:], err[-200:]), failures)
        print("    %s: presses pictured %s of %d, %d pictures, tape %d bytes" % (
            job, pictured, marks, len(shots),
            os.path.getsize(os.path.join(folder, "lodestar-tape.bin")) if
            os.path.exists(os.path.join(folder, "lodestar-tape.bin")) else 0))
        failures += more(result, d, foes, pictured, folder)
        failures += check_lines(("ELDENNET", "init", {"state": "ready"}), ("LAUNCHER", "end", {"kind": "clean"}))(result)
        return failures + ready_no_call(result) + no_store(result) + en_log_is_clean(result)
    return check


def rows_by(flat, n):
    return [flat[i:i + n] for i in range(0, len(flat) - n + 1, n)]


def job_tables(result, d, foes, pictured, folder):
    """The tables' survey over the fake game's two stores: every table found, in both passes alike, with no word of
    any text and no byte of a row in the samples; a near character's kind is found by its row's id."""
    failures = []
    t = d.get("tables") or {}
    text, params = t.get("text_store") or {}, t.get("param_store") or {}
    need(t.get("table_passes", 0) >= 2 and t.get("differ") == 0 and t.get("capped") is False and
         t.get("table_dropped") == 0, "the walks: %s" % {k: v for k, v in t.items() if not isinstance(v, (list, dict))},
         failures)
    # The stores as world.cpp makes them: seven text tables (three of one group), six sheets of rows.
    need("names_search" not in t, "a job that names no names searched for them", failures)
    need(text.get("there") is True and text.get("tables_found") == 7 and text.get("failed") == 0,
         "the text's store: %s" % {k: v for k, v in text.items() if k != "samples"}, failures)
    need(params.get("there") is True and params.get("tables_found") == 6 and params.get("failed") == 0 and
         params.get("items") == 12 + 200 + 9 + 64 + 700 + 24,
         "the params' store: %s" % {k: v for k, v in params.items() if k != "samples"}, failures)
    looked, listed = rows_by(t.get("param_lookups") or [], 3), result.paths["truth"]["layout"]["TableVaultImp"]["list"]
    need(any(81100 <= r[0] <= 81600 and r[2] == listed["off"] + 6 * listed["step"] for r in looked), "the near characters' kinds looked up: %s" % looked[:6], failures)
    need(t.get("text_wanted", 0) >= 1, "a line's number was asked for: %s" % t.get("text_wanted"), failures)
    # No text: no two units of the invented strings stand together in any sample's words.
    letters = {ord(a) | (ord(b) << 16) for a, b in zip("Invented phrase", "nvented phrase")}
    kept = {w for store in (text, params) for x in store.get("samples") or [] for w in x.get("sample_words") or []}
    need(not (kept & letters), "a sample holds text", failures)
    need(pictured == [1, 2, 3, 4], "the presses' pictures: %s" % pictured, failures)
    print("    tables: %d passes, ends %s ms, copies %s, %d cuts; text %d groups %d ids %d with a string" % (
        t.get("table_passes", 0), t.get("pass_ms"), t.get("pass_copies"), t.get("table_cuts", 0), text.get("items", 0),
        text.get("strings", 0), text.get("present", 0)))
    return failures


def job_place(result, d, foes, pictured, folder):
    """The place: the watch of small numbers saw the screen's number at the title, while loading, in the world and
    under the menus, from the menus' desk's own word."""
    failures = []
    small = d.get("small_watch") or {}
    at = result.paths["truth"]["layout"]["MenuDeskImp"]["screen_state"]["off"]
    events = [e for e in rows_by(small.get("small_events") or [], 6) if e[2] == 0]
    offsets = {e[3] for e in events}
    states = {o: [e[5] for e in events if e[3] == o] for o in offsets}
    whole = [o for o in offsets if {2, 4, 8} <= set(states[o])]
    need(small.get("small_looks", 0) >= 300 and whole == [at],
         "the screen's number: %s of %s looks (rows %d)" % (states, small.get("small_looks"), len(events)), failures)
    need(pictured == list(range(1, 12)), "the presses' pictures: %s" % pictured, failures)
    print("    small numbers: %s looks, %d rows, the screen's %s" % (small.get("small_looks"), len(events),
                                                                   states.get(whole[0]) if whole else None))
    return failures


def job_great(result, d, foes, pictured, folder):
    """The great foe: a bar that names a character between two presses is one episode or more, told while the tape
    reads the board whole."""
    failures = []
    need(len(foes.get("foe_episodes") or []) >= 1, "the bar's episode: %s" % foes.get("foe_episodes"), failures)
    need(pictured == [1, 2, 3, 4, 5], "the presses' pictures: %s" % pictured, failures)
    return failures


def job_settings(result, d, foes, pictured, folder):
    """The settings: the second press falls while the main menu's system page is up, and has no picture; the others
    have theirs. The page is held back in the counts too."""
    failures = []
    need(pictured == [1, 3, 4, 5, 6, 7], "the presses' pictures: %s (the second is under the system page)" % pictured,
         failures)
    need((foes.get("pictures") or {}).get("no_system", 0) >= 1, "the system page held nothing back: %s"
         % foes.get("pictures"), failures)
    return failures


def job_fields(d, text):
    """A job's fields as the report tells them: every one asked for has its row, none failed or has no place in the fake
    game's table, and each was read. Answers what is wrong, and each field's stands by its label."""
    failures = []
    asked = tomllib.loads(text)["seek"]["fields"]
    f = d.get("layout_reads") or {}
    rows, stands = rows_by(f.get("layout_rows") or [], 9), rows_by(f.get("layout_stands") or [], 9)
    need(len(rows) == len(asked) and f.get("layout_looks", 0) >= 200, "the fields' rows: %d of %d, looks %s" % (
        len(rows), len(asked), f.get("layout_looks")), failures)
    wrong = {n: r[3:7] for n, r in zip(asked, rows) if r[5] or (r[6] and n not in NO_PLACE)}
    need(not wrong, "fields that failed or have no place: %s" % wrong, failures)
    return failures, {n: [s for s in stands if s[0] == i] for i, n in enumerate(asked)}


# Fields of a job of the game's that the fake game's table has no place for: the round says so of each, and goes on.
NO_PLACE = {"characters.player_set_len"} | {"item_id.id[%d]" % n for n in range(6, 22)}


def job_names(result, d, foes, pictured, folder):
    """The names: the fake game has none of the tables that the file names, and the round says so of each and names no
    field; EldenNet's own reader has the screen's number from the title on, and the speaker while he speaks."""
    failures, stands = job_fields(d, PACKAGE.read_job("p51-names")[0].decode())
    t = d.get("tables") or {}
    n = t.get("names_search") or {}
    # (The first bar always names someone here: its number is asked for, and no table has it.)
    need([r[:2] for r in rows_by(n.get("name_tables") or [], 6)] == [[428, 0], [328, 0], [18, 0]] and
         not n.get("name_fields") and all(a[0] == 2 and a[5:] == [0xFFFFFFFF, 0xFFFF, 0] for a in
                                          rows_by(n.get("name_answers") or [], 8)),
         "tables that are not there: %s" % n, failures)
    need(not t.get("text_ranges") and (t.get("text_store") or {}).get("tables_found") == 7, "the ranges: %s" %
         t.get("text_ranges"), failures)
    screens = [s[7] for s in stands.get("menus.screen_state", []) if s[5] == 3]
    # Its own start, the title, the world, and the two menus held open.
    need(screens[-6:] == [2, 4, 8, 4, 8, 4], "the screens in order: %s" % screens, failures)
    speakers = {s[6] for s in stands.get("talk_record.speaker", []) if s[5] == 3}
    need(speakers & {4, 5}, "whom the speaker's field names: %s" % speakers, failures)
    need(pictured == list(range(1, 9)), "the presses' pictures: %s" % pictured, failures)
    return failures + check_store_reads(folder)


def job_names_again(result, d, foes, pictured, folder):
    """The names, by the survey and by EldenNet's own reader on the two stores, each through its own code; the talk's
    speaker and lines; and a tape of the objects that may hold the place's number."""
    failures, stands = job_fields(d, PACKAGE.read_job("p52-names")[0].decode())
    t = d.get("tables") or {}
    n = t.get("names_search") or {}
    need([r[:2] for r in rows_by(n.get("name_tables") or [], 6)] == [[428, 0], [328, 0], [18, 0]] and
         not t.get("text_ranges") and (t.get("text_store") or {}).get("tables_found") == 7,
         "tables that are not there: %s" % n, failures)
    screens = [s[7] for s in stands.get("menus.screen_state", []) if s[5] == 3]
    # Its own start, the title, the world, and the three menus held open.
    need(screens[-8:] == [2, 4, 8, 4, 8, 4, 8, 4], "the screens in order: %s" % screens, failures)
    need({s[6] for s in stands.get("talk_record.speaker", []) if s[5] == 3} & {4, 5}, "whom the speaker's field names: %s" %
         stands.get("talk_record.speaker"), failures)
    need(pictured == list(range(1, 8)), "the presses' pictures: %s" % pictured, failures)
    return failures + check_store_reads(folder)


def check_places(folder):
    """Where the player stood by EldenNet's own reader (K439, K478), at each press: the one resting place that has been
    found (the sixth, flag 7005) where it is among the six nearest and within a hundred metres, else none; and the
    nearest one's area whether it has been found or not. The survey's own arrivals say where that was."""
    failures = []
    with open(os.path.join(folder, "lodestar-found.json")) as f:
        d = json.load(f)
    came = rows_by((d["tables"].get("sheets_search") or {}).get("sheet_arrivals") or [], 5)
    stands = rows_by((d.get("store_reads") or {}).get("store_places") or [], 13)
    need(came and stands and d["store_reads"].get("store_places_more") == 0, "the places: %s at %s" % (stands[:3], came), failures)
    for press, _, *at in came:
        far = [math.dist(at, (150 * i, 120, 2000)) for i in range(64)]
        near = sorted(range(64), key=lambda i: far[i])
        got = [s for s in stands if s[2] == press]
        found = 5 in near[:6] and far[5] <= 1000
        # (The survey notes the place at the first look after the press, five a second; the reader at the next of its own.)
        need(got and got[0][4] == (4 if found else 3) and (not found or (got[0][5:7] == [1, 5035] and abs(got[0][10] - far[5]) <= 20)) and
             got[0][11] in {3000000 + i // 8 for i in near[:2]} and abs(got[0][12] - far[near[0]]) <= 20,
             "at press %d, %.0f from the sixth and %.0f from the nearest: %s" % (press, far[5], far[near[0]], got[:2]), failures)
    return failures


def job_names_true(result, d, foes, pictured, folder):
    """The names by EldenNet's own reader, the list of players with one in it, and the dead bit beside the health: one
    character falls, with both, and nobody has one of the two alone for longer than a look."""
    failures, stands = job_fields(d, PACKAGE.read_job("p54-names")[0].decode())
    there = {k: sorted({s[7] for s in stands.get("player_slot.chr[%d]" % k, []) if s[5] == 3}) for k in range(6)}
    need(1 in there[0] and not any(1 in v for k, v in there.items() if k), "the list of players: %s" % there, failures)
    both, odd = foes.get("dead_health") or [], foes.get("odd_dead") or []
    need(len(both) == 4 and both[0] <= 1 and both[1] > 0 and both[2] > 0 and both[3] == 0 and
         all(o["odd_looks"] == 1 for o in odd), "the dead bit beside the health: %s, %s" % (both, odd), failures)
    need(pictured == list(range(1, 9)), "the presses' pictures: %s" % pictured, failures)
    return failures + check_store_reads(folder) + check_places(folder)


def job_journey(result, d, foes, pictured, folder):
    """The journey: the save data's object is read whole at every look; the fake game loads no other character, and the
    round says so of the two presses that wait for one."""
    failures = []
    need(pictured == [1, 2, 3], "the presses' pictures: %s" % pictured, failures)
    return failures


def job_journey_read(result, d, foes, pictured, folder):
    """The journey by EldenNet's own reader: each field of the file is read through the table, the journey's number the
    first of them; it reads nothing throughout, since the fake game loads no other character."""
    failures, stands = job_fields(d, PACKAGE.read_job("p55-journey")[0].decode())
    need(pictured == [1, 2, 3, 4], "the presses' pictures: %s" % pictured, failures)
    read = {s[7] for s in stands.get("save_data.ng_level", []) if s[5] == 3}
    need(read == {0}, "the journey's number: %s" % stands.get("save_data.ng_level"), failures)
    return failures


def job_doll(result, d, foes, pictured, folder):
    """The doll's flags (package 57): a job's own flags stand after the round's own in the report, by their ranges; each of
    the stages' range is answered, the one that is set is told with its time, and the others, for which the fake
    game has no group, are told as not answered. The talk's speaker is one of those near, and a line stands with it."""
    failures, stands = job_fields(d, PACKAGE.read_job("p57-doll")[0].decode())
    stages = list(range(3745, 3752)) + [3758]
    asked = list(range(12019270, 12019274)) + [12012716, 1045379208, 12019255, 12019256, 12019257, 12019260, 12019265,
        12019280, 12012710, 12012711, 12012712, 12012715] + stages + [1042369407, 1042369410, 1042369411, 60110] + [
        1034509400 + n for n in (5, 6, 10, 11, 16, 17, 19, 21, 24, 25)] + list(range(400391, 400395)) + [
        400159, 34117500, 9410, 9412]
    return failures + job_talk_flags(foes, stands, pictured, asked, stages, 3746)


def job_church(result, d, foes, pictured, folder):
    """The guide's offer and the witch at the church (package 57): the job's own flags after the round's, the one that is
    set told with its time, those of its group answered and the others told as not; and while someone speaks, whom the
    talk's record names, and a line."""
    failures, stands = job_fields(d, PACKAGE.read_job("p57-church")[0].decode())
    church = list(range(1042369400, 1042369416))
    asked = list(range(4680, 4689)) + list(range(3740, 3752)) + [3758, 3759] + church + [
        1042362732, 1042362733, 1042362734, 60110, 60100, 1034509419, 3062]
    return failures + job_talk_flags(foes, stands, pictured, asked, church, 1042369407)


def job_tower(result, d, foes, pictured, folder):
    """The end of the witch's road (package 57): the job's own flags after the round's, the one that is set told with its
    time, those of the stages' range answered and the others told as not; and while someone speaks, whom the talk's
    record names, and a line."""
    failures, stands = job_fields(d, PACKAGE.read_job("p57-tower")[0].decode())
    wolf, smith = list(range(3600, 3604)) + list(range(3612, 3620)), list(range(3760, 3764)) + [3766, 3767, 3768]
    asked = [12019000 + n for n in (255, 256, 257, 258, 260, 261, 265, 266, 270, 271, 272, 273, 275, 276, 280)] + [
        12012713, 12012715, 12012716, 1034509406, 3750, 3751, 400393, 1045379208, 1034509433] + wolf + [
        1044359255] + smith + [1034499241, 1034499242]
    return failures + job_talk_flags(foes, stands, pictured, asked, [3750, 3751] + wolf + smith, 3603, 10)


def job_talk_flags(foes, stands, pictured, asked, answered, one, presses=7):
    """What the three jobs of a talk's flags have alike: 46 flags of their own, last in the report and in the file's order;
    those of the fake game's group answered and clear at first, and `one` of them set, once, and nothing else; a
    speaker, a line, and the presses with their pictures."""
    failures = []
    rows = foes.get("flag_rows") or []
    own = [r for r in rows if r.get("flag_kind") == "job"]
    need([r["flag"] for r in own] == asked and own == rows[-46:] and foes.get("flags_asked") == len(rows) == 208 + 46,
         "the job's flags: %d of %d" % (len(own), len(rows)), failures)
    need([r["flag"] for r in own if r.get("answered")] == answered, "answered: %s" % [
        r["flag"] for r in own if r.get("answered")], failures)
    need([(r["flag"], r["set_first"], r["changes_seen"]) for r in own if r.get("set_now")] == [(one, False, 1)] and
         not any(r["set_first"] for r in own if r.get("answered")), "set: %s" % [r for r in own if r.get("set_now")], failures)
    changes = foes.get("flag_changes") or []
    need([(c["flag"], c["set"]) for c in changes] == [(one, True)], "the changes: %s" % changes, failures)
    need({s[6] for s in stands.get("talk_record.speaker", []) if s[5] == 3} & {4, 5}, "whom the speaker's field names: %s" %
         stands.get("talk_record.speaker"), failures)
    need({s[7] for s in stands.get("talk_record.line", []) if s[5] == 3} - {0, 0xFFFFFFFF}, "no line stood: %s" %
         stands.get("talk_record.line"), failures)
    need(pictured == list(range(1, presses + 1)), "the presses' pictures: %s" % pictured, failures)
    return failures


def job_blows(result, d, foes, pictured, folder):
    """The blows (package 57): each is a row of the report by the one struck, with less health; and on the tape, on the
    character the near watch holds, the striker's handle: the player's, the spirit's and the player's again on the foe,
    and the foe's on the spirit, who is not on the game's near list and has a slot all the same."""
    failures, stands = job_fields(d, PACKAGE.read_job("p57-blows")[0].decode())
    aspects = [s for s in stands.get("view.aspect", []) if s[5] == 3 and s[7] not in (0, 0xFFFFFFFF)]
    need(aspects, "the view's width to its height was not read: %s" % stands.get("view.aspect"), failures)
    blows = foes.get("blows") or []
    need(len(blows) == 6 and foes.get("blows_more") == 0 and all(0 < b["hp_after"] < b["hp_before"] for b in blows),
         "the blows: %s" % blows, failures)
    kinds = [b["kind_number"] for b in blows]
    need(len(kinds) == 6 and len(set(kinds)) == 2 and [k == kinds[0] for k in kinds] == [True] * 3 + [False] + [True] * 2,
         "who was struck: %s" % kinds, failures)
    tool, _ = load_tape_tool()
    with open(os.path.join(folder, "lodestar-tape.bin"), "rb") as f:
        tape = tool.Tape(f.read())
    slots = [i for i, r in enumerate(tape.roots) if r["kind"] == 5]
    parts = [r for r in tape.roots if r["kind"] == 6]
    need(len(slots) == 4 and len(parts) == 4 * 32, "the near watch's roots: %d characters, %d parts" % (
        len(slots), len(parts)), failures)
    hits, summoned, listed, struck = {}, set(), set(), set()
    try:
        for record in tape.records():
            if record[0] == tool.NEAR:
                summoned |= {n[0] for n in record[1] if n[5] & 4}
                listed |= {n[0] for n in record[1] if not n[5] & 4}
                struck |= {n[0] for n in record[1] if n[3] in kinds}
            elif record[0] == tool.CHANGES and record[1] in slots:
                data = tape.targets[record[1]].data
                who, by = struct.unpack_from("<Q", data, 0x10)[0], struct.unpack_from("<Q", data, 0x28)[0]
                if who in struck and by and hits.setdefault(who, [None])[-1] != by:
                    hits[who].append(by)
    except tool.TapeError as e:
        return failures + ["the tape does not read: %s" % e]
    foe = [w for w, by in hits.items() if len(by) == 4]
    need(len(hits) == 2 and len(foe) == 1, "who was struck on the tape: %s" % sorted(len(v) - 1 for v in hits.values()),
         failures)
    if len(foe) == 1:
        by = hits[foe[0]][1:]
        need(by[0] == by[2] and by[0] not in summoned | listed and by[1] in summoned, "the foe's strikers", failures)
        need(len(summoned) == 2 and hits.get(by[1]) == [None, foe[0]], "the spirit's striker", failures)
    need(pictured == list(range(1, 8)), "the presses' pictures: %s" % pictured, failures)
    return failures


def job_items(result, d, foes, pictured, folder):
    """The items: the gear is told at each press by the layout's places, and the goods of the list, where the file says it
    stands; each number is looked up by EldenNet's reader, in the tables the layout names, and by the walker, in those
    that the file names, of which the fake game has none."""
    failures, _ = job_fields(d, PACKAGE.read_job("p56-items")[0].decode())
    need(pictured == list(range(1, 15)), "the presses' pictures: %s" % pictured, failures)
    r, t = d.get("store_reads") or {}, d.get("tables") or {}
    gear, goods = rows_by(r.get("store_gear") or [], 5), rows_by(r.get("store_goods") or [], 5)
    need({g[0] for g in gear} == set(range(15)) and r.get("store_items_more") == 0 and
         [g[1:] for g in goods if g[0]] == [[0, 4, 1003, 6]],  # (the one that became more, at the press after it)
         "the presses with gear %s, the goods that changed %s" % (sorted({g[0] for g in gear}), [g for g in goods if g[0]]),
         failures)
    held = {g[3] for g in goods if g[0] == 0}
    need(held == {1003, 2001, 1008, 8000, 2004}, "the goods held: %s" % held, failures)
    names = {(n[1], n[3]) for n in rows_by(r.get("store_names") or [], 7) if n[0] == 3 and n[2] == 5}
    need({(0, 1003), (0, 2001), (0, 2004), (1, 1100000), (1, 2200000), (2, 3300000)} <= names, "the names found: %s" % names, failures)
    found = rows_by(t.get("item_lookups") or [], 5)
    need(len(found) == t.get("items_wanted") >= 11 and all(f[2:4] == [0xFFFFFFFF, 0xFFFF] for f in found),
         "tables that are not there: %s" % found, failures)
    return failures


def job_bag(result, d, foes, pictured, folder):
    """The bag: the list behind the sheet's pointer is read whole, past what one copy holds, and its goods alone are told;
    the press after a use tells the one entry that went down, and no other press any; the names of the goods are looked up
    by both readers, and the sheet's words that say where the list is are on the tape."""
    failures, _ = job_fields(d, PACKAGE.read_job("p57-bag")[0].decode())
    need(pictured == list(range(1, 6)), "the presses' pictures: %s" % pictured, failures)
    r, t = d.get("store_reads") or {}, d.get("tables") or {}
    goods = rows_by(r.get("store_goods") or [], 5)
    first = [g for g in goods if g[0] == 0]
    need([g[1] for g in first] == list(range(2, 853, 3)) and all(g[2] == 4 for g in first) and
         [g[3:] for g in first[:3]] == [[2001, 11], [1003, 6], [3008, 1]] and r.get("store_items_more") == 0,
         "the first look: %d goods, %s" % (len(first), first[:4]), failures)
    need([g for g in goods if g[0]] == [[3, 2, 4, 2001, 10], [5, 5, 4, 1003, 5]],
         "what changed at a press: %s" % [g for g in goods if g[0]], failures)
    need(r.get("store_goods_entries") == [853, 284, 852] and r.get("store_goods_looks", 0) >= 5,
         "the entries in use: %s, looks %s" % (r.get("store_goods_entries"), r.get("store_goods_looks")), failures)
    names = {n[3]: n[2] for n in rows_by(r.get("store_names") or [], 7) if n[0] == 3 and n[1] == 0}
    need({g[3] for g in first} <= set(names) and {n for n, how in names.items() if how == 5} == {2001, 1003} and
         {how for how in names.values()} == {4, 5}, "the names: %d asked, %s" % (len(names), sorted(
             n for n, how in names.items() if how == 5)), failures)
    found = rows_by(t.get("item_lookups") or [], 5)
    need(len(found) == t.get("items_wanted") >= 284 and all(f[2:4] == [0xFFFFFFFF, 0xFFFF] for f in found),
         "tables that are not there: %d of %s" % (len(found), t.get("items_wanted")), failures)
    return failures


def job_places(result, d, foes, pictured, folder):
    """The places: the fake game has none of the sheets that the file names, and the round says so of each; the player's
    map is read at every press, and the talk's line is asked for."""
    failures, stands = job_fields(d, PACKAGE.read_job("p53-places")[0].decode())
    t = (d.get("tables") or {}).get("sheets_search") or {}
    need(rows_by(t.get("sheet_rows") or [], 5) == [[n, 0, 0, 0, 0] for n in (18, 43, 87, 90)] and t.get("sheets_left") == 0 and
         not any(t.get(k) for k in ("sheet_fields", "sheet_places", "sheet_answers", "sheet_flags", "sheet_lit")),
         "sheets that are not there: %s" % t, failures)
    came = [r[:2] for r in rows_by(t.get("sheet_arrivals") or [], 5)]
    need(came == [[p, 0x0A1B0000 if p < 5 else 0x0A1C0000] for p in range(1, 10)] and t.get("sheet_lines", 0) >= 1,
         "where the presses were made: %s, lines %s" % (came, t.get("sheet_lines")), failures)
    maps = [s[7] for s in stands.get("player_character.map_id", []) if s[5] == 3]
    need(maps == [0x0A1B0000, 0x0A1C0000], "the player's maps: %s" % maps, failures)
    need(pictured == list(range(1, 10)), "the presses' pictures: %s" % pictured, failures)
    return failures + check_store_reads(folder)


def job_holds(result, d, foes, pictured, folder):
    """The holds: the player's state goes 1, 3, 5 and back in each of three, by EldenNet's own reader; the other's stands
    on the tape, behind the same part; and each strike makes the player reel once."""
    failures, stands = job_fields(d, PACKAGE.read_job("p53-holds")[0].decode())
    states = [s[7] for s in stands.get("grip_node.throw_state", []) if s[5] == 3]
    need(states == [0] + [1, 3, 5, 0] * 3, "the player's holds: %s" % states, failures)
    reels = [s[7] for s in stands.get("reaction.reels", []) if s[5] == 3]
    need(reels == [0] + [1, 0] * 3, "the reeling: %s" % reels, failures)
    need(pictured == list(range(1, 9)), "the presses' pictures: %s" % pictured, failures)
    return failures + check_store_reads(folder)


def job_fight(result, d, foes, pictured, folder):
    """The hands and the fight: each hand's slot changes in its own step and comes back; who struck the player last names
    the three that struck, in order, by the number of their kinds; and the great foe's bar with its name's number."""
    failures, stands = job_fields(d, PACKAGE.read_job("p52-fight")[0].decode())
    for name, first in (("player_data.right_slot", 1), ("player_data.left_slot", 2)):
        slots = [(s[1], s[7]) for s in stands.get(name, []) if s[5] == 3]
        need([v for _, v in slots] == [0, 1, 0] and [span for span, _ in slots][1:] == [first, 3], "%s: %s" % (name, slots),
             failures)
    struck = [(s[6], s[7]) for s in stands.get("talk_record.player_struck_by", []) if s[5] == 3]
    need(struck == [(2, 0), (4, 81100), (4, 81300), (4, 81100)], "who struck last: %s" % struck, failures)
    names = {s[7] for s in stands.get("boss_bar.name_id[0]", []) if s[5] == 3}
    need(names == {9100, 0xFFFFFFFF}, "the bar's name's numbers: %s" % names, failures)
    need(pictured == list(range(1, 9)), "the presses' pictures: %s" % pictured, failures)
    return failures + check_store_reads(folder)


def job_character(result, d, foes, pictured, folder):
    """The character: a level gained, and the first right-hand slot emptied and filled again, are the changes of the
    sheet, by the reader and by the tape alike, each in its own step; and no field is the name's."""
    failures, stands = job_fields(d, PACKAGE.read_job("p51-character")[0].decode())
    levels = [s[7] for s in stands.get("player_data.level", []) if s[5] == 3]
    need(len(levels) == 2 and levels[1] == levels[0] + 1, "the levels: %s" % levels, failures)
    slot = [(s[1], s[7]) for s in stands.get("item_id.id[1]", []) if s[5] == 3]
    held = slot[0][1] if slot else 0
    need([v for _, v in slot] == [held, 0xFFFFFFFF, held] and held not in (0, 0xFFFFFFFF), "the slot: %s" % slot, failures)
    need([span for span, _ in slot][1:] == [4, 11], "the slot's steps: %s" % slot, failures)
    need(pictured == list(range(1, 15)), "the presses' pictures: %s" % pictured, failures)
    return failures


def job_great_again(result, d, foes, pictured, folder):
    """The great foe, again: the bar's three numbers by EldenNet's own reader while it stands, its foe by the number of
    their kind; what stands behind the player and the parts on the tape; and whom each character near names as
    who felled it: no one in life, the player in death, and no one again once it lives."""
    failures, stands = job_fields(d, PACKAGE.read_job("p51-great")[0].decode())
    names = {s[7] for s in stands.get("boss_bar.name_id[0]", []) if s[5] == 3}
    need(names == {9100, 0xFFFFFFFF}, "the bar's name's numbers: %s" % names, failures)
    need({s[6] for s in stands.get("boss_bar.handle[0]", []) if s[5] == 3} == {2, 4}, "whom the bar names: %s" %
         stands.get("boss_bar.handle[0]"), failures)
    need(len(foes.get("foe_episodes") or []) >= 1, "the bar's episode: %s" % foes.get("foe_episodes"), failures)
    tape = d.get("tape") or {}
    need(tape.get("tape_targets", 0) > 40, "what stands behind: %s targets" % tape.get("tape_targets"), failures)
    need(pictured == list(range(1, 8)), "the presses' pictures: %s" % pictured, failures)
    reads = d.get("layout_reads") or {}
    felled = [reads["felled_rows"][i:i + 9] for i in range(0, len(reads.get("felled_rows") or []), 9)]
    need(reads.get("felled_looks", 0) > 100 and reads.get("felled_more") == 0, "who felled whom: %s looks, %s more" %
         (reads.get("felled_looks"), reads.get("felled_more")), failures)
    killed = [r for r in felled if r[0] in {x[0] for x in felled if x[4] == 3}]
    # (The columns: layout_look.hpp's LayoutFound. The dead one's bit and its killer are written in one step.)
    need([r[3:6] for r in killed] == [[0, 2, 0], [1, 3, 0], [0, 2, 0]], "the one that died: %s" % killed, failures)
    # The others name no one, the one among them that lay dead from the start too.
    others = [r for r in felled if r not in killed]
    need(others and all(r[4:6] == [2, 0] for r in others), "the others: %s" % felled, failures)
    need([s[6] for s in stands.get("character.felled_by", []) if s[5] == 3] == [2], "the player's own: %s" %
         stands.get("character.felled_by"), failures)
    return failures


JOB_GAME = ["--field-mirror", "--title-frames", "720", "--wide-sheet", "--actors", "8", "--wide-leads",
            "--camera-follow", "--tape", "--talk-record", "--offer", "--paint-window",
            # Bottom left and narrow, clear of the launcher's panel at the top right: Wine cannot leave the panel out
            # of a copy as Windows does, and a job's panel is as tall as the screen.
            "--window-width", "560", "--window-under", "9000,9001"]
# Each job of the package: its pace in seconds, the game's own happenings, the frame its window closes at, its checks. A
# new job file has a row here (what the fake game plays for it) and one in JOB_GATHERED (what each step is answered).
# The world begins twelve seconds in; a job's marks come one pace apart, waits and tasks alike, from the title's row on.
JOB_CASES = {
    # (The spirit is the sixth near: the list of the summoned holds it from the 29th second on, the near list never. The
    # foe is the second: the first names the player as its striker every other second, with no blow.)
    "p57-blows": ("5", ["--voice", "--summon-span", "29,60", "--summons-apart",
                        "--near-blows", "10,0,2,20,0,2,31,6,2,35,2,6,40,6,2,41,0,2"], 4500, job_blows),
    # (One flag of the stages' range is set while the second character is asked for, and is never taken back; the fake
    # game has no group for the others.)
    "p57-doll": ("5", ["--foe-flag", "3746,10", "--talk-spans", "24,27", "--talk-lines", "--talk-who", "0", "--voice"], 4800,
                 job_doll),
    "p57-bag": ("5", ["--items", "--hands", "10,3,15,2,20,1", "--bag", "15,25"], 4200, job_bag),
    "p57-church": ("5", ["--foe-flag", "1042369407,25", "--talk-spans", "24,27", "--talk-lines", "--talk-who", "0", "--voice"],
                   4200, job_church),
    "p57-tower": ("5", ["--foe-flag", "3603,10", "--talk-spans", "24,27", "--talk-lines", "--talk-who", "0", "--voice"],
                  6000, job_tower),
    "p56-items": ("5", ["--items", "--level-at-s", "59"], 6900, job_items),
    "p55-journey": ("5", [], 3600, job_journey_read),
    "p54-names": ("5", ["--kill-at-s", "31", "--struck-at", "36,0", "--throw-spans", "26,29"], 4200, job_names_true),
    "p54-journey": ("5", [], 3300, job_journey),
    "p53-places": ("5", ["--talk-spans", "50,54", "--talk-lines", "--talk-who", "0", "--voice", "--block-at-s", "32"], 4500,
                   job_places),
    "p53-holds": ("5", ["--throw-spans", "13,16,21,23,47,49", "--struck-at", "26,0,31,2,36,0"], 4200, job_holds),
    "p52-names": ("5", ["--talk-spans", "16,21", "--talk-lines", "--talk-who", "0", "--voice", "--menu-spans", "21,27,35,37,45,47"],
                  4800, job_names_again),
    "p52-fight": ("5", ["--slot-spans", "15,26,1,20,26,0", "--struck-at", "31,0,36,2,45,0", "--bar-span", "41,48,0"], 4200,
                  job_fight),
    "p51-names": ("5", ["--talk-spans", "36,41", "--talk-lines", "--talk-who", "0", "--voice", "--menu-spans", "41,47,51,57"],
                  5100, job_names),
    # (The slot is filled again three seconds and more after the press before: a change within two of a press still counts
    # for that press's step, jobcheck.hpp's kJobLateMs.)
    "p51-character": ("5", ["--level-at-s", "17", "--strip-spans", "26,64,1"], 6000, job_character),
    "p51-great": ("5", ["--bar-span", "41,48,0", "--kill-at-s", "26", "--live-at-s", "32"], 4200, job_great_again),
    "p50-tables": ("6", ["--talk-spans", "18,30", "--talk-lines", "--talk-who", "0", "--voice"], 3300, job_tables),
    "p50-place": ("5", ["--talk-spans", "46,52", "--talk-lines", "--talk-who", "0", "--voice",
                        "--families", "1,52,61,4,66,76", "--menu-spans", "52,61,66,76"], 6300, job_place),
    # (A hit in the step that strikes, and what it took given back in the next: each finds a change of the player's parts.)
    "p50-great": ("5", ["--bar-span", "31,38,0", "--wide-hud", "1100", "--hit-at-s", "12", "--heal-at-s", "17"], 3900,
                  job_great),
    "p50-settings": ("5", ["--families", "4,10,16", "--menu-spans", "10,16", "--menu-kinds", "32784"], 5400,
                     job_settings),
}
for number, job in enumerate(READ_JOBS, 1):
    pace, happen, close_at, more = JOB_CASES[job]
    case("launcher-eldennet-read-job%d" % number,
         LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}"] +
         start_file_line(job, "eldennet-launcher.exe") + ["--read-pace-s", pace] + PACE_MS +
         game(*JOB_GAME, *happen, "--close-window-at", str(close_at), frames=close_at + 120),
         program="{launcher}", needs=EN_PICTURE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=300, cwd="{case}",
         prepare=install_eldennet(None, probe=True, gal_change=read_foes_gal, then=with_job_file(job)),
         check=check_read_job(job, more),
         what="the package's job %d (%s), by its start file's own line: %s" % (
             number, job, " ".join(more.__doc__.split())))


# A job of the harness's own: every kind of `expect`, answered yes and no, over an object that holds the planted name.
OWN_JOB = """schema = 1
id = "own-again"
what = "the harness's own"

[seek]
tables = true
names = [20, 7]
sheets = [4, 7]

[[watch]]
object = "menus"
span = 0x40

[[watch]]
object = "sheet"
span = 0x4000

[[step]]
do = "Load the character"
detail = "When you stand in the world, press Pause."
button = "I am in the world"

[[step]]
do = "Open the menu"
detail = "With the menu open, press Pause."
button = "It is open"
expect = ["looks", "changed:1"]

[[step]]
do = "Close it and meet a foe"
detail = "Press Pause."
button = "Its bar shows"
expect = ["changed:1", "bar"]

[[step]]
do = "Talk to someone"
detail = "Press Pause after a line."
button = "I heard a line"
expect = ["line"]

[[step]]
do = "Meet no one"
detail = "Press Pause."
button = "No one is here"
expect = ["looks", "bar"]

[[step]]
do = "Leave the menu closed"
detail = "Press Pause."
button = "It is still closed"
expect = ["changed:1"]

[[step]]
do = "Say nothing"
detail = "Press Pause."
button = "All is quiet"
expect = ["line"]

[end]
title = "The harness's own end"
detail = "Close the game."
"""
# The marks come five seconds apart, the first some three seconds after the world begins: so the menu opens in the second
# span (at 5 s) and closes in the third (at 11 s), the bar names someone in the third and the fourth (10 to 17 s), and
# the only talk is in the fourth (14 to 17 s). What the fifth to the seventh ask for never comes.
OWN_GATHERED = [1, 1, 1, 1, 2, 2, 2]
OWN_CHANGED = OWN_JOB.replace("Press Pause after a line.", "Press Pause after a line or two.")
OWN_BROKEN = OWN_JOB.replace('span = 0x40\n', 'span = 0x40\naddress = 0x1000\n', 1)


def sha_of(text):
    return hashlib.sha256(text.encode()).hexdigest()


def put_job(paths, text):
    paths["jobfile"] = os.path.join(paths["case"], "job-file.toml")
    with open(paths["jobfile"], "wb") as f:
        f.write(text.encode())


def own_job_args(text, word=True, frames=3300, more=()):
    return (LBASE + ["--no-steam-check", "--game", "{game}", "--dll", "{eldennetdll}", "--read", "--read-job", "{jobfile}",
                     "--read-job-sha256", sha_of(text)] + (["--allow-sheet"] if word else []) +
            ["--read-pace-s", "5"] + PACE_MS +
            game(*JOB_GAME, "--talk-spans", "14,17", "--talk-lines", "--talk-who", "0", "--voice", "--menu-spans", "5,11",
                 "--bar-span", "10,17,1", *more,
                 "--close-window-at", str(frames), frames=frames + 120))


def job_home(paths):
    return os.path.join(paths["appdata"], "EldenNet", "probe", "job-own-again")


def files_under(folder):
    """Every file below a folder, by its place there, with its SHA-256."""
    out = {}
    for at, _, names in os.walk(folder):
        for name in names:
            path = os.path.join(at, name)
            with open(path, "rb") as f:
                out[os.path.relpath(path, folder).replace(os.sep, "/")] = hashlib.sha256(f.read()).hexdigest()
    return out


def between_own_runs(paths, n):
    paths["kept_%d" % n] = files_under(job_home(paths))
    if n == 2:
        put_job(paths, OWN_CHANGED)


def check_store_reads(folder):
    """EldenNet's own reader on the two stores (package 52), through the build's table alone: both proved, and each kind
    near looked up by its row's number of a name; a bar's number is in none of the tables that the layout names."""
    failures = []
    with open(os.path.join(folder, "lodestar-found.json")) as f:
        r = json.load(f).get("store_reads") or {}
    need(r.get("store_proofs") == [2, 0, 0, 2, 0, 0] and r.get("store_ticks", 0) >= 2 and r.get("store_names_more") == 0,
         "the stores' proofs: %s" % {k: v for k, v in r.items() if k != "store_names"}, failures)
    lengths = {1100: 10, 1101: 12, 1102: 11}  # world.cpp's three invented names
    names = rows_by(r.get("store_names") or [], 7)
    near, bars = [n for n in names if n[0] == 1], [n for n in names if n[0] == 2]
    actors = [n for n in near if 81100 <= n[1] <= 81600]
    need(actors and all(n[2:6] == [5, 1100 + (n[1] - 81000) // 100 % 3, 7, lengths.get(n[3])] for n in actors),
         "the kinds near, by the reader: %s" % near, failures)
    need(all(n[2] == 4 and n[4:6] == [0, 0] for n in bars), "the bars, by the reader: %s" % bars, failures)
    return failures


def check_names_search(folder):
    """The names' search (Engine's K336) on the fake game's tables: the field of the kinds' rows that holds their name's
    number, each kind near by it, and the bar by its own number; each with its table and its string's length."""
    failures = []
    with open(os.path.join(folder, "lodestar-found.json")) as f:
        t = json.load(f).get("tables") or {}
    n = t.get("names_search") or {}
    # The bar's number is looked for in every table of the store besides. (The store leads to a list of one, whose entry
    # is the list of tables: the row's third number is the outer entry, its fourth the inner one, counted from one.)
    need([r[2:4] for r in rows_by(t.get("text_lookups") or [], 6) if r[0] == 9101] == [[0, 21]], "the bar among all tables",
         failures)
    tables = rows_by(n.get("name_tables") or [], 6)
    need(tables == [[20, 1, 192, 192 - 29, 7000, 9163], [7, 1, 4, 3, 1100, 1103]], "the tables of names: %s" % tables, failures)
    sheets = rows_by(n.get("name_sheets") or [], 6)
    # The kinds' sheet by its entry's place in the store: the list's 0x20, and six steps of 0x30.
    need(len(sheets) == 1 and sheets[0][1:5] == [0x20 + 6 * 0x30, 24, 16, 24] and sheets[0][5] >= 1,
         "the sheet of kinds: %s" % sheets, failures)
    fields = rows_by(n.get("name_fields") or [], 9)
    need(len(fields) == 1 and fields[0][:6] == [0, 0, 0, 21, 3, 0] and 16 <= fields[0][6] <= 21 and
         fields[0][7:] == [0, 1] and n.get("name_fields_by") == [0, 0, 0, 15, 0, 0, 1, 6] and
         [n.get(k) for k in ("name_verdict", "name_sheet", "name_at")] == [1, 0, 0], "the name's field: %s" % n, failures)
    lengths = {1100: 10, 1101: 12, 1102: 11}  # world.cpp's three invented names
    answers = rows_by(n.get("name_answers") or [], 8)
    near, bars = [a for a in answers if a[0] == 1], [a for a in answers if a[0] == 2]
    need(near and all(a[2:4] == [0, 0] and a[4] == 1100 + (a[1] - 81000) // 100 % 3 and
                      a[5:] == [1, lengths[a[4]], 0] for a in near), "the kinds near: %s" % near, failures)
    need(len(bars) == 1 and 81100 <= bars[0][1] <= 81600 and bars[0][4] == 9101 and bars[0][5] == 0 and bars[0][7] == 0 and
         bars[0][6] == len("Invented phrase and more"), "the bar: %s" % bars, failures)
    need(n.get("name_bars_wanted") == 1 and n.get("names_left") == 0, "the search was not done: %s" % n, failures)
    return failures


def check_sheets_search(folder):
    """The sheets' search (Engine's K439) on the fake game's resting places and lines (world.cpp): the fields that hold
    texts' numbers and flags', the rows near the player at each press by the fields that tell where they stand, and the
    line spoken by its row."""
    failures = []
    with open(os.path.join(folder, "lodestar-found.json")) as f:
        t = (json.load(f).get("tables") or {}).get("sheets_search") or {}
    need(rows_by(t.get("sheet_rows") or [], 5) == [[4, 64, 0x30, 64, 2], [7, 700, 0x10, 700, 1]] and t.get("sheets_left") == 0,
         "the sheets: %s left %s" % (t.get("sheet_rows"), t.get("sheets_left")), failures)
    fields = [r[:5] + r[6:8] for r in rows_by(t.get("sheet_fields") or [], 12)]
    need([0, 0x08, 0, 64, 0, 12, 64] in fields and [1, 0x04, 0, 700, 0, 20, 700] in fields, "the texts' fields: %s" % fields,
         failures)
    flags = [r[:5] for r in rows_by(t.get("sheet_flags") or [], 6)]
    need([0, 0x00, 1, 63, 0] in flags, "the flags' fields: %s" % flags, failures)
    came = rows_by(t.get("sheet_arrivals") or [], 5)
    need([r[:2] for r in came] == [[p, 0x0A1B0000] for p in range(1, 8)], "the presses: %s" % came, failures)
    places = rows_by(t.get("sheet_places") or [], 8)
    for press, _, x, y, z in came:
        near = [r for r in places if r[0] == press]
        # The rows stand fifteen metres apart along x, from nothing, at the player's height and 200 metres in. (Halfway
        # between two of them either may be told.)
        far = {row: math.dist((x, y, z), (150 * (row - 1), 120, 2000)) for row in range(1, 65)}
        least = min(far.values())
        need(near and near[0][1:5] == [0, 0x10, 1, 0x14] and far.get(near[0][5], 1e9) <= least + 1 and
             abs(near[0][6] - least) <= 1 and near[0][7] >= len(near) and
             all(a[6] <= b[6] for a, b in zip(near, near[1:])), "the nearest at press %d: %s (at %.1f)" % (
                 press, near[:2], least), failures)
    answers = rows_by(t.get("sheet_answers") or [], 8)
    need(any(a[:7] == [1, 7001, 1, 7001, 0, 0x04, 20] for a in answers), "the line's row: %s" % [a for a in answers if a[0] == 1],
         failures)
    lit = rows_by(t.get("sheet_lit") or [], 5)
    need(lit and all(r[4] == (1 if r[2] == 6 else 0) for r in lit if r[1] == 0 and r[3] == 0), "the flags of the rows near: %s" %
         lit[:12], failures)
    return failures


# A job of items (package 56): the numbers worn and those of the sheet's list of goods, each looked up twice.
OWN_ITEMS = """schema = 1
id = "own-again"
what = "the harness's items"

[seek]
tables = true

[seek.items]
goods = [14, 15]
weapons = [16]
armour = [17]
talismans = [18]
list = { off = 0xB14, step = 24, len = 8 }

[[step]]
do = "Load the character"
detail = "When you stand in the world, press Pause."
button = "I am in the world"

[[step]]
do = "Open the equipment"
detail = "With the page open, press Pause."
button = "It is open"

[[step]]
do = "Open the goods"
detail = "With the page open, press Pause."
button = "They show"
"""


def check_own_items(result):
    """The gear by the layout's places, with the slot in use, at the start and at each press; the list's goods, one of no
    table among them, whole at the start and then the one that changes, and one of another kind that is counted alone; each number's name by EldenNet's reader and by the walker,
    which share no code: the same table and the same length, or none by both; the weapon's level no part of its name's
    number; and no text and no name of the character's in any file."""
    folder = job_home(result.paths)
    failures = check_job_run(result, folder, OWN_ITEMS, [1, 1, 1])
    failures += any_line(result, "ELDENNET", "read", stage="job", read=1, why="none", marks=3, watches=0, sheet=1)
    with open(os.path.join(folder, "lodestar-found.json")) as f:
        d = json.load(f)
    r, t = d.get("store_reads") or {}, d.get("tables") or {}
    need(r.get("store_proofs") == [2, 0, 0, 2, 0, 0], "the stores' proofs: %s" % r.get("store_proofs"), failures)
    worn = [[1, 1, 1, 2200000], [0, 1, 1, 1100003]] + [[2 + i, 2, 0, n] for i, n in enumerate(
        (3300000, 3301000, 3302000, 3303000))]
    gear = rows_by(r.get("store_gear") or [], 5)
    presses = sorted({g[0] for g in gear})
    need(presses == [0, 1, 2, 3] and all([g[1:] for g in gear if g[0] == p] == worn for p in presses),
         "the gear: %s" % gear, failures)
    goods = rows_by(r.get("store_goods") or [], 5)
    need([g[1:] for g in goods if g[0] == 0] == [[0, 4, 1003, 5], [1, 4, 2001, 1], [3, 4, 1008, 2], [6, 4, 8000, 9],
                                                 [7, 4, 2004, 1]] and
         [g[1:] for g in goods if g[0]] == [[0, 4, 1003, 6]] and r.get("store_goods_entries") == [6, 5, 7],
         "the goods: %s, entries %s" % (goods, r.get("store_goods_entries")), failures)
    # Kind, the name's number: the table and the length, as world.cpp's invented phrases have them (none: an id that
    # seven divides, and one of no table).
    length = lambda n: len("Invented phrase") + n % 5 * len(" and more")
    want = {(1, 1100000): 16, (1, 2200000): 16, (0, 1003): 15, (0, 2001): 14, (0, 1008): None, (0, 8000): None,
            (0, 2004): 15}
    want.update({(2, n): 17 for n in (3300000, 3301000, 3302000, 3303000)})
    reader = {(n[1], n[3]): (n[2], n[4], n[5]) for n in rows_by(r.get("store_names") or [], 7) if n[0] == 3}
    walker = {(n[0], n[1]): (n[2], n[3]) for n in rows_by(t.get("item_lookups") or [], 5)}
    need(reader == {k: (5, at, length(k[1])) if at else (4, 0, 0) for k, at in want.items()},
         "the names by the reader: %s" % reader, failures)
    need(set(walker) == set(want) and all(walker[k] == (at, length(k[1])) if at else walker[k][0] == 0xFFFFFFFF
                                          for k, at in want.items()) and t.get("items_wanted") == len(want) and
         walker.get((0, 1008)) == (0xFFFFFFFF, 0xFFFE), "the names by the walker: %s" % walker, failures)
    for name in sorted(os.listdir(folder)):
        path = os.path.join(folder, name)
        if os.path.isfile(path):
            data = open(path, "rb").read()
            need(b"Invented phrase" not in data and "Invented phrase".encode("utf-16-le") not in data,
                 "a name's text in %s" % name, failures)
    return failures


def check_own_again(result):
    """One id, one file (K315, c; K326): a second run of the same file goes into again-1 and leaves the first run's
    files as they were; the runs' list names both, with the hashes their files have; and another file under the same
    id is refused before anything starts, with nothing of the folder changed."""
    first, second, third = result.runs
    failures = []
    home, kept, after = job_home(result.paths), result.paths["kept_1"], result.paths["kept_2"]
    for run, again, folder in ((first, 0, home), (second, 1, os.path.join(home, "again-1"))):
        failures += any_line(run, "LAUNCHER", "job", folder=1, id="own-again", again=again)
        failures += any_line(run, "ELDENNET", "read", stage="job", read=1, why="none", again=again, marks=7, watches=2,
                             sheet=1, sha=sha_of(OWN_JOB)[:8])
        failures += any_line(run, "LAUNCHER", "read", job_summary=1)
        failures += ["run %d: %s" % (again, f) for f in check_job_run(run, folder, OWN_JOB, OWN_GATHERED)]
        failures += ["run %d: %s" % (again, f) for f in check_names_search(folder) + check_store_reads(folder) +
                     check_sheets_search(folder)]
    changed = {n for n in kept if n != "job-runs.json" and after.get(n) != kept[n]}
    need(kept and not changed and all(n in kept or n.startswith("again-1/") for n in after),
         "the first run's files after the second: changed %s, new %s" % (
             sorted(changed), sorted(n for n in after if n not in kept and not n.startswith("again-1/"))), failures)
    with open(os.path.join(home, "job-runs.json")) as f:
        listed = json.load(f)
    need(listed["job"] == "own-again" and listed["job_file_sha256"] == sha_of(OWN_JOB) and
         [r["folder"] for r in listed["runs"]] == ["job-own-again", "job-own-again/again-1"] and
         all(after.get(("again-1/" if r["folder"].endswith("again-1") else "") + x["name"]) == x["sha256"]
             for r in listed["runs"] for x in r["files"]) and all(len(r["files"]) == 7 for r in listed["runs"]),
         "the runs' list: %s" % listed, failures)
    # And how each run ended (Engine's K478): the game's exit code, and the last line of EldenNet's own log.
    need(all(r["exit_code"] == "0x00000000" and r["end"] == "clean" and r.get("after_leaving_ms", -1) >= 0 and
             r["last_line"].startswith("ELDENNET read stage=left ") for r in listed["runs"]),
         "how the runs ended: %s" % [{k: v for k, v in r.items() if k != "files"} for r in listed["runs"]], failures)
    failures += any_line(third, "LAUNCHER", "job", folder=0)
    need(not third.events("LAUNCHER", "job") or not any(e.get("folder") == "1" for e in third.events("LAUNCHER", "job")),
         "the changed file was given a folder", failures)
    need(not third.events("FAKEGAME", "init") and files_under(home) == after, "the refused file changed something",
         failures)
    return failures


def refused_between(paths, n):
    put_job(paths, (OWN_JOB, OWN_JOB, OWN_BROKEN, OWN_BROKEN)[n])


def check_own_refused(result):
    """A file that is not the one named, one that asks for the character's sheet without the word, and one that breaks a
    rule: each refused with its reason before anything starts, no folder made; and --check-job says the same."""
    failures = []
    reasons = (r"not the one this package was made with", r"allow-sheet|owner's word", r"address", r"address")
    for n, (run, reason) in enumerate(zip(result.runs, reasons), 1):
        problems = [l for l in run.lines if l.startswith("LAUNCHER job ok=0")]
        need(problems and re.search(reason, " ".join(problems)), "session %d's reason: %s" % (n, problems), failures)
        need(not run.events("FAKEGAME", "init"), "session %d started the game" % n, failures)
    need(not os.path.exists(job_home(result.paths)), "a refused file made a folder", failures)
    # What a tester sends back of a job that never had a folder (O228): the launcher's log, with its reason.
    last = os.path.join(os.path.dirname(job_home(result.paths)), "launcher-last.log")
    text = open(last, encoding="utf-8").read() if os.path.exists(last) else ""
    need("LAUNCHER job ok=0" in text and "LAUNCHER finish exit=" in text and ":\\" not in text,
         "launcher-last.log: %s" % (text[-300:] or "none"), failures)
    return failures


def spoil_the_copy(paths, during):
    """Changes the job's copy in the run's folder as soon as the launcher has written it, before the DLL reads it."""
    path = os.path.join(job_home(paths), "job.toml")
    for _ in range(20000):
        if os.path.exists(path) and os.path.getsize(path) == len(OWN_JOB):
            with open(path, "ab") as f:
                f.write(b"\n")
            during["spoilt"] = True
            return
        time.sleep(0.002)


def check_own_spoilt(result):
    """The job's copy changed after the launcher checked it, by one empty line: the DLL holds it to the launcher's sum,
    says so, and reads nothing of the game; no report, no tape, no picture of a step."""
    failures = [] if result.during.get("spoilt") else ["the copy was not changed: the case shows nothing"]
    failures += any_line(result, "ELDENNET", "read", stage="job", read=0, why="sum")
    failures += any_line(result, "ELDENNET", "read", stage="stopped", why="job")
    need(not [e for e in result.events("ELDENNET", "read") if e.get("stage") not in ("job", "stopped", "plan", "gathered")],
         "stages after a refused copy: %s" % [e.get("stage") for e in result.events("ELDENNET", "read")][:12], failures)
    left = set(files_under(job_home(result.paths)))
    need(not {"lodestar-found.json", "lodestar-tape.bin", "lodestar-table.toml"} & left, "files: %s" % sorted(left), failures)
    return failures


# The panel's rows are the wait at the title, the file's steps and its end: the file's step n is the panel's n + 1. A note
# as the menu opens (row 3); the answer to the first question, which comes as row 7 begins (row 6 was not gathered); and a
# box opened at row 8 and dropped. Rows 7 and 8 are asked about and not answered.
NOTE_WORDS = ("By the gate, nothing strange.", "Nobody came  near me.")
NOTE_HOOK = "3=%s|?=%s|8=" % NOTE_WORDS


def check_own_notes(result):
    """The tester's notes (the owner's request): a box opened while the job runs, its words kept in the run's folder with
    the time, the step and the question they answer, and in no other file, log or line of the console; a question for
    each step that was not gathered; the runs' list with the file's own hash; the round itself as without them."""
    folder, failures = job_home(result.paths), []
    failures += check_job_run(result, folder, OWN_JOB, OWN_GATHERED)
    failures += any_line(result, "LAUNCHER", "notes", on=1)
    said = result.events("LAUNCHER", "note")
    opened, kept = [e for e in said if e.get("open") == "1"], [e for e in said if e.get("kept") == "1"]
    need([(e["step"], e["about"]) for e in opened] == [("3", "0"), ("7", "6"), ("8", "0")], "the boxes: %s" % opened, failures)
    need([(e["n"], e["step"], e["about"], e["wrote"]) for e in kept] == [("1", "3", "0", "1"), ("2", "7", "6", "1")],
         "the notes kept: %s" % kept, failures)
    failures += any_line(result, "LAUNCHER", "note", kept=0, step=8)
    failures += any_line(result, "LAUNCHER", "notes", kept=2, unanswered=2, wrote=1)
    path = os.path.join(folder, "notes.txt")
    if not os.path.exists(path):
        return failures + ["no notes.txt: %s" % sorted(os.listdir(folder))]
    with open(path, encoding="utf-8", newline="") as f:
        text = f.read()
    got = re.findall(r"\r\n(\d+)\. ms=(\d+) step=(\d+) about=(\d+) picture=([01])\r\n([^\r\n]+)\r\n", text)
    need([(g[0], g[2], g[3], g[5]) for g in got] == [("1", "3", "0", NOTE_WORDS[0]),
                                                    ("2", "7", "6", " ".join(NOTE_WORDS[1].split()))] and
         text.endswith("Not gathered, and no note about it: step 7, 8.\r\n"), "notes.txt: %r" % text, failures)
    shots = os.listdir(os.path.join(folder, "shots"))
    need(all(("shot-%09d-note.jpg" % int(g[1]) in shots) == (g[4] == "1") for g in got),
         "the notes' pictures: %s of %s" % ([g[1:5] for g in got], sorted(n for n in shots if "note" in n)), failures)
    # The words are nowhere else: not on the console, in a log, in the report, the tape or the runs' list.
    probe = os.path.dirname(folder)
    for at, _, names in os.walk(os.path.join(result.paths["appdata"], "EldenNet")):
        for name in names:
            other = os.path.join(at, name)
            if other == path:
                continue
            with open(other, "rb") as f:
                data = f.read()
            for words in ("By the gate", "Nobody came"):
                need(words.encode() not in data and words.encode("utf-16-le") not in data,
                     "a note's words in %s" % os.path.relpath(other, probe), failures)
    need(not [l for l in result.lines if "By the gate" in l or "Nobody came" in l], "a note's words on the console", failures)
    with open(os.path.join(folder, "job-runs.json")) as f:
        run = json.load(f)["runs"][0]
    named = {x["name"]: x["sha256"] for x in run["files"]}
    need(named.get("notes.txt") == files_under(folder)["notes.txt"] and run["others"] == 0, "the runs' list: %s" % run, failures)
    failures += check_lines(("LAUNCHER", "end", {"kind": "clean"}))(result)
    print("    notes: %d kept, pictured %s" % (len(got), [g[4] for g in got]))
    return failures


def with_own_job(text):
    def then(paths):
        job_leads(paths)
        put_job(paths, text)
    return then


# A job file of the harness's own for EldenNet's own reader: fields read through the build's table, the ids of two tables
# of text, and what stands behind the player's parts. Its gal/ names neither the text's store nor the HUD's object nor
# the params' store to the round (read_unnamed_gal): as in package 50, the round's naming does not reach them, and the
# table must.
OWN_FIELDS = """schema = 1
id = "own-fields"
what = "the harness's own, by the table"

[seek]
tables = true
names = [20]
ranges = [20, 7, 5]
small = ["menus", "hud"]
fields = ["menus.open_kinds", "boss_bar.handle[0]", "boss_bar.name_id[0]", "hud.hud_state", "menus.screen_state",
          "character.handle", "character.last_hit_by", "player_data.level", "item_id.id[1]", "player_slot.chr[0]",
          "view.fov", "save_data.boss_fight", "talk_record.speaker", "popup.talk_id", "hud_leads.hud_state",
          "save_data.play_time"]

[[watch]]
object = "parts"
span = 0x40
part = 1
behind = true

[[watch]]
object = "parts"
span = 0x40
behind = true

[[watch]]
object = "player"
span = 0x80
behind = true

[[step]]
do = "Load the character"
detail = "When you stand in the world, press Pause."
button = "I am in the world"

[[step]]
do = "Open the menu"
detail = "With the menu open, press Pause."
button = "It is open"
expect = ["looks", "field:1"]

[[step]]
do = "Close it and meet a foe"
detail = "Press Pause."
button = "Its bar shows"
expect = ["field:2", "field:3", "bar"]

[[step]]
do = "Talk to someone"
detail = "Press Pause after a line."
button = "I heard a line"
expect = ["field:13"]

[[step]]
do = "Meet no one"
detail = "Press Pause."
button = "No one is here"
expect = ["field:8"]
"""
OWN_FIELDS_GATHERED = [1, 1, 1, 1, 2]
UNNAMED = ("gauge_board", "table_vault", "phrase_book")


def read_unnamed_gal(gal):
    """The foes watch's gal/, with no lead for three of the statics: the round cannot name them, and has them from the
    build's table alone."""
    read_foes_gal(gal)
    path = os.path.join(gal, "leads.toml")
    with open(path) as f:
        text = f.read()
    for label in UNNAMED:
        label = READ_LABELS.get(label, label)
        cut = re.sub(r"(?m)^%s = .*\n" % label, "", text)
        assert cut != text, "the leads' %s line was not found" % label
        text = cut
    with open(path, "w") as f:
        f.write(text)


def check_own_fields(result):
    """A job's fields through the build's table: each placed, read twenty times a second and told as a number, or by whom
    it names, with each step's answer from their changes; the main player's handle told only as his; and the three
    statics that the round cannot name (package 50's fault) taken from the table, at the title."""
    failures = check_job_run(result, os.path.join(result.paths["appdata"], "EldenNet", "probe", "job-own-fields"),
                             OWN_FIELDS, OWN_FIELDS_GATHERED)
    asked = tomllib.loads(OWN_FIELDS)["seek"]["fields"]
    failures += any_line(result, "ELDENNET", "read", stage="tables", text=1, params=1, names=1, ranges=3, marks=0)
    failures += any_line(result, "ELDENNET", "read", stage="small", objects=2, marks=0)
    failures += any_line(result, "ELDENNET", "read", stage="job_fields", fields=len(asked), placed=len(asked))
    with open(os.path.join(result.paths["appdata"], "EldenNet", "probe", "job-own-fields", "lodestar-found.json")) as f:
        d = json.load(f)
    named = {c["label"] for c in d["lead_classes"]} | \
        {m["label"] for m in d["instances"]["managers"] if m["status"] != "missing"}
    need("menus" in named and not named & {"hud", "param_store", "messages"},
         "the round named what the case hides, or not the rest: %s" % sorted(named), failures)
    small = d.get("small_watch") or {}
    need({r[0] for r in rows_by(small.get("small_words") or [], 6)} == {0, 1}, "the small watch's objects", failures)
    # The ids of the tables named: the group store's one (entry 20) and the names' (7); entry 5's own.
    ranges = rows_by((d.get("tables") or {}).get("text_ranges") or [], 3)
    need({r[0] for r in ranges} >= {20, 7} and all(a <= b for _, a, b in ranges) and
         [r for r in ranges if r[0] == 7] and min(r[1] for r in ranges if r[0] == 7) == 1100, "the ranges: %s" % ranges[:8],
         failures)
    f = d.get("layout_reads") or {}
    rows = rows_by(f.get("layout_rows") or [], 9)
    stands = rows_by(f.get("layout_stands") or [], 9)
    need(len(rows) == len(asked), "the rows: %d of %d" % (len(rows), len(asked)), failures)
    if len(rows) != len(asked):
        return failures
    looks = f.get("layout_looks", 0)
    need(looks >= 200 and all(r[3] >= looks * 0.6 or n in ("popup.talk_id", "talk_record.speaker") for r, n in zip(rows, asked))
         and all(r[5] == 0 and r[6] == 0 for r in rows), "the looks: %s of %s" % (
             {n: r[3:7] for n, r in zip(asked, rows)}, looks), failures)
    told = {n: [(s[5], s[6], s[7] | s[8] << 32) for s in stands if s[0] == i] for i, n in enumerate(asked)}
    values = {n: {v[2] for v in vs if v[0] == 3} for n, vs in told.items()}
    kinds = {n: {v[1] for v in vs if v[0] == 3} for n, vs in told.items()}
    need(9101 in values["boss_bar.name_id[0]"] and len(values["menus.open_kinds"]) >= 2 and
         len(values["player_data.level"]) == 1 and len(values["item_id.id[1]"]) == 1, "the numbers: %s" % {
             n: sorted(v)[:6] for n, v in values.items()}, failures)
    need(kinds["character.handle"] == {3} and kinds["player_slot.chr[0]"] == {1} and kinds["view.fov"] == {6} and
         kinds["boss_bar.handle[0]"] == {2, 4} and any(81000 <= v[2] <= 81700 for v in told["boss_bar.handle[0]"] if v[1] == 4),
         "whom the handles name: %s" % {n: k for n, k in kinds.items()}, failures)
    # A field that changes at every look fills its share of the list, and the report is written all the same.
    need(len(told["save_data.play_time"]) >= looks // 2, "the play time's stands: %d in %d looks" % (
        len(told["save_data.play_time"]), looks), failures)
    tape = d.get("tape") or {}
    need(tape.get("tape_targets", 0) >= 45, "what stands behind the parts: %s targets" % tape.get("tape_targets"), failures)
    print("    fields: %d looks, %s us each on the average, %s at most; %d stands; tape's targets %s" % (
        looks, (f.get("layout_us", 0) // max(looks, 1)), f.get("layout_us_most"), len(stands), tape.get("tape_targets")))
    return failures


case("launcher-eldennet-read-own-fields", own_job_args(OWN_FIELDS, frames=2700),
     program="{launcher}", needs=EN_PICTURE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=200,
     prepare=install_eldennet(None, probe=True, gal_change=read_unnamed_gal, then=with_own_job(OWN_FIELDS)),
     check=check_own_fields,
     what="a job file that names fields: " + " ".join(check_own_fields.__doc__.split()))
case("launcher-eldennet-read-own-items", own_job_args(OWN_ITEMS, frames=2700, more=["--items"]),
     program="{launcher}", needs=EN_PICTURE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=200,
     prepare=install_eldennet(None, probe=True, gal_change=read_foes_gal, then=with_own_job(OWN_ITEMS)),
     check=check_own_items,
     what="a job of items: " + " ".join(check_own_items.__doc__.split()))
case("launcher-eldennet-read-own-again", own_job_args(OWN_JOB), exit=3, again=[own_job_args(OWN_JOB), own_job_args(OWN_CHANGED)],
     between=between_own_runs, program="{launcher}", needs=EN_PICTURE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=300,
     prepare=install_eldennet(None, probe=True, gal_change=read_foes_gal, then=with_own_job(OWN_JOB)),
     check=check_own_again,
     what="a job file run twice and then changed under its own id: " + " ".join(check_own_again.__doc__.split()))
case("launcher-eldennet-read-own-notes", own_job_args(OWN_JOB), program="{launcher}", needs=EN_PICTURE_NEEDS,
     toolchains=("clang-cl",), env=dict(EN_ENV, ELDENNET_TEST_NOTE=NOTE_HOOK), timeout=200,
     prepare=install_eldennet(None, probe=True, gal_change=read_foes_gal, then=with_own_job(OWN_JOB)), check=check_own_notes,
     what="a job with notes: " + " ".join(check_own_notes.__doc__.split()))
case("launcher-eldennet-read-own-refused", own_job_args(OWN_CHANGED), exit=2, first_exit=2,
     again=[own_job_args(OWN_JOB, word=False), own_job_args(OWN_BROKEN), LBASE + ["--check-job", "{jobfile}", "--allow-sheet"]],
     between=refused_between, program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV,
     prepare=install_eldennet(None, probe=True, gal_change=read_foes_gal, then=with_own_job(OWN_JOB)),
     check=check_own_refused,
     what="job files refused by the launcher: " + " ".join(check_own_refused.__doc__.split()))
case("launcher-eldennet-read-own-spoilt", own_job_args(OWN_JOB, frames=1500), exit=None, during=spoil_the_copy,
     program="{launcher}", needs=EN_PROBE_NEEDS, toolchains=("clang-cl",), env=EN_ENV, timeout=120,
     prepare=install_eldennet(None, probe=True, gal_change=read_foes_gal, then=with_own_job(OWN_JOB)),
     check=check_own_spoilt,
     what="a job file refused by the DLL: " + " ".join(check_own_spoilt.__doc__.split()))


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = parser.add_subparsers(dest="command", required=True)
    for name in ("list", "setup", "run"):
        p = sub.add_parser(name)
        p.add_argument("--toolchain", choices=("clang-cl", "mingw"), default="clang-cl")
        p.add_argument("--native", action="store_true", help="run on Windows itself, with no Wine")
        p.add_argument("--wine")
        p.add_argument("--xvfb-run")
        p.add_argument("--prefix")
        p.add_argument("--have", default="", help="names given with --set, comma-separated (for list)")
        if name == "run":
            p.add_argument("--set", action="append", default=[], metavar="NAME=PATH")
            p.add_argument("case")
            p.add_argument("--exe", required=True)
            p.add_argument("--vehprobe", required=True)
            p.add_argument("--work", required=True)
            p.add_argument("--verbose", action="store_true")
    args = parser.parse_args()
    if args.command == "list":
        have = set(filter(None, args.have.split(",")))
        for c in CASES:
            if args.toolchain in c.toolchains and set(c.needs) <= have:
                print(c.name)
        return 0
    if not args.native and not (args.wine and args.xvfb_run and args.prefix):
        parser.error("--wine, --xvfb-run and --prefix are needed unless --native")
    return cmd_setup(args) if args.command == "setup" else cmd_run(args)


if __name__ == "__main__":
    sys.exit(main())
