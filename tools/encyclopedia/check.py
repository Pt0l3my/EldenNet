#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Checks the encyclopedia's records against the knowledge library (proposal 0015 §3, §4 and §9).

    python3 -I tools/encyclopedia/check.py [--content content/eldenring] [--write-opens]

Prints one line for each fault, and a line of counts; exits 1 on any fault. --write-opens puts right the `opens` of
records whose library lines have changed since, and nothing else.
"""
import argparse
import collections
import json
import pathlib
import re
import sys
import tomllib

KINDS = ("place", "person", "people", "beast", "power", "custom", "thing", "event", "material")
FIELDS = {"id", "kind", "title", "themes", "regions", "entries", "see", "opens", "profile", "note"}
PROFILE_FIELDS = {"id", "spoiler", "when"}
NOTE_FIELDS = {"id", "text", "spoiler", "when", "item"}
ITEM_LISTS = ("goods", "weapons", "armour", "talismans", "ashes")
EVENT = re.compile(r"(?<![a-z_!])(?:flag|passed|world|boss)\(")
PLACE = re.compile(r"(?<![a-z_])(?:reached|region)\(")
TITLE_MAX = 40
THEMES_MAX = 3
FILE_MAX = 64 * 1024  # what the engine reads of one content file
# The page's list goes to a view in one frame, which holds 256 KB, and each of its rows brings the words of all its open
# texts, for the search. The bar leaves an eighth of the frame free (a fifth until B213), since a player's own additions
# come on top. Near the frame's end the page cuts the longest texts short (fitted, src/en-overlay/src/encyclopedia.cpp).
LIST_MAX = 224 * 1024


def holds_back(level, conditions):
    """0015 §4: a text is locked at spoiler level 2 or 3, or when it hangs on an event of the story."""
    return level >= 2 or any(EVENT.search(c) for c in conditions)


def real(conditions):
    return [c for c in conditions if c != "true"]


def texts(entry):
    """Every text of a library entry the page may show: (where, level, conditions). `inside` lines are never shown."""
    def of(where, unit, level, conditions):
        if unit.get("text"):
            yield where, level, conditions
        for n, version in enumerate(unit.get("version", [])):
            yield f"{where}~{n}", level, conditions + real(version["when"])

    level, conditions = entry["spoiler"], real(entry["when"])
    yield from of(entry["id"], entry, level, conditions)
    for part in entry.get("part", []):
        yield from of(f"{entry['id']}#{part['id']}", part, max(level, part.get("spoiler", level)),
                      conditions + real(part.get("when", [])))


def words(entry):
    """The words the page can hold of an entry at once: of each line, which has one form at a time, the longest."""
    units = [[" ".join([v["text"], *v.get("tales", [])]) for v in (u, *u.get("version", [])) if v.get("text")]
             for u in (entry, *entry.get("part", []))]
    return [max(forms, key=lambda f: len(f.encode("utf-8"))) for forms in units if forms]


def list_size(records, library, people, regions):
    """The bytes of the page's list with every text open, at the most (book_list_body, src/en-overlay). `regions` are
    their names by key, which the rows say."""
    rows = []
    for r in records:
        said = [people.get(p.get("id"), {}).get("public", {}).get("summary", "") for p in r.get("profile", [])]
        for e in r.get("entries", []):
            said += words(library.get(e, {}))
        said += [n.get("text", "") for n in r.get("note", [])]
        places = [n for n in (regions.get(k) for k in r.get("regions", [])) if n]
        rows.append({"id": "00.0000000000", "title": r["title"], "kind": "Peoples and orders", "themes": r["themes"],
                     "about": ", ".join(r["themes"]) + " \u00b7 " + ", ".join(places), "regions": places,
                     "words": " ".join(s for s in said if s), "later": "Later"})
    return len(json.dumps(rows, ensure_ascii=False, separators=(",", ":")).encode("utf-8"))


def spelling(content, library, records):
    """knowledge/aliases.toml's `names`, for lines typed in a hurry (src/en-core's spelling.hpp): each is a word the
    library is searched by, and each name in a record's title is there, or in `ordinary` where it is an everyday word."""
    word = re.compile(r"[^\W\d_]+")
    aliases = tomllib.loads((content / "knowledge" / "aliases.toml").read_text(encoding="utf-8"))
    names = {w.lower() for n in aliases.get("names", []) for w in word.findall(n)}
    if not names:
        return []
    ordinary = {w for some in aliases.get("ordinary", []) for w in some.lower().split()}
    searched = {w.lower() for a in aliases.get("alias", []) for t in (a["topic"], *a["says"]) for w in word.findall(t)}
    small = set()
    for e in library.values():
        for unit in (e, *e.get("part", [])):
            searched.update(w.lower() for t in unit.get("topics", []) for w in word.findall(t))
        for text in words(e):
            small.update(w for w in word.findall(text) if w[0].islower())
    titled = {w.lower() for r in records for w in word.findall(r["title"].replace("'s", "")) if w[0].isupper() and len(w) > 4}
    known = names | {n + "s" for n in names} | ordinary | small
    return ([f"aliases.toml: names: {n} is no word of a topic, an alias or a title" for n in sorted(names - searched - titled)] +
            [f"aliases.toml: {w} stands in a title, and in neither names nor ordinary" for w in sorted(titled - known)])


def check(content):
    faults, lines, wrong_opens = [], collections.Counter(), {}
    library = {}
    for path in sorted((content / "knowledge" / "lore").rglob("*.toml")):
        for entry in tomllib.loads(path.read_text("utf-8")).get("entry", []):
            library[entry["id"]] = entry
    regions = {r["key"]: r.get("name", "")
               for r in tomllib.loads((content / "regions.toml").read_text("utf-8"))["region"]}
    themes, records = [], []
    for path in sorted((content / "encyclopedia").glob("*.toml")):
        book = tomllib.loads(path.read_text("utf-8"))
        themes += book.get("themes", [])
        for r in book.get("record", []):
            records.append(r)
            if r["kind"] != path.stem:
                faults.append(f"{r['id']}: it stands in {path.name}, and its kind is {r['kind']}")
        if path.stat().st_size > FILE_MAX:
            faults.append(f"{path.name} is larger than {FILE_MAX // 1024} KB")
    people = {p.stem: tomllib.loads(p.read_text("utf-8")) for d in ("personas", "characters")
              for p in sorted((content / d).glob("*.toml"))}
    told = collections.Counter(p.get("id") for r in records for p in r.get("profile", []))
    by_id = {r["id"]: r for r in records}
    if len(by_id) != len(records):
        faults.append("an id is used twice")
    titles = collections.Counter(r["title"].casefold() for r in records)
    used = collections.Counter(e for r in records for e in r.get("entries", []))

    for r in records:
        rid = r["id"]

        def fault(what):
            faults.append(f"{rid}: {what}")

        if extra := set(r) - FIELDS:
            fault(f"unknown field {', '.join(sorted(extra))}")
        if r["kind"] not in KINDS or not re.fullmatch(re.escape(r["kind"]) + r"\.[a-z0-9_]+", rid):
            fault("the kind is not one of the nine, or the id does not begin with it")
        if titles[r["title"].casefold()] > 1 or not 0 < len(r["title"]) <= TITLE_MAX:
            fault(f"the title is used twice, empty or longer than {TITLE_MAX}")
        t = r["themes"]
        if not 1 <= len(t) <= THEMES_MAX or len(set(t)) != len(t) or set(t) - set(themes):
            fault(f"themes: one to {THEMES_MAX}, each once, all from the list")
        if bad := set(r.get("regions", [])) - regions.keys():
            fault(f"unknown region {', '.join(sorted(bad))}")
        if not r.get("see"):
            fault("no cross-reference")
        for other in r.get("see", []):
            if other == rid or other not in by_id:
                fault(f"a link to {other}, which is itself or no record")
            elif rid not in by_id[other].get("see", []):
                fault(f"the link to {other} does not come back")
        if len(set(r.get("see", []))) != len(r.get("see", [])):
            fault("a link stands twice")

        shown = []
        for p in r.get("profile", []):
            who = p.get("id")
            if set(p) - PROFILE_FIELDS or not people.get(who, {}).get("public", {}).get("summary"):
                fault(f"the profile {who} has an unknown field, or no such file has a public summary")
            if told[who] > 1:
                fault(f"the profile {who} stands in more than one record")
            shown.append((f"{rid}@{who}", p.get("spoiler", 0), real(p.get("when", []))))
        for e in r.get("entries", []):
            if e not in library:
                fault(f"no such library entry {e}")
                continue
            if used[e] > 1:
                fault(f"{e} stands in more than one record")
            shown += texts(library[e])
        seen = set()
        for note in r.get("note", []):
            if extra := set(note) - NOTE_FIELDS:
                fault(f"a note has the unknown field {', '.join(sorted(extra))}")
            if not note.get("text") or not note.get("id") or note["id"] in seen:
                fault("a note has no text, or its id is missing or used twice")
            seen.add(note.get("id"))
            item = note.get("item")
            if item is not None and (set(item) != {"list", "id"} or item["list"] not in ITEM_LISTS
                                     or not isinstance(item["id"], int) or item["id"] <= 0):
                fault(f"note {note.get('id')}: an item is {{ list, id }}, with one of the game's five lists")
            shown.append((f"{rid}#{note.get('id')}", note.get("spoiler", 0), real(note.get("when", []))))
        if not shown:
            fault("nothing to show: neither a profile, an entry nor a note")
            continue
        locked = [holds_back(level, conditions) for _, level, conditions in shown]
        for (where, _, conditions), shut in zip(shown, locked):
            lines["locked" if shut else "open"] += 1
            if shut:
                by_event = any(EVENT.search(c) for c in conditions)
                if by_event or any(PLACE.search(c) for c in conditions):
                    lines["by event" if by_event else "by place"] += 1
                else:
                    fault(f"{where} is locked, and neither a place nor an event opens it")
        opens = "shut" if all(locked) else "part" if any(locked) else "start"
        lines[opens] += 1
        if r["opens"] != opens:
            wrong_opens[rid] = opens
            fault(f"opens says {r['opens']}, and the texts say {opens}")

    for e in sorted(set(library) - set(used)):
        faults.append(f"{e} stands in no record")
    faults += spelling(content, library, records)
    links = sum(len(r.get("see", [])) for r in records) // 2
    size = list_size(records, library, people, regions)
    if size > LIST_MAX:
        faults.append(f"the page's list is {size // 1024} KB with everything open, over {LIST_MAX // 1024}: a view takes "
                      "256 in one frame")
    counts = (f"{len(records)} records over {len(library)} entries, {links} links; {lines['start']} open, "
              f"{lines['part']} in part, {lines['shut']} shut; texts: {lines['open']} open, {lines['locked']} locked "
              f"({lines['by place']} by place, {lines['by event']} by event); the list at most {size // 1024} KB")
    return faults, counts, wrong_opens


def write_opens(path, wrong):
    out, rid = [], None
    for line in path.read_text("utf-8").split("\n"):
        if m := re.fullmatch(r'id = "([^"]+)"', line):
            rid = m[1]
        if line.startswith("opens = ") and rid in wrong:
            line = f'opens = "{wrong[rid]}"'
        out.append(line)
    path.write_text("\n".join(out), "utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--content", type=pathlib.Path,
                        default=pathlib.Path(__file__).resolve().parents[2] / "content" / "eldenring")
    parser.add_argument("--write-opens", action="store_true")
    args = parser.parse_args()
    faults, counts, wrong = check(args.content)
    if args.write_opens and wrong:
        for path in sorted((args.content / "encyclopedia").glob("*.toml")):
            write_opens(path, wrong)
        faults, counts, _ = check(args.content)
    for f in faults:
        print(f)
    print(f"encyclopedia: {counts}; {len(faults)} fault(s)")
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
