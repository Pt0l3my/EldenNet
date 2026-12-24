#!/usr/bin/env python3
"""The lines a character's stages open, read as the game reads them (MEM §6.6, §7.8).

usage: stages_as_the_game_test.py --engine ELDENNET_ENGINE --root REPOSITORY

For each character with stages, a state for every stage whose own steps have numbers, with the steps of the stages
before it: early and late in a journey, with none, one or all of the other steps with numbers that the character's
stages and lines name. A step made of others (`when_set`, `when_clear`) is never said in a state: the engine makes it of
those, and a stage that asks for one has the steps it needs. Each state is read twice: saying "not yet" of every step without a number, and saying nothing of
them, which is Unknown, as in the game. A line that opens in the first reading alone is one the game keeps shut there,
and no fixture state need show it. Those known to wait for a number are in WAITING. It fails on any other, and on one
of WAITING that waits no longer, so that the list stays true. (KN16 finds what can never open; this finds what doesn't
open where it should.) After Lore's own script for its review of the steps (B59).
"""
import argparse
import collections
import concurrent.futures
import glob
import os
import re
import subprocess
import sys
import tempfile
import tomllib

# (character, the line's block, its id): the steps it waits for, and where it is shut meanwhile.
WAITING = {
    ("tanith", "self", "draught_given"): "tanith.daughter_forgot and tanith.daughter_dead; shut everywhere (KN16)",
    ("melina", "self", "story"): "melina.plateau_told; shut from the capital to the forge",
    ("ranni", "self", "body"): "ranni.past_told; shut from the shadow's fall",
}

ASKS = re.compile(r"(?:flag|passed)\('([a-z0-9_.]+)'\)")
HOLDS = re.compile(r"(?<!!)(?:flag|passed)\('([a-z0-9_.]+)'\)")  # not under a `!` of its own
WORLD = ("boss.", "story.", "runes.")
EARLY = (["limgrave", "stormhill", "stormveil", "liurnia", "roundtable"],
         ["boss.margit", "story.hub_open", "boss.godrick", "runes.ge1"])


def load(path):
    with open(path, "rb") as f:
        return tomllib.load(f)


def words(when):
    return [when] if isinstance(when, str) else list(when or [])


def states_of(npc, stages, segments, catalogue, numbered, made, late):
    """(name, regions, the steps set) of every state for one character."""
    own = {a for s in segments for w in words(s.get("when")) for a in ASKS.findall(w)}
    own |= {a for a in catalogue if a.split(".")[0] == npc}
    steps = [[n for w in words(s.get("when")) for a in HOLDS.findall(w) for n in made.get(a, [a]) if n in numbered]
             for s in stages]
    staged = {a for s in steps for a in s}
    others = sorted(a for a in own & numbered if a not in staged and not a.startswith(WORLD))
    out, so_far = [], set()
    for i, stage in enumerate(stages):
        so_far |= set(steps[i])
        for when, (regions, world) in (("early", EARLY), ("late", late)):
            with_ = [("none", [])] + [(str(k), [a]) for k, a in enumerate(others)]
            if len(others) > 1:
                with_.append(("all", others))
            for tag, more in with_:
                out.append(("%s_%s_%s" % (stage["id"], when, tag), regions, sorted(set(world) | so_far | set(more))))
    return out


def quoted(names):
    return "[%s]" % ", ".join('"%s"' % n for n in names)


def write_states(folder, states, not_yet):
    os.makedirs(folder)
    for name, regions, steps in states:
        with open(os.path.join(folder, name + ".toml"), "w", encoding="utf-8") as f:
            f.write('schema = 1\nstate = "%s"\njourney = 1\nreached = %s\n[flags]\n' % (name, quoted(regions)))
            f.writelines('"%s" = true\n' % a for a in steps)
            f.writelines('"%s" = false\n' % a for a in not_yet if a not in steps)


def open_lines(engine, content, folder, npc):
    """The open lines of each state, from the engine's own unlock golden: the first state in full, the rest against it."""
    out = folder + ".txt"
    p = subprocess.run([engine, "golden", "update", "--unlock", content, "--states", folder, "--npc", npc,
                        "--golden", out], capture_output=True, text=True, timeout=120, check=False)
    if p.returncode != 0 or not os.path.exists(out):
        raise RuntimeError("%s: %s" % (npc, (p.stdout + p.stderr)[-300:]))
    lines, base, now = {}, None, None
    with open(out, encoding="utf-8") as f:
        for line in f:
            head = re.match(r"== (\S+) @ (\S+)", line)
            if head:
                first = base is None
                now = set() if first else set(base)
                base = now if first else base
                lines[head[2]] = now
            elif now is None or not line.strip() or line[0] in " #=":
                continue
            elif first:
                now.add(line.strip())
            elif line[0] == "+":
                now.add(line[1:].strip())
            elif line[0] == "-":
                now.discard(line[1:].strip())
    return lines


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--engine", required=True)
    ap.add_argument("--root", required=True)
    a = ap.parse_args()
    content = os.path.join(a.root, "content", "eldenring")
    rows = load(os.path.join(content, "flags", "catalog.toml"))["flag"]
    catalogue = [r["alias"] for r in rows]
    made = {r["alias"]: r.get("when_set", []) for r in rows if "when_set" in r or "when_clear" in r}
    unnumbered = sorted(r["alias"] for r in rows if not r.get("id") and "offset" not in r and r["alias"] not in made)
    numbered = set(catalogue) - set(unnumbered) - set(made)
    burned = load(os.path.join(a.root, "tests", "fixtures", "flagstates", "erdtree_burned.toml"))
    late = (burned["reached"], [k for k, v in burned["flags"].items() if v and k in numbered])

    shut = collections.defaultdict(set)
    characters = count = 0
    with tempfile.TemporaryDirectory() as work, concurrent.futures.ThreadPoolExecutor(os.cpu_count() or 2) as pool:
        jobs = []
        for path in sorted(glob.glob(os.path.join(content, "personas", "*.toml"))):
            npc = os.path.basename(path)[:-5]
            stages = load(path).get("stages", [])
            if not stages:
                continue
            known = os.path.join(content, "knowledge", "npcs", npc + ".toml")
            segments = load(known).get("segment", []) if os.path.exists(known) else []
            states = states_of(npc, stages, segments, catalogue, numbered, made, late)
            folders = [os.path.join(work, npc + "." + reading) for reading in ("not_yet", "unknown")]
            write_states(folders[0], states, unnumbered)
            write_states(folders[1], states, [])
            jobs.append((npc, [pool.submit(open_lines, a.engine, content, f, npc) for f in folders]))
            characters += 1
            count += len(states)
        for npc, (not_yet, unknown) in jobs:
            game = unknown.result()
            for state, lines in not_yet.result().items():
                for line in lines - game[state]:
                    shut[npc, line.split()[0], line.split()[-1]].add(state)

    failures = ["%s: its %s line %s opens in %d states only if a step without a number says \"not yet\", as in %s: the game "
                "keeps it shut there" % (*key, len(at), sorted(at)[0]) for key, at in sorted(shut.items()) if key not in WAITING]
    failures += ["%s: its %s line %s waits for nothing now: take it out of WAITING" % key for key in sorted(WAITING) if key not in shut]
    for f in failures:
        print("FAIL: " + f)
    print("stages as the game: %d characters, %d states, %d lines wait for a number, %d failures"
          % (characters, count, len(shut), len(failures)))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
