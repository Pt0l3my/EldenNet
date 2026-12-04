#!/usr/bin/env python3
"""eldennet-engine's lint --knowledge and golden --unlock, end to end (proposal 0006, 9.3 and 9.4): the knowledge
fixtures lint clean and agree with their committed golden; the shipped content lints with no error; a slip in a copy of
the fixtures is an error named by rule, file and key, never by a value; a changed criterion shows as a diff of the
golden, and golden update writes the new one; usage errors. Every word of the fixtures is invented.

    knowledge_cli_test.py --engine ENGINE --root REPOSITORY --work DIR
"""
import argparse
import os
import shutil
import subprocess
import sys

FAILURES = []


def need(cond, text):
    if not cond:
        FAILURES.append(text)


def run(engine, *argv):
    out = subprocess.run([engine] + list(argv), capture_output=True, text=True, check=False, timeout=120)
    return out.returncode, out.stdout, out.stderr


def edit(path, old, new):
    with open(path, encoding="utf-8") as f:
        text = f.read()
    need(old in text, "the fixture no longer holds what the test changes: " + os.path.basename(path))
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text.replace(old, new, 1))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--engine", required=True)
    ap.add_argument("--root", required=True)
    ap.add_argument("--work", required=True)
    a = ap.parse_args()
    content = os.path.join(a.root, "content", "eldenring")
    fixtures = os.path.join(a.root, "tests", "fixtures", "knowledge")
    states = os.path.join(a.root, "tests", "fixtures", "flagstates")
    golden = os.path.join(fixtures, "golden", "unlock.txt")

    def layers(folder):
        return ["--overrides", os.path.join(a.root, "tests", "scenarios", "talk", "pilot-overrides"), "--overrides", folder,
                "--bind", "test_stake=" + os.path.join(a.root, "tests", "fixtures", "personas", "test_stake.toml"),
                "--characters", os.path.join(fixtures, "characters.toml"), "--states", states]

    shutil.rmtree(a.work, ignore_errors=True)
    os.makedirs(a.work)

    # The fixtures: no error, no warning; the golden agrees.
    code, out, err = run(a.engine, "lint", "--knowledge", content, *layers(fixtures))
    need(code == 0, "lint --knowledge, the fixtures: exit %d (%s)" % (code, err.strip()))
    need("32 entries, 4 NPC files, 9 states: 0 errors, 0 warnings" in out, "lint --knowledge, the fixtures: the summary")
    need("KN9 report knowledge/npcs/x1_regal.toml:0: a profile has no knowledge file" in out,
         "lint --knowledge: KN9's report")
    only = ["--npc", "test_stake", "--npc", "test_tollwarden"]
    code, out, err = run(a.engine, "golden", "check", "--unlock", content, *layers(fixtures), *only, "--golden", golden)
    need(code == 0 and "agrees" in out, "golden check --unlock, the fixtures: exit %d (%s)" % (code, err.strip()))

    # The shipped content: no error; both its profiles have their files.
    code, out, err = run(a.engine, "lint", "--knowledge", content, "--states", states)
    need(code == 0 and "27 entries, 2 NPC files, 9 states: 0 errors, 0 warnings" in out,
         "lint --knowledge, the shipped content: exit %d (%s)" % (code, err.strip()))
    shipped_golden = os.path.join(a.root, "tests", "knowledge", "golden", "unlock.txt")
    code, out, err = run(a.engine, "golden", "check", "--unlock", content, "--states", states, "--golden", shipped_golden)
    need(code == 0 and "agrees" in out, "golden check --unlock, the shipped content: exit %d (%s)" % (code, err.strip()))
    code, out, err = run(a.engine, "lint", "--knowledge", content, "--states", states, "--release")
    # A release refuses a review that is still to come (KN10). B2's and B3's sixteen entries and the Lantern-Keeper's
    # file carry the owner's review of 2026-12-04; B4's six entries and B5's five, and Kalé's file since it links them, wait.
    # So do the seven of B2's and B3's whose texts N1 reworded with the map's names (O191): places/limgrave's and
    # places/stormhill's. When a batch's sheet is answered this expects fewer; test_units_lint.cpp holds the refusal.
    waits = [line for line in out.splitlines() if line.startswith("KN10 ")]
    b4 = ("weeping_peninsula", "soldiery", "commoners", "nobles", "misbegotten", "shattering", "npcs/kale",
          "liurnia", "caelid", "beasts/", "places/limgrave", "places/stormhill")
    need(code == 1 and len(waits) == 19 and "19 errors" in out and all(any(k in line for k in b4) for line in waits),
         "lint --knowledge --release, the shipped content: exit %d" % code)
    code, out, err = run(a.engine, "lint", "--knowledge", content, *layers(fixtures), "--release")
    waits = [line for line in out.splitlines() if line.startswith("KN10 ")]
    need(not any("test_" in line or "tollfolk" in line or "strangers" in line for line in waits),
         "lint --knowledge --release, the fixtures: no fixture's review is still to come")

    # A slip: a level's spoiler below what its criteria read. An error, named without the file's values.
    slip = os.path.join(a.work, "slip")
    shutil.copytree(fixtures, slip)
    edit(os.path.join(slip, "knowledge", "lore", "history", "test_age.toml"), "spoiler = 2", "spoiler = 1")
    code, out, err = run(a.engine, "lint", "--knowledge", content, *layers(slip))
    need(code == 1, "lint --knowledge, a slip: exit %d" % code)
    need("KN5 error knowledge/lore/history/test_age.toml:" in out and "entry[0].spoiler" in out, "lint --knowledge, a slip: KN5")
    need("Smoke" not in out and "erdtree" not in out, "lint --knowledge, a slip: a value of the file is printed")

    # A file that cannot be read as a knowledge file: the content's own error, exit 1.
    broken = os.path.join(a.work, "broken")
    shutil.copytree(fixtures, broken)
    edit(os.path.join(broken, "knowledge", "npcs", "test_stake.toml"), 'certainty = "fact"', 'certainty = "certain"')
    code, out, err = run(a.engine, "lint", "--knowledge", content, *layers(broken))
    need(code == 1 and "error knowledge/npcs/test_stake.toml:" in out, "lint --knowledge, a broken file: exit %d" % code)

    # A changed criterion shows as a diff, by NPC, state and unit; update writes the new golden, which then agrees.
    later = os.path.join(a.work, "later")
    shutil.copytree(fixtures, later)
    edit(os.path.join(later, "knowledge", "lore", "things", "test_bridge.toml"),
         "when    = [\"world('castle_fallen')\", \"runes >= 2\"]", "when    = [\"world('queen_fallen')\"]")
    code, out, err = run(a.engine, "golden", "check", "--unlock", content, *layers(later), *only, "--golden", golden)
    need(code == 1 and "differs" in out, "golden check --unlock, a changed criterion: exit %d" % code)
    need("- == test_tollwarden @ after_godrick  known topic rumour s1 text lore.things.test_bridge.gully_ford" in out,
         "golden check --unlock: the diff names the unit that closed")
    need("+ == " not in out, "golden check --unlock: the diff adds a line though nothing opened")
    mine = os.path.join(a.work, "unlock.txt")
    code, out, err = run(a.engine, "golden", "update", "--unlock", content, *layers(later), "--golden", mine)
    need(code == 0 and os.path.isfile(mine), "golden update --unlock: exit %d" % code)
    code, out, err = run(a.engine, "golden", "check", "--unlock", content, *layers(later), "--golden", mine)
    need(code == 0, "golden check --unlock, after update: exit %d" % code)
    with open(mine, encoding="utf-8") as f:
        need(all(len(line.rstrip("\n")) <= 120 for line in f), "the unlock golden: a line passes 120 columns")

    # Usage.
    code, out, err = run(a.engine, "lint", "--knowledge", content)
    need(code == 2 and "usage:" in err, "lint --knowledge with no states: exit %d" % code)
    code, out, err = run(a.engine, "golden", "check", "--unlock", content, "--states", states)
    need(code == 2 and "usage:" in err, "golden --unlock with no golden: exit %d" % code)
    code, out, err = run(a.engine, "lint", "--knowledge", os.path.join(a.work, "none"), "--states", states)
    need(code == 2, "lint --knowledge on no folder: exit %d" % code)
    code, out, err = run(a.engine, "golden", "check", "--unlock", content, *layers(fixtures), "--golden",
                         os.path.join(a.work, "none.txt"))
    need(code == 2, "golden check --unlock with no golden file: exit %d" % code)

    for f in FAILURES:
        print("FAIL: " + f)
    print("knowledge_cli_test: %d failures" % len(FAILURES))
    return 1 if FAILURES else 0


if __name__ == "__main__":
    sys.exit(main())
