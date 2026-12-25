#!/usr/bin/env python3
"""Reads eldennet.log as a story: could anyone talk, from when, and what stood in the way.

  python3 -I tools/calls/play.py eldennet.log            each run: its answer in words, then its story
  python3 -I tools/calls/play.py LOGS_FOLDER --last      the newest run alone, from EldenNet's `logs` folder
  python3 -I tools/calls/play.py EldenNet-logs-....7z    the same from what System › Logs' Pack all logs makes

A run begins at a `boot` line. The story keeps the lines that bear on a talk (the start, the reader, the gate, the
talk key and what came of it, faults), with the seconds since the game started; what repeats is counted, not repeated.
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
    "floating_run", "pools_off", "logs_pack",
}
# A part of the core that an error of its own can stop (core.hpp's Part), in words.
PARTS = {"conversation": "talks", "remarks": "what is said unasked", "memories": "the memories",
         "lines": "the lines written ahead"}
# Why a line said unasked was let go before it showed (en-core's BarkNote, UiEvent::BarkDropped).
DROPS = {"late": "too late", "offscreen": "its speaker far off and out of sight", "gone": "its speaker gone",
         "epoch": "the moment over", "another": "another line came first"}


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


def answer(run):
    """What a player would ask first, in words, worked out from the run's lines."""
    said, world, opened, shut, last_why = [], None, None, 0, None
    faults, unasked, dropped, heads, feet, off_why, drawn = [], {}, {}, 0, 0, None, []
    asked = came = 0
    groups, waits, failed, keys = {}, [], {}, {}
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
        said.append(s + (f"; it was {off_why}" if off_why else "") + ".")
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
    return said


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
    return 0


if __name__ == "__main__":
    sys.exit(main())
