#!/usr/bin/env python3
"""Tests of the player's package (build.py): invented build trees, one that packs and one for each reason it is refused.
Run with `python3 -I tools/release/test_build.py`. No program of a real build is read, started or needed."""
import contextlib
import hashlib
import importlib.util
import io
import os
import re
import shutil
import stat
import sys
import tempfile
import unittest
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("release_build", os.path.join(HERE, "build.py"))
build = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(build)

VERSION, COMMIT = build.pin()


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data if isinstance(data, bytes) else data.encode())


def cache(tree, **values):
    base = {"CMAKE_BUILD_TYPE": "Release", "CMAKE_TOOLCHAIN_FILE": "cmake/clang-cl.cmake", "CMAKE_HOME_DIRECTORY": tree}
    write(os.path.join(tree, "CMakeCache.txt"),
          "".join("%s:STRING=%s\n" % kv for kv in {**base, **values}.items()))


DETAILS = ("CompanyName", "FileDescription", "FileVersion", "LegalCopyright", "ProductName")


def program(flags, more=b"", details=DETAILS):
    """The least of a Windows program that names its rule for libraries (/DEPENDENTLOADFLAG), one section with a load
    configuration in it, and says whose it is: `more` behind it, its `details`, and its checksum over the whole."""
    head = bytearray(0x400)
    head[0:2], head[60:64], head[64:68] = b"MZ", (64).to_bytes(4, "little"), b"PE\0\0"
    head[64 + 6:64 + 8], head[64 + 20:64 + 22] = (1).to_bytes(2, "little"), (240).to_bytes(2, "little")
    head[64 + 24 + 192:64 + 24 + 196] = (0x1000).to_bytes(4, "little")
    for k, value in ((8, 0x100), (12, 0x1000), (16, 0x100), (20, 0x300)):
        head[64 + 24 + 240 + k:64 + 24 + 240 + k + 4] = value.to_bytes(4, "little")
    head[0x300 + 0x4E:0x300 + 0x50] = flags.to_bytes(2, "little")
    whole = bytes(head) + more + b"".join(k.encode("utf-16-le") for k in details)
    return whole[:64 + 88] + build.checksum(whole).to_bytes(4, "little") + whole[64 + 92:]


class Package(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.dir)
        self.tree, self.grace = os.path.join(self.dir, "b"), os.path.join(self.dir, "g")
        self.out = os.path.join(self.dir, "out", "EldenNet.zip")
        self.commit = "abc1234"
        real = build.shared.git_commit
        build.shared.git_commit = lambda repo=build.REPO: COMMIT if repo == self.grace else self.commit
        self.addCleanup(setattr, build.shared, "git_commit", real)
        self.engine(0)
        self.graceui()
        self.eldennet("player", "0.1.0")
        self.addCleanup(setattr, build, "STEPS", build.STEPS)
        build.STEPS = os.path.join(self.dir, "steps")
        self.steps()

    def steps(self, name="prealpha-3", id="prealpha-3", **step):
        one = {"title": "Ring the bell", "where": "The tower.", "do": "Ring it.", "minutes": 2, **step}
        write(os.path.join(self.dir, "steps", name + ".toml"), 'schema = 1\nid = "%s"\n[[step]]\n%s' % (
            id, "".join("%s = %s\n" % (k, v if isinstance(v, int) else '"%s"' % v) for k, v in one.items())))

    def engine(self, code, text=0):
        """An engine that says `code` of the game's table and `text` of the content."""
        self.eng = os.path.join(self.dir, "engine")
        self.asked = os.path.join(self.dir, "asked")
        write(self.asked, "")
        write(self.eng, "#!/bin/sh\necho \"$@\" >> %s\ncase \"$2\" in\n"
                        "--gal) echo 'talk waits on: ui'; exit %d ;;\n"
                        "*) echo 'KN6 report a.toml:1: a flag'; echo 'KN10 error a.toml:2: review'; exit %d ;;\nesac\n"
              % (self.asked, code, text))
        os.chmod(self.eng, os.stat(self.eng).st_mode | stat.S_IXUSR)

    def eldennet(self, kind, label, dll=b"", flags=0x800, details=DETAILS, **options):
        cache(self.tree, EN_VERSION_LABEL=label, EN_PROBE="ON" if kind == "play" else "OFF", **options)
        with open(os.path.join(build.REPO, "src", "en-launcher", "src", "win", "launcher.manifest"), "rb") as f:
            manifest = f.read()
        for name in ("eldennet-launcher.exe", "eldennet-dashboard.exe"):
            write(os.path.join(self.tree, "src", "en-launcher", name), program(flags, label.encode() + manifest, details))
        write(os.path.join(self.tree, "devkit", "eldennet-devkit.exe"), program(0x800, label.encode()))
        self.model(b"a net")
        body = label.encode() + b" cloud-budget " + dll
        write(os.path.join(self.tree, "src", "eldennet", "eldennet.dll"), program(0, body))
        write(os.path.join(self.tree, "src", "eldennet", "probe", "eldennet.dll"), program(0, body + build.SPECIAL_BUILD))
        for lib in ("nlohmann/LICENSE.MIT", "tomlplusplus/LICENSE", "imgui-1.93.0/LICENSE.txt"):
            write(os.path.join(self.tree, "_deps", *lib.split("/")), "A licence.\n")
        for lib in ("libogg-1.3.5", "libvorbis-1.3.7"):
            write(os.path.join(self.tree, "_deps", lib, "COPYING"), "The licence of %s.\n" % lib)
        write(os.path.join(self.tree, "_deps", "dr_mp3-0.7.4", "LICENSE"), "The licence of dr_mp3-0.7.4.\n")

    def model(self, data):
        """A search model of the tree's own, pinned as this checkout would pin it."""
        write(os.path.join(self.tree, "search", "search.model"), data)
        write(os.path.join(self.dir, "pins", "cmake", "search_model.cmake"),
              "set(EN_SEARCH_SHA256 %s)\n" % hashlib.sha256(data).hexdigest())
        self.addCleanup(setattr, build, "PINS", build.PINS)
        build.PINS = os.path.join(self.dir, "pins")

    def graceui(self, version=VERSION, dll=program(0, b"grace"), listed=None, more=None, **options):
        cache(self.grace, **options)
        folder = os.path.join(self.grace, "GraceUI")
        shutil.rmtree(folder, ignore_errors=True)
        files = {"graceui.dll": dll, "LICENSE.txt": b"A licence.\n",
                 "web/index.html": b'<!doctype html><script src="/assets/index-Ab1.js"></script>\n'
                                   b'<link rel="stylesheet" href="/assets/style-Ef3.css">\n',
                 "web/assets/style-Ef3.css": b"".join(b"url(/assets/face-%d.woff2)\n" % i for i in range(9)),
                 **{"web/assets/face-%d.woff2" % i: b"wOF2%d" % i for i in range(9)},
                 "web/assets/index-Ab1.js": b'import("./map-Cd2.js")\n', "web/assets/map-Cd2.js": b"0\n", **(more or {})}
        for name, data in files.items():
            write(os.path.join(folder, *name.split("/")), data)
        toml = 'graceui = "%s"\nabi = [1, 20]\n' % version
        for name, data in {**files, **(listed or {})}.items():
            toml += '[files."%s"]\nsize = %d\nsha256 = "%s"\n' % (name, len(data), hashlib.sha256(data).hexdigest())
        write(os.path.join(folder, "graceui.toml"), toml)

    def run_build(self, kind="player"):
        """The exit code and what was said."""
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = build.main([kind, "--build", self.tree, "--graceui", self.grace, "--engine", self.eng,
                               "--out", self.out])
        return code, out.getvalue() + err.getvalue()

    def refused(self, words, kind="player"):
        code, said = self.run_build(kind)
        self.assertEqual(code, 1, said)
        self.assertIn(words, said)
        self.assertFalse(os.path.exists(self.out))

    def test_a_players_package(self):
        code, said = self.run_build()
        self.assertEqual(code, 0, said)
        with open(self.asked, encoding="utf-8") as f:
            self.assertRegex(f.read(), r"^lint --gal \S+ --for talk --release\n"
                                       r"lint --knowledge \S+eldenring --states \S+flagstates --release\n$")
        with zipfile.ZipFile(self.out) as z:
            files = {n: z.read(n) for n in z.namelist()}
        # The zip holds one folder, so that unpacking it anywhere leaves nothing loose (the owner, 2026-12-26).
        self.assertEqual({n.split("/")[0] for n in files}, {"EldenNet"})
        files = {n[len("EldenNet/"):]: d for n, d in files.items()}
        # What lies in it goes into the game's folder: one program and two folders (O269), no file of the player's own.
        self.assertEqual({n.split("/")[0] for n in files}, {"EldenNet.exe", "EldenNet", "GraceUI"})
        self.assertEqual([n for n in files if n.split("/")[1:2] == ["user"]], [])
        self.assertTrue({"EldenNet.exe", "GraceUI/graceui.dll", "GraceUI/graceui.toml"} | {"EldenNet/" + n for n in (
            "eldennet-dashboard.exe", "eldennet-devkit.exe", "eldennet.dll", "search.model", "gal/builds.toml", "README.txt",
            "LICENSE.txt", "THIRD_PARTY.md", "THIRD-PARTY-NOTICES.txt", "SHA256SUMS")} <= set(files))
        # Every file but the sums themselves is in them, at its own hash.
        sums = dict(reversed(line.split("  ", 1)) for line in files["EldenNet/SHA256SUMS"].decode().splitlines())
        self.assertEqual(set(sums), set(files) - {"EldenNet/SHA256SUMS"})
        for name, digest in sums.items():
            self.assertEqual(hashlib.sha256(files[name]).hexdigest(), digest, name)
        for lib in ("libogg-1.3.5", "libvorbis-1.3.7", "dr_mp3-0.7.4"):  # the voices' decoders in eldennet-devkit.exe
            self.assertIn("The licence of %s.\r\n" % lib, files["EldenNet/THIRD-PARTY-NOTICES.txt"].decode())
        text = files["EldenNet/README.txt"].decode()
        self.assertTrue(text.startswith("EldenNet 0.1.0\r\n==============\r\n"))
        self.assertNotIn("TEST BUILD", text)
        self.assertNotIn("steps.toml", text)
        self.assertNotIn("EldenNet/steps.toml", files)
        self.assertIn("GraceUI %s" % VERSION, " ".join(text.split()))
        self.assertEqual([line for line in text.split("\r\n") if len(line) > 80], [])
        # What the in-game page Installing says the download holds, it holds.
        with open(os.path.join(build.REPO, "src", "en-overlay", "docs", "installing.md"), encoding="utf-8") as f:
            page = f.read().split("## What is in the download", 1)[1].split("\n## ", 1)[0]
        named = re.findall(r"^- (?:The )?`([^`]+)`", page, re.M)
        self.assertEqual(named, ["EldenNet.exe", "EldenNet", "GraceUI", "EldenNet/eldennet.dll",
                                 "EldenNet/eldennet-dashboard.exe", "EldenNet/eldennet-devkit.exe",
                                 "EldenNet/search.model", "EldenNet/gal"])
        for name in named:
            self.assertTrue(any(f == name or f.startswith(name + "/") for f in files), name)
        with open(self.out, "rb") as f:
            first = f.read()
        self.assertEqual(self.run_build()[0], 0)
        with open(self.out, "rb") as f:
            self.assertEqual(f.read(), first)  # the same inputs, the same zip

    def test_a_play_package(self):
        self.eldennet("play", "0.1.0-prealpha.3")
        self.engine(0, text=1)  # the owner's own play may hold text that still waits for its review
        code, said = self.run_build("play")
        self.assertEqual(code, 0, said)
        with open(self.asked, encoding="utf-8") as f:
            asked = f.read()
        self.assertNotIn("--release", asked)
        self.assertNotIn("--knowledge", asked)
        with zipfile.ZipFile(self.out) as z:
            self.assertIn(b"THIS IS A TEST BUILD", z.read("EldenNet/EldenNet/README.txt"))
            self.assertNotIn(b"eldennet-hand", z.read("EldenNet/EldenNet/README.txt"))  # nor is it there
            self.assertIn(b"Ring the bell", z.read("EldenNet/EldenNet/steps.toml"))
            self.assertIn(build.SPECIAL_BUILD, z.read("EldenNet/EldenNet/eldennet.dll"))

    def test_a_package_that_only_logs_the_games_talk_says_so(self):
        for talk, said in (("off", False), ("dry", True)):
            self.eldennet("play", "0.1.0-prealpha.3", EN_GAME_TALK=talk)
            self.assertEqual(self.run_build("play")[0], 0)
            with zipfile.ZipFile(self.out) as z:
                self.assertEqual(b"ONE THING RUNS OUT OF SIGHT" in z.read("EldenNet/EldenNet/README.txt"), said)

    def test_what_to_test_is_of_this_build_and_short(self):
        self.eldennet("play", "0.1.0-prealpha.4")
        self.refused("no steps to test: prealpha-4.toml", "play")
        self.steps("prealpha-4")
        self.refused("prealpha-4.toml is not the list of this build", "play")
        self.steps("prealpha-4", "prealpha-4", minutes=3)
        self.refused("step 1 of prealpha-4.toml takes more than two minutes", "play")
        self.steps("prealpha-4", "prealpha-4", title="a" * 57)
        self.refused("step 1 of prealpha-4.toml: too long: title", "play")
        self.steps("prealpha-4", "prealpha-4", where="")
        self.refused("it needs a title, a place and what to do", "play")
        self.steps("prealpha-4", "prealpha-4")
        self.assertEqual(self.run_build("play")[0], 0)

    def test_the_lists_that_are_written(self):
        build.STEPS = os.path.join(HERE, "steps")
        for name in os.listdir(build.STEPS):
            self.assertIn(b"[[step]]", build.steps("0.1.0-" + name[:-len(".toml")].replace("-", ".")), name)

    def test_the_search_model_is_the_one_that_is_pinned(self):
        path = os.path.join(self.tree, "search", "search.model")
        write(path, b"another net")
        self.refused("the build's search model isn't the one this checkout pins")
        os.remove(path)
        self.refused("the build has no search model")

    def test_a_table_that_cannot_carry_a_conversation(self):
        self.engine(1)
        self.refused("talk waits on: ui")

    def test_text_nobody_has_reviewed(self):
        self.engine(0, text=1)
        self.refused("the content is not ready for a release:\nKN10 error a.toml:2: review")
        self.assertNotIn("KN6", self.run_build()[1])

    def test_the_wrong_tree(self):
        self.eldennet("play", "0.1.0-prealpha.3")
        self.refused("EN_PROBE off")
        self.eldennet("player", "0.1.0")
        self.refused("EN_PROBE on", "play")
        for label in ("0.1.0-prealpha.1", "0.1.0-lodestar.52", "0.1"):
            self.eldennet("player", label)
            self.refused("EN_VERSION_LABEL")
        self.eldennet("player", "0.1.0", EN_GAME_TALK="dry")
        self.refused("EN_GAME_TALK must be off")
        self.eldennet("player", "0.1.0", CMAKE_BUILD_TYPE="Debug")
        self.refused("Release one")
        self.eldennet("player", "0.1.0", CMAKE_TOOLCHAIN_FILE="cmake/mingw.cmake")
        self.refused("clang-cl one")
        self.eldennet("player", "0.1.0", EN_ACTIONS="ON")
        self.refused("EN_ACTIONS must be off")
        self.eldennet("player", "0.1.0-rc.2")
        self.commit = "abc1234+changes"
        self.refused("clean checkout")

    def test_a_program_that_takes_libraries_from_its_folder(self):
        self.eldennet("player", "0.1.0", flags=0)
        self.refused("eldennet-launcher.exe would take Windows' libraries from the folder it lies in")

    def test_a_program_that_does_not_say_whose_it_is(self):
        self.eldennet("player", "0.1.0", details=DETAILS[1:])
        self.refused("eldennet-launcher.exe doesn't say whose it is: its version details hold no CompanyName")
        self.eldennet("player", "0.1.0")
        self.graceui(dll=program(0, b"grace", details=()))
        self.refused("GraceUI\\graceui.dll doesn't say whose it is: its version details hold no CompanyName, File")
        self.graceui(dll=program(0, b"grace") + b"!")
        self.refused("GraceUI\\graceui.dll has a wrong checksum")

    def test_the_checksum_of_a_program(self):
        """Worked out by hand: three words that run over, the field itself left out, and an odd length."""
        data = bytearray(164)
        data[60], data[64 + 88:64 + 92] = 64, b"\xff\xff\xff\xff"
        data[156:163] = b"\xff\xff\xff\xff\x02\x00\x01"
        self.assertEqual(build.checksum(bytes(data[:163])), 64 + 2 + 1 + 163)

    def test_the_wrong_dll(self):
        self.eldennet("player", "0.1.0", dll=build.SPECIAL_BUILD)
        self.refused("the probe build")
        self.eldennet("player", "0.1.0", dll=b"MH_CreateHook")
        self.refused("GraceUI's alone")
        for name, why in (("eldennet-trial.dll", "knows the trial that writes to the game"),
                          ("eldennet-hand.dll", "knows the file that changes numbers in the game, and this package has none")):
            for letters in ("ascii", "utf-16-le"):
                self.eldennet("play", "0.1.0-prealpha.3", dll=build.SPECIAL_BUILD + b" " + name.encode(letters))
                self.refused(why, "play")
        self.eldennet("player", "0.1.0")
        write(os.path.join(self.tree, "src", "eldennet", "eldennet.dll"), b"MZ 0.1.0")
        self.refused("no presets")

    def test_the_file_that_changes_numbers_in_the_game(self):
        """It goes with a test build that named its kinds, and with those alone (O261); the game's own lines are hidden in
        no package before the owner's yes to that very one (O267)."""
        label, mark = "0.1.0-prealpha.3", b"eldennet-hand kind: %s\0"
        knows = build.SPECIAL_BUILD + " eldennet-hand.dll".encode("utf-16-le")

        def hand(*kinds, details=DETAILS):
            write(os.path.join(self.tree, *build.HAND_AT),
                  program(0, label.encode() + b"".join(mark % k for k in kinds), details))
        self.eldennet("play", label, dll=knows, EN_HAND_PLAY="turn")
        for kinds in ((), (b"lines",), (b"turn", b"lines")):
            hand(*kinds)
            self.refused("and its build named ['turn']", "play")
        hand(b"turn", details=DETAILS[1:])
        self.refused("eldennet-hand.dll doesn't say whose it is", "play")
        hand(b"turn")
        code, said = self.run_build("play")
        self.assertEqual(code, 0, said)
        with zipfile.ZipFile(self.out) as z:
            self.assertIn("EldenNet/EldenNet/eldennet-hand.dll", z.namelist())
            told = z.read("EldenNet/EldenNet/README.txt")
        self.assertIn(b"ONE THING IN THE GAME CHANGES", told)
        self.assertIn(b"- eldennet-hand.dll: turns someone", told)
        os.remove(self.out)
        self.eldennet("play", label, dll=build.SPECIAL_BUILD, EN_HAND_PLAY="turn")
        self.refused("doesn't know the file that changes numbers in the game", "play")
        for named in ("lines", "turn;lines"):
            self.eldennet("play", label, dll=knows, EN_HAND_PLAY=named)
            self.refused("EN_HAND_PLAY names ['lines']", "play")
        self.eldennet("player", "0.1.0", EN_HAND_PLAY="turn")
        self.refused("EN_HAND_PLAY must be empty")

    def test_the_keys_that_answer_the_games_lists(self):
        """In a test package whose build named them, which tells what they can cost, and never in a player's (O286)."""
        label = "0.1.0-prealpha.3"
        self.eldennet("play", label, dll=build.SPECIAL_BUILD + build.ANSWERS)
        self.refused("eldennet.dll answers the game's own lists by keys, and its build says otherwise", "play")
        self.eldennet("play", label, dll=build.SPECIAL_BUILD, EN_ANSWERS="ON")
        self.refused("eldennet.dll doesn't answer the game's own lists by keys", "play")
        for dll, options, tells in ((build.ANSWERS, {"EN_ANSWERS": "ON"}, True), (b"", {}, False)):
            self.eldennet("play", label, dll=build.SPECIAL_BUILD + dll, **options)
            code, said = self.run_build("play")
            self.assertEqual(code, 0, said)
            with zipfile.ZipFile(self.out) as z:
                told = b" ".join(z.read("EldenNet/EldenNet/README.txt").split())
            os.remove(self.out)
            self.assertEqual(b"WHAT YOU SAY CAN CHOOSE IN THE GAME" in told, tells)
            self.assertEqual(b"can cost you an item, a quest or a character" in told, tells)
        self.eldennet("player", "0.1.0", EN_ANSWERS="ON")
        self.refused("EN_ANSWERS must be off")
        self.eldennet("player", "0.1.0", dll=build.ANSWERS)
        self.refused("answers the game's own lists by keys")

    def test_the_wrong_graceui(self):
        self.graceui(version="0.2.1")
        self.refused("pinned to %s" % VERSION)
        self.graceui(GRACEUI_TEST_EXPORTS="ON")
        self.refused("without GRACEUI_TEST_EXPORTS")
        self.graceui(dll=b"MZ GraceUI_Test_GetState")
        self.refused("test build")
        self.graceui(listed={"fonts/OFL.txt": b"missing"})
        self.refused("differ: ['fonts/OFL.txt']")
        self.graceui()
        write(os.path.join(self.grace, "GraceUI", "web", "index.html"), b"changed")
        self.refused("is not the file")
        self.graceui(more={"web/assets/face-4.woff2": b"<!doctype html>"})
        self.refused("GraceUI's folder holds 8 of the nine fonts of its browser view")
        self.graceui(more={"web/assets/index-Zz9.js": b"an older page\n"})
        self.refused("earlier build, which its page never asks for: ['GraceUI/web/assets/index-Zz9.js']")
        self.graceui()
        write(os.path.join(self.grace, "GraceUI", "user", "graceui.toml"), b"mine")
        code, said = self.run_build()
        self.assertEqual(code, 0, said)  # a test run's kept settings: left out, not refused
        with zipfile.ZipFile(self.out) as z:
            self.assertFalse([n for n in z.namelist() if "/user/" in n])


class Tables(unittest.TestCase):
    """A patch day's release: gal/ alone, held to the release it is for."""

    def setUp(self):
        self.dir = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.dir)
        self.out = os.path.join(self.dir, "tables.zip")
        self.now = dict((n[len("gal/"):], d) for n, d in build.shared.gal_files())
        self.old = {**self.now, "builds.toml": b'[[build]]\nkey = "2.7.2.0-ww"\napp = "1.17.2"\n'}
        self.commit = "0123abc"
        for target, name, value in ((build, "released_tables", lambda release: self.old),
                                    (build.shared, "git_commit", lambda: self.commit)):
            self.addCleanup(setattr, target, name, getattr(target, name))
            setattr(target, name, value)
        self.engine()

    def engine(self, label="0.1.0", code=0):
        self.eng = os.path.join(self.dir, "engine")
        write(self.eng, "#!/bin/sh\nif [ \"$1\" = version ]; then echo eldennet-engine %s; exit 0; fi\n"
                        "[ \"$1 $2 $4 $5 $6\" = 'lint --gal --for talk --release' ] || exit 9\n"
                        "echo 'talk waits on: ui'; exit %d\n" % (label, code))
        os.chmod(self.eng, os.stat(self.eng).st_mode | stat.S_IXUSR)

    def run_build(self, *more, release="v0.1.0"):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = build.main(["tables", "--release", release, "--engine", self.eng, "--out", self.out, *more])
        return code, out.getvalue() + err.getvalue()

    def refused(self, words, **options):
        code, said = self.run_build(**options)
        self.assertEqual(code, 1, said)
        self.assertIn(words, said)
        self.assertFalse(os.path.exists(self.out))

    def test_the_package(self):
        code, said = self.run_build()
        self.assertEqual(code, 0, said)
        with zipfile.ZipFile(self.out) as z:
            files = {n: z.read(n) for n in z.namelist()}
        # One folder, which takes the old one's place, and in it every table byte for byte.
        self.assertEqual({n.split("/", 1)[0] for n in files}, {"gal"})
        self.assertEqual(set(files), {"gal/" + n for n in self.now} | {"gal/UPDATE.txt", "gal/SHA256SUMS"})
        for name, data in self.now.items():
            self.assertEqual(files["gal/" + name], data, name)
        text = files["gal/UPDATE.txt"].decode()
        self.assertTrue(text.startswith("EldenNet 0.1.0: new tables for the game\r\n====="))
        self.assertIn("knows with them: 1.17.2.", text)
        self.assertEqual([line for line in text.split("\r\n") if len(line) > 80], [])
        with open(self.out, "rb") as f:
            first = f.read()
        self.assertEqual(self.run_build(release="0.1.0")[0], 0)
        with open(self.out, "rb") as f:
            self.assertEqual(f.read(), first)

    def test_what_is_refused(self):
        self.engine(code=1)
        self.refused("talk waits on: ui")
        self.engine(label="0.2.0")
        self.refused("--engine is the one of 0.2.0, not of v0.1.0")
        self.engine(label="0.1.0-prealpha.3")
        self.refused("not a release's own")
        self.engine()
        self.commit += "+changes"
        self.refused("clean checkout")
        self.commit = "0123abc"
        self.old["builds.toml"] += b'[[build]]\nkey = "2.7.1.0-ww"\napp = "1.17.1"\n'
        self.refused("a build that v0.1.0 knew is gone: 2.7.1.0-ww")
        self.old = dict(self.now)
        self.refused("is what v0.1.0 holds already")

    def test_options_of_the_other_kinds(self):
        for more in (["--build", self.dir], ["--graceui", self.dir]):
            with self.assertRaises(SystemExit):
                self.run_build(*more)
        with self.assertRaises(SystemExit), contextlib.redirect_stderr(io.StringIO()):
            build.main(["player", "--engine", self.eng, "--out", self.out])


class Debug(unittest.TestCase):
    """The debug files beside a release, each held to its program."""

    def setUp(self):
        self.tree = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.tree)
        self.out = os.path.join(self.tree, "out", "debug.zip")
        cache(self.tree, EN_VERSION_LABEL="0.1.0", EN_PROBE="OFF")
        for n, parts in enumerate(build.DEBUGGED):
            self.program(parts, bytes([n + 1]) * 16)

    def program(self, parts, mark, pdb=None, held=None):
        pdb = pdb or parts[-1].rsplit(".", 1)[0] + ".pdb"
        write(os.path.join(self.tree, *parts), b"MZ..RSDS" + mark + b"\1\0\0\0" + pdb.encode() + b"\0rest")
        write(os.path.join(self.tree, *parts[:-1], pdb), b"Microsoft C/C++ MSF 7.00" + (held or mark))

    def run_build(self):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = build.main(["debug", "--build", self.tree, "--out", self.out])
        return code, out.getvalue() + err.getvalue()

    def test_the_package(self):
        code, said = self.run_build()
        self.assertEqual(code, 0, said)
        with zipfile.ZipFile(self.out) as z:
            files = {n[len("EldenNet-debug/"):]: z.read(n) for n in z.namelist()}
        self.assertEqual({n for n in files if n.endswith(".pdb")}, {
            "eldennet.pdb", "eldennet-launcher.pdb", "eldennet-dashboard.pdb", "eldennet-devkit.pdb"})
        with open(os.path.join(self.tree, *build.DEBUGGED[0]), "rb") as f:
            self.assertEqual(files["eldennet.dll.sha256"].decode().strip(), hashlib.sha256(f.read()).hexdigest())

    def test_a_debug_file_of_another_program(self):
        self.program(build.DEBUGGED[3], b"d" * 16, held=b"e" * 16)  # what two programs that share one leave behind
        code, said = self.run_build()
        self.assertEqual(code, 1)
        self.assertIn("eldennet-devkit.pdb is not the debug file of this eldennet-devkit.exe", said)
        self.program(build.DEBUGGED[3], b"d" * 16, pdb="C:\\build\\x.pdb")
        self.assertIn("by a whole path", self.run_build()[1])


class BuiltFrom(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.dir)
        self.source = os.path.join(self.dir, "src")
        os.mkdir(self.source)

    def beside(self, text):
        with open(os.path.join(self.dir, "COMMIT"), "w", encoding="ascii") as f:
            f.write(text)

    def test_a_tree_without_a_checkout_is_what_the_file_beside_it_names(self):
        self.beside("0123456789abcdef0123456789abcdef01234567\n")
        self.assertEqual(build.built_from(self.source), "0123456789abcdef0123456789abcdef01234567")

    def test_a_file_that_names_no_commit(self):
        for text in ("", "0123456\n", "main\n", "0123456789abcdef0123456789abcdef01234567 and more\n"):
            self.beside(text)
            with self.assertRaises(build.Refused):
                build.built_from(self.source)

    def test_the_trees_own_checkout_comes_first(self):
        self.beside("0123456789abcdef0123456789abcdef01234567\n")
        os.mkdir(os.path.join(self.source, ".git"))  # one that can't be read isn't passed over
        with self.assertRaises(build.subprocess.CalledProcessError):
            build.built_from(self.source)


class ReleasedTables(unittest.TestCase):
    def test_from_the_checkouts_own_history(self):
        try:
            build.shared.git_commit()
        except (OSError, build.subprocess.CalledProcessError):
            self.skipTest("no checkout with a history")
        had = build.released_tables("HEAD")
        self.assertIn("2.7.2.0-ww", build.builds_of(had["builds.toml"]))
        self.assertIn("layouts/2.7.2.0-ww.toml", had)
        for no_release in ("v99.0.0", "--output=x"):
            with self.assertRaises(build.Refused):
                build.released_tables(no_release)


if __name__ == "__main__":
    unittest.main()
