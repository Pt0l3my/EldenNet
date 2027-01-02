#!/usr/bin/env python3
"""Reads eldennet.log as a story: could anyone talk, from when, and what stood in the way.

  python3 -I tools/calls/play.py eldennet.log            each run: its answer in words, then its story
  python3 -I tools/calls/play.py LOGS_FOLDER --last      the newest run alone, from EldenNet's `logs` folder
  python3 -I tools/calls/play.py EldenNet-logs-....7z    the same from what System › Logs' Pack all logs makes

A run begins at a `boot` line. The story keeps the lines that bear on a talk (the start, the reader, the gate, the
talk key and what came of it, faults), with the seconds since the game started; what repeats is counted, not repeated.
Where GraceUI's own log lies beside it, the end says what drawing cost in its session (GraceUI 0.2.179 on).
The answer is worked out from those lines alone. Nothing is written, and nothing is asked of the network.
"""
import argparse
import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import packed  # noqa: E402  (beside this file: -I leaves its folder out)

# Each row opens with the date and time since play.7; an older log has none.
LINE = re.compile(r"^(?:\[[0-9-]{10} [0-9:.]{12}\] )?ELDENNET ([a-z_0-9]+)((?: [a-z_0-9]+=\S*)*)\s*$")
# The seven parts of the game a conversation needs (en-core's conversation.cpp).
NEEDED = ("session", "world", "player", "flags", "ui", "place", "params")
# What a press of the talk key came to, in words (en-core's KeyNote; the rest say themselves).
KEYS = {
    "opened": "the box opened", "free": "the box opened with nobody at hand",
    "again": "the box opened again", "retarget": "the talk moved to them",
    "call": "a call-out's box", "nobody": "nobody we know was near", "mute": "one with nothing to say",
    "chat_off": "talking is switched off", "held": "the content held it", "not_active": "EldenNet was not ready",
    "talk_rest": "less than 3 s after the game's own talk", "just_met": "less than 3 s after coming near",
    "hud": "the game's own screen was not plain", "menu": "a menu was up", "hostiles": "a foe was near",
    "combat": "in a fight", "boss": "in a boss fight", "player": "riding or dead",
    "native_talk": "the game was talking",
}
TOLD = {
    "key", "gate", "first_reading", "group", "waits_long", "waits_for", "unknown", "readings", "chat", "commit",
    "conversation", "llm", "bark", "ai_config", "content_load", "store_open", "store_failed", "store_tripped",
    "banner", "second_copy", "overlay", "stall", "anticheat", "ersc", "crash", "object", "change", "reader",
    "discovery", "settings_problem", "connect", "part_fault", "core_fault", "core_ended", "bark_note", "floating",
    "floating_run", "joints", "pools_off", "logs_pack", "cost", "answers", "game_talk", "game_lines",
    "answer_held", "own_list", "wares", "said_again", "game_question", "own_answer", "talk_key",
    "way", "turn", "beside", "hand", "buy", "sell", "own_goods",
}
# A part of the core that an error of its own can stop (core.hpp's Part), in words.
PARTS = {"conversation": "talks", "remarks": "what is said unasked", "memories": "the memories",
         "lines": "the lines written ahead"}
# DESIGN §1.3's targets that a log can speak of: C3's for the reader's step in microseconds, and C5's for the first page
# of an answer in milliseconds, by where the talk's model runs (en-proto's perf.hpp and traces.hpp).
STEP_US = (150, 500)
FRAME_US = 500
PAGE_MS = {"0": (1600, 3000), "1": (2500, 4500)}
# Why a line said unasked was let go before it showed (en-core's BarkNote, UiEvent::BarkDropped).
DROPS = {"late": "too late", "offscreen": "its speaker far off and out of sight", "gone": "its speaker gone",
         "epoch": "the moment over", "another": "another line came first"}


# Why none of a talk's lines was named before the game said them (the shell's TalkReading and win/game_lines.cpp).
UNNAMED = {"asking": "no answer yet", "late": "no answer in time", "failed": "the reader had no answer",
           "empty": "read, and no line found", "flags": "the game's flags not read",
           "words": "the game's words not read", "choice": "it began at a choice", "unseen": "nobody asked"}


def times(n):
    return f"{n} time{'s' if n != 1 else ''}"


def runs(text):
    """Every run of the log, each a list of (kind, fields, t in ms). A line of another form is passed over."""
    out = []
    for raw in text.splitlines():
        m = LINE.match(raw)
        if not m:
            continue
        f = dict(p.split("=", 1) for p in m.group(2).split())
        t = int(f.pop("t", "0")) if f.get("t", "0").isdigit() else 0
        if m.group(1) == "log":  # the line each file begins with (since prealpha.8): the build, which `boot` has too
            continue
        if m.group(1) == "boot" or not out:
            out.append([])
        out[-1].append((m.group(1), f, t))
    return out


def seconds(ms):
    return f"{ms / 1000:.1f} s"


def held(ok):
    return "within the target" if ok else "over the target"


def measures(run):
    """What the run says of the release's own criteria (DESIGN §1.3): time played, cost and speed. The figures are a
    whole session's, so the last lines hold all of them."""
    said, since, played, end = [], None, 0, 0
    last, held_mb = {}, []
    for kind, f, t in run:
        end = max(end, t)
        if kind == "change" and f.get("what") == "phase":
            if since is not None:
                played, since = played + t - since, None
            if f.get("to") == "in_world":
                since = t
        elif kind in ("cost", "answers"):
            last[kind] = {k: int(v) for k, v in f.items() if v.isdigit()}
            if kind == "cost" and last[kind].get("process_mb"):
                held_mb.append((t, last[kind]["process_mb"]))
    if since is not None:
        played += end - since
    if played:
        said.append(f"In the world for {played / 60000:.0f} minutes (C1).")
    c = last.get("cost")
    if c and c.get("steps"):
        mean, p99 = c.get("mean_us", 0), c.get("p99_us", 0)
        said.append(f"The reader's step: {mean / 1000:.2f} ms on average, 99 in 100 within {p99 / 1000:.2f} ms, "
                    f"{held(mean <= STEP_US[0] and p99 <= STEP_US[1])} (C3); the core's: "
                    f"{c.get('core_mean_us', 0) / 1000:.2f} ms, 99 in 100 within "
                    f"{c.get('core_p99_us', 0) / 1000:.2f} ms, the longest {c.get('core_max_us', 0) / 1000:.1f} ms.")
    if c and c.get("frames"):
        p99 = c.get("frame_p99_us", 0)
        said.append(f"Words over heads: {c['frames']} frames of the game's, {c.get('frame_mean_us', 0) / 1000:.2f} ms of "
                    f"each on average, 99 in 100 within {p99 / 1000:.2f} ms, {held(p99 <= FRAME_US)} (C3).")
    if len(held_mb) > 1:
        (first, was), (then, now) = held_mb[0], held_mb[-1]
        said.append(f"The whole game, its mods with it, held {was} MB at {first / 60000:.0f} minutes and {now} MB at "
                    f"{then / 60000:.0f}, {max(mb for _, mb in held_mb)} MB at most.")
    a = last.get("answers")
    if a and "page_median_ms" in a:
        median, p90 = PAGE_MS[str(a.get("local", 0))]
        slow = a.get("page_p90_ms")
        ok = a["page_median_ms"] <= median and (slow is None or slow <= p90)
        where = "on a server of the player's own" if a.get("local") else "in the cloud"
        said.append(f"The first page of {a.get('shown', 0)} answers: half within "
                    f"{a['page_median_ms'] / 1000:.1f} s" +
                    (f", nine in ten within {slow / 1000:.1f} s" if slow is not None else "") +
                    f", {held(ok)} for a model {where} (C5).")
    return said


# GraceUI's lines of what its drawing took (its docs/release.md): each counts from its session's first frame, so the
# last of a kind holds the whole session. The number after "over" is that kind's own target.
DRAWN = re.compile(r"GraceUI: frame times in (\d+) s: (.+?): (.+)$")
FRAMES = re.compile(r"(\d+) frames, ([\d.]+) ms median, ([\d.]+) p99, ([\d.]+) worst(?:, (\d+) over ([\d.]+))?")


def drawn(text):
    """What GraceUI's log says of its drawing, in words; nothing where it holds no such line."""
    last, whole = {}, 0
    for raw in text.splitlines():
        m = DRAWN.search(raw.strip())
        if m:
            whole = max(whole, int(m.group(1)))
            last[m.group(2)] = m.group(3)
        elif " starting (ABI" in raw:  # another session in the same file
            last, whole = {}, 0
    out = []
    for kind, words in last.items():
        f = FRAMES.match(words)
        if not f:
            out.append(f"{kind}: {words}")
            continue
        n, p99, over = int(f.group(1)), float(f.group(3)), f.group(6)
        out.append(f"{kind}: {n} frames, 99 in 100 within {p99:.2f} ms, the longest {float(f.group(4)):.2f} ms" +
                   (f", {held(p99 <= float(over))} of {float(over):.2f} ms" if over else ""))
    return [f"GraceUI's drawing in {whole / 60:.0f} minutes:"] + ["  " + s for s in out] if out else []


def number(f, key):
    return int(f[key]) if f.get(key, "").isdigit() else 0


def middle(values):
    v = sorted(values)
    return (v[(len(v) - 1) // 2] + v[len(v) // 2]) / 2


def taken(run):
    """The game's own talk in the person's own words (O267): how often a version was ready when the game came to its
    line, by how much, and what the reader of the game's talk scripts made of it and cost."""
    notes = [f for k, f, _ in run if k == "game_talk"]
    lines = [f for k, f, _ in run if k == "game_lines"]
    if not notes and not lines:
        return []

    def of(what):
        return [f for f in notes if f.get("what") == what]

    def good(rows):
        return [f for f in rows if f.get("ok") == "1"]

    said = []
    met, came = of("met"), of("answered")
    if notes:
        s = f"The game's own talk: {times(len(of('begun')))}, and {len(met)} passages of it reached"
        if met:
            ready = good(met)
            s += f"; a version stood ready for {len(ready)} of them"
            if ready:
                early = [number(f, "ms") for f in ready]
                s += (f", half of the time {middle(early) / 1000:.1f} s before it was needed, "
                      f"at least {min(early) / 1000:.1f} s")
        said.append(s + ".")
    if of("asked"):
        s = f"Passages asked of the model: {len(of('asked'))}; {len(good(came))} came back good"
        if good(came):
            ms = [number(f, "ms") for f in good(came)]
            s += f", half within {middle(ms) / 1000:.1f} s, the slowest after {max(ms) / 1000:.1f} s"
        said.append(s + f", {len(came) - len(good(came))} failed or were refused.")
    if of("chosen"):
        chosen = of("chosen")
        said.append(f"Answers chosen in the game's lists: {len(chosen)}, {len(good(chosen))} of them known.")
    if of("undrawn"):
        said.append(f"Pages of ours that never came on the screen: {len(of('undrawn'))}.")
    ends = {}
    for f in lines:
        if f.get("what") in ("known", "unknown", "late"):
            ends.setdefault(f["what"], []).append(number(f, "ms"))
    if ends:
        said.append("What the talk's reading came to: " + ", ".join(
            f"{len(v)} {k} (half within {middle(v) / 1000:.1f} s)" for k, v in ends.items()) + ".")
    stretches = [f for f in lines if f.get("what") == "said"]
    # Two places of the game's say what was chosen: the list's number, and the window's own, which has a question's too.
    for count, among, whose in (("chose", "on_offer", "game's own number"), ("picked", "picked_on_offer", "window's own number")):
        chose = sum(number(f, count) for f in stretches)
        if chose:
            known = sum(number(f, count) for f in stretches if number(f, "offers"))
            said.append(f"Choices that the {whose} showed: {chose}; the answers on offer were known for {known}, and "
                        f"{sum(number(f, among) for f in stretches)} of these were one of them.")
    heard = [f for f in stretches if number(f, "said")]
    if heard:
        firsts = [number(f, "first") for f in heard if number(f, "named")]
        s = f"The game itself spoke {times(len(heard))}"
        if firsts:
            s += (f"; with its lines named beforehand {times(len(firsts))}: it began with the first of them "
                  f"{times(firsts.count(1))}, with another {times(sum(n > 1 for n in firsts))} and with none of them "
                  f"{times(firsts.count(0))}")
        lines_said = sum(number(f, "said") for f in heard if number(f, "named"))
        if lines_said:
            s += f"; {sum(number(f, 'in_order') for f in heard)} of its {lines_said} lines came as named, in their order"
        said.append(s + ".")
        why = {}
        for f in heard:
            if not number(f, "named"):
                w = UNNAMED.get(f.get("none"), "the log doesn't say why")
                why[w] = why.get(w, 0) + 1
        if why:
            said.append("Where none of its lines was named: " +
                        ", ".join(f"{w} ({n})" for w, n in sorted(why.items(), key=lambda x: (-x[1], x[0]))) + ".")
    unseen = sum(f.get("what") == "unseen" for f in lines)
    if unseen:
        said.append(f"Talks with somebody whose body the readings didn't have: {unseen}.")
    halts, kinds, stops, opened, stays = {}, {}, {}, [], {}
    for f in lines:
        if f.get("what") == "stay":
            what = f'{"c" if f.get("calling") == "1" else ""}{number(f, "question")}:{f.get("asked", "?")}:{f.get("with", "-")}'
            stays[what] = stays.get(what, 0) + 1
        if f.get("what") != "reader":
            continue
        if f.get("does") == "road":
            halts[f.get("how", "?")] = halts.get(f.get("how", "?"), 0) + 1
            if "asks" in f:
                kinds[number(f, "asks")] = kinds.get(number(f, "asks"), 0) + 1
        elif f.get("does") == "stopped":
            stops[f.get("how", "?")] = stops.get(f.get("how", "?"), 0) + 1
        elif f.get("does") == "opened":
            opened.append(number(f, "ms"))
    if opened:
        said.append(f"The reader of the talk scripts was open after {opened[0] / 1000:.1f} s.")
    if halts:
        said.append("Its answers halted at: " + ", ".join(f"{k} ({n})" for k, n in sorted(halts.items())) + ".")
    if kinds:
        said.append("Questions of the scripts that it can't answer, by their number: " +
                    ", ".join(f"{k} ({n})" for k, n in sorted(kinds.items())) + ".")
    if stays:
        most = sorted(stays.items(), key=lambda x: (-x[1], x[0]))
        said.append("Where the scripts stay they ask (question:how:with, c for one that waits for a part it called): " +
                    ", ".join(f"{k} ({n})" for k, n in most[:12]) +
                    (f" and {len(most) - 12} more" if len(most) > 12 else "") + ".")
    if stops:
        said.append("It stopped: " + ", ".join(f"{k} ({n})" for k, n in sorted(stops.items())) + ".")
    use = [f for f in lines if f.get("what") == "reader_use"]
    if use:
        said.append(f"It held {max(number(f, 'most_kb') for f in use) / 1024:.0f} MB at most and used "
                    f"{number(use[-1], 'cpu_ms') / 1000:.1f} s of the processor.")
    words = [f for f in lines if f.get("what") == "words" and f.get("state") in ("ready", "off")]
    if words:
        f = words[-1]
        said.append("The game's own words could be read." if f["state"] == "ready" else
                    f"The game's own words could not be read (sheet {f.get('sheet', '?')}, text {f.get('text', '?')}, "
                    f"table {f.get('table', '?')}).")
    found = {}
    for f in lines:
        if f.get("what") == "texts":
            at = found.setdefault((f.get("of") == "answers", number(f, "table")), [0, 0, 0])
            at[0] += number(f, "read")
            at[1] += number(f, "none") + number(f, "unread")
            at[2] = max(at[2], number(f, "longest"))
    for (answers, table), (read, out, longest) in sorted(found.items()):
        where = f"in the game's table {table}" if table else "in none of the tables"
        said.append(f"Words of its {'answers' if answers else 'lines'} {where}: {read} read" +
                    (f", {out} without words or not read" if out else "") +
                    (f", the longest {longest} characters" if longest else "") + ".")
    return said


def hidden(run):
    """The game's own lines hidden while the person says them (O267): the silent sounds found in the player's own game, the
    rows that stood hidden, and those that were the game's after all."""
    notes = [f for k, f, _ in run if k == "hand"]

    def of(what):
        return [f for f in notes if f.get("what") == what]

    said = []
    for f in of("missing")[:1]:
        said.append("The game's own lines could not be hidden: " +
                    ("the file that writes isn't made for it" if f.get("why") == "kind" else
                     f"the file that writes was not taken ({f.get('why', '?')})") + ".")
    for f in of("sounds")[-1:]:
        found = [number(f, k) for k in ("long_ms", "short_ms") if number(f, k)]
        said.append("Silent sounds of the game's own: " +
                    (" and ".join(f"{ms / 1000:.1f} s" for ms in found) if found else
                     f"none, so no line of its was hidden ({f.get('why', f.get('how', '?'))})") + ".")
    rows = of("rows")
    if rows:
        def count(key):
            return sum(number(f, key) for f in rows)
        s = (f"Lines of the game's that stood hidden: {count('held')}, at most {max(number(f, 'most') for f in rows)} at "
             f"one time")
        for key, words in (("changed", "given the other silence"), ("late", "begun before they were hidden, so the game's"),
                           ("refused", "refused by the file that writes"), ("lost", "taken back by the game or the file")):
            s += f"; {count(key)} {words}" if count(key) else ""
        said.append(s + ".")
    if of("stopped"):
        said.append("The file that writes stopped, and put back what it had.")
    return said


# Why nothing is known of a person's own list (the shell's RowsReading) or of a shop's goods (Wares).
UNREAD = {"failed": "the reader had no answer", "flags": "the game's flags not read", "late": "no answer in time",
          "unread": "the game's table not read"}


def offered(run):
    """What a person's own menu in the game was read as, and a shop's goods (O285): counts, as the log has no more. The
    places in the game's tables are leads until one look in play has shown them right, so what speaks for or against one
    is said here."""
    lists = [f for k, f, _ in run if k == "own_list"]
    wares = [f for k, f, _ in run if k == "wares"]
    said = []

    def unread(rows):
        why = {}
        for f in rows:
            if f.get("what") in UNREAD:
                why[UNREAD[f["what"]]] = why.get(UNREAD[f["what"]], 0) + 1
        return ", ".join(f"{w} ({n})" for w, n in sorted(why.items(), key=lambda at: (-at[1], at[0])))

    known = [f for f in lists if f.get("what") == "known"]
    if any(f.get("what") != "window" for f in lists):  # windows() tells those
        by = {}
        for f in known:
            by.setdefault(number(f, "row"), []).append(f)
        s = f"Lists of people's own read: {len(known)}, of {len(by)} {'person' if len(by) == 1 else 'people'}"
        for row, seen in sorted(by.items()):
            f = max(seen, key=lambda at: number(at, "held"))
            leads = ", ".join(f"{number(f, k)} to {w}" for k, w in (
                ("talk", "a talk"), ("shop", "a shop"), ("other", "something else"), ("leave", "leaving"),
                ("unknown", "what isn't known")) if number(f, k))
            s += f"; row {row}: {number(f, 'held')}" + (f" of {number(f, 'entries')}" if number(f, "entries") else "")
            s += " entries hold at most"
            s += f" ({leads})" if leads else ""
            s += f", {number(f, 'mute')} without words" if number(f, "mute") else ""
            s += f", questions without an answer {f['asks']}" if "asks" in f else ""
        said.append(s + ".")
        if unread(lists):
            said.append(f"Lists that could not be read: {unread(lists)}.")

    tables = [f for f in wares if f.get("what") == "tables"]
    if tables and tables[-1].get("state") == "off":
        said.append(f"The game's tables of goods were refused (check {tables[-1].get('miss', '?')} of table "
                    f"{tables[-1].get('table', '?')}).")
    shops = [f for f in wares if f.get("what") == "goods"]
    if shops:
        f = max(shops, key=lambda at: number(at, "held"))
        kinds = ", ".join(f"{number(f, k)} {k}" for k in
                          ("goods", "weapons", "armour", "talismans", "ashes", "unknown") if number(f, k))
        s = (f"A shop's goods read {times(len(shops))}, first after {number(shops[0], 'ms') / 1000:.1f} s; the fullest has "
             f"{number(f, 'rows')} rows ({kinds}), {number(f, 'held')} for sale, {number(f, 'finite')} that run out")
        for key, word in (("unsure", "not sure"), ("nameless", "without a name"), ("strange", "paid otherwise")):
            s += f", {number(f, key)} {word}" if number(f, key) else ""
        said.append(s + ".")
        if number(f, "odd") or number(f, "unknown"):
            bare = (f" ({number(f, 'bare')} of them run out with no flag to count them)" if number(f, "bare") else "")
            said.append(f"Against the places in the shops' table: {number(f, 'odd')} rows where the number of pieces and "
                        f"the flag that counts them don't fit together{bare}, {number(f, 'unknown')} of no known kind.")
    if unread(wares):
        said.append(f"Shops whose goods could not be read: {unread(wares)}.")
    shown = [f for f in wares if f.get("what") == "shown"]
    if shown:
        said.append(f"Goods were looked at {times(len(shown))}, for {sum(number(f, 'ms') for f in shown) / 1000:.0f} s in "
                    f"all, with {sum(number(f, 'turns') for f in shown)} turns of the tabs; at most "
                    f"{max(number(f, 'pictures') for f in shown)} pictures and {max(number(f, 'words') for f in shown)} "
                    f"descriptions had come, {max(number(f, 'blank') for f in shown)} had no picture.")
    drawn_ = [f for f in wares if f.get("what") == "pictures"]
    if drawn_:
        n, ms = sum(number(f, "drawn") for f in drawn_), sum(number(f, "ms") for f in drawn_)
        said.append(f"Pictures of goods: {n} drawn" + (f", {ms / n:.0f} ms each" if n else "") +
                    f", the slowest {max(number(f, 'most_ms') for f in drawn_)} ms; "
                    f"{sum(number(f, 'missing') for f in drawn_)} not in the game's files.")
    places = {}
    for f in wares:
        if f.get("what") == "place" and number(f, "numbers"):
            places.setdefault(f.get("of", "?"), []).append(f)
    for kind, rows in places.items():
        share = lambda at: number(at, "pictured") / number(at, "numbers")
        best, own = max(rows, key=share), next((f for f in rows if f.get("own") == "1"), None)
        s = f"Where the pictures of {kind} stand: "
        if own is not None:
            s += (f"the layout's place {number(own, 'place')} has a picture for {number(own, 'pictured')} of "
                  f"{number(own, 'numbers')} numbers, " + ("so it is right" if share(own) >= 0.9 else "so it is wrong"))
        if own is None or (share(own) < 0.9 and best is not own):
            s += ("" if own is None else "; ") + (f"the best is place {number(best, 'place')} with {number(best, 'pictured')} "
                                                  f"of {number(best, 'numbers')}")
        said.append(s + ".")
    # Whether the goods of a kind go by the game's own number (the shell's WaresOrder), and which order the kinds have.
    orders = {}
    for f in wares:
        if f.get("what") == "order":
            orders.setdefault(f.get("of", "?"), []).append(f)
    for kind, rows in orders.items():
        own = next((f for f in rows if f.get("own") == "1"), None)
        others = [f for f in rows if f.get("own") != "1"]
        s = f"The order of {kind}: "
        if own is not None:
            s += (f"the layout's place {number(own, 'place')} " +
                  ("can be sorted by, and is" if own.get("holds") == "1" else
                   "can't be sorted by, so they stand as the game's table has them") +
                  f" ({number(own, 'held')} of {number(own, 'rows')} rows have a number, {number(own, 'numbers')} "
                  f"different ones; {number(own, 'sorts')} sorts of things in {number(own, 'runs')} stretches, by chance "
                  f"{number(own, 'chance')})")
        if others:
            s += ("" if own is None else "; ") + "other places that could be it: " + ", ".join(
                f"{number(f, 'place')} ({number(f, 'sorts')} sorts in {number(f, 'runs')} stretches, by chance "
                f"{number(f, 'chance')})" for f in others)
        said.append(s + ".")
    # Bytes that are the same for goods which stand together in that order, the game's thin lines LIKELY among them.
    aparts = {}
    for f in wares:
        if f.get("what") == "apart":
            aparts.setdefault((f.get("of", "?"), number(f, "by")), {})[number(f, "place")] = f
    for (kind, by), rows in aparts.items():
        said.append(f"Within {kind}, in order by place {by}, things that stand together share a byte at: " + ", ".join(
            f"{place} ({number(f, 'sorts')} sorts in {number(f, 'runs')} stretches of {number(f, 'rows')} rows, by chance "
            f"{number(f, 'chance')})" for place, f in rows.items()) + ".")
    for f in wares:
        if f.get("what") == "across":
            counts = ("what", "kinds", "rows", "runs", "chance", "t", "ms")
            tabs = sorted((int(v), k) for k, v in f.items() if k not in counts and v.isdigit())
            n = number(f, "kinds")
            said.append(f"The kinds by their middle numbers: {', '.join(k for _, k in tabs)} ({number(f, 'runs')} "
                        f"stretches in {number(f, 'rows')} rows of {n} table{'' if n == 1 else 's'}, by chance "
                        f"{number(f, 'chance')}).")
    return said


# How it was known which of a talk's lists or questions stood on the screen, or why it wasn't (the shell's OpenQuestion).
WINDOWS = {"first": "the first of the talk", "behind": "behind what was chosen", "back": "the one before, or one above it",
           "only": "no other has so many lines"}
UNTOLD = {"none": "none of the lists it knows fits", "several": "more than one could be it", "unsure": "a line hangs on "
          "something nobody knows", "late": "gone before that was known", "doubt": "a wrong one was told before"}
# How an answer given by the game's own keys ended, and what became of a tap that didn't arrive.
TALKS_ENDED = {"opened": "the talk began", "not_offered": "the game offered none with them",
               "other_act": "the game offered something else there first",
               "player": "the player pressed something, or the screen went", "refused": "GraceUI gave no key", "unheard": "the game did nothing with the key",
               "stopped": "broken off: a fight, a menu, the switch"}
KEYS_ENDED = {"done": "chosen, and the game said so", "gone": "the window went first",
              "changed": "it was another window by then", "lost": "the light didn't go where it was sent",
              "player": "broken off: a key of the player's, the box closed, a fight",
              "refused": "the player hasn't allowed it in GraceUI", "late": "out of time",
              "wrong": "another line was chosen",
              "page": "chosen, and the game's next page was up before it said which line"}
# What became of a page of the game's own that the player asked for from our screen or in words (en-core's way_in.hpp).
WAYS_ENDED = {"chosen": "the entry found on their list and chosen", "far": "the game offers no talk from there",
              "other_act": "the game offers something else there first",
              "by_hand": "left to the player's hand", "gone": "a fight, a menu, the switch or the talk's end came "
              "first",
              "no_entry": "no such entry on their list"}
# Somebody turned to the player (O261): how that ended (win/turned.cpp) and for what (en-core's turning.hpp).
TURNS_ENDED = {"back": "as they stood before", "taken": "the game turned them itself", "gone": "their body was gone",
               "leaving": "not yet back when told", "open": "never let go"}
TURNS_WHY = {"none": "no reason told", "no_talk": "the talk was over", "far": "too far off",
             "unfit": "no body to turn then", "missing": "not among who is near", "danger": "a fight or a scene",
             "may_not": "the switch, the world or a talk of the game's", "another": "the talk went on with another",
             "late": "EldenNet had stopped asking", "silent": "silent for a while, the talk still open",
             "body": "another body asked for", "file": "the file let go by itself"}
TAPS_LOST = {"unread": "the game never read it", "player": "the player pressed a key first", "stopped": "GraceUI stopped it"}


def windows(run):
    """The windows of choices that the game put up in a talk, whether it was known which each was, and what became of the
    player's own words to them (O286). The window's places are leads: a choice that the list told doesn't have speaks
    against them, or against the way there."""
    seen = [f for k, f, _ in run if k == "own_list" and f.get("what") == "window"]
    said = []

    def counts(rows, key, words):
        n = {w: sum(f.get(key) == k for f in rows) for k, w in words.items()}
        return ", ".join(f"{w} {c}" for w, c in n.items() if c)

    if seen:
        told = [f for f in seen if f.get("how") in WINDOWS]
        kinds = {"lines as a list alone": sum(bool(number(f, "list")) and not number(f, "question") for f in seen),
                 "as a question alone": sum(bool(number(f, "question")) and not number(f, "list") for f in seen),
                 "as both": sum(bool(number(f, "list")) and bool(number(f, "question")) for f in seen)}
        s = (f"Windows of choices that the game put up: {len(seen)} (" +
             ", ".join(f"{w} {c}" for w, c in kinds.items() if c) + f"); which it was is known for {len(told)}")
        if told:
            ms = sorted(number(f, "ms") for f in told)
            s += f" ({counts(told, 'how', WINDOWS)}), after {ms[len(ms) // 2]} ms in the middle and {ms[-1]} at most"
        said.append(s + ".")
        # Each class by its place in the game's image: one that the build's layout doesn't name yet is named from here.
        classes = {}
        for f in seen:
            if number(f, "kind"):
                at = classes.setdefault(number(f, "kind"), {})
                lines = " and ".join(f"{w} of {number(f, k)}" for k, w in (("list", "a list"), ("question", "a question"))
                                     if number(f, k))
                at[lines] = at.get(lines, 0) + 1
        if classes:
            said.append("The windows' classes, by their place in the game's image: " + "; ".join(
                f"{k} (" + ", ".join(f"{w} {c}" for w, c in sorted(at.items())) + ")" for k, at in sorted(classes.items())) + ".")
        # Nobody has seen one in play: the first is news, and until then none may be chosen from (open_question.hpp).
        boxed = sum(f.get("box") == "1" and bool(number(f, "list")) and not number(f, "question") for f in told)
        if boxed:
            said.append(f"Questions of a yes and a no in a list's own window: {boxed}.")
        if len(told) < len(seen):
            said.append(f"Not known for {len(seen) - len(told)}: {counts(seen, 'how', UNTOLD)}.")
        wrong = sum(f.get("chose") == "other" for f in seen)
        said.append("What was chosen in them: " + (counts(seen, "chose", {
            "known": "an answer that it has", "left": "left without one", "some": "an answer, where it wasn't known which it is",
            "none": "nothing that was seen"}) or "nothing") +
            (f"; an answer that none of the lists it could be has: {wrong}, so a wrong one was told" if wrong else "") + ".")

    notes = [f for k, f, _ in run if k == "game_question"]
    if notes:
        n = lambda what, ok=None: sum(f.get("what") == what and (ok is None or f.get("ok") == ok) for f in notes)
        done = sorted(number(f, "ms") for f in notes if f.get("what") == "done")
        said.append(f"The game's choices shown with their answers: {n('opened')}, {n('opened', '1')} of them certain enough to "
                    f"choose from. The player's own words gave an answer {times(n('said'))} ({n('said', '1')} by rule, "
                    f"{n('said', '0')} by the model) and none {times(n('neither'))}; the person spoke of the choice "
                    f"{times(n('told'))}" + (f", and {times(n('failed'))} no line of theirs came" if n("failed") else "") + ".")
        if n("asked") or n("by_hand"):
            said.append(f"Choices made for the player: {n('asked')} begun, {len(done)} came about" +
                        (f", the slowest after {done[-1]} ms" if done else "") +
                        f"; left to the player's own hand: {n('by_hand')}.")

    keys = [f for k, f, _ in run if k == "own_answer"]
    over = [f for f in keys if f.get("what") == "over"]
    # A shop's page is up in the same moment as its line is chosen: the list's window went, and no line was seen chosen.
    over = [dict(f, how="page") if f.get("how") == "gone" and f.get("chose") == "1" else f for f in over]
    if keys:
        taps, ms = [number(f, "taps") for f in over], sorted(number(f, "ms") for f in over if f.get("how") == "done")
        s = (f"The game's own keys pressed for the player: {sum(f.get('what') == 'begun' for f in keys)} answers begun, "
             f"the light moved {sum(taps)} times" + (f"; chosen after {ms[len(ms) // 2]} ms in the middle and {ms[-1]} at most" if ms else ""))
        said.append(s + "; how they ended: " + (counts(over, "how", KEYS_ENDED) or "none did") + ".")
        lost = counts([f for f in keys if f.get("what") == "tap"], "how", TAPS_LOST)
        if lost:
            said.append(f"Taps that came to nothing: {lost}.")
        other = sum(f.get("how") == "page" and f.get("said") == "other" for f in over)
        if other:
            said.append(f"The number that stood there with the next page up was another than the wanted line's {times(other)}: "
                        "to be looked at.")
        if any(f.get("how") == "wrong" for f in over):
            said.append("The game chose another line than the one that was lit for the player: what is known of its window "
                        "is wrong, and no more was pressed until the next start.")

    doors = [f for k, f, _ in run if k == "talk_key"]
    if doors:
        over = [dict(f, how=f.get("how", "stopped")) for f in doors if f.get("what") in ("over", "stopped")]
        ms = sorted(number(f, "ms") for f in over if f.get("how") == "opened")
        said.append(f"The game's own talk, opened for the player from our screen: asked for "
                    f"{times(sum(f.get('what') == 'begun' for f in doors))}; how it ended: " +
                    (counts(over, "how", TALKS_ENDED) or "nothing was told") +
                    (f"; the slowest after {ms[-1]} ms" if ms else "") + ".")
    return said


# How a good bought or a thing sold on the game's own page for the player ended (the shell's GoodsEnd).
GOODS_ENDED = {
    "bought": "bought", "sold": "sold", "shown": "only shown, as the first of each start is",
    "gone": "the page went, or never came", "changed": "the page or the runes changed meanwhile",
    "lost": "the light didn't go where it was sent", "far": "it stands too far along",
    "unsure": "the page couldn't be told for sure", "differs": "the game's number there was another than ours",
    "player": "the player took over, or there was danger", "refused": "GraceUI took no press",
    "late": "out of time", "asks": "the game asked something, the player's to answer",
    "nothing": "chosen, and the runes stayed the same", "untold": "chosen, and nobody can tell what came of it",
    "wrong": "something else was bought or sold", "short": "sold for less than it should bring",
}
# What a press of "Buy" or "Sell" ended in before any key was pressed (en-core's BuyNote).
NOT_ASKED = {"short": "the runes don't reach", "left": "not for sale any more", "by_hand": "left to the player on the page"}


def traded(run, counts):
    """Goods bought and things sold in one go from our screen (O286's note of 2027-01-01), in counts: never which."""
    said = []
    for kind, word, flag in (("buy", "Goods bought", "0"), ("sell", "Things sold", "1")):
        presses = [f for k, f, _ in run if k == kind and f.get("what") != "over"]
        over = [f for k, f, _ in run if k == "own_goods" and f.get("what") == "over" and f.get("sells") == flag]
        if not presses and not over:
            continue
        before = [f for f in presses if f.get("what") in NOT_ASKED]
        s = f"{word} for the player in one go: pressed {len(presses)} times" if len(presses) != 1 else \
            f"{word} for the player in one go: pressed once"
        s += f"; no key for {len(before)} of them ({counts(before, 'what', NOT_ASKED)})" if before else ""
        if over:
            ms = sorted(number(f, "ms") for f in over if f.get("how") in ("bought", "sold"))
            s += f"; how the others ended: {counts(over, 'how', GOODS_ENDED)}"
            s += f"; {ms[len(ms) // 2]} ms in the middle and {ms[-1]} at most" if ms else ""
            s += f"; the light moved {sum(number(f, 'taps') for f in over)} times"
        said.append(s + ".")
        why = [f for f in over if f.get("why", "none") != "none" and f.get("how") not in ("bought", "sold", "shown")]
        if why:
            said.append(f"What GraceUI said to the last press of those that came to nothing: {counts(why, 'why', {})}.")
        if any(f.get("how") in ("wrong", "short") for f in over):
            said.append("What was bought or sold wasn't what was asked for, or not for its price: to be looked at before "
                        "anything else. No more was pressed for it until the next start.")
    return said


def led(run):
    """The pages of the game's own asked for from our screen or in words (way_in.hpp), the screen beside somebody and how
    far it was seen from, and who was turned to the player (O261), in counts."""
    said = []

    def counts(rows, key, words):
        n = {}
        for f in rows:
            n[f.get(key, "none")] = n.get(f.get(key, "none"), 0) + 1
        order = sorted(n.items(), key=lambda at: (-at[1], at[0]))
        return ", ".join(f"{words.get(k, k.replace('_', ' '))} {c}" for k, c in order)

    ways = [f for k, f, _ in run if k == "way"]
    over = [f for f in ways if f.get("what") in WAYS_ENDED]
    if ways:
        ms = sorted(number(f, "ms") for f in over if f["what"] == "chosen")
        s = (f"Pages of the game's own asked for from our screen or in words: {len(over)}; what became of them: " +
             (counts(over, "what", WAYS_ENDED) or "nothing was told"))
        s += f"; from the asking to the choice {ms[len(ms) // 2]} ms in the middle and {ms[-1]} at most" if ms else ""
        said.append(s + ".")

    said += traded(run, counts)

    screens = [f for k, f, _ in run if k == "beside"]
    shown = [f for f in screens if f.get("state") == "shown"]
    if screens:
        cm = sorted(number(f, "camera_cm") for f in shown if number(f, "camera_cm"))
        looks = max(number(f, "looks") for f in screens)
        said.append(f"The screen beside somebody: shown {times(len(shown))}" +
                    (f", from {cm[0] / 100:.1f} to {cm[-1] / 100:.1f} m off" if cm else "") +
                    f"; the camera was turned with the right button held {times(looks)}.")

    turns = [f for k, f, _ in run if k == "turn"]
    if turns:
        begun, done = ([f for f in turns if f.get("what") == w] for w in ("begun", "over"))
        s = f"Somebody turned to the player: {times(len(begun))}"
        if begun:
            deg = sorted(abs(int(f["deg"])) for f in begun if re.fullmatch(r"-?\d+", f.get("deg", "")))
            s += f", by {deg[0]} to {deg[-1]} degrees" if deg else ""
        if done:
            s += f"; how it ended: {counts(done, 'how', TURNS_ENDED)}; for what: {counts(done, 'why', TURNS_WHY)}"
            other = sum(number(f, "other") for f in done)
            s += f"; looks that found a heading neither ours nor theirs: {other}" if other else ""
        said.append(s + ".")
        refused, missing = (sum(f.get("what") == w for f in turns) for w in ("refused", "missing"))
        if refused or missing:
            said.append(f"Not turned: the file refused {times(refused)}" +
                        (", and it wasn't there" if missing else "") + ".")
    return said


def blacked_out(run):
    """Values that our own log took for no word (logline.hpp's Line::word), and so told nobody: a fault of the line's."""
    n = {}
    for kind, f, _ in run:
        for key, value in f.items():
            if value == "redacted":
                n[f"{kind} {key}"] = n.get(f"{kind} {key}", 0) + 1
    return ["Blacked out by the log itself, a fault of ours: " +
            ", ".join(f"{k} ({c})" for k, c in sorted(n.items(), key=lambda at: (-at[1], at[0]))) + "."] if n else []


def repeated(run):
    """What was asked again and what was said again in a talk (WHY 2120), in counts."""
    n = {}
    for kind, f, _ in run:
        if kind == "said_again":
            n[f.get("what", "?")] = n.get(f.get("what", "?"), 0) + (number(f, "n") if f.get("what") == "kept" else 1)
    if not n:
        return []
    return [f"Lines of the player's that had been answered before: {n.get('asked', 0)}; replies that began with what was said "
            f"before and were asked for once more: {n.get('anew', 0)}; sentences left out for it: {n.get('left_out', 0)}, "
            f"shown all the same as nothing else came: {n.get('kept', 0)}."]


# What a speech server came to (en-voice's Fault), in words.
VOICE_FAULTS = {"stopped": "no longer wanted", "address": "no address that is allowed", "no_connection": "nobody there",
                "timed_out": "no answer in time", "busy": "the server busy", "refused": "refused",
                "not_found": "no such call there", "bad_request": "the request not taken",
                "server": "the server broke down", "no_sound": "an answer without a sound", "too_large": "too large",
                "needs_sample": "no sample to speak with", "takes_no_sample": "a server that takes no sample"}


def aloud(run):
    """The sentences that a speech server made: how many, how long each took beside how long it is, and what failed."""
    made, failed, again, back = [], {}, 0, 0
    for kind, f, _ in run:
        if kind != "voice_line":
            continue
        again += f.get("again") == "1"
        if "failed" in f:
            failed[f["failed"]] = failed.get(f["failed"], 0) + 1
        else:
            made.append((number(f, "took_ms"), number(f, "length_ms")))
            back += f.get("again") == "1"
    if not made and not failed:
        return []
    unheard = failed.pop("stopped", 0)  # no fault of the server's: nobody waited for it any more
    s = f"Voices: {len(made)} sentence{'s' if len(made) != 1 else ''} made"
    if made:
        took, length = (sum(m[i] for m in made) for i in (0, 1))
        s += (f", in {middle([m[0] for m in made]) / 1000:.1f} s as a rule and "
              f"{max(m[0] for m in made) / 1000:.1f} s at most")
        if length:
            s += f"; a second of speech took {took / length:.1f} s to make"
    if failed:
        s += f"; {sum(failed.values())} failed (" + ", ".join(
            f"{n} {VOICE_FAULTS.get(k, k)}" for k, n in sorted(failed.items(), key=lambda at: (-at[1], at[0]))) + ")"
    if again:
        s += f"; {again} asked for once more, {back} of them made then"
    if unheard:
        s += f"; {unheard} given up before {'its' if unheard == 1 else 'their'} voice came, as the talk had ended"
    return [s + "."]


def answer(run):
    """What a player would ask first, in words, worked out from the run's lines."""
    said, world, opened, shut, last_why = [], None, None, 0, None
    faults, unasked, dropped, heads, feet, off_why, drawn = [], {}, {}, 0, 0, None, []
    joints = {}  # the last line's: its counts run on
    asked = came = 0
    groups, waits, failed, keys = {}, [], {}, {}
    held_by, let_go = {}, {}  # answers held back, and those dropped so, by what held them
    waiting = False
    for kind, f, t in run:
        if kind == "change" and f.get("what") == "phase" and f.get("to") == "in_world" and world is None:
            world = t
        elif kind == "change" and f.get("what") == "gate_opened" and opened is None:
            opened = t
        elif kind == "change" and f.get("what") == "gate_closed":
            shut += 1
            last_why = f.get("to")
        elif kind == "status":
            last_why = f.get("why", last_why)
        elif kind == "group" and "name" in f:
            groups[f["name"]] = f.get("state")
        elif kind == "waits_long":
            waiting = f.get("over") != "1"
            waits = [] if waiting else waits
        elif kind == "waits_for" and waiting:
            waits.append(f.get("group") or "the gate (" + f.get("gate", "?") + ")")
        elif kind == "commit" and f.get("kind") == "player_said":
            asked += 1
        elif kind == "commit" and f.get("kind") == "npc_said" and f.get("page") == "0":
            came += 1
        elif kind == "answer_held" and f.get("what") in ("began", "dropped"):
            of = held_by if f["what"] == "began" else let_go
            of[f.get("by", "?")] = of.get(f.get("by", "?"), 0) + 1
        elif kind == "llm" and f.get("what") == "failed":
            failed[f.get("error", "?")] = failed.get(f.get("error", "?"), 0) + 1
        elif kind == "key":
            who = f.get("who", "none")
            if who in ("none", "own"):  # "own": a character the player wrote, whom the log knows by their row alone
                near = f"row {f['row']}, model {f.get('model', '?')}, {int(f['dm']) / 10:.1f} m" if "row" in f else ""
                who = ", ".join(x for x in ("one the player wrote" if who == "own" else "", near) if x)
            keys.setdefault((f.get("what", "?"), who), []).append(t)
        elif kind == "part_fault":
            part = PARTS.get(f.get("part"), f.get("part", "?"))
            faults.append(f"An error inside EldenNet at {seconds(t)}, in {part} ({f.get('kind', '?')})" +
                          (": switched off for the rest of the run." if f.get("off") == "1" else "."))
        elif kind == "core_fault" or kind == "crash":
            faults.append(f"{'A crash' if kind == 'crash' else 'EldenNet stopped itself'} at {seconds(t)}.")
        elif kind == "bark_note":
            unasked[f.get("what")] = unasked.get(f.get("what"), 0) + 1
            if f.get("what") == "dropped":
                dropped[f.get("why", "none")] = dropped.get(f.get("why", "none"), 0) + 1
        elif kind == "floating":
            heads += f.get("page") == "head"
            feet += f.get("page") == "foot"
            off_why = f.get("state") if f.get("state") != "on" else off_why
        elif kind == "floating_run":
            drawn.append({k: int(v) for k, v in f.items() if v.isdigit()})
        elif kind == "joints":
            joints = {k: int(v) for k, v in f.items() if v.isdigit() and k != "t"}
        elif kind == "first_reading" and f.get("state") not in ("running", None):
            said.append(f"The reader never began: {f['state']}" + (f" ({f['why']})." if "why" in f else "."))
    if world is None:
        said.append("No world was reached: no save was loaded, or the reader never saw one.")
    else:
        said.append(f"The world was there after {seconds(world)}.")
        if opened is None:
            said.append(f"Talk was never let through: {last_why or 'no reason in the log'}.")
        else:
            said.append(f"Talk was let through from {seconds(opened)}" +
                        (f", and shut {shut} time{'s' if shut != 1 else ''} after." if shut else "."))
    off = [g for g in NEEDED if groups.get(g) not in (None, "ok")]
    if off:
        said.append("At the end these parts of the game were not read: " +
                    ", ".join(f"{g} ({groups[g]})" for g in off) + ".")
    if waiting:
        said.append("It ended still waiting for " + (", ".join(waits) or "something the log does not name") + ".")
    for (what, who), at in sorted(keys.items(), key=lambda k: k[1][0]):
        said.append(f"The talk key, {times(len(at))} from {seconds(at[0])}: "
                    f"{KEYS.get(what, what.replace('_', ' '))}" + (f" ({who})" if who else "") + ".")
    spoke = [f.get("row", "?") for k, f, _ in run if k == "not_silent"]
    if spoke:
        said.append("Recorded as having no line of the game's own, and heard with one: row " + ", ".join(spoke) + ".")
    if asked or came:
        said.append(f"The player wrote {asked} line{'s' if asked != 1 else ''}, "
                    f"and {came} answer{'s' if came != 1 else ''} came.")
    elif opened is not None:
        said.append("No line was sent to anyone.")
    if held_by:
        words = {"talk": "while the game itself was talking", "hidden": "while a menu or the like stood over them"}
        said.append(f"Answers held back: {sum(held_by.values())} (" + ", ".join(
            f"{n} {words.get(k, k)}" for k, n in sorted(held_by.items())) + f"); dropped so, {sum(let_go.values())}.")
    if unasked:
        a, shown = unasked.get("admitted", 0), unasked.get("shown", 0)
        words = {k: DROPS.get(k, k.replace(".", " ").replace("_", " ")) for k in dropped}
        why = ", ".join(f"{n} {words[k]}" for k, n in sorted(dropped.items()))
        said.append(f"Said unasked: {shown} shown of {a} let through" + (f"; not shown: {why}" if why else "") + ".")
    if heads or feet or drawn:
        s = f"Floating Text: pages went over a head {times(heads)} and to the foot of the screen {times(feet)}"
        if drawn:
            frames, moved, gap = (sum(r.get("frames", 0) for r in drawn), sum(r.get("moved", 0) for r in drawn),
                                  max(r.get("gap_us", 0) for r in drawn))
            s += (f"; {frames} frames drawn, {moved} of them moved, the camera's readings {gap / 1000:.1f} ms apart "
                  "at most")
            if any("on_head" in r for r in drawn):
                s += f"; in {sum(r.get('on_head', 0) for r in drawn)} the words hung from the head's own place"
            refused = {k: n for k, n in joints.items() if k != "good" and n}
            if refused:
                s += ("; looks for that place that found none: " +
                      ", ".join(f"{k} {n}" for k, n in sorted(refused.items(), key=lambda at: -at[1])))
        said.append(s + (f"; it was {off_why}" if off_why else "") + ".")
    said += aloud(run)
    said += repeated(run)
    said += taken(run)
    said += hidden(run)
    said += offered(run)
    said += windows(run)
    said += led(run)
    said += blacked_out(run)
    said += faults
    if failed:
        said.append("Calls that failed: " + ", ".join(f"{n} {k}" for k, n in sorted(failed.items())) + ".")
    reads = [f for k, f, _ in run if k == "readings"]
    if reads:
        r = {k: int(v) for k, v in reads[-1].items() if v.isdigit()}
        whole = r.get("good", 0) + r.get("torn", 0) + r.get("lost", 0)
        if whole:
            said.append(f"Readings: {r.get('good', 0)} good of {whole} ({100 * r.get('good', 0) / whole:.1f} %), "
                        f"{r.get('torn', 0)} torn, {r.get('lost', 0)} lost, {r.get('held', 0)} held.")
    return said + measures(run)


def story(run):
    """The lines that bear on a talk, one after another, equal ones that follow each other counted."""
    out = []
    for kind, f, t in run:
        if kind not in TOLD:
            continue
        words = kind + "".join(f" {k}={v}" for k, v in f.items() if not k.endswith("_ms") or k == "ms")
        if out and out[-1][1] == words:
            out[-1][2] += 1
        else:
            out.append([t, words, 1])
    return [f"{seconds(t):>9}  {w}" + (f"  ({n} times)" if n > 1 else "") for t, w, n in out]


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("log", type=pathlib.Path)
    ap.add_argument("--last", action="store_true", help="the newest run alone")
    ap.add_argument("--short", action="store_true", help="the answers without the stories")
    a = ap.parse_args(argv)
    try:
        logs = packed.Logs(a.log)
        text = logs.read("eldennet.log")
    except (OSError, ValueError) as e:
        print(f"can't be read: {e}")
        return 1
    if text is None:
        print("no eldennet.log here, but: " + (", ".join(logs.names()) or "nothing"))
        return 1
    crashes = [n for n in logs.names() if n.startswith("crashes/")]
    if crashes:
        print("Crash records: " + ", ".join(crashes))
    found = runs(text)
    if not found:
        print("no line of EldenNet's in this file")
        return 1
    first = len(found) if a.last else 1
    for i, run in enumerate(found[first - 1:], first):
        boot = run[0][1] if run[0][0] == "boot" else {}
        game = next((f["game"] for k, f, _ in run if k == "gate" and "game" in f), "?")
        print(f"Run {i} of {len(found)}: EldenNet {boot.get('version', '?')}, the game's build {game}, "
              f"{seconds(max(t for _, _, t in run))} long")
        for s in answer(run):
            print("  " + s)
        if not a.short:
            for s in story(run):
                print(s)
    grace = next((n for n in logs.names() if n.rsplit("/", 1)[-1] == "graceui.log"), None)
    for s in drawn(logs.read(grace) or "") if grace else []:
        print(s)
    return 0


if __name__ == "__main__":
    sys.exit(main())
