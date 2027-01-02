#!/usr/bin/env python3
"""eldennet-engine's lint --knowledge, golden --unlock, golden --pick and explain, end to end (proposal 0006, 9.3 and
9.4; 0009, 2.3; 0010, 3):
the knowledge fixtures lint clean and agree with their committed golden; the shipped content lints with no error; a slip in a copy of
the fixtures is an error named by rule, file and key, never by a value; a changed criterion shows as a diff of the
golden, and golden update writes the new one; usage errors. Every word of the fixtures is invented.

    knowledge_cli_test.py --engine ENGINE --root REPOSITORY --work DIR
"""
import argparse
import os
import re
import shutil
import subprocess
import sys

FAILURES = []


def need(cond, text):
    if not cond:
        FAILURES.append(text)


def run(engine, *argv):
    out = subprocess.run([engine] + list(argv), capture_output=True, text=True, check=False, timeout=600)
    return out.returncode, out.stdout, out.stderr


def character_ids(content):
    with open(os.path.join(content, "identity", "characters.toml"), encoding="utf-8") as f:
        return [line for line in f if line.startswith("id = ")]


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

    # The fixtures: no error; the golden agrees. One warning, since the folder's lint runs PL5 as the game's load does: a
    # word in one of X1's invented personas, which stays as the runs that used it had it. 128 NPC files: the pastor's, derived from his persona's
    # `[belongs]`, since C9's set listed him in the pilot's index.
    code, out, err = run(a.engine, "lint", "--knowledge", content, *layers(fixtures))
    need(code == 0, "lint --knowledge, the fixtures: exit %d (%s)" % (code, err.strip()))
    # Beside it, what the shipped content has waiting for a step's number (KN16): such a line stays shut in the game
    # until the number is found, so it is shown each time and refuses nothing.
    shut = [line for line in out.splitlines() if line.startswith("KN16 warn ")]
    # And of the invented library, what no character is given (KN18): of the shipped one there is none.
    unheard = [line for line in out.splitlines() if line.startswith("KN18 warn ")]
    ours = [line for line in unheard if "tollfolk" in line or "snowfield" in line or "test_bridge" in line]
    need(len(unheard) == 3 and ours == unheard, "lint --knowledge, the fixtures: KN18 on %s" % unheard)
    # And the shipped looks that meet a search word of the invented library's (KN20): none meets a shipped one's.
    looks = [line for line in out.splitlines() if line.startswith("KN20 warn ")]
    need(all(".test_" in line or ".strangers." in line for line in looks), "lint --knowledge, the fixtures: KN20 on %s" % looks)
    need("468 entries, 130 NPC files, 14 states: 0 errors, %d warnings" % (1 + len(shut) + len(unheard) + len(looks)) in out,
         "lint --knowledge, the fixtures: the summary")
    need("warning personas/x1_broken.toml:0: private.personality" in out, "lint --knowledge, the fixtures: the one warning")
    need("KN9 report knowledge/npcs/x1_regal.toml:0: a profile has no knowledge file" in out,
         "lint --knowledge: KN9's report")
    only = ["--npc", "test_stake", "--npc", "test_tollwarden"]
    code, out, err = run(a.engine, "golden", "check", "--unlock", content, *layers(fixtures), *only, "--golden", golden)
    need(code == 0 and "agrees" in out, "golden check --unlock, the fixtures: exit %d (%s)" % (code, err.strip()))

    # The shipped content: no error, and no warning but KN16's; both its profiles have their files. No key of the light
    # check stands in a line its character may tell from the start, but for those the file lets stand there (KN22).
    may_stand = os.path.join(a.root, "tests", "knowledge", "light_open.toml")
    code, out, err = run(a.engine, "lint", "--knowledge", content, "--states", states, "--light-open", may_stand)
    shut = [line for line in out.splitlines() if line.startswith("KN16 warn ")]
    need(code == 0 and "462 entries, 128 NPC files, 14 states: 0 errors, %d warnings" % len(shut) in out,
         "lint --knowledge, the shipped content: exit %d (%s)" % (code, err.strip()))

    # With nothing let stand there, each is a warning, named by its short id; a file that is no such list is refused.
    none = os.path.join(a.work, "light_none.toml")
    with open(none, "w", encoding="utf-8", newline="\n") as f:
        f.write("# none\n")
    code, out, err = run(a.engine, "lint", "--knowledge", content, "--states", states, "--light-open", none)
    with open(may_stand, encoding="utf-8") as f:
        ids = sorted(re.findall(r'"([0-9a-f]{6})"', f.read()))
    kn22 = r"^KN22 warn lexicon/lightcheck\.toml:0: \w+: the light check's key (\w{6}) stands in"
    told = sorted(re.findall(kn22, out, re.M))
    need(code == 0 and ids and told == ids, "lint --knowledge, no key let stand: exit %d, %s" % (code, told))
    with open(none, "a", encoding="utf-8", newline="\n") as f:
        f.write('kale = "all"\n')
    code, out, err = run(a.engine, "lint", "--knowledge", content, "--states", states, "--light-open", none)
    need(code == 2 and "--light-open" in err, "lint --knowledge, no such list: exit %d" % code)

    # The pilot's overrides replace the shipped index of characters whole, so it lists the same ones.
    pilot = os.path.join(a.root, "tests", "scenarios", "talk", "pilot-overrides")
    need(character_ids(content) == character_ids(pilot), "the pilot's index of characters: not the shipped one's ids")
    shipped_golden = os.path.join(a.root, "tests", "knowledge", "golden", "unlock.txt")
    code, out, err = run(a.engine, "golden", "check", "--unlock", content, "--states", states, "--golden", shipped_golden)
    need(code == 0 and "agrees" in out, "golden check --unlock, the shipped content: exit %d (%s)" % (code, err.strip()))
    code, out, err = run(a.engine, "lint", "--knowledge", content, "--states", states, "--release")
    # A release refuses a review that is still to come (KN10). Every shipped entry and NPC file carries a review by
    # its sheet's name (docs/lore/reviews): the owner's of 2026-12-04 to B6, and Lore's from B7 on, as the owner
    # delegated that day, S14.1.c's stage tracks on P11 to P13 and P15 to P17 among them, and the great foes' file
    # on P20, the sixth batch (tracks.md §15) on P23, the seventh and eighth (§16, §17) on P25, and the ninth and
    # tenth (§26, §28) on P26, the six mid-game profiles drafted from Lore's notes (S14.1.b) on P27, and their stage
    # tracks (tracks.md §29) on P28, the prisoner's first meeting (Lore's e167) on P29, and the lady of the manor's
    # daughter thread (tracks.md §31) on P31, so nothing of theirs is still to come; test_units_lint.cpp holds the
    # refusal itself. The cards alone wait, for the owner's one sheet before the first testers (O166).
    waits = [line for line in out.splitlines() if line.startswith("KN10 ")]
    cards = [line for line in waits if line.startswith("KN10 error archetypes/")]
    need(waits == cards and ("%d errors" % len(cards)) in out and code == (1 if cards else 0),
         "lint --knowledge --release, the shipped content: exit %d, %d still to come beside the cards"
         % (code, len(waits) - len(cards)))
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

    # One file per character (the shipped golden's form): the index lists a file for each NPC with a knowledge file;
    # update keeps the form; a changed file, a file no character has and a character with no file all show as a diff.
    with open(shipped_golden, encoding="utf-8") as f:
        index = [line.rstrip("\n") for line in f if line.startswith("@ ")]
    need("@ unlock/kale.txt" in index and len(index) == 128, "the shipped golden: an index of one hundred and twenty-eight files")
    need(all(os.path.isfile(os.path.join(os.path.dirname(shipped_golden), line[2:])) for line in index),
         "the shipped golden: a file the index names is missing")
    per = os.path.join(a.work, "per", "unlock.txt")
    os.makedirs(os.path.dirname(per))
    code, out, err = run(a.engine, "golden", "update", "--per-npc", "--unlock", content, "--states", states, "--golden", per)
    need(code == 0 and os.path.isfile(os.path.join(a.work, "per", "unlock", "kale.txt")),
         "golden update --unlock --per-npc: exit %d (%s)" % (code, err.strip()))
    code, out, err = run(a.engine, "golden", "check", "--unlock", content, "--states", states, "--golden", per)
    need(code == 0 and "agrees" in out, "golden check --unlock, one file per character: exit %d" % code)
    for name in sorted(os.listdir(os.path.join(a.work, "per", "unlock"))):
        with open(os.path.join(a.work, "per", "unlock", name), encoding="utf-8") as f:
            mine_text = f.read()
        with open(os.path.join(os.path.dirname(shipped_golden), "unlock", name), encoding="utf-8") as f:
            need(mine_text == f.read(), "the shipped golden: %s is not what update writes" % name)
        need(all(len(line) <= 120 for line in mine_text.split("\n")), "the unlock golden: a line passes 120 columns")
    kale = os.path.join(a.work, "per", "unlock", "kale.txt")
    edit(kale, "known always fact s0 text trade\n", "known always rumour s0 text trade\n")
    code, out, err = run(a.engine, "golden", "check", "--unlock", content, "--states", states, "--golden", per)
    need(code == 1 and "differs" in out and "- == kale @ fresh  known always rumour s0 text trade" in out,
         "golden check --unlock, a changed file: exit %d" % code)
    need("== boc @" not in out, "golden check --unlock, a changed file: another character's lines are in the diff")
    with open(per, "a", encoding="utf-8", newline="\n") as f:
        f.write("@ unlock/zz_ghost.txt\n")
    ghost = os.path.join(a.work, "per", "unlock", "zz_ghost.txt")
    keep = os.path.join(a.work, "per", "unlock", "notes.md")
    for path in (ghost, keep):
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write("nobody's\n")
    os.remove(os.path.join(a.work, "per", "unlock", "boc.txt"))
    code, out, err = run(a.engine, "golden", "check", "--unlock", content, "--states", states, "--golden", per)
    need(code == 1 and "- @ unlock/zz_ghost.txt" in out, "golden check --unlock: a file no character has: exit %d" % code)
    need("+ == boc @ fresh" in out, "golden check --unlock: a character with no file")
    code, out, err = run(a.engine, "golden", "update", "--unlock", content, "--states", states, "--golden", per)
    need(code == 0 and not os.path.exists(ghost) and os.path.isfile(keep),
         "golden update --unlock: the file the old index named is removed, and nothing else")
    code, out, err = run(a.engine, "golden", "check", "--unlock", content, "--states", states, "--golden", per)
    need(code == 0, "golden check --unlock, after the update: exit %d" % code)
    # An index names only files of its own shape, in order by id: another folder, a path upwards, an absolute path
    # or a line out of order is refused with the line's number, by check and by update, and nothing is removed.
    with open(per, encoding="utf-8") as f:
        good = f.read()
    victim = os.path.join(a.work, "per", "victim.txt")
    with open(victim, "w", encoding="utf-8", newline="\n") as f:
        f.write("not a golden\n")
    for bad_line in ("@ unlock/../victim.txt", "@ ../per/victim.txt", "@ /tmp/victim.txt", "@ other/zz.txt",
                     "@ unlock/Zed.txt", "@ unlock/alexander.txt", "unlock/zz.txt"):
        with open(per, "w", encoding="utf-8", newline="\n") as f:
            f.write(good + bad_line + "\n")
        for verb in ("check", "update"):
            code, out, err = run(a.engine, "golden", verb, "--unlock", content, "--states", states, "--golden", per)
            need(code == 2 and ("line %d of the index" % (len(good.splitlines()) + 1)) in err, "golden %s --unlock, a bad index line (%s): exit %d"
                 % (verb, bad_line, code))
    need(os.path.isfile(victim), "golden update --unlock: a file outside the folder was removed")
    with open(per, "w", encoding="utf-8", newline="\n") as f:
        f.write(good)
    code, out, err = run(a.engine, "golden", "check", "--unlock", content, "--states", states, "--npc", "kale",
                         "--golden", per)
    need(code == 1 and "- @ unlock/boc.txt" in out and "== kale @" not in out,
         "golden check --unlock --npc: the golden covers the NPCs named and no others: exit %d" % code)

    # A changed criterion shows as a diff, by NPC, state and unit; update writes the new golden, which then agrees.
    later = os.path.join(a.work, "later")
    shutil.copytree(fixtures, later)
    edit(os.path.join(later, "knowledge", "lore", "things", "test_bridge.toml"),
         "when    = [\"world('castle_fallen')\", \"runes >= 2\"]", "when    = [\"world('queen_fallen')\"]")
    code, out, err = run(a.engine, "golden", "check", "--unlock", content, *layers(later), *only, "--golden", golden)
    need(code == 1 and "differs" in out, "golden check --unlock, a changed criterion: exit %d" % code)
    need("- == test_tollwarden @ after_godrick  + known topic rumour s1 text lore.things.test_bridge.gully_ford" in out,
         "golden check --unlock: the diff names the unit that closed")
    need("+ == " not in out, "golden check --unlock: the diff adds a line though nothing opened")
    mine = os.path.join(a.work, "unlock.txt")
    code, out, err = run(a.engine, "golden", "update", "--unlock", content, *layers(later), *only, "--golden", mine)
    need(code == 0 and os.path.isfile(mine), "golden update --unlock: exit %d" % code)
    code, out, err = run(a.engine, "golden", "check", "--unlock", content, *layers(later), *only, "--golden", mine)
    need(code == 0, "golden check --unlock, after update: exit %d" % code)
    with open(mine, encoding="utf-8") as f:
        need(all(len(line.rstrip("\n")) <= 120 for line in f), "the unlock golden: a line passes 120 columns")

    # explain (proposal 0009, 2.3): a hand-made file names the segment that links a unit; a file with [belongs] names
    # the path that gave it, or the audience it does not meet.
    # No shipped file is hand-made any longer (the switch, sheet P6): the fixtures' toll-warden is.
    code, out, err = run(a.engine, "explain", "--knowledge", content, *layers(fixtures)[:-2], "--npc", "test_tollwarden",
                         "--unit", "lore.things.test_bridge.toll_bridge")
    need(code == 0 and "lore.things.test_bridge.toll_bridge#base  linked by hand in segment bridge" in out,
         "explain, a hand-made file: exit %d (%s %s)" % (code, out.strip(), err.strip()))
    derived = os.path.join(a.work, "derived")
    shutil.copytree(fixtures, derived)
    with open(os.path.join(derived, "knowledge", "npcs", "test_tollwarden.toml"), "w", encoding="utf-8", newline="\n") as f:
        f.write('schema = 1\nnpc    = "test_tollwarden"\ndrafted = "hand"\nreview  = "fixture"\n\n[[segment]]\n'
                'id        = "post"\nwhen      = ["true"]\nmode      = "always"\ncertainty = "fact"\npriority  = 80\n'
                'text      = "The toll at the bridge is two coins for a traveller and four for a cart."\n\n'
                '[belongs]\nkinds = ["warrior"]\n')
    quiet = layers(derived)[:-2]  # explain reads no state
    code, out, err = run(a.engine, "explain", "--knowledge", content, *quiet, "--npc", "test_tollwarden", "--unit",
                         "lore.places.limgrave.roads#base")
    need(code == 0 and "fact    lore.places.limgrave.roads#base  by ground" in out,
         "explain, a derived file: exit %d (%s %s)" % (code, out.strip(), err.strip()))
    code, out, err = run(a.engine, "explain", "--knowledge", content, *quiet, "--npc", "test_tollwarden", "--unit",
                         "lore.things.test_bridge.toll_bridge#base")
    need(code == 0 and "lore.things.test_bridge.toll_bridge#base  not held: it meets none of the audience: none" in out,
         "explain, a unit not held: exit %d (%s)" % (code, out.strip()))
    code, out, err = run(a.engine, "explain", "--knowledge", content, *quiet, "--npc", "test_tollwarden")
    need(code == 0 and "kinds: warrior" in out and " by kind:warrior" in out, "explain, the whole file: exit %d" % code)
    code, out, err = run(a.engine, "explain", "--knowledge", content)
    need(code == 2 and "usage:" in err, "explain with no npc: exit %d" % code)
    code, out, err = run(a.engine, "explain", "--knowledge", content, "--npc", "kale", "--unit", "lore.places.limgrave.none")
    need(code == 2 and "names no entry" in err, "explain with an unknown unit: exit %d" % code)
    code, out, err = run(a.engine, "explain", "--knowledge", content, "--npc", "nobody")
    need(code == 2, "explain with an unknown npc: exit %d" % code)
    # explain --inside (Lore's e175.2): every tie from inside beside the text it gives the character, for the review. The
    # two that told a character it was what it is not (e175.1) stand from outside now, so neither is listed.
    code, out, err = run(a.engine, "explain", "--knowledge", content, "--inside")
    need(code == 0 and "explain: " in out and " ties from inside, " in out
         and "bernahl  lore.peoples.recusants.hunters_of_kin#base  belongs.tie[0], when since('at_manor'):\n    You are a" in out
         and "tanith  lore.peoples.recusants" not in out and "gideon_ofnir  lore.peoples.albinaurics.made_folk" not in out,
         "explain --inside, the shipped content: exit %d (%s)" % (code, err.strip()))
    # Lore's e185: a part is listed only under the tie that gives it, and the two kinds of unit with no inside text
    # have a word each.
    heads = [line.split(":")[0] for line in out.splitlines() if line and not line.startswith("    ") and not line.startswith("explain: ")]
    units = [" ".join(h.split()[:2]) for h in heads]
    need("no inside text" not in out and " listed under another tie" in out and " held back and never given" in out
         and len(units) == len(set(units)), "explain --inside: a unit listed twice, or the old word")
    code, out, err = run(a.engine, "explain", "--knowledge", content, "--inside", "--npc", "albus")
    rows = [line for line in out.splitlines() if not line.startswith("    ") and not line.startswith("explain: ")]
    need(code == 0 and rows and all(line.startswith("albus  ") for line in rows), "explain --inside --npc: exit %d" % code)
    code, out, err = run(a.engine, "explain", "--knowledge", content, "--inside", "--unit", "lore.peoples.albinaurics.made_folk")
    need(code == 2 and "usage:" in err, "explain --inside with a unit: exit %d" % code)

    # The pick golden (proposal 0010, 3 rule 5): the shipped content's fixture turns agree; a changed turn shows as a
    # diff under its case; an update rewrites it; the cases file is read strictly.
    cases = os.path.join(a.root, "tests", "knowledge", "pick", "cases.toml")
    pick_golden = os.path.join(a.root, "tests", "knowledge", "golden", "pick.txt")
    pick = ("--pick", content, "--states", states)
    code, out, err = run(a.engine, "golden", "check", *pick, "--cases", cases, "--golden", pick_golden)
    need(code == 0 and "agrees" in out, "golden check --pick, the shipped content: exit %d (%s)" % (code, err.strip()))
    with open(pick_golden, encoding="utf-8") as f:
        need(all(len(line.rstrip("\n")) <= 120 for line in f), "the pick golden: a line passes 120 columns")
    with open(cases, encoding="utf-8") as f:
        cases_text = f.read()
    moved = os.path.join(a.work, "cases_moved.toml")
    with open(moved, "w", encoding="utf-8") as f:
        f.write(cases_text.replace('name   = "kale_greets"\nnpc    = "kale"\nstate  = "fresh"\n',
                                   'name   = "kale_greets"\nnpc    = "kale"\nstate  = "fresh"\nnearby = ["blaidd"]\n'))
    code, out, err = run(a.engine, "golden", "check", *pick, "--cases", moved, "--golden", pick_golden)
    need(code == 1 and "differs" in out and "+ == kale_greets: kale at fresh  =3 " in out and "- " not in out,
         "golden check --pick, a changed turn: exit %d (%s)" % (code, out.strip()))
    mine_pick = os.path.join(a.work, "pick.txt")
    code, out, err = run(a.engine, "golden", "update", *pick, "--cases", moved, "--golden", mine_pick)
    need(code == 0 and os.path.isfile(mine_pick), "golden update --pick: exit %d" % code)
    code, out, err = run(a.engine, "golden", "check", *pick, "--cases", moved, "--golden", mine_pick)
    need(code == 0, "golden check --pick, after update: exit %d" % code)
    head = '[[case]]\nname = "one"\nnpc = "kale"\nstate = "fresh"\n'
    for text, says in ((head + 'mood = "wry"\n', "case[0].mood: is no key of a case"),
                       (head + 'nearby = "blaidd"\n', "case[0].nearby: is of the wrong kind"),
                       (head + "lines = 40\n", "case[0].lines: is 1 to 16"),
                       (head + head, "case[1].name: is given twice"),
                       (head.replace("kale", "nobody"), "one: its npc has no knowledge file"),
                       (head.replace("fresh", "never"), "one: its state is no file of --states"),
                       (head + '[[case.event]]\nsubject = "player"\n', "case[0].event[0].kind: is missing"),
                       (head + '[[case.event]]\nkind = "A"\n[[case.event]]\nkind = "B"\nprompt = true\n',
                        "case[0].event[1].prompt: only the first event prompts the line"),
                       ('title = "x"\n' + head, "holds [[case]] tables and nothing else"),
                       ("", "holds [[case]] tables and nothing else")):
        bad = os.path.join(a.work, "cases_bad.toml")
        with open(bad, "w", encoding="utf-8") as f:
            f.write(text)
        code, out, err = run(a.engine, "golden", "check", *pick, "--cases", bad, "--golden", pick_golden)
        need(code == 2 and says in err, "golden check --pick, a bad cases file (%s): exit %d (%s)" % (says, code, err.strip()))
    code, out, err = run(a.engine, "golden", "check", *pick, "--golden", pick_golden)
    need(code == 2 and "usage:" in err, "golden --pick with no cases: exit %d" % code)
    code, out, err = run(a.engine, "golden", "check", "--unlock", content, "--states", states, "--cases", cases,
                         "--golden", pick_golden)
    need(code == 2 and "usage:" in err, "golden --unlock with cases: exit %d" % code)

    # The book golden (proposal 0015, 9): what is open of the encyclopedia at each state agrees; a record whose `opens`
    # says something else than its lines is KN15's error, and one that opens sooner shows in the golden.
    book_golden = os.path.join(a.root, "tests", "knowledge", "golden", "book.txt")
    code, out, err = run(a.engine, "golden", "check", "--book", content, "--states", states, "--golden", book_golden)
    need(code == 0 and "agrees" in out, "golden check --book, the shipped content: exit %d (%s)" % (code, err.strip()))
    with open(book_golden, encoding="utf-8") as f:
        need(all(len(line.rstrip("\n")) <= 120 for line in f), "the book golden: a line passes 120 columns")
    book = os.path.join(a.work, "book")
    shutil.copytree(content, book)
    events = os.path.join(book, "encyclopedia", "event.toml")
    with open(events, encoding="utf-8") as f:
        events_text = f.read()
    need('opens = "start"' in events_text, "the events' records: none that is open from the start")
    with open(events, "w", encoding="utf-8", newline="\n") as f:
        f.write(events_text.replace('opens = "start"', 'opens = "shut"', 1))
    code, out, err = run(a.engine, "lint", "--knowledge", book, "--states", states)
    need(code == 1 and "KN15" in out and "encyclopedia/event.toml" in out,
         "lint --knowledge, a record's opens: exit %d (%s)" % (code, err.strip()))
    code, out, err = run(a.engine, "golden", "check", "--book", content, "--states", states)
    need(code == 2 and "usage:" in err, "golden --book with no golden: exit %d" % code)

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
