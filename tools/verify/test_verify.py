"""Tests for tools/verify/verify.py: what may go when, what a second run does again, and what it reads.

  python3 -I -m unittest discover -s tools/verify

Nothing is built here: the steps are stood in for by functions of the test's own.
"""
import argparse
import contextlib
import io
import json
import pathlib
import re
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import verify  # noqa: E402

KEY = {"commit": "a" * 40, "dirty": "", "label": "x"}


def passed(record, *names):
    for st in verify.STAGES:
        if not names or st.name in names:
            for step in st.steps():
                record.set_step(st.name, step, True, 1, "")


class Verdict(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.path = pathlib.Path(self.dir.name) / "record.json"

    def tearDown(self):
        self.dir.cleanup()

    def test_a_package_waits_for_what_bears_on_it_and_nothing_else(self):
        r = verify.Record(self.path, KEY)
        self.assertFalse(verify.verdict(r)[0])
        passed(r, "gcc", "rel", "clang", "asan")
        self.assertFalse(verify.verdict(r)[0])
        passed(r, "dbg")
        ready, whole, missing = verify.verdict(r)
        self.assertTrue(ready)
        self.assertFalse(whole)
        self.assertEqual({m[0].split(".")[0] for m in missing}, {"off", "mingw"})
        passed(r)
        self.assertTrue(verify.verdict(r)[1])

    def test_one_failed_step_holds_the_package(self):
        r = verify.Record(self.path, KEY)
        passed(r)
        r.set_step("dbg", "cases", False, 1, "")
        self.assertEqual(verify.verdict(r)[0], False)
        r.set_step("dbg", "cases", True, 1, "")
        r.set_step("mingw", "wine", False, 1, "")
        self.assertEqual(verify.verdict(r)[:2], (True, False))

    def test_the_two_builds_never_sent_come_last(self):
        sends = [st.sends for st in verify.STAGES]
        self.assertEqual(sends, sorted(sends, reverse=True))
        self.assertEqual([st.name for st in verify.STAGES if st.keep], ["rel", "trial"])

    def test_the_trials_package_waits_for_its_own_stage_and_no_other_does(self):
        r = verify.Record(self.path, dict(KEY, trial_label="y"))
        passed(r, "trial")
        self.assertFalse(verify.trials_may_go(r))
        passed(r, "gcc", "rel", "clang", "asan", "dbg", "off", "mingw")
        self.assertTrue(verify.trials_may_go(r))
        r.set_step("trial", "cases", False, 1, "")
        self.assertEqual((verify.verdict(r)[:2], verify.trials_may_go(r)), ((True, False), False))
        without = verify.Record(self.path.with_name("other.json"), KEY)
        passed(without)
        self.assertTrue(verify.verdict(without)[1])
        self.assertFalse(verify.trials_may_go(without))

    def test_the_record_outlives_the_run_and_ends_with_the_commit(self):
        r = verify.Record(self.path, KEY)
        passed(r, "gcc")
        r.set_case("rel", "one", {"ok": True, "s": 1, "failed": 0})
        again = verify.Record(self.path, KEY)
        self.assertTrue(again.step("gcc", "tests")["ok"])
        self.assertTrue(again.case("rel", "one")["ok"])
        for other in (dict(KEY, commit="b" * 40), dict(KEY, dirty="c"), dict(KEY, label="y")):
            new = verify.Record(self.path, other)
            self.assertTrue(new.anew)
            self.assertIsNone(new.step("gcc", "tests"))


class Kept(unittest.TestCase):
    """What a record keeps for another commit."""

    def next_one(self, names, key=None, first=KEY):
        """The record of commit b, after all has passed on commit a; `names` is what git says lies between them."""
        with tempfile.TemporaryDirectory() as d:
            path = pathlib.Path(d) / "record.json"
            r = verify.Record(path, first)
            passed(r)
            r.set_case("rel", "one", {"ok": True, "s": 1, "failed": 0})
            r.set_case("rel", "two", {"ok": False, "s": 1, "failed": 1})
            r.set_step("off", "wine", False, 1, "")
            return verify.Record(path, key or dict(KEY, commit="b" * 40), lambda old, new: names)

    def test_a_mended_harness_runs_the_cases_and_the_first_stage_again(self):
        r = self.next_one(["tests/fakegame/harness.py", "tools/spikepkg/README-READ.txt.in"])
        for stage, step in (("rel", "build"), ("rel", "wine"), ("rel", "tests"), ("asan", "tests"), ("mingw", "wine")):
            self.assertEqual(r.step(stage, step)["on"], "a" * 40)
        for stage, step in (("gcc", "build"), ("gcc", "tests"), ("rel", "cases"), ("dbg", "cases"), ("off", "wine")):
            self.assertIsNone(r.step(stage, step), stage + "." + step)
        self.assertIsNone(r.case("rel", "one"))
        self.assertFalse(verify.verdict(r)[0])

    def test_another_sheet_keeps_the_cases_that_passed(self):
        r = self.next_one(["tools/spikepkg/README-S0E-S4.txt.in", "tools/verify/README.md"])
        self.assertTrue(r.step("dbg", "cases")["ok"])
        self.assertTrue(r.case("rel", "one")["ok"])
        self.assertIsNone(r.case("rel", "two"))
        self.assertEqual({m[0] for m in verify.verdict(r)[2]}, {"gcc.build", "gcc.tests", "gcc.lint", "off.wine"})

    def test_anything_built_and_anything_unknown_keeps_nothing(self):
        for names in (["src/en-gal/src/reader.cpp"], ["tests/fakegame/harness.py", "tests/fakegame/world.cpp"],
                      ["tools/spikepkg/jobs/p64-head.toml"], ["gal/ids.toml"], ["tests/fakegame/CMakeLists.txt"],
                      ["tools/verify/verify.py"], None):
            r = self.next_one(names)
            self.assertEqual((r.kept, r.data["steps"], r.data["cases"], r.anew), ({}, {}, {}, True), names)
        for key in (dict(KEY, commit="b" * 40, label="y"), dict(KEY, commit="b" * 40, dirty="c")):
            self.assertEqual(self.next_one([], key).data["steps"], {})
        changes = dict(KEY, dirty="c")
        self.assertEqual(self.next_one([], dict(changes, commit="b" * 40), changes).data["steps"], {})

    def test_what_is_kept_twice_is_compared_with_where_it_passed(self):
        with tempfile.TemporaryDirectory() as d:
            path, asked = pathlib.Path(d) / "record.json", []

            def changed(old, new):
                asked.append((old[0], new[0]))
                return ["tests/fakegame/harness.py"]
            passed(verify.Record(path, KEY))
            r = verify.Record(path, dict(KEY, commit="b" * 40), changed)
            r.set_step("gcc", "build", True, 1, "")
            r.set_step("rel", "tests", True, 1, "")
            r = verify.Record(path, dict(KEY, commit="c" * 40), changed)
            self.assertEqual({k: len(v) > 0 for k, v in r.kept.items()}, {"a" * 40: True, "b" * 40: True})
            self.assertEqual(r.step("rel", "tests")["on"], "b" * 40)
            self.assertEqual(set(asked), {("a", "b"), ("a", "c"), ("b", "c")})

    def test_git_tells_the_files_or_nothing(self):
        with tempfile.TemporaryDirectory() as d:
            def git(*args):
                return verify.git("-c", "user.name=t", "-c", "user.email=t@example.invalid", *args, cwd=d)
            git("init", "-q")
            for name in ("one", "two"):
                (pathlib.Path(d) / name).write_text(name)
                git("add", name)
                git("commit", "-q", "-m", name)
            self.assertEqual(verify.changed_between("HEAD~1", "HEAD", cwd=d), ["two"])
            self.assertIsNone(verify.changed_between("f" * 40, "HEAD", cwd=d))


class Readers(unittest.TestCase):
    def test_doctest(self):
        text = "[doctest] test cases:   80 |   78 passed | 2 failed | 0 skipped\r\n[doctest] assertions: 9 | 9 passed"
        self.assertEqual(verify.doctest_line(text), (80, 78, 2))
        self.assertIsNone(verify.doctest_line("it stopped"))
        self.assertEqual(verify.doctest_total("[doctest] unskipped test cases passing the current filters: 1182\r\n"), 1182)
        self.assertEqual(verify.doctest_total("it stopped"), 0)

    def test_a_part_tells_its_cases_by_their_times(self):
        text = "0.000120 s: a\r\n12.500000 s: b 3 s: c\nsays 1.0 s: no\n[doctest] test cases: 9 | 9 passed | 0 failed |"
        self.assertEqual(verify.doctest_ran(text), 2)

    def test_parts_hold_every_case_once(self):
        for total, parts in ((1182, 4), (3, 4), (4, 4), (1, 1)):
            held = [n for a, b in verify.parts_of(total, parts) for n in range(a, b + 1)]
            self.assertEqual(held, list(range(1, total + 1)))

    def test_junit(self):
        with tempfile.TemporaryDirectory() as d:
            p = pathlib.Path(d) / "t.xml"
            p.write_text('<testsuite><testcase name="a" time="2.5" status="run"/>'
                         '<testcase name="b" time="9" status="fail"/><testcase name="c" status="notrun"/></testsuite>')
            count, bad, longest = verify.junit(p)
        self.assertEqual((count, bad), (3, ["b", "c"]))
        self.assertEqual(longest[0], (9.0, "b"))

    def test_warnings(self):
        self.assertEqual(verify.warnings_in("a.cpp:1:2: warning: x\nb\nld: warning: y\n"), 2)


class Steps(unittest.TestCase):
    """A run with its steps stood in for."""

    def run_with(self, work, fail=(), stages="", changes=False, trial=""):
        args = argparse.Namespace(work=work, dirty=False, label="x", trial_label=trial, stages=stages, wine="w",
                                  xvfb="x", lanes=2, jobs=2, ccache=False, clang="c", clangxx="c++")
        done = []

        def step(name):
            def f(run, st):
                done.append("%s.%s" % (st.name, name))
                return done[-1] not in fail, "n"
            return f
        states = iter([("a" * 40, "")] + [("a" * 40, "z" if changes else "")] * 99)
        with mock.patch.object(verify, "head_state", lambda: next(states)), \
                mock.patch.multiple(verify.Run, **{n: step(n) for n in ("build", "wine", "tests", "lint", "cases")}), \
                contextlib.redirect_stdout(io.StringIO()) as out:
            try:
                code = verify.Run(args).go()
            except SystemExit as e:
                code = str(e)
        return code, done, out.getvalue()

    def configured(self, ccache):
        """What each tree is configured with, its build stood in for."""
        seen = {}

        def call(run, cmd, *_, **__):
            if cmd[0] == "cmake" and "-S" in cmd:
                seen[str(cmd[cmd.index("-B") + 1]).rsplit("-", 1)[1]] = cmd
            return 0
        with tempfile.TemporaryDirectory() as d, mock.patch.object(verify, "ROOT", pathlib.Path(d) / "tree"), \
                mock.patch.object(verify, "head_state", lambda: ("a" * 40, "")), \
                mock.patch.object(verify.shutil, "which", lambda _: "x"), \
                mock.patch.multiple(verify.Run, call=call, text=lambda run, log: ""), \
                contextlib.redirect_stdout(io.StringIO()):
            (pathlib.Path(d) / "tree").mkdir()
            run = verify.Run(argparse.Namespace(work=d + "/work", dirty=False, label="x", trial_label="t", stages="",
                                                wine="w", xvfb="x", lanes=2, jobs=2, ccache=ccache, clang="c",
                                                clangxx="c++"))
            for st in verify.STAGES:
                verify.Run.build(run, st)
        return seen

    def under_wine(self, total=10, breaks="", loses=0):
        """The suites of a tree under Wine, one of them split: (passed, note, what was run)."""
        ran = []

        def call(run, cmd, log, **_):
            exe, more = cmd[1], list(cmd[2:])
            ran.append((exe, *more))
            if more == ["--count"]:
                pathlib.Path(log).write_text("filters: %d\n" % total if total else "")
                return 0
            bad = breaks != "" and breaks in " ".join([exe] + more)
            # As doctest does: the last lines have the suite's cases, whatever part of them ran.
            cases, times = (total, "") if more else (5, "")
            if more:
                self.assertEqual(more[0], "--duration=true")
                first, last = (int(m.split("=")[1]) for m in more[1:])
                times = "0.010000 s: a case\n" * (last - first + 1 - loses)
            pathlib.Path(log).write_text("%stest cases: %d | %d passed | %d failed" % (times, cases, cases - bad, bad))
            return int(bad)
        with tempfile.TemporaryDirectory() as d, mock.patch.object(verify, "ROOT", pathlib.Path(d) / "tree"), \
                mock.patch.object(verify, "head_state", lambda: ("a" * 40, "")), \
                mock.patch.multiple(verify.Run, call=call, lanes=lambda run, work, todo, _: [work(0, "p", x) for x in todo]):
            run = verify.Run(argparse.Namespace(work=d + "/work", dirty=False, label="x", trial_label="t", stages="",
                                                wine="w", xvfb="x", lanes=2, jobs=2, ccache=False, clang="c", clangxx="c++"))
            st = next(s for s in verify.STAGES if s.name == "dbg")
            for name in ("en_core_tests", "en_gal_tests"):
                at = run.tree(st) / "src" / name
                at.mkdir(parents=True)
                (at / (name + ".exe")).write_text("")
            return (*verify.Run.wine(run, st), ran)

    def test_the_longest_suite_runs_in_parts_that_hold_every_case(self):
        ok, note, ran = self.under_wine()
        self.assertTrue(ok)
        self.assertEqual(note, "2 suites, 15 cases")
        self.assertEqual(ran, [("./en_core_tests.exe", "--count")] + [
            ("./en_core_tests.exe", "--duration=true", "--first=%d" % a, "--last=%d" % b)
            for a, b in ((1, 2), (3, 5), (6, 7), (8, 10))] +
            [("./en_gal_tests.exe",)])

    def test_a_part_that_fails_or_loses_a_case_fails_the_suite(self):
        ok, note, _ = self.under_wine(breaks="--first=3")
        self.assertFalse(ok)
        self.assertIn("failed: en_core_tests-part2", note)
        ok, note, _ = self.under_wine(loses=1)
        self.assertFalse(ok)
        self.assertIn("en_core_tests: 6 of 10 cases ran", note)

    def test_a_suite_that_tells_no_count_runs_whole(self):
        ok, _, ran = self.under_wine(total=0)
        self.assertTrue(ok)
        self.assertEqual(ran[1:], [("./en_core_tests.exe",), ("./en_gal_tests.exe",)])

    def test_only_two_trees_precompile_headers(self):
        seen = self.configured(ccache=False)
        self.assertEqual(sorted(n for n, cmd in seen.items() if "-DEN_PCH=ON" in cmd), ["dbg", "off"])
        self.assertEqual(len(seen), len(verify.STAGES))
        self.assertFalse([n for n, cmd in self.configured(ccache=True).items() if "-DEN_PCH=ON" in cmd])

    def test_the_trials_tree_alone_writes_and_has_its_own_label(self):
        seen = self.configured(ccache=True)
        self.assertEqual([n for n, cmd in seen.items() if "-DEN_TRIAL=ON" in cmd], ["trial"])
        self.assertEqual([n for n, cmd in seen.items() if "-DEN_VERSION_LABEL=t" in cmd], ["trial"])
        self.assertEqual(sorted(n for n, cmd in seen.items() if "-DCMAKE_CXX_COMPILER_LAUNCHER=ccache" not in cmd),
                         ["rel", "trial"])

    def test_the_trials_stage_runs_where_its_label_is_given(self):
        with tempfile.TemporaryDirectory() as d:
            _, done, out = self.run_with(d)
        self.assertFalse([x for x in done if x.startswith("trial.")])
        self.assertIn("the trials' package is not checked", out)
        self.assertNotIn("TRIALS-MAY-GO", out)
        with tempfile.TemporaryDirectory() as d:
            code, done, out = self.run_with(d, trial="y")
        self.assertEqual((code, done[-1]), (0, "trial.cases"))
        self.assertLess(out.index("PACKAGE-MAY-GO"), out.index("TRIALS-MAY-GO"))
        self.assertIn("ALL-PASSED", out)
        with tempfile.TemporaryDirectory() as d:
            code, _, out = self.run_with(d, trial="y", fail=("trial.cases",))
        self.assertEqual(code, 1)
        self.assertNotIn("TRIALS-MAY-GO", out)
        self.assertNotIn("ALL-PASSED", out)

    def test_a_package_may_go_before_the_last_two(self):
        with tempfile.TemporaryDirectory() as d:
            code, done, out = self.run_with(d)
        self.assertEqual(code, 0)
        self.assertLess(out.index("dbg.cases ok"), out.index("PACKAGE-MAY-GO"))
        self.assertLess(out.index("PACKAGE-MAY-GO"), out.index("off.build"))
        self.assertIn("ALL-PASSED", out)
        self.assertEqual(done[:3], ["gcc.build", "gcc.tests", "gcc.lint"])

    def test_a_failure_is_told_holds_the_package_and_alone_is_run_again(self):
        with tempfile.TemporaryDirectory() as d:
            code, _, out = self.run_with(d, fail=("rel.cases",))
            self.assertEqual(code, 1)
            self.assertNotIn("PACKAGE-MAY-GO", out)
            self.assertIn("rel.cases: failed", out)
            code, done, out = self.run_with(d)
            self.assertEqual(code, 0)
            # The tree is gone in this test (nothing was built), so it is built again first.
            self.assertEqual(done, ["rel.build", "rel.cases"])
            self.assertIn("PACKAGE-MAY-GO", out)

    def test_a_tree_of_another_commit_is_not_run_from(self):
        with tempfile.TemporaryDirectory() as d, mock.patch.object(verify, "ROOT", pathlib.Path(d) / "tree"):
            self.run_with(d + "/work", fail=("rel.cases",), stages="rel")
            tree = pathlib.Path(d) / "tree" / "build-v-rel"
            tree.mkdir(parents=True)
            for commit, again in (("a", ["rel.cases"]), ("b", ["rel.build", "rel.cases"])):
                (tree / "verify-key.json").write_text(json.dumps(dict(KEY, commit=commit * 40)))
                _, done, _ = self.run_with(d + "/work", fail=("rel.cases",), stages="rel")
                self.assertEqual(done, again)

    def test_a_build_that_fails_runs_nothing_from_it(self):
        with tempfile.TemporaryDirectory() as d:
            _, done, _ = self.run_with(d, fail=("asan.build",), stages="asan")
        self.assertEqual(done, ["asan.build"])

    def test_what_a_round_wrote_is_kept_from_its_next_run(self):
        with tempfile.TemporaryDirectory() as d:
            lane = pathlib.Path(d) / "lane"
            made = lane / "clang-cl-read-one" / "appdata" / "EldenNet" / "probe" / "job-x"
            made.mkdir(parents=True)
            run = mock.Mock(work=pathlib.Path(d) / "work")
            for tail, tape in (("", b"first"), ("-alone", b"second")):
                (made / "lodestar-tape.bin").write_bytes(tape)
                verify.Run.keep_round(run, verify.STAGES[1], lane, "read-one", tail)
            verify.Run.keep_round(run, verify.STAGES[1], lane, "writes-nothing")
            kept = run.work / "kept" / verify.STAGES[1].name
            self.assertEqual(sorted(k.name for k in kept.iterdir()), ["read-one", "read-one-alone"])
            self.assertEqual((kept / "read-one" / "job-x" / "lodestar-tape.bin").read_bytes(), b"first")
            self.assertEqual((kept / "read-one-alone" / "job-x" / "lodestar-tape.bin").read_bytes(), b"second")

    def test_a_checkout_that_changes_meanwhile_does_not_count(self):
        with tempfile.TemporaryDirectory() as d:
            code, done, _ = self.run_with(d, stages="gcc", changes=True)
            self.assertIn("does not count", code)
            self.assertEqual(done, ["gcc.build"])
            record = verify.Record(pathlib.Path(d) / "record.json", dict(KEY))
            self.assertIsNone(record.step("gcc", "build"))


class Sources(unittest.TestCase):
    def test_no_path_of_one_machine(self):
        for name in ("verify.py", "README.md"):
            text = (pathlib.Path(__file__).resolve().parent / name).read_text(encoding="utf-8")
            self.assertIsNone(re.search(r"/(home|root|tmp|Users)/", text), name)


if __name__ == "__main__":
    unittest.main()
