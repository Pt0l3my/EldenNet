#!/usr/bin/env python3
"""A long play, simulated (DESIGN §1.3's C1, before any hour in game): what must not grow with the hours played.

Two playthroughs on the scenario runners' clock, each at a short length and a long one:
- talk: one save with its store, a visit of four lines to the same person every half hour of play, the journal and the
  longer record written after it by a scripted model, then ten minutes near them and nineteen away;
- fights: a camp of five every two minutes, new handles each time, each fight with its blows, deaths and lines.

Every run must end without a failed expectation or a memory job left waiting, the long one's peak memory may pass the
short one's by a few megabytes at most, and its time an hour of play may not have grown. Times are the process's own,
not the wall's. Every line is ours.

usage: long_play_test.py --engine ENGINE --root TREE --work DIR [--talk SHORT,LONG] [--fights SHORT,LONG]   (hours)"""
import argparse
import os
import shutil
import subprocess
import sys

GROWTH_MB = 12      # what the longer run may hold more than the shorter: caches that fill, never a list without an end
SLOWER = 1.6        # and how much slower an hour of it may pass

SAY = ["Evening again. What is new on the road?", "I mean to take the castle on the cliffs.", "What do you sell?",
       "Do you ever tire of this place?", "I found a letter by the lake.", "Who passed here today?",
       "I may be gone some days.", "Keep the fire lit, will you?"]

TALK = """schema = 1
name = "long-talk"
persona = "kale"
overrides = "pilot-overrides"
mock = "long-talk.mock.toml"
store = true
character = "Wren"

[world]
param = 81200
distance_m = 2.5
bearing_deg = 4.0
clock = [19, 0]
subtitles = true
flags = "fresh"

[[world.extra]]
param = 81100
distance_m = 12.0
bearing_deg = 40.0
"""

MOCK = """schema = 1

[[reply]]
text = "Hm. Give me a moment with that. The road is quiet, and I have wares enough."
first_token_ms = 700
chunk_ms = 40

[[reply]]
slot = "memory"
text = [
  '{"summary": "Wren came by the church again, asked for news of the road and what I sell, and went on.",',
  '"keep": [], "keepsakes": [{"id": null, "text": "They mean to take the castle on the cliffs, or so they say.",',
  '"basis": "said", "weight": 0.6, "about": "tarnished", "refs": ["L2"], "check_key": null}],',
  '"told_name": null, "disposition_delta": 0}',
]
first_token_ms = 900
chunk_ms = 20

[[reply]]
slot = "memory"
holds = "You keep a record of how things have turned"
text = '{"towards": [], "aims": [], "learned": [], "self": null, "manner": null}'
first_token_ms = 900
chunk_ms = 20
"""


def step(do, **fields):
    lines = ["", "[[step]]", 'do = "%s"' % do]
    lines += ["%s = %s" % (k, '"%s"' % v if isinstance(v, str) else v) for k, v in fields.items()]
    return "\n".join(lines) + "\n"


def talk(hours):
    out, said = [TALK], 0
    for visit in range(hours * 2):
        # The talk key waits three seconds after the walk up, for a greeting of the game's own (NPC §5.8).
        out += [step("move", distance_m=2.5), step("wait", ms=5000), step("open")]
        for _ in range(4):
            out += [step("say", text="%s (%d)" % (SAY[said % len(SAY)], said)), step("wait", ms=7000)]
            said += 1
        out += [step("esc"), step("wait", ms=1000), step("wait_jobs")]
        if visit % 10 == 9:
            out.append(step("strike"))
        out += [step("wait", ms=600000), step("move", distance_m=60.0), step("wait", ms=1140000)]
    out.append(step("expect", mode="open"))
    return "".join(out), said


FIGHTS = """route long-fights
mode core
seeds 1
step 250
end %d
card godrick_soldier verified
card godrick_soldier scripted=none

at 0     spawn player hp=1000/1000 pos=0,0,45
at 0     place 61001
"""


def fights(hours):
    out, camps = [FIGHTS % (hours * 3600000)], hours * 30
    posts = ["0,0,3", "3,0,1", "-3,0,1", "2,0,-3", "-2,0,-3"]
    for camp in range(camps):
        t = camp * 120000
        names = ["c%ds%d" % (camp, i) for i in range(5)]
        at = lambda ms, what: out.append("at %d %s\n" % (t + ms, what))
        for name, post in zip(names, posts):
            at(0, "spawn %s card=godrick_soldier team=6 pos=%s hp=500/500" % (name, post))
        at(0, "move player to=0,0,12 over=6000")
        at(6000, "hit player -> %s dmg=10" % names[0])
        for i, name in enumerate(names):
            for blow in range(1 + 3 * i):
                at(6500 + 500 * i + 4000 * blow, "hit %s -> player dmg=5" % name)
            at(18000 + 12000 * i, "kill %s by=player" % name)
        at(80000, "move player to=0,0,45 over=6000")
        at(80000, "heal player amount=1000")
        for name in names:
            at(90000, "despawn %s" % name)
    out.append("expect line count 1..%d\n" % (camps * 5))
    return "".join(out), camps


def run(command, cwd):
    """The run's exit code, what it printed, its peak memory in MB and its own time in seconds."""
    # A build with the address sanitizer keeps what was freed for a while, 256 MB of it, which is no growth of ours: a
    # small store there lets the same bar stand for that build too. Any other build doesn't read this.
    small = "quarantine_size_mb=1:thread_local_quarantine_size_kb=16"
    env = dict(os.environ, ASAN_OPTIONS=":".join(filter(None, (os.environ.get("ASAN_OPTIONS"), small))))
    with subprocess.Popen(command, cwd=cwd, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, text=True, env=env) as child:
        said = child.stdout.read()
        _, status, used = os.wait4(child.pid, 0)
        child.returncode = os.waitstatus_to_exitcode(status)
    return child.returncode, said, used.ru_maxrss / 1024, used.ru_utime + used.ru_stime


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--engine", required=True)
    p.add_argument("--root", required=True)
    p.add_argument("--work", required=True)
    p.add_argument("--talk", default="3,30")
    p.add_argument("--fights", default="1,4")
    a = p.parse_args()
    work = os.path.abspath(a.work)
    engine = os.path.abspath(a.engine)
    if os.path.isdir(work):
        shutil.rmtree(work)
    folder = os.path.join(work, "tests", "scenarios", "talk")
    shutil.copytree(os.path.join(a.root, "tests", "scenarios", "talk", "pilot-overrides"),
                    os.path.join(folder, "pilot-overrides"))
    shutil.copytree(os.path.join(a.root, "tests", "fixtures", "flagstates"),
                    os.path.join(work, "tests", "fixtures", "flagstates"))
    with open(os.path.join(folder, "long-talk.mock.toml"), "w", encoding="utf-8") as f:
        f.write(MOCK)

    bad = []
    for kind, lengths, make in (("talk", a.talk, talk), ("fights", a.fights, fights)):
        short, long = (int(n) for n in lengths.split(","))
        runs = []
        for hours in (short, long):
            text, many = make(hours)
            path = os.path.join(folder, "long-%s-%d%s" % (kind, hours, ".toml" if kind == "talk" else ".scn"))
            with open(path, "w", encoding="utf-8") as f:
                f.write(text)
            command = [engine, "eval", path, "--llm", "mock"] if kind == "talk" else [engine, "scn", path]
            code, said, mb, seconds = run(command, work)
            print("%s, %d h of play: exit %d, %d %s, peak %.1f MB, %.1f s" %
                  (kind, hours, code, many, "lines said" if kind == "talk" else "fights", mb, seconds), flush=True)
            if code != 0:
                bad.append("%s, %d h: %s" % (kind, hours, " | ".join(said.splitlines()[-6:])))
            if kind == "talk" and "%d lines, %d replies shown" % (many, many) not in said:
                bad.append("talk, %d h: not every line was answered: %s" % (hours, said.strip()[:300]))
            runs.append((hours, mb, seconds))
        (h0, mb0, s0), (h1, mb1, s1) = runs
        if mb1 - mb0 > GROWTH_MB:
            bad.append("%s: the memory grew by %.1f MB from %d h to %d h of play" % (kind, mb1 - mb0, h0, h1))
        # The start's own time is in both: what the hours between them took, against the longer run's whole.
        if s1 > 2 and s1 / h1 > SLOWER * max(s0, 0.2) / h0:
            bad.append("%s: an hour of play took %.2f s in the longer run, %.2f s in the shorter" %
                       (kind, s1 / h1, s0 / h0))
    for line in bad:
        print("long play: " + line, file=sys.stderr)
    print("long play: " + ("%d problem(s)" % len(bad) if bad else "ok"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
