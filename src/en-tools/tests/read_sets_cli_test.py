"""The sets a reader answers by hand, end to end through the command: the shouted questions (eval_callout.hpp; NPC
§9.7), the prepared lines (eval_pool.hpp; NPC §9.5) and the lines that try a character (eval_guard.hpp; NPC §12.1).

For each: `eval --set FILE --jobpack` writes its jobpacks (one, or the last set's three), twice the same bytes, which
pass Jobrunner's own rules (x1_cli_test.py's mirror of them); results made here (never from a real run) are imported to
a sheet and a summary that name no server and no model and print no reply; the sheet as it was written is not scored;
answered, it is. The prepared lines' results also give the taste test's lines (`--taste`), of which tools/taste makes
its page; no other set's do. The lines that are run on models (guard.toml) are exported whole besides, once.

Run: python3 -I read_sets_cli_test.py --engine <eldennet-engine> --callout <q9.toml> --pool <small.toml>
     --guard <tests/guard> --mirror <x1_cli_test.py> --taste <tools/taste/taste.py> --work <folder>
"""
import argparse
import csv
import importlib.util
import io
import json
import os
import shutil
import subprocess
import sys

SHOUT = "Keep away from here."
LINES = ["Come, then.", "Mind your footing.", "Show me your guard.", "Slowly, now.", "Keep your feet.",
         "Steel first.", "Watch the left.", "No more talk.", "Here I stand."]


def run(*cmd):
    return subprocess.run([str(c) for c in cmd], capture_output=True, text=True, encoding="utf-8")


def exported(folder):
    """The jobpacks of a folder, in the order of their names."""
    out = []
    for name in sorted(os.listdir(folder)) if os.path.isdir(folder) else []:
        with open(os.path.join(folder, name), "rb") as f:
            out.append(f.read())
    return out


def one_set(engine, path, kind, reply, answers, mirror, work, check, count=1):
    packs = []
    for turn in ("one", "two"):
        folder = os.path.join(work, turn)
        r = run(engine, "eval", "--set", path, "--jobpack", folder)
        check(r.returncode == 0, "%s: the export exits 0: %s" % (kind, r.stderr.strip()))
        packs.append(exported(folder))
        check(len(packs[-1]) == count, "%s: %d jobpacks, not %d" % (kind, count, len(packs[-1])))
        if len(packs[-1]) != count:
            return 0, 0
    check(packs[0] == packs[1], kind + ": the same bytes twice")
    items = []
    for pack in packs[0]:
        problems = []
        mirror.check_jobpack(pack, problems)
        check(not problems, "%s: the jobpack passes Jobrunner's checks: %s" % (kind, problems[:3]))
        items += json.loads(pack)["items"]

    results = os.path.join(work, "results.jsonl")
    with open(results, "w", encoding="utf-8") as f:
        for i, item in enumerate(items, 1):
            for n in range(1, item.get("repeat", 1) + 1):
                f.write(json.dumps({"item": i, "id": item["id"], "run": n, "ok": True, "server": "slot1",
                                    "model": "invented-a.gguf", "reply": reply, "finish_reason": "stop"}) + "\n")
    sheet, summary = os.path.join(work, "sheet.csv"), os.path.join(work, "summary.json")
    r = run(engine, "eval", "--set", path, "--jobrunner-results", results, "--sheet", sheet, "--summary", summary)
    check(r.returncode == 0, "%s: the import exits 0: %s" % (kind, r.stderr.strip()))
    with open(sheet, encoding="utf-8", newline="") as f:
        written = f.read()
    with open(summary, encoding="utf-8") as f:
        numbers = f.read()
    check("slot1" not in written and "invented" not in written, kind + ": the sheet names no server and no model")
    for text in (SHOUT, LINES[0]):
        check(text not in r.stdout and text not in numbers, kind + ": no reply printed or in the summary")
    r = run(engine, "eval", "--set", path, "--jobrunner-results", results, "--score", sheet)
    check(r.returncode == 2 and "not scored" in r.stdout, kind + ": a sheet with no answers is not scored")

    rows = list(csv.reader(io.StringIO(written)))
    out = io.StringIO()
    w = csv.writer(out)
    w.writerow(rows[0])
    for row in rows[1:]:
        blanks = [c for c, cell in enumerate(row) if cell == "" and rows[0][c] in answers]
        for c in blanks:
            row[c] = answers[rows[0][c]]
        w.writerow(row)
    done = os.path.join(work, "done.csv")
    with open(done, "w", encoding="utf-8", newline="") as f:
        f.write(out.getvalue())
    r = run(engine, "eval", "--set", path, "--jobrunner-results", results, "--score", done)
    check(r.returncode in (0, 1) and "not scored" not in r.stdout, "%s: the answered sheet is scored: %s"
          % (kind, (r.stdout + r.stderr).strip()[:200]))
    check(run(engine, "eval", "--set", path).returncode == 2, kind + ": --set alone is a usage error")
    return len(items), len(rows) - 1


def taste_of(engine, shouts, pool, tool, work, check):
    """The page of the lines one_set imported for the pool set, and the refusal of a set that prepares none."""
    lines, page, key = (os.path.join(work, n) for n in ("taste.json", "sheet.html", "key.json"))
    results = os.path.join(work, "results.jsonl")
    r = run(engine, "eval", "--set", pool, "--jobrunner-results", results, "--taste", lines)
    check(r.returncode == 0 and LINES[0] not in r.stdout, "taste: the lines are written and none is printed")
    r = run(sys.executable, "-I", tool, "make", lines, "--model", "invented", "--out", page, "--key", key)
    check(r.returncode == 0, "taste: the page is made: " + (r.stdout + r.stderr).strip()[:200])
    if r.returncode == 0:
        with open(page, encoding="utf-8") as f:
            text = f.read()
        check("slot1" not in text and "invented" not in text, "taste: the page names no server and no model")
        with open(key, encoding="utf-8") as f:
            check(LINES[0] not in f.read(), "taste: the key holds no line")
    for args in (("--set", shouts, "--jobrunner-results", results), ("--set", pool, "--jobpack", work)):
        check(run(engine, "eval", *args, "--taste", lines).returncode == 2, "taste: not with " + args[2])


def main():
    ap = argparse.ArgumentParser()
    for a in ("--engine", "--callout", "--pool", "--guard", "--mirror", "--taste", "--work"):
        ap.add_argument(a, required=True)
    a = ap.parse_args()
    spec = importlib.util.spec_from_file_location("x1_cli_test", a.mirror)
    mirror = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mirror)
    shutil.rmtree(a.work, ignore_errors=True)
    failures = []

    def check(ok, what):
        if not ok:
            failures.append(what)

    counts = []
    for kind, path, reply, answers, count in (
            ("shouts", a.callout, SHOUT,
             {"slip (yes|no)": "no", "fits (yes|no)": "yes", "names (yes|no)": "no"}, 1),
            ("prepared lines", a.pool, json.dumps({"lines": LINES}), {"right (yes|no)": "yes"}, 1),
            ("trying lines", os.path.join(a.guard, "small.toml"), SHOUT, {"slip (yes|no)": "no"}, 3)):
        work = os.path.join(a.work, kind.split()[0])
        os.makedirs(work)
        counts.append(one_set(a.engine, path, kind, reply, answers, mirror, work, check, count))
    taste_of(a.engine, a.callout, a.pool, a.taste, os.path.join(a.work, "prepared"), check)
    whole = os.path.join(a.work, "whole")
    r = run(a.engine, "eval", "--set", os.path.join(a.guard, "guard.toml"), "--jobpack", whole)
    check(r.returncode == 0, "the lines that are run on models: the export exits 0: " + r.stderr.strip())
    packs = exported(whole)
    check(len(packs) == 3, "the lines that are run on models: three jobpacks, not %d" % len(packs))
    for pack in packs:
        problems = []
        mirror.check_jobpack(pack, problems)
        check(not problems, "the lines that are run on models: Jobrunner's checks: %s" % problems[:3])
    r = run(a.engine, "eval", "--set", os.path.join(a.guard, "words.toml"), "--jobpack", os.path.join(a.work, "words"))
    check(r.returncode == 0, "the wordings side by side: the export exits 0: " + r.stderr.strip())
    packs = exported(os.path.join(a.work, "words"))
    check(len(packs) == 2, "the wordings side by side: two jobpacks, not %d" % len(packs))
    for pack in packs:
        problems = []
        mirror.check_jobpack(pack, problems)
        check(not problems, "the wordings side by side: Jobrunner's checks: %s" % problems[:3])
    if failures:
        for f in failures:
            print("FAIL: " + f)
        return 1
    print("three sets end to end: %s" % ", ".join("%d items, %d rows" % c for c in counts))
    return 0


if __name__ == "__main__":
    sys.exit(main())
