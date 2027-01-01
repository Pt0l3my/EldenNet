#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""tools/pages/build.py: EldenNet's space, from its one source to what eldennet.dll registers (PAGES §2; GraceUI's
D160 and eldennet-changes §19 item 3).

    python3 -I tools/pages/build.py           write the outputs
    python3 -I tools/pages/build.py --check   write nothing; fail if an output is not what the source builds

The source is src/en-overlay/pages/space.toml, in GraceUI's page format. Its outputs:

  - src/en-overlay/pages/pages.json: the protocol's `space_pages` (the space, its name, the protocol minor its
    components need, its categories, pages, topics, commands, slow commands, sensitive commands and quick switches);
  - src/en-overlay/pages/settings.json: the protocol's `settings_description` (its schema number, the hash GraceUI's
    format gives it, the first 16 hex digits of the SHA-256 of its settings' canonical JSON, and every setting with
    `synonyms` and `locked` filled in);
  - src/en-overlay/pages/off_game/pages.json: the pages of the dashboard with the game closed (O76; proposal 0014 §7):
    space.toml's with what src/en-overlay/pages/off_game.toml leaves out taken away, its words in their places, and the
    pages that are only there;
  - src/en-overlay/src/space_data.cpp: all three, compact, as the string views eldennet.dll hands to register_pages.

The same JSON is what grace-dev reads from a space folder (GraceUI's §26): CTest assembles one for each fixture state
under tests/pages/ with these two files and the state's topics.json. The checks here are only those the conversion needs
(the fields each part may have); GraceUI's own lint (its tools/pages/build.py --lint, from the pinned GraceUI) checks
the rest in CTest. Standard library only; it reads nothing but its two sources.
"""
import argparse
import copy
import hashlib
import json
import pathlib
import sys
import tomllib

ROOT = pathlib.Path(__file__).resolve().parent.parent.parent
SOURCE = ROOT / "src" / "en-overlay" / "pages" / "space.toml"
OFF_GAME = ROOT / "src" / "en-overlay" / "pages" / "off_game.toml"
PAGES_JSON = ROOT / "src" / "en-overlay" / "pages" / "pages.json"
SETTINGS_JSON = ROOT / "src" / "en-overlay" / "pages" / "settings.json"
OFF_GAME_JSON = ROOT / "src" / "en-overlay" / "pages" / "off_game" / "pages.json"
SPACE_CPP = ROOT / "src" / "en-overlay" / "src" / "space_data.cpp"

PROTOCOL_MINOR = 45  # the floor's (GraceUI refuses page data of a newer minor, D264): 1.45's picture of a size beside
#                     its slider (`preview`, D543; GraceUI 0.2.201); 1.44's window for a row's words
#                     (`words`, D511; GraceUI 0.2.190); 1.43's own things in the search
#                     at the top (D508; GraceUI 0.2.188); 1.41's window to choose from, chosen row
#                     with an action and file's name (D502 to D504; GraceUI 0.2.185); 1.40's chosen row in a form and in a
#                     drop zone, and several files there (D499, D500; GraceUI 0.2.184); 1.39's file for the browser and
#                     24 sensitive commands a space (D464, D467; GraceUI 0.2.171); 1.38's example in a text
#                     setting's empty field (D448; GraceUI 0.2.166); 1.37's section shown with a
#                     topic, picker on a picker's row and form field's example (D443 to D445; GraceUI 0.2.165); 1.36's family of
#                     a row and a scope, unscoped list and tab shown with a topic (D429 to D432; GraceUI 0.2.159); 1.35's setting
#                     beside its switch, two columns and transcript (D425 to D427; GraceUI 0.2.158); 1.34's list with headings, filter
#                     over several values and header switch that asks (D409, D410; GraceUI 0.2.153, the Encyclopedia); 1.33's row that opens a
#                     document (D400; GraceUI 0.2.149, AI › Payloads as a list); 1.32's 128 topics a space (D379); 1.31's node image (D370), a
#                     step's picture (S14.3.e); 1.30's chains and private detail
#                     family (D368), the Journey's chains and steps (S14.3.c; GraceUI 0.2.135); 1.29's
#                     graph in parts, scoped graph and six icons (D363 to D365) and 1.28's graphs (D361), the journey
#                     graph's (S14.3.b); 1.22's category icons (D277), 1.21's confirm_after_ms and private
#                     topics (D274), 1.20's pages and topics on this PC alone (pc_only, D264), on 1.19's report preview's share (D263), 1.18's filter's own
#                     choices on a bar GraceUI filters itself (D262), 1.17's page in the browser alone, shown with a
#                     setting, gated and ribboned (D258), 1.16's
#                     stream's filter bar (D257), 1.15's header switch (D256), 1.13's
#                     quick switches and live pages (D252), 1.12's document block, prose field and report preview's
#                     command (D251), 1.11's filter bar (D250), 1.10's foot (D248), 1.8's sensitive commands and
#                     settings (D221), 1.7's editor block (D217), 1.6's slow commands (D216), 1.5's topic families and
#                     master list (D215), 1.3's chip and live status (D202) and 1.2's row actions, row secrets, a form
#                     and pickers (D192 to D196)
# Of a space (GraceUI's protocol.toml).
MOST_COMMANDS = {"commands": 64, "sensitive_commands": 32, "download_commands": 4, "file_commands": 4}
SPACE_FIELDS = ("id", "name", "settings_schema", "commands", "slow_commands", "sensitive_commands", "download_commands",
                "file_commands", "quick", "scope", "finds")
PAGE_FIELDS = ("id", "category", "name", "description", "help", "related", "increment", "tag", "actions", "master",
               "tabs", "sections", "live", "browser_only", "shown_with", "gate", "ribbon", "pc_only", "flow", "scoped")
SETTING_FIELDS = ("key", "type", "default", "min", "max", "step", "unit", "choices", "choices_from", "third", "label",
                  "help", "synonyms", "home", "effect", "availability", "locked", "sensitive", "with", "example",
                  "preview")
DELIMITER = ")space\""


class SourceError(Exception):
    pass


def only(where, table, fields):
    unknown = sorted(set(table) - set(fields))
    if unknown:
        raise SourceError(f"{where} has fields the format does not know: {', '.join(unknown)}")


def documents(text):
    source = tomllib.loads(text)
    only("the source", source, ("space", "topic", "category", "setting", "page", "graph"))
    space = source.get("space")
    if not isinstance(space, dict) or space.get("id") != "eldennet":
        raise SourceError("the source has no [space] with the id eldennet")
    only("[space]", space, SPACE_FIELDS)
    pages = []
    for page in source.get("page", []):
        only(f"page {page.get('id')}", page, PAGE_FIELDS)
        pages.append({k: page[k] for k in PAGE_FIELDS if k in page})
    space_pages = {
        "space": space["id"],
        "name": space["name"],
        "minor": PROTOCOL_MINOR,
        "categories": source.get("category", []),
        "pages": pages,
        "topics": source.get("topic", []),
        "commands": space.get("commands", []),
    }
    for optional in ("slow_commands", "sensitive_commands", "download_commands", "file_commands", "quick", "scope", "finds"):
        if optional in space:
            space_pages[optional] = space[optional]
    within(space_pages, "space.toml")
    if "graph" in source:
        space_pages["graphs"] = source["graph"]  # each [[graph]] of the space's (GraceUI D361)
    settings = []
    for entry in source.get("setting", []):
        only(f"setting {entry.get('key')}", entry, SETTING_FIELDS)
        one = dict(entry)
        one.setdefault("synonyms", [])
        one.setdefault("locked", False)
        settings.append({k: one[k] for k in SETTING_FIELDS if k in one})
    canonical = json.dumps(settings, ensure_ascii=False, separators=(",", ":"), sort_keys=True)
    description = {
        "schema": {"number": space.get("settings_schema", 1),
                   "hash": hashlib.sha256(canonical.encode("utf-8")).hexdigest()[:16]},
        "settings": settings,
    }
    return space_pages, description


def within(space_pages, where):
    """GraceUI refuses a space's pages whole for one command too many, so the build does it first (protocol.toml)."""
    for name, most in MOST_COMMANDS.items():
        have = len(space_pages.get(name, []))
        if have > most:
            raise SourceError(f"{where}: {have} {name}, and GraceUI takes {most}: let one command do two things' work")


# ---- The pages with the game closed (off_game.toml).

def texts(value):
    """Every text under a value, in order."""
    if isinstance(value, str):
        yield value
    elif isinstance(value, dict):
        for v in value.values():
            yield from texts(v)
    elif isinstance(value, list):
        for v in value:
            yield from texts(v)


def said(value, words, used):
    """The value with each whole text that `words` names said otherwise; one said as nothing leaves its list."""
    if isinstance(value, str):
        if value not in words:
            return value
        used.add(value)
        return words[value]
    if isinstance(value, dict):
        return {k: said(v, words, used) for k, v in value.items()}
    if isinstance(value, list):
        out = [said(v, words, used) for v in value]
        return [new for old, new in zip(value, out) if new != "" or old == ""]
    return value


def without(items, ids, where, key="id"):
    """The items but those `ids` names, each of which must be there."""
    missing = sorted(set(ids) - {i.get(key) for i in items})
    if missing:
        raise SourceError(f"off_game: {where} has no {', '.join(missing)}")
    return [i for i in items if i.get(key) not in ids]


def split(names, parts, kind):
    """["<page>/<id>", ...] by page; every name has as many parts as `parts`."""
    out = {}
    for name in names:
        at = name.split("/")
        if len(at) != parts:
            raise SourceError(f"off_game: {kind} {name} has not {parts} parts")
        out.setdefault(at[0], []).append(at[1:])
    return out


def sections_of(page):
    """Each list of sections a page has: its own, and each tab's."""
    if "sections" in page:
        yield page["sections"]
    for tab in page.get("tabs", []):
        yield tab["sections"]


DESCRIPTION_MAX = 160  # GraceUI refuses a space with a page's description longer than this


def off_game(space_pages, settings, text):
    """The `space_pages` of the dashboard with the game closed (proposal 0014 §7)."""
    source = tomllib.loads(text)
    only("off_game.toml", source, ("leave", "note", "scope", "topic", "section", "commands", "map", "page", "say"))
    leave = source.get("leave", {})
    only("off_game.toml's [leave]", leave, ("pages", "quick", "actions", "row_actions", "tabs", "sections", "blocks"))
    full = space_pages
    out = copy.deepcopy(full)

    # What is left out: pages, with the links to them and a category they empty; then parts of the others.
    gone = leave.get("pages", [])
    out["pages"] = without(out["pages"], gone, "the space")
    for category in out["categories"]:
        category["pages"] = [p for p in category["pages"] if p not in gone]
    out["categories"] = [c for c in out["categories"] if c["pages"]]
    by_id = {p["id"]: p for p in out["pages"]}
    actions, tabs = split(leave.get("actions", []), 2, "action"), split(leave.get("tabs", []), 2, "tab")
    sections, blocks = split(leave.get("sections", []), 2, "section"), split(leave.get("blocks", []), 3, "block")
    row_actions = split(leave.get("row_actions", []), 3, "row action")
    for page_id in [*actions, *row_actions, *tabs, *sections, *blocks]:
        if page_id not in by_id:
            raise SourceError(f"off_game: there is no page {page_id}")
    for page in out["pages"]:
        if "related" in page:
            page["related"] = [r for r in page["related"] if r not in gone]
        want = [a for (a,) in actions.get(page["id"], [])]
        found = set()
        for holder in [page, *(s for group in sections_of(page) for s in group)]:
            if "actions" in holder:
                found |= {a["id"] for a in holder["actions"]} & set(want)
                holder["actions"] = [a for a in holder["actions"] if a["id"] not in want]
                if not holder["actions"]:
                    del holder["actions"]
        if found != set(want):
            raise SourceError(f"off_game: {page['id']} has no action {', '.join(sorted(set(want) - found))}")
        for section, action in row_actions.get(page["id"], []):
            held = [b for group in sections_of(page) for s in group if s["id"] == section
                    for b in s.get("blocks", []) if any(a["id"] == action for a in b.get("row_actions", []))]
            if not held:
                raise SourceError(f"off_game: {page['id']}/{section} has no row action {action}")
            for block in held:
                block["row_actions"] = [a for a in block["row_actions"] if a["id"] != action]
                if not block["row_actions"]:
                    del block["row_actions"]
        if page["id"] in tabs:
            lost_tabs = [t for (t,) in tabs[page["id"]]]
            page["tabs"] = without(page["tabs"], lost_tabs, page["id"])
            if "optional" in page.get("flow", {}):
                page["flow"]["optional"] = [t for t in page["flow"]["optional"] if t not in lost_tabs]
        want = {s for (s,) in sections.get(page["id"], [])}
        for group in sections_of(page):
            held = want & {s["id"] for s in group}
            group[:] = [s for s in group if s["id"] not in held]
            want -= held
            if not group:
                raise SourceError(f"off_game: {page['id']} keeps a list of sections with none in it")
        if want:
            raise SourceError(f"off_game: {page['id']} has no section {', '.join(sorted(want))}")
        for section, topic in blocks.get(page["id"], []):
            at = [s for group in sections_of(page) for s in group if s["id"] == section]
            if not at or not any(b.get("topic") == topic for b in at[0]["blocks"]):
                raise SourceError(f"off_game: {page['id']} has no block {section}/{topic}")
            at[0]["blocks"] = [b for b in at[0]["blocks"] if b.get("topic") != topic]
            if not at[0]["blocks"]:
                raise SourceError(f"off_game: {page['id']}/{section} keeps no block")
    if "quick" in out:
        out["quick"] = without(out["quick"], leave.get("quick", []), "quick")
        if not out["quick"]:
            del out["quick"]

    # Its words in the pages' places, then what is only here, whose words are its own.
    words = {}
    for one in source.get("say", []):
        only("off_game.toml's [[say]]", one, ("from", "to"))
        if one["from"] in words:
            raise SourceError(f"off_game: said twice: {one['from']}")
        words[one["from"]] = one["to"]
    used = set()
    out["pages"] = said(out["pages"], words, used)
    if unused := sorted(set(words) - used):
        raise SourceError(f"off_game: no page says: {unused[0]}")
    note = source.get("note", {})
    only("off_game.toml's [note]", note, ("text", "pages"))
    by_id = {p["id"]: p for p in out["pages"]}
    for page_id in note.get("pages", []):
        if page_id not in by_id:
            raise SourceError(f"off_game: there is no page {page_id}")
        page = by_id[page_id]
        page["description"] += " " + note["text"]
        if len(page["description"].encode()) > DESCRIPTION_MAX:
            raise SourceError(f"off_game: {page_id}'s description with the note is over {DESCRIPTION_MAX} bytes: "
                              "give it shorter words by a [[say]]")
    for one in source.get("section", []):
        section = {k: v for k, v in one.items() if k not in ("page", "after")}
        groups = list(sections_of(by_id[one["page"]])) if one["page"] in by_id else []
        at = [(g, i) for g in groups for i, s in enumerate(g) if s["id"] == one["after"]]
        if len(at) != 1:
            raise SourceError(f"off_game: there is no section {one['page']}/{one['after']}")
        at[0][0].insert(at[0][1] + 1, section)
    for one in source.get("page", []):  # a page that is only here, after another of its category
        where = f"off_game: page {one.get('id')}"
        only(where, one, (*PAGE_FIELDS, "after"))
        category = next((c for c in out["categories"] if c["id"] == one["category"]), None)
        if category is None or one.get("after") not in category["pages"]:
            raise SourceError(f"{where}: {one['category']} has no page {one.get('after')} to stand after")
        if one["id"] in {p["id"] for p in full["pages"]} | {p["id"] for p in out["pages"]}:
            raise SourceError(f"{where} is there already")
        if len(one["description"].encode()) > DESCRIPTION_MAX:
            raise SourceError(f"{where}'s description is over {DESCRIPTION_MAX} bytes")
        category["pages"].insert(category["pages"].index(one["after"]) + 1, one["id"])
        at = next(i for i, p in enumerate(out["pages"]) if p["id"] == one["after"])
        out["pages"].insert(at + 1, {k: one[k] for k in PAGE_FIELDS if k in one})
    if "map" in source:  # the maps its own pages draw (GraceUI D295): the game's pages have none so far
        if "maps" in full:
            raise SourceError("off_game: the game's pages have maps of their own now: say which of them stay")
        out["maps"] = source["map"]
    if "scope" in source:
        only("off_game.toml's [scope]", source["scope"], ("label",))
        out["scope"] = {**out["scope"], **source["scope"]}

    # A topic or a command that only what is left out used goes too.
    parts = ("pages", "quick", "scope", "graphs")
    before = {s for part in parts for s in texts(full.get(part, []))}
    after = {s for part in parts for s in texts(out.get(part, []))}
    lost = before - after
    out["topics"] = [t for t in out["topics"] if t["id"] not in lost] + source.get("topic", [])
    for optional in ("commands", "slow_commands", "sensitive_commands", "download_commands", "file_commands"):
        if optional in out:
            out[optional] = [c for c in out[optional] if c not in lost]
            if not out[optional] and optional != "commands":
                del out[optional]

    # The commands of what is only here, each with a place that sends it and new to the pages.
    here = source.get("commands", {})
    only("off_game.toml's [commands]", here, ("names", "sensitive"))
    sent = {s for part in ("pages", "quick") for s in texts(out.get(part, []))}
    for name in here.get("names", []):
        if name in full["commands"] or name not in sent:
            raise SourceError(f"off_game: the command {name} is the game's own, or nothing here sends it")
    if unknown := sorted(set(here.get("sensitive", [])) - set(here.get("names", []))):
        raise SourceError(f"off_game: {unknown[0]} is no command of [commands]")
    out["commands"] = out["commands"] + here.get("names", [])
    if here.get("sensitive"):
        out["sensitive_commands"] = out.get("sensitive_commands", []) + here["sensitive"]
    within(out, "off_game")

    # Nothing left names what is gone.
    names = {c["id"]: c["name"] for c in full["categories"]}
    for page in full["pages"]:
        if page["id"] not in gone:
            continue
        mention = f"{names[page['category']]} › {page['name']}"
        for one in texts({k: v for k, v in out.items() if k != "topics"}):
            if one == page["id"] or mention in one:
                raise SourceError(f"off_game: {mention} is left out, and this names it: {one}")
    homes = {s["home"] for s in settings if s.get("home")} - {p["id"] for p in out["pages"]}
    if homes:
        raise SourceError(f"off_game: settings live on pages left out: {', '.join(sorted(homes))}")
    return out


def pretty(value):
    return json.dumps(value, ensure_ascii=False, indent=2) + "\n"


def compact(value):
    return json.dumps(value, ensure_ascii=False, separators=(",", ":"))


def space_cpp(space_pages, closed, description):
    pages, settings, off = compact(space_pages), compact(description), compact(closed)
    if DELIMITER in pages or DELIMITER in settings or DELIMITER in off:
        raise SourceError("the space's text holds the raw string's delimiter")
    return "\n".join([
        "// SPDX-License-Identifier: MIT",
        "// Generated by tools/pages/build.py from src/en-overlay/pages/space.toml: do not edit (PAGES §2; GraceUI D160).",
        "// EldenNet's page data and settings description, as the protocol's JSON, for register_pages (space.hpp); the",
        "// page data with the game closed is off_game.toml's (proposal 0014 §7).",
        '#include "en/overlay/space.hpp"',
        "",
        "#if defined(__clang__)",  # past 65,536 bytes each, as cmake/embed_files.cmake's literals may be, and why there
        '#pragma clang diagnostic ignored "-Woverlength-strings"',
        "#endif",
        "",
        "namespace en::overlay {",
        "",
        "namespace {",
        "",
        f'constexpr std::string_view kPages = R"space({pages}){DELIMITER[1:]};',
        f'constexpr std::string_view kOffGame = R"space({off}){DELIMITER[1:]};',
        f'constexpr std::string_view kSettings = R"space({settings}){DELIMITER[1:]};',
        "",
        "}  // namespace",
        "",
        "std::string_view space_pages() noexcept { return kPages; }",
        "std::string_view off_game_pages() noexcept { return kOffGame; }",
        "std::string_view settings_description() noexcept { return kSettings; }",
        "",
        "}  // namespace en::overlay",
        "",
    ])


def run(argv):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="fail if an output is not what the source builds")
    args = parser.parse_args(argv)
    try:
        space_pages, description = documents(SOURCE.read_text(encoding="utf-8"))
        closed = off_game(space_pages, description["settings"], OFF_GAME.read_text(encoding="utf-8"))
        outputs = {PAGES_JSON: pretty(space_pages), SETTINGS_JSON: pretty(description), OFF_GAME_JSON: pretty(closed),
                   SPACE_CPP: space_cpp(space_pages, closed, description)}
    except (SourceError, tomllib.TOMLDecodeError, KeyError, TypeError, OSError) as error:
        print(f"pages: {error}", file=sys.stderr)
        return 1
    if args.check:
        stale = [p for p, text in outputs.items() if not p.is_file() or p.read_text(encoding="utf-8") != text]
        for path in stale:
            print(f"pages: {path.relative_to(ROOT).as_posix()} is not what the source builds: run "
                  "python3 -I tools/pages/build.py", file=sys.stderr)
        if not stale:
            print("pages: ok (eldennet: %d pages, %d of them with the game closed, %d settings)" %
                  (len(space_pages["pages"]), len(closed["pages"]), len(description["settings"])))
        return 1 if stale else 0
    for path, text in outputs.items():
        path.parent.mkdir(exist_ok=True)
        path.write_text(text, encoding="utf-8")
    print("pages: wrote " + ", ".join(p.relative_to(ROOT).as_posix() for p in outputs))
    return 0


if __name__ == "__main__":
    sys.exit(run(sys.argv[1:]))
