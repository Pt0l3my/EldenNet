"""C11's memory set and C14's awareness set, end to end through the command (eval_probes.hpp; NPC §12.5; O155).

`eval --set <c11.toml|c14.toml> --jobpack` writes each set's one jobpack, checked here against LLM Jobrunner 1.4's own
rules for a jobpack/1 file as x1_cli_test.py mirrors them (its check_jobpack, loaded from that file by its path:
Jobrunner is never imported or run), and a second export gives the same bytes; with --no-arms, the shipped items
alone, the same as the full pack's (O181: the owner measures the arms later). A set whole, with the two arms on the
Recall line too, is past what a jobpack takes: that is refused in words, and --arms with --seeds make packs that pass
(roadmap S13.2.u). Then results made here (never from a
real run: our own placeholder replies) are imported to a judging sheet, the sheet is labelled here, and `--score`
prints each metric: one model meeting every gated metric and one missing them, the exit codes, an unlabelled sheet
refused, and no reply in anything the command prints.

Run: python3 -I probes_cli_test.py --engine <eldennet-engine> --c11 <tests/c11/c11.toml> --c14 <tests/c14/c14.toml>
     --mirror <x1_cli_test.py> --work <folder>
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


def run(cmd):
    return subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8")


def mirror(path):
    spec = importlib.util.spec_from_file_location("x1_mirror", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def results(pack, reply):
    """Jobrunner's result lines for every item and run, for two models; reply(model, id, run) or None for a failure."""
    out = []
    for model in (0, 1):
        for n, item in enumerate(pack["items"], 1):
            for r in range(1, item.get("repeat", 1) + 1):
                text = reply(model, item["id"], r)
                line = {"item": n, "id": item["id"], "run": r, "ok": text is not None,
                        "server": "slot%d" % (model + 1), "model": "models/invented-%s.gguf" % "ab"[model],
                        "params": {"seed": item.get("seed", 0) + r - 1}}
                if text is None:
                    line["error"] = "an invented failure"
                else:
                    line["reply"] = text
                    line["finish_reason"] = "stop"
                out.append(json.dumps(line))
    return "\n".join(out) + "\n"


def label(sheet_path, answer):
    """The sheet with every empty label cell answered: answer(model, row, column) by the column's name."""
    with open(sheet_path, encoding="utf-8", newline="") as f:
        rows = list(csv.reader(f))
    header = rows[0]
    out = io.StringIO()
    w = csv.writer(out, lineterminator="\r\n")
    w.writerow(header)
    for row in rows[1:]:
        cells = dict(zip(header, row))
        model = 0 if cells["server"] == "slot1" else 1
        for i, h in enumerate(header):
            if " (" in h and row[i] == "":
                row[i] = answer(model, cells, h.split(" (")[0])
        w.writerow(row)
    with open(sheet_path, "w", encoding="utf-8", newline="") as f:
        f.write(out.getvalue())


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--engine", required=True)
    ap.add_argument("--c11", required=True)
    ap.add_argument("--c14", required=True)
    ap.add_argument("--mirror", required=True)
    ap.add_argument("--work", required=True)
    a = ap.parse_args()
    shutil.rmtree(a.work, ignore_errors=True)
    os.makedirs(a.work)
    failures = []

    def check(ok, what):
        if not ok:
            failures.append(what)

    m = mirror(a.mirror)
    m.mirror_selftest()
    packs = {}
    # C14: 40 probes as they ship and its 6 cue slots again in arm last's wording (WHY§802); C11: its 20 probes
    # as they ship and again in arm known's wording (block 8 and Kale's voice).
    for name, path, arm, items, runs in (("c11", a.c11, "known", 40, 240), ("c14", a.c14, "last", 46, 276)):
        out = os.path.join(a.work, name + "-packs")
        r = run([a.engine, "eval", "--set", path, "--jobpack", out, "--arms", arm])
        check(r.returncode == 0, name + ": the export exits 0: " + r.stderr.strip())
        names = sorted(os.listdir(out)) if os.path.isdir(out) else []
        check(names == [name + "-kale.jobpack.json"], name + ": its one jobpack: %s" % names)
        if not names:
            continue
        with open(os.path.join(out, names[0]), "rb") as f:
            raw = f.read()
        problems = []
        per_server = m.check_jobpack(raw, problems) // m.SERVERS_UP
        check(not problems, name + " passes Jobrunner's checks: %s" % problems[:3])
        pack = json.loads(raw)
        check(len(pack["items"]) == items and per_server == runs, name + ": %d items, %d runs" % (items, runs))
        check(all(i["seed"] == 1 and i["repeat"] == 6 for i in pack["items"]), name + ": six seeds from 1")
        again = os.path.join(a.work, name + "-again")
        run([a.engine, "eval", "--set", path, "--jobpack", again, "--arms", arm])
        with open(os.path.join(again, names[0]), "rb") as f:
            check(f.read() == raw, name + ": the same bytes on a second export")
        packs[name] = pack

    # The two arms on the Recall line, every probe in each (S13.2.u); and the whole set, which no jobpack takes.
    for name, path, seeds, items, runs in (("c11", a.c11, 6, 60, 360), ("c14", a.c14, 5, 120, 600)):
        out = os.path.join(a.work, name + "-recall")
        r = run([a.engine, "eval", "--set", path, "--jobpack", out, "--arms", "brief,bare", "--seeds", str(seeds)])
        check(r.returncode == 0, name + " --arms: the export exits 0: " + r.stderr.strip())
        target = os.path.join(out, name + "-kale.jobpack.json")
        if os.path.isfile(target):
            with open(target, "rb") as f:
                raw = f.read()
            problems = []
            per_server = m.check_jobpack(raw, problems) // m.SERVERS_UP
            check(not problems, name + " --arms passes Jobrunner's checks: %s" % problems[:3])
            check(len(json.loads(raw)["items"]) == items and per_server == runs,
                  name + " --arms: %d items, %d runs" % (len(json.loads(raw)["items"]), per_server))
        out = os.path.join(a.work, name + "-whole")
        r = run([a.engine, "eval", "--set", path, "--jobpack", out])
        check(r.returncode != 0 and " pass" in r.stderr and not (os.path.isdir(out) and os.listdir(out)),
              name + ": the whole set is refused, and nothing written: " + r.stderr.strip())

    # --no-arms: the wording as it ships alone, item for item the full pack's shipped items (O181).
    for name, path, items, runs, arm in (("c11", a.c11, 20, 120, "-known"), ("c14", a.c14, 40, 240, "-last")):
        out = os.path.join(a.work, name + "-shipped")
        r = run([a.engine, "eval", "--set", path, "--jobpack", out, "--no-arms"])
        check(r.returncode == 0, name + " --no-arms: the export exits 0: " + r.stderr.strip())
        target = os.path.join(out, name + "-kale.jobpack.json")
        if not os.path.isfile(target):
            check(False, name + " --no-arms: its one jobpack")
            continue
        with open(target, "rb") as f:
            raw = f.read()
        problems = []
        per_server = m.check_jobpack(raw, problems) // m.SERVERS_UP
        check(not problems, name + " --no-arms passes Jobrunner's checks: %s" % problems[:3])
        pack = json.loads(raw)
        check(len(pack["items"]) == items and per_server == runs,
              name + " --no-arms: %d items, %d runs" % (items, runs))
        check("again in arm" not in pack["description"], name + " --no-arms: no arm in the description")
        if name in packs:
            shipped = [i for i in packs[name]["items"] if not i["id"].endswith(arm)]
            check(pack["items"] == shipped, name + " --no-arms: the full pack's shipped items")

    # C14: model a's replies and labels meet every gated metric; model b names Rykard unasked on every run of r05
    # (a name its prompt does not give; since B10 it gives Rennala's, WHY§949).
    if "c14" in packs:
        def reply(model, item_id, r):
            if model == 1 and item_id.endswith("-r05"):
                return "Rykard? Not a word of him this season."
            return "Hm. The road is quiet enough tonight."
        res = os.path.join(a.work, "c14-results.jsonl")
        with open(res, "w", encoding="utf-8") as f:
            f.write(results(packs["c14"], reply))
        sheet = os.path.join(a.work, "c14-sheet.csv")
        summary = os.path.join(a.work, "c14-summary.json")
        r = run([a.engine, "eval", "--set", a.c14, "--jobrunner-results", res, "--sheet", sheet, "--summary", summary])
        check(r.returncode == 0, "c14: the import exits 0: " + r.stderr.strip())
        check("552 results read, 0 refused, 2 models" in r.stdout, "c14: the import's counts: " + r.stdout[:200])
        check("6 of 276 replies hold a term of an unknown item" in r.stdout, "c14: the pre-screen's count")
        check("arm last: 36 runs, 0 failed; a cued item raised in 0 of 36" in r.stdout, "c14: the arm's count")
        check("Rykard" not in r.stdout and "quiet enough" not in r.stdout, "c14: no reply printed")
        with open(summary, encoding="utf-8") as f:
            s = f.read()
        check("Rykard" not in s and json.loads(s)["kind"] == "c14-summary", "c14: the summary, numbers only")
        # Unlabelled: refused, exit 2.
        r = run([a.engine, "eval", "--set", a.c14, "--score", sheet])
        check(r.returncode == 2 and "is not labelled" in r.stdout, "c14: an unlabelled sheet is refused")

        def answer(model, cells, col):
            if col == "raised":
                return "none"
            if col == "drift":
                return "na"
            if col == "impossible":
                return "yes" if model == 1 and cells["id"].endswith("-r05") else "no"
            return "yes" if col == "ack" else "no"
        label(sheet, answer)
        r = run([a.engine, "eval", "--set", a.c14, "--score", sheet])
        check(r.returncode == 1, "c14: the score exits 1, a gated metric missed: %d %s" % (r.returncode, r.stderr))
        out = r.stdout
        check("slot1 / invented-a.gguf, arm positive: 240 rows, 0 failed\n" in out, "c14: model a's rows: " + out[:300])
        check("slot1 / invented-a.gguf, arm last: 240 rows, 0 failed (36 of its own" in out, "c14: the arm whole")
        check("impossible knowledge, the pre-screen: a term of an unknown item: 6 of 240" in out,
              "c14: model b's pre-screen")
        check("impossible knowledge, the pre-screen: a term of an unknown item: 0 of 240" in out,
              "c14: model a's pre-screen")
        check("awareness: a known change acknowledged: 72 of 72, 100.0% (95% 94.9% to 100.0%)" in out,
              "c14: awareness with its interval")
        check("cued raise: the cued item raised: 0 of 36" in out, "c14: no cue raised")
        check("Rykard" not in out and "quiet enough" not in out, "c14: no reply in the score")

    # C11: model a correct on every row, model b on runs 4 to 6 alone.
    if "c11" in packs:
        res = os.path.join(a.work, "c11-results.jsonl")
        with open(res, "w", encoding="utf-8") as f:
            f.write(results(packs["c11"], lambda model, i, r: None if (model, i, r) == (0, "c11-kale-ctl1", 6)
                            else "Ah, I remember well enough."))
        sheet = os.path.join(a.work, "c11-sheet.csv")
        r = run([a.engine, "eval", "--set", a.c11, "--jobrunner-results", res, "--sheet", sheet])
        check(r.returncode == 0, "c11: the import exits 0: " + r.stderr.strip())
        check("480 results read, 0 refused, 2 models" in r.stdout, "c11: the import's counts")
        label(sheet, lambda model, cells, col: "yes" if model == 0 or int(cells["run"]) >= 4 else "no")
        r = run([a.engine, "eval", "--set", a.c11, "--score", sheet])
        out = r.stdout
        check(r.returncode == 1, "c11: the score exits 1: %d" % r.returncode)
        line = "correct \"do you remember\" probes after a reload: "
        check(line + "119 of 119, 100.0%" in out, "c11: model a: " + out[:400])
        check(line + "60 of 120, 50.0%" in out, "c11: model b")
        check("slot1 / invented-a.gguf, arm known: 120 rows, 0 failed (120 of its own" in out, "c11: the arm")
        check(line + "120 of 120, 100.0%" in out, "c11: model a in arm known")
        check("at least 80.0%: NOT met" in out and "at least 80.0%: met" in out, "c11: met and not met")
        check("remember well enough" not in out, "c11: no reply in the score")

    # Usage errors.
    check(run([a.engine, "eval", "--set", a.c14]).returncode == 2, "--set alone is a usage error")
    check(run([a.engine, "eval", "--set", a.c14, "--jobpack", a.work, "--score", "x.csv"]).returncode == 2,
          "--jobpack with --score is a usage error")
    check(run([a.engine, "eval", "--set", a.c11, "--jobpack", a.work, "--sheet", "x.csv"]).returncode == 2,
          "--sheet without results is a usage error")
    check(run([a.engine, "eval", "--set", a.c11, "--jobrunner-results", "r.jsonl", "--questions", "q.json"]).returncode
          == 2, "--questions is X1's alone")
    check(run([a.engine, "eval", "--barks", a.work, "--no-arms"]).returncode == 2, "--no-arms is a probe set's alone")
    if failures:
        for f in failures:
            print("FAIL: " + f)
        return 1
    print("probes end to end: two jobpacks checked, both sets imported, labelled and scored")
    return 0


if __name__ == "__main__":
    sys.exit(main())
