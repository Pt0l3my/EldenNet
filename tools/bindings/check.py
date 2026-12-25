#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Checks that everybody EldenNet knows is bound to every body the game gives them to talk with (O45, O59).

    python3 -I tools/bindings/check.py [--content content/eldenring] [--census FILE] [--left-out FILE] [--list]

A named character may stand in the game as several rows, one for each place or shape, and at some of them under another
name number. The census (docs/research/eldenring/leads/named-census.json) holds every placed row with its name number
and its talk id. A placed row that can talk belongs to somebody when its name number, or its talk group, is one of a
bound row's of theirs. Such a row is bound, or stands in left_out.toml with a reason; anything else is a fault: a person
whom EldenNet would not know when the player stands before them. A kind that has nothing to say, a range of rows in
identity/speech.toml with that hint, must hold at least one such row: a range that holds none was guessed wrong. What is
left over in the base game stands in left_out.toml's `nobody` with what it is taken for: a new one is a fault. --list
names them.

A foe whom nothing else names falls to a card of ours, and a card may say that its people have no line of the game's own.
A row that the game gives a talk has one, whoever it is. So every such row of the shared human model that is bound to
nobody stands in identity/types.toml's list of those with a voice (`[[named]]`, `scripted = "unknown"`), which no card's
word covers; the rows without a name come from unnamed-speakers.json, beside the census. A row missing there, or one there
too many, is a fault.

A row may also be a person's only between two of their stages. tests/knowledge/bodies.toml says which step of their road
brings each body out, and the row has to be theirs at the first stage that reads that step: otherwise the person stands
there and is nobody. A row with such a bound that is not in that file is a fault too. Prints one line for each fault and a line of counts; exits 1 on any fault.
"""
import argparse
import json
import pathlib
import re
import sys
import tomllib

ROOT = pathlib.Path(__file__).resolve().parents[2]
CENSUS = ROOT / "docs/research/eldenring/leads/named-census.json"
UNNAMED = CENSUS.with_name("unnamed-speakers.json")
BODIES = ROOT / "tests/knowledge/bodies.toml"
HUMAN = 0  # the model every person of the game's shares (identity/humanoid_models.toml), the only one a card falls to
EXPANSION = ("20", "21", "22", "25", "28", "61")  # a map's first two digits: its people have no profile before 1.x


def bound_rows(content):
    """{row: person} of both index files."""
    out = {}
    for name, table, key in (("personas.toml", "persona", "npc_params"), ("characters.toml", "character", "bindings")):
        doc = tomllib.loads((content / "identity" / name).read_text(encoding="utf-8"))
        for person in doc.get(table, []):
            for row in person.get(key, []):
                if "param" in row:
                    out[row["param"]] = person["id"]
    return out


def silent_kinds(content):
    """[(first row, last row, what they are)] of the ranges in speech.toml whose people have nothing to say."""
    doc = tomllib.loads((content / "identity" / "speech.toml").read_text(encoding="utf-8"))
    return [(*e["match"]["range"], e.get("brief", "?")) for e in doc.get("entry", [])
            if e.get("hint") == "nothing_to_say" and "range" in e["match"]]


def of_kinds(kinds, nobody):
    """(faults, rows of nobody and of no kind, rows of a kind)"""
    held = {k: [n for n in nobody if k[0] <= n[0] <= k[1]] for k in kinds}
    faults = ["no body that can talk stands in %d to %d, where %s should be" % k for k in kinds if not held[k]]
    in_one = {n[0] for rows in held.values() for n in rows}
    return faults, [n for n in nobody if n[0] not in in_one], len(in_one)


def unexplained(known, nobody):
    """The faults between the rows left_out.toml says are nobody's and those the census leaves over."""
    over = {n[0]: n for n in nobody}
    return (["row %d (name number %d, on %s) can talk and is nobody we know: bind it, give its kind, or say what it is "
             "in left_out.toml" % (r, over[r][1], ", ".join(map(str, over[r][2]))) for r in sorted(over)
             if r not in known] +
            ["row %d is said to be nobody's, and is not left over" % r for r in sorted(known) if r not in over])


def talking(census):
    """[(row, name number, talk groups, [maps])] of every row placed with a talk id."""
    out = []
    for name in census["names"]:
        for row, _team, _kind, places in name["rows"]:
            spoken = [p for p in places if p[2] > 0]
            if spoken:
                groups = sorted({p[2] // 1000000 for p in spoken})
                out.append((row, name["nameId"], groups, sorted({p[0] for p in spoken})))
    return out


def voiced(content):
    """The rows that types.toml says may have a line of the game's own, whatever card they fall to."""
    doc = tomllib.loads((content / "identity" / "types.toml").read_text(encoding="utf-8"))
    return {row for e in doc.get("named", []) if e.get("scripted") == "unknown" for row in e["match"].get("params", [])}


def human_voices(census, unnamed):
    """Every row of the human model that is placed with a talk id, with a name or without."""
    named = {row for name in census["names"] for row, _team, _kind, places in name["rows"]
             if any(p[2] > 0 and p[3] == HUMAN for p in places)}
    return named | {r["npcParamId"] for r in unnamed["rows"] if r["model"] == HUMAN and r["talkId"] > 0}


def unheld(bound, held, voices):
    """The faults between the list of those with a voice and the rows that have one and are bound to nobody."""
    want = voices - set(bound)
    return (["row %d has a talk of the game's own and is bound to nobody: types.toml's list of those with a voice "
             "lacks it" % r for r in sorted(want - held)] +
            ["row %d is in types.toml's list of those with a voice, and has none or is bound" % r
             for r in sorted(held - want)])


def stages_of(content):
    """{person: ([(stage's id, its `when`)], {row: (from_stage, until_stage)})} of the personas."""
    out = {}
    for p in tomllib.loads((content / "identity/personas.toml").read_text(encoding="utf-8")).get("persona", []):
        if p.get("test_only") or not p.get("npc_params"):
            continue
        record = tomllib.loads((content / p["file"]).read_text(encoding="utf-8"))
        out[p["id"]] = ([(s["id"], s["when"]) for s in record["stages"]],
                        {r["param"]: (r.get("from_stage"), r.get("until_stage")) for r in p["npc_params"]})
    return out


def out_of_reach(people, bodies):
    """Faults of rows that are not their person's at a stage at which the game brings the body out."""
    faults, seen = [], set()
    for person in bodies:
        who = person["id"]
        if who not in people:
            faults.append("bodies.toml names %s, who is no bound persona" % who)
            continue
        stages, rows = people[who]
        order = [s for s, _ in stages]
        excused = {(b["row"], b["not_at"]) for b in person["bodies"] if "not_at" in b}
        for b in person["bodies"]:
            row = b["row"]
            seen.add(row)
            if row not in rows:
                faults.append("bodies.toml gives %s the row %d, which is not bound to them" % (who, row))
                continue
            first, last = rows[row]
            begin, end = order.index(first) if first else 0, order.index(last) if last else len(order)
            for step in b.get("by", []):
                at = next((i for i, (_, when) in enumerate(stages) if re.search(r"'%s'" % re.escape(step), when)), None)
                if at is None:
                    faults.append("row %d of %s: no stage reads the step %s" % (row, who, step))
                elif begin <= at < end:
                    if (row, step) in excused:
                        faults.append("row %d is said not to be %s's at %s, and is" % (row, who, step))
                elif (row, step) not in excused:
                    faults.append("row %d is brought out by %s, and is not %s's at the stage %s" % (row, step, who, order[at]))
    for who, (_, rows) in sorted(people.items()):
        faults += ["row %d is %s's between two stages alone, and bodies.toml doesn't say what brings it out" % (r, who)
                   for r, b in sorted(rows.items()) if any(b) and r not in seen]
    return faults


def check(bound, left_out, rows):
    """(faults, rows of nobody we know, bound talking rows)"""
    names, groups = {}, {}
    for row, name, group, _ in rows:
        if row in bound:
            names.setdefault(name, set()).add(bound[row])
            for g in group:
                groups.setdefault(g, set()).add(bound[row])
    faults, nobody, known = [], [], 0
    for row, name, group, maps in rows:
        whose = names.get(name, set()).union(*(groups.get(g, set()) for g in group))
        if row in bound:
            known += 1
            if row in left_out:
                faults.append("row %d is bound to %s and left out as well" % (row, bound[row]))
        elif row in left_out:
            if left_out[row] not in whose:
                faults.append("row %d is left out as %s, whose it is not" % (row, left_out[row]))
        elif whose:
            faults.append("row %d (name number %d, on %s) can talk and is likely %s, who is not bound to it" %
                          (row, name, ", ".join(map(str, maps)), " or ".join(sorted(whose))))
        else:
            nobody.append((row, name, maps))
    placed = {r[0] for r in rows}
    faults += ["row %d is left out, and no body of that row can talk" % r for r in sorted(left_out) if r not in placed]
    return faults, nobody, known


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--content", type=pathlib.Path, default=ROOT / "content/eldenring")
    ap.add_argument("--census", type=pathlib.Path, default=CENSUS)
    ap.add_argument("--unnamed", type=pathlib.Path, default=UNNAMED)
    ap.add_argument("--bodies", type=pathlib.Path, default=BODIES)
    ap.add_argument("--left-out", type=pathlib.Path, default=pathlib.Path(__file__).with_name("left_out.toml"))
    ap.add_argument("--list", action="store_true", help="name the talking rows that belong to nobody we know")
    a = ap.parse_args(argv)
    doc = tomllib.loads(a.left_out.read_text(encoding="utf-8"))
    census = json.loads(a.census.read_text(encoding="utf-8"))
    rows = talking(census)
    left = {r["row"]: r["who"] for r in doc.get("rows", [])}
    bound = bound_rows(a.content)
    faults, nobody, known = check(bound, left, rows)
    more, nobody, kinds = of_kinds(silent_kinds(a.content), nobody)
    here = [n for n in nobody if not all(str(m).startswith(EXPANSION) for m in n[2])]
    faults += more + unexplained({r["row"] for r in doc.get("nobody", [])}, here)
    voices = human_voices(census, json.loads(a.unnamed.read_text(encoding="utf-8")))
    faults += unheld(bound, voiced(a.content), voices)
    faults += out_of_reach(stages_of(a.content), tomllib.loads(a.bodies.read_text(encoding="utf-8")).get("person", []))
    for f in faults:
        print("bindings: " + f)
    if a.list:
        for row, name, maps in here:
            print("nobody we know: row %d, name number %d, on %s" % (row, name, ", ".join(map(str, maps))))
    print("bindings: %d rows that can talk, %d bound, %d left out, %d of a kind with nothing to say, %d of nobody we "
          "know in the base game, %d in the expansion: %d faults" %
          (len(rows), known, len(left), kinds, len(here), len(nobody) - len(here), len(faults)))
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
