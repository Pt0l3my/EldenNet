"""Tests for tools/calls/calls.py, on entries of our own invention.

  python3 -I tools/calls/test_calls.py
"""
import datetime
import io
import json
import pathlib
import sys
import tempfile
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import calls  # noqa: E402


def entry(when, **e):
    return "[2026-12-24 %s] %s\n" % (when, json.dumps(e, indent=2, ensure_ascii=False))


def ask(when, request, words, attempt=1, purpose="reply", speaker="Lantern-Keeper"):
    return entry(when, request=request, attempt=attempt, t=1000, purpose=purpose, speaker=speaker,
                 provider="lantern-box", body={"model": "invented-lantern-a", "temperature": 0.8,
                       "messages": [{"role": "system", "content": "You keep the lantern."},
                                    {"role": "user", "content": words}]})


def answer(when, request, words, first=300, total=900, **more):
    return entry(when, request=request, t=2000, provider="lantern-box", model="invented-lantern-a",
                 first_token_ms=first, total_ms=total, content=words, **more)


# A line that quotes a header, at a line's start in the text itself, is no header.
QUOTES = "He said:\n[2026-12-24 20:00:00.000] {\"request\": 99}\nand no more."


class Calls(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.addCleanup(self.dir.cleanup)
        self.folder = pathlib.Path(self.dir.name)

    def write(self, name, *parts):
        (self.folder / name).write_text("".join(parts), encoding="utf-8")

    def run_it(self, *args):
        out = io.StringIO()
        err, sys.stderr = sys.stderr, io.StringIO()
        try:
            code = calls.main([str(self.folder), *args], out)
            return code, out.getvalue(), sys.stderr.getvalue()
        finally:
            sys.stderr = err

    def evening(self):
        self.write("requests.log", ask("21:04:05.100", 17, "Where does the road go?"),
                   ask("21:04:06.900", 17, "Where does the road go?", attempt=2),
                   ask("21:09:00.000", 18, QUOTES), ask("21:20:00.000", 19, "Hail.", speaker="Oar-Mender"),
                   ask("21:30:00.000", 20, "Sum it up.", purpose="memory"))
        self.write("replies.log", answer("21:04:08.000", 17, "Down to\nthe water."),
                   answer("21:09:01.000", 18, "Aye.", first=500, total=1100),
                   answer("21:20:30.000", 19, "", first=-1, total=30000, error="first_token_timeout"))

    def test_a_line_a_call(self):
        self.evening()
        code, out, err = self.run_it()
        self.assertEqual((code, err), (0, ""))
        lines = out.splitlines()
        self.assertEqual([x.split()[0] for x in lines], ["17", "18", "19", "20"])
        self.assertIn("Down to the water.", lines[0])
        self.assertIn("0.30 s", lines[0])
        self.assertIn("first_token_ti", lines[2])
        self.assertIn("no answer", lines[3])

    def test_by_the_clock_a_name_a_job_and_what_failed(self):
        self.evening()
        ids = lambda *a: [x.split()[0] for x in self.run_it(*a)[1].splitlines()]
        self.assertEqual(ids("--at", "21:05"), ["17"])
        self.assertEqual(ids("--at", "21:05", "--within", "5"), ["17", "18"])
        self.assertEqual(ids("--speaker", "oar"), ["19"])
        self.assertEqual(ids("--job", "memory"), ["20"])
        self.assertEqual(ids("--failed"), ["19", "20"])
        self.assertEqual(ids("--at", "03:00"), ["none"])

    def test_across_midnight(self):
        self.write("requests.log", ask("23:59:30.000", 1, "Late."))
        self.assertEqual(self.run_it("--at", "00:00:30")[1].split()[0], "1")

    def test_one_call_whole(self):
        self.evening()
        code, out, _ = self.run_it("--show", "17")
        self.assertEqual(code, 0)
        self.assertIn("sent, attempt 1", out)
        self.assertIn("sent, attempt 2", out)
        self.assertIn("[user]\nWhere does the road go?", out)
        self.assertTrue(out.endswith("Down to\nthe water.\n"))
        self.assertIn(QUOTES, self.run_it("--show", "18")[1])
        self.assertEqual(self.run_it("--show", "5")[0], 1)

    def test_the_summary(self):
        self.evening()
        rows = {x.split()[0]: x.split() for x in self.run_it("--summary")[1].splitlines()}
        self.assertEqual(rows["reply"][1:3], ["3", "1"])
        self.assertIn("0.30", rows["reply"])
        self.assertIn("0.50", rows["reply"])
        self.assertEqual(rows["memory"][1:3], ["1", "1"])

    def test_the_nearest_rank(self):
        self.assertEqual([calls.rank([5], 50), calls.rank([4, 1, 3, 2], 50), calls.rank(range(1, 11), 90)], [5, 2, 9])

    def test_an_entry_cut_off(self):
        whole = ask("21:00:00.000", 1, "One.")
        self.write("requests.log", whole, ask("21:01:00.000", 2, "Two.")[:-40])
        code, out, err = self.run_it()
        self.assertEqual((code, len(out.splitlines())), (0, 1))
        self.assertIn("1 entries could not be read", err)

    def test_an_answer_whose_request_is_gone(self):
        self.write("requests.log", "")
        self.write("replies.log", answer("21:00:00.000", 7, "Aye."))
        self.assertIn("Aye.", self.run_it()[1])
        self.assertIn("Aye.", self.run_it("--show", "7")[1])

    def test_the_other_files(self):
        self.write("requests.1.log", ask("20:00:00.000", 3, "Before."))
        self.write("dashboard-requests.log", ask("19:00:00.000", 4, "Closed."))
        self.assertEqual(self.run_it()[0], 1)
        self.assertEqual(self.run_it("--last")[1].split()[0], "3")
        self.assertEqual(self.run_it("--dashboard")[1].split()[0], "4")

    def test_a_decision(self):
        self.write("replies.log", entry("21:00:00.000", request=8, t=1, purpose="decision", provider="lantern-box",
                                        model="m", total_ms=120, task="addressee", pick="B", picked_by_rules=False))
        self.assertIn("picked B", self.run_it()[1])

    def test_when(self):
        e, bad = calls.entries(ask("21:04:05.100", 17, "x"))
        self.assertEqual((e[0]["when"], bad), (datetime.datetime(2026, 12, 24, 21, 4, 5, 100000), 0))


if __name__ == "__main__":
    unittest.main()
