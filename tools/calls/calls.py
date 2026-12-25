#!/usr/bin/env python3
"""Reads EldenNet's requests.log and replies.log (O240): what was asked of the models, and what came back.

  python3 -I tools/calls/calls.py FOLDER                      a line a call, in the order they were sent
  python3 -I tools/calls/calls.py FOLDER --at 21:04           those within two minutes of a time on the clock
  python3 -I tools/calls/calls.py FOLDER --show 17            one call: its messages as sent, its answer as it came
  python3 -I tools/calls/calls.py FOLDER --summary            by job: how many, how many failed, how long they took

FOLDER is EldenNet's `logs` folder, a copy of the files, or the `.7z` of System › Logs' Pack all logs; `--last` reads
the run before (`requests.1.log`), and `--dashboard` the dashboard's own files. The files hold what the player typed:
read them, never pass them on. An entry cut off by a crash is counted and passed over. Nothing is written, and nothing
is asked of the network.
"""
import argparse
import datetime
import json
import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import packed  # noqa: E402  (beside this file: -I leaves its folder out)

HEAD = re.compile(r"^\[(\d{4}-\d\d-\d\d \d\d:\d\d:\d\d(?:\.\d{1,3})?)\] ", re.M)


def entries(text):
    """The entries of one file, each with its time under `when`, and how many could not be read. A header is one only at
    a line's start with an entry's JSON behind it, so a text that quotes one is never taken for it: a string's own line
    ends are escaped in JSON."""
    out, bad = [], 0
    heads = list(HEAD.finditer(text))
    if text[:heads[0].start() if heads else len(text)].strip():
        bad += 1
    for i, m in enumerate(heads):
        body = text[m.end():heads[i + 1].start() if i + 1 < len(heads) else len(text)]
        try:
            e = json.loads(body)
            when = datetime.datetime.fromisoformat(m.group(1))
        except ValueError:
            bad += 1
            continue
        if not isinstance(e, dict) or "request" not in e:
            bad += 1
            continue
        e["when"] = when
        out.append(e)
    return out, bad


def pair(sent, came):
    """One call for each request: its attempts in order, and its answer when one came. An answer with no request (the
    file before was moved aside meanwhile) is a call of its own."""
    calls = {}
    for e in sent:
        calls.setdefault(e["request"], {"id": e["request"], "sent": [], "came": None})["sent"].append(e)
    for e in came:
        calls.setdefault(e["request"], {"id": e["request"], "sent": [], "came": None})["came"] = e
    return sorted(calls.values(), key=lambda c: when_of(c))


def when_of(call):
    return (call["sent"] or [call["came"]])[0]["when"]


def field(call, name, default=""):
    """From the answer first: the record may have learned more of the call by then."""
    for e in ([call["came"]] if call["came"] else []) + call["sent"][::-1]:
        if name in e:
            return e[name]
    return default


def outcome(call):
    came = call["came"]
    if came is None:
        return "no answer"
    return came.get("error") or ("picked " + str(came["pick"]) if "pick" in came else "answered")


def said(call):
    return " ".join(str((call["came"] or {}).get("content", "")).split())


def near(call, clock, minutes):
    """Whether the call was sent or answered within `minutes` of `clock` (a time of day, also across midnight)."""
    want = clock.hour * 3600 + clock.minute * 60 + clock.second
    for e in call["sent"] + ([call["came"]] if call["came"] else []):
        t = e["when"].hour * 3600 + e["when"].minute * 60 + e["when"].second
        apart = abs(t - want)
        if min(apart, 86400 - apart) <= minutes * 60:
            return True
    return False


def line(call, width=70):
    came = call["came"] or {}
    first = came.get("first_token_ms")
    total = came.get("total_ms")
    text = said(call)
    return "%6s  %s  %-12s %-20s %7s %7s  %-14s %s" % (
        call["id"], when_of(call).strftime("%H:%M:%S"), field(call, "purpose", "?"), str(field(call, "speaker"))[:20],
        "" if first is None else "%.2f s" % (first / 1000), "" if total is None else "%.2f s" % (total / 1000),
        outcome(call)[:14], text if len(text) <= width else text[:width - 3] + "...")


def show(call):
    out = ["call %s, %s, %s, %s: %s" % (call["id"], when_of(call), field(call, "purpose", "?"),
                                        field(call, "speaker") or "no speaker", outcome(call))]
    for e in call["sent"]:
        body = e.get("body")
        head = "--- sent, attempt %s, to %s" % (e.get("attempt", 1), e.get("provider", "?"))
        if not isinstance(body, dict):
            out += [head, str(body)]
            continue
        out.append(head + ", " + json.dumps({k: v for k, v in body.items() if k != "messages"}, ensure_ascii=False))
        for m in body.get("messages") or []:
            text = m.get("content") if isinstance(m, dict) else m
            out += ["[%s]" % (m.get("role", "?") if isinstance(m, dict) else "?"),
                    text if isinstance(text, str) else json.dumps(text, ensure_ascii=False)]
    came = call["came"]
    if came is None:
        return "\n".join(out + ["--- no answer in the file"])
    skip = ("when", "content", "reasoning", "request", "t", "purpose", "slot", "speaker")
    out.append("--- came %s, %s" % (came["when"].strftime("%H:%M:%S"), json.dumps(
        {k: v for k, v in came.items() if k not in skip}, ensure_ascii=False)))
    if came.get("reasoning"):
        out += ["[reasoning]", came["reasoning"]]
    out.append(str(came.get("content", "")))
    return "\n".join(out)


def rank(values, share):
    """The nearest-rank percentile, as the speed test and the Performance page take it."""
    ordered = sorted(values)
    return ordered[max(0, -(-len(ordered) * share // 100) - 1)]


def summary(calls):
    jobs = {}
    for c in calls:
        jobs.setdefault(field(c, "purpose", "?"), []).append(c)
    out = ["%-14s %6s %6s  %-23s %s" % ("job", "calls", "failed", "first word p50 / p90", "whole p50 / p90")]
    for job, of in sorted(jobs.items()):
        good = [c["came"] for c in of if c["came"] and not c["came"].get("error")]
        cells = []
        for key in ("first_token_ms", "total_ms"):
            v = [e[key] for e in good if isinstance(e.get(key), int) and e[key] >= 0]
            cells.append("%.2f s / %.2f s" % (rank(v, 50) / 1000, rank(v, 90) / 1000) if v else "-")
        out.append("%-14s %6d %6d  %-23s %s" % (job, len(of), len(of) - len(good), cells[0], cells[1]))
    return "\n".join(out)


def clock_of(text):
    for form in ("%H:%M:%S", "%H:%M"):
        try:
            return datetime.datetime.strptime(text, form).time()
        except ValueError:
            pass
    raise argparse.ArgumentTypeError("a time as 21:04 or 21:04:30")


def main(argv=None, out=sys.stdout):
    p = argparse.ArgumentParser(description=__doc__.split("\n", 1)[0])
    p.add_argument("folder", type=pathlib.Path)
    p.add_argument("--last", action="store_true", help="the run before this one")
    p.add_argument("--dashboard", action="store_true", help="the dashboard's own, with the game closed")
    p.add_argument("--at", type=clock_of, metavar="HH:MM")
    p.add_argument("--within", type=float, default=2, metavar="MINUTES", help="how near to --at (2)")
    p.add_argument("--speaker", metavar="NAME", help="those of a speaker whose name holds this")
    p.add_argument("--job", metavar="PURPOSE", help="those of one job: reply, own_initiative, memory, ...")
    p.add_argument("--failed", action="store_true", help="those with an error, or with no answer")
    how = p.add_mutually_exclusive_group()
    how.add_argument("--show", type=int, metavar="ID")
    how.add_argument("--summary", action="store_true")
    a = p.parse_args(argv)
    found = {}
    bad = 0
    try:
        logs = packed.Logs(a.folder)
    except (OSError, ValueError) as e:
        print("can't be read: %s" % e, file=sys.stderr)
        return 1
    if logs.single:
        print("one file: give the folder or the archive it is in", file=sys.stderr)
        return 1
    for name in ("requests", "replies"):
        f = "%s%s%s.log" % ("dashboard-" if a.dashboard else "", name, ".1" if a.last else "")
        text = logs.read(f)
        if text is None:
            print("not there: %s" % f, file=sys.stderr)
            text = ""
        found[name], damaged = entries(text)
        bad += damaged
    if not found["requests"] and not found["replies"]:
        print("no call in either file", file=sys.stderr)
        return 1
    calls = pair(found["requests"], found["replies"])
    if bad:
        print("%d entries could not be read" % bad, file=sys.stderr)
    if a.show is not None:
        one = next((c for c in calls if c["id"] == a.show), None)
        if one is None:
            print("no call %d" % a.show, file=sys.stderr)
            return 1
        print(show(one), file=out)
        return 0
    if a.at:
        calls = [c for c in calls if near(c, a.at, a.within)]
    if a.speaker:
        calls = [c for c in calls if a.speaker.casefold() in str(field(c, "speaker")).casefold()]
    if a.job:
        calls = [c for c in calls if field(c, "purpose") == a.job]
    if a.failed:
        calls = [c for c in calls if c["came"] is None or c["came"].get("error")]
    print(summary(calls) if a.summary else "\n".join(line(c) for c in calls) or "none", file=out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
