#!/usr/bin/env python3
"""Tests of reproduce.py: invented programs and folders. Nothing is built. Run with
`python3 -I tools/release/test_reproduce.py`."""
import contextlib
import importlib.util
import io
import os
import struct
import subprocess
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("release_reproduce", os.path.join(HERE, "reproduce.py"))
reproduce = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(reproduce)


def program(text=b"code", data=b"data"):
    """The least of a Windows program that has two sections of 16 bytes."""
    head = bytearray(0x200)
    head[:2] = b"MZ"
    struct.pack_into("<I", head, 0x3C, 0x80)
    head[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<H", head, 0x86, 2)
    struct.pack_into("<H", head, 0x94, 0)  # no optional header
    for i, name in enumerate((b".text", b".data")):
        at = 0x80 + 24 + 40 * i
        head[at:at + len(name)] = name
        struct.pack_into("<II", head, at + 16, 16, 0x200 + 16 * i)
    return bytes(head) + text.ljust(16, b"\0") + data.ljust(16, b"\0")


class Compare(unittest.TestCase):
    def setUp(self):
        self.held = tempfile.TemporaryDirectory()
        self.addCleanup(self.held.cleanup)
        self.a, self.b = (os.path.join(self.held.name, x) for x in "ab")

    def fill(self, folder, flat=False, **changed):
        for name in reproduce.PROGRAMS:
            path = os.path.join(folder, os.path.basename(name) if flat else name)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "wb") as f:
                f.write(changed.get(os.path.basename(name).split(".")[0].replace("-", "_"), program()))

    def test_two_builds_alike_whether_a_tree_or_a_folder_of_programs(self):
        self.fill(self.a)
        self.fill(self.b, flat=True)
        out = io.StringIO()
        self.assertTrue(reproduce.compare(self.a, self.b, out))
        self.assertEqual(out.getvalue().count("the same"), len(reproduce.PROGRAMS))

    def test_a_test_builds_dll_is_one_of_its_own_and_never_taken_for_the_releases(self):
        self.fill(self.a)
        os.makedirs(os.path.join(self.a, "src", "eldennet", "probe"))
        os.replace(os.path.join(self.a, "src", "eldennet", "eldennet.dll"), os.path.join(self.a, reproduce.PROBE))
        self.assertEqual(reproduce.programs(self.a)["probe/eldennet.dll"], os.path.join(self.a, reproduce.PROBE))
        self.assertNotIn("eldennet.dll", reproduce.programs(self.a))
        self.fill(self.b)
        with self.assertRaises(reproduce.Refused):  # a test build against a release
            reproduce.compare(self.a, self.b)
        self.assertIn("eldennet_probe", reproduce.targets(True))
        self.assertNotIn("eldennet", reproduce.targets(True))
        self.assertEqual(reproduce.targets(False), reproduce.TARGETS)

    def test_a_release_never_follows_the_games_own_talk_by_itself(self):
        self.assertIn("-DEN_GAME_TALK=off", reproduce.options("0.1.0", False))
        self.assertIn("-DEN_GAME_TALK=dry", reproduce.options("0.1.0-prealpha.9", True, "dry"))
        with self.assertRaises(reproduce.Refused):
            reproduce.options("0.1.0", False, "dry")

    def test_a_build_answers_the_games_lists_only_where_it_is_asked_to(self):
        for probe in (False, True):
            self.assertIn("-DEN_ANSWERS=OFF", reproduce.options("0.1.0-prealpha.9" if probe else "0.1.0", probe))
        self.assertIn("-DEN_ANSWERS=ON", reproduce.options("0.1.0-prealpha.9", True, answers=True))
        with self.assertRaises(reproduce.Refused):
            reproduce.options("0.1.0", False, answers=True)

    def test_the_file_that_changes_the_game_is_made_only_where_it_is_asked_for(self):
        self.assertIn("-DEN_HAND_PLAY=", reproduce.options("0.1.0-prealpha.9", True))
        self.assertNotIn("eldennet-hand-play", reproduce.targets(True))
        self.assertIn("-DEN_HAND_PLAY=turn", reproduce.options("0.1.0-prealpha.9", True, hand="turn"))
        self.assertIn("eldennet-hand-play", reproduce.targets(True, "turn"))
        with self.assertRaises(reproduce.Refused):
            reproduce.options("0.1.0", False, hand="turn")

    def test_says_in_which_sections_a_program_differs(self):
        self.fill(self.a)
        self.fill(self.b, eldennet_launcher=program(text=b"coda", data=b"dote"))
        out = io.StringIO()
        self.assertFalse(reproduce.compare(self.a, self.b, out))
        self.assertIn("eldennet-launcher.exe: differs: 1 bytes in .text, 2 bytes in .data", out.getvalue())
        self.assertEqual(out.getvalue().count("the same"), len(reproduce.PROGRAMS) - 1)

    def test_another_length_or_no_program_at_all(self):
        self.assertEqual(reproduce.differences(program(), program() + b"x"), ["544 bytes and 545"])
        self.assertEqual(reproduce.differences(b"one", b"two"), ["3 bytes in the header"])
        self.assertEqual(reproduce.sections(b"MZ"), [])

    def test_refuses_folders_that_hold_different_programs_or_none(self):
        self.fill(self.a)
        os.makedirs(self.b)
        with self.assertRaises(reproduce.Refused):
            reproduce.compare(self.a, self.b)
        with self.assertRaises(reproduce.Refused):
            reproduce.compare(self.b, self.b)


class Place(unittest.TestCase):
    def test_empties_its_own_folder_and_refuses_anybody_elses(self):
        with tempfile.TemporaryDirectory() as held:
            place = os.path.join(held, "place")
            reproduce.make_place(place)
            self.assertEqual(os.listdir(place), [reproduce.MARK])
            with open(os.path.join(place, "old"), "w", encoding="utf-8"):
                pass
            reproduce.say_commit("ab" * 20, place)
            with open(os.path.join(place, "COMMIT"), encoding="ascii") as f:
                self.assertEqual(f.read(), "ab" * 20 + "\n")
            reproduce.make_place(place)
            self.assertEqual(os.listdir(place), [reproduce.MARK])  # and no word of a commit that isn't built any more
            other = os.path.join(held, "other")
            os.makedirs(other)
            with open(os.path.join(other, "theirs"), "w", encoding="utf-8"):
                pass
            with self.assertRaises(reproduce.Refused):
                reproduce.make_place(other)
            self.assertEqual(os.listdir(other), ["theirs"])
            link = os.path.join(held, "link")
            os.symlink(place, link)
            with self.assertRaises(reproduce.Refused):
                reproduce.make_place(link)


class Twice(unittest.TestCase):
    """`build` is stood in for: a folder with programs that say which commit they were made from."""

    def git(self, repo, *args):
        return subprocess.run(["git", "-C", repo, "-c", "user.name=t", "-c", "user.email=t@example.invalid", *args],
                              capture_output=True, text=True, check=True).stdout.strip()

    def commit(self, repo):
        self.git(repo, "commit", "--quiet", "--allow-empty", "-m", "another")

    def test_both_builds_are_of_one_commit_when_the_branch_moves_on_between_them(self):
        with tempfile.TemporaryDirectory() as held:
            repo = os.path.join(held, "repo")
            os.makedirs(repo)
            self.git(repo, "init", "--quiet")
            self.commit(repo)
            before, built = self.git(repo, "rev-parse", "HEAD"), []

            def build(label, commit, probe, jobs=0, talk="off", hand="", answers=False):
                built.append(reproduce_named(commit, repo))
                tree = os.path.join(held, f"tree{len(built)}")
                dll = os.path.join(tree, reproduce.PROBE if probe else "eldennet.dll")
                os.makedirs(os.path.dirname(dll))
                with open(dll, "wb") as f:
                    f.write(program(built[-1][:16].encode()))
                self.commit(repo)
                return tree

            reproduce_named, kept = reproduce.named, reproduce.build
            reproduce.build, reproduce.named = build, lambda c: reproduce_named(c, repo)
            try:
                with contextlib.redirect_stdout(io.StringIO()) as out:
                    self.assertTrue(reproduce.twice("0.1.0", "HEAD", False))
                self.assertEqual(built, [before, before])
                self.assertIn("commit " + before, out.getvalue())
                with contextlib.redirect_stdout(io.StringIO()) as out:
                    self.assertTrue(reproduce.twice("0.1.0-prealpha.1", "HEAD", True))
                self.assertIn("probe/eldennet.dll: the same", out.getvalue())
            finally:
                reproduce.build, reproduce.named = kept, reproduce_named

    def test_refuses_a_commit_that_is_not_there(self):
        with self.assertRaises(reproduce.Refused):
            reproduce.named("no-such-branch")


if __name__ == "__main__":
    unittest.main()
