#!/usr/bin/env python3
"""Builds EldenNet's own package, the one a player unpacks anywhere on the PC (O269 and O271, proposals 0019 and 0020;
DESIGN §3.2; ARCH §2.5, §12.1; the in-game page Installing). The zip holds one folder, EldenNet, and in it lies what the
launcher puts into a game's folder: EldenNet.exe, which is eldennet-launcher.exe under its installed name; a folder
EldenNet with eldennet.dll, eldennet-dashboard.exe, eldennet-devkit.exe, search.model, gal/, the licences, README.txt
and SHA256SUMS;
and the folder GraceUI this EldenNet is pinned to. Nothing else lies there. Run it with `python3 -I`, from anywhere:

    build.py player --build build-cl-rel --graceui <graceui>/build-cl-rel --engine build/src/en-tools/eldennet-engine
                    --out EldenNet-0.1.0.zip
    build.py play   --build build-cl-play --graceui <graceui>/build-cl-rel --engine build/src/en-tools/eldennet-engine
                    --out EldenNet-0.1.0-prealpha.8.zip
    build.py debug  --build build-cl-rel --out EldenNet-0.1.0-debug.zip
    build.py tables --release v0.1.0 --engine <that release's own eldennet-engine> --out EldenNet-tables-0.1.0.zip

`player` is a release: the release eldennet.dll (EN_PROBE off), labelled X.Y.Z or X.Y.Z-rc.N, from a clean checkout. It is
refused while a release build could not hold a conversation on gal/'s own proved entries (lint --gal --release --for
talk), and while any text it carries still waits for its review (lint --knowledge --release), whatever else is ready.

`play` is the owner's first play of the whole before a release: the probe build of eldennet.dll (EN_PROBE on), labelled
X.Y.Z-prealpha.N (0.1.0-play.N until the seventh), which may also rest on gal/'s leads (lint --gal --for talk). It is
for the owner's PC alone, and its README.txt says so. With it goes steps.toml, what to test, which the launcher's panel
shows over the game (O265): tools/release/steps/prealpha-N.toml, refused where there is none for its label.

`debug` is what stays beside a release and is no part of it (DESIGN §2.6): the debug files of its programs, each held to
its program by the mark the linker wrote in both. With them the places that a player's crash report names, which are
numbers alone, are read as source lines.

`tables` is a patch day's release (docs/ops/patch-drill.md, step 7): the folder gal/ alone, for the players of a release
that is out, where the new build of the game needs no change of the programs. The engine is the one of that release, so
that its own reader says whether it can hold a conversation on the new tables; every build the release knew must still be
in them; and what changes nothing is refused.

Both build trees must be clang-cl Release ones. GraceUI's must be the pinned version at the pinned commit
(graceui_pin.hpp, THIRD_PARTY.md), without GRACEUI_TEST_EXPORTS: every file of its GraceUI folder is held to its own
graceui.toml, and none is added, left out or changed. The presets are inside eldennet.dll. The zip is the same for the
same inputs. SHA256SUMS is signed by hand afterwards (minisign, ARCH §12.1): this script holds no key and asks for none.

Nothing is read from outside the checkout and the two build trees. The package holds no path of this PC (each text file
is checked) and no test's export; the privacy sweep still runs on the zip before it leaves.
"""
import argparse
import array
import hashlib
import importlib.util
import os
import re
import subprocess
import sys
import tomllib  # Python 3.11 and later

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
PLAYER_LABEL = re.compile(r"[0-9]+\.[0-9]+\.[0-9]+(-rc\.[0-9]+)?")
PLAY_LABEL = re.compile(r"[0-9]+\.[0-9]+\.[0-9]+-prealpha\.[0-9]+")
STEPS = os.path.join(HERE, "steps")
PINS = REPO  # whose cmake/search_model.cmake names the search model's sum
DOWNLOAD = "EldenNet"  # the zip's one folder, so that unpacking it anywhere leaves nothing loose (the owner, 2026-12-26)
HOME = "EldenNet/"  # in it: the folder everything of ours but the one program goes into
PROGRAM = "EldenNet.exe"
TOPS = (PROGRAM, HOME, "GraceUI/")
# The longest text a step's panel shows of each, as the launcher holds it (`--check-steps` is the whole check).
STEP_LIMITS = {"title": 56, "do": 400, "where": 240, "should": 240, "button": 32}
SPECIAL_BUILD = "SpecialBuild".encode("utf-16-le")  # the probe build's version resource
# The one file of ours that may change a number in the running game, and the kinds of change it can make, each by the mark
# that its own source puts into the file (src/en-hand; EN_HAND_PLAY). A test package has it only when its build names a
# kind, and only with the kinds the owner said yes to for a package: people turned to the player (O261, 2026-12-28).
HAND = "eldennet-hand.dll"
HAND_KIND = re.compile(rb"eldennet-hand kind: ([a-z]+)\0")
HAND_MAY = {"turn"}
HAND_AT = ("src", "en-hand", "play", HAND)
# The DLL that answers the game's own lists for the player, by taps of the game's keys (O286; EN_ANSWERS), by the name of
# its lines in the log. Seen in play on 2027-01-01 (package 77): every road by which the game's list hears a key is one
# that GraceUI covers. So a test package may have it, and its README.txt says what it can cost; a player's may not.
ANSWERS = b"own_answer"


def _spikepkg():
    """The test packages' builder: the parts both kinds of package share are written once, there."""
    spec = importlib.util.spec_from_file_location("spikepkg_build", os.path.join(REPO, "tools", "spikepkg", "build.py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


shared = _spikepkg()


class Refused(Exception):
    """Why no package is written, in words."""


def pin(repo=REPO):
    """GraceUI's pinned version and commit, as graceui_pin.hpp names them."""
    with open(os.path.join(repo, "src", "en-proto", "include", "en", "proto", "graceui_pin.hpp"), encoding="utf-8") as f:
        m = re.search(r'kCommit = "([0-9a-f]{7,40})";.*GraceUI ([0-9]+\.[0-9]+\.[0-9]+)\s*$', f.read(), re.M)
    if not m:
        raise Refused("graceui_pin.hpp names no commit and version")
    return m.group(2), m.group(1)


def check_tree(cache, kind):
    """The build tree's own settings: clang-cl, Release, the label of its kind, and no option a release leaves out."""
    if "clang-cl" not in cache.get("CMAKE_TOOLCHAIN_FILE", ""):
        raise Refused("the build tree must be the clang-cl one")
    if cache.get("CMAKE_BUILD_TYPE") != "Release":
        raise Refused("the build tree must be a Release one")
    label = cache.get("EN_VERSION_LABEL", "")
    probe = cache.get("EN_PROBE", "OFF") == "ON"
    if kind == "player" and (probe or not PLAYER_LABEL.fullmatch(label)):
        raise Refused("a player's package takes EN_PROBE off and EN_VERSION_LABEL=X.Y.Z or X.Y.Z-rc.N")
    if kind == "play" and not (probe and PLAY_LABEL.fullmatch(label)):
        raise Refused("a play package takes EN_PROBE on and EN_VERSION_LABEL=X.Y.Z-prealpha.N")
    for option in ("EN_HOOKS", "EN_ACTIONS", "EN_FREEZE"):
        if cache.get(option, "OFF") == "ON":
            raise Refused("%s must be off" % option)
    if kind == "player" and cache.get("EN_GAME_TALK", "off") != "off":  # O267: a player's own choice, off by itself
        raise Refused("EN_GAME_TALK must be off")
    if kind == "player" and hand_kinds(cache):
        raise Refused("EN_HAND_PLAY must be empty: %s goes with test builds alone" % HAND)
    if not hand_kinds(cache) <= HAND_MAY:
        raise Refused("EN_HAND_PLAY names %s, and no package may change that" % sorted(hand_kinds(cache) - HAND_MAY))
    if kind == "player" and answers(cache):
        raise Refused("EN_ANSWERS must be off: only test builds answer the game's lists yet (O286)")
    return label


def answers(cache):
    return cache.get("EN_ANSWERS", "OFF") == "ON"


def hand_kinds(cache):
    return {k for k in cache.get("EN_HAND_PLAY", "").split(";") if k}


def check_hand(data, kinds):
    """The file that changes numbers in the running game: with the kinds its build named, and not one more."""
    found = {k.decode() for k in HAND_KIND.findall(data)}
    if found != kinds:
        raise Refused("%s can change %s, and its build named %s" % (HAND, sorted(found), sorted(kinds)))


def check_program(name, data, label, kind, kinds=frozenset(), chooses=False):
    """One program of ours: its label, its manifest, the right build of the DLL, and nothing linked that may not be.
    `kinds`: what the package's own file may change in the running game; nothing, and it has no such file. `chooses`:
    whether the build answers the game's own lists."""
    shared.launcher_checks(name, data, label)
    if name in ("eldennet-launcher.exe", "eldennet-dashboard.exe", "eldennet-devkit.exe") and load_flags(data) != 0x800:
        raise Refused("%s would take Windows' libraries from the folder it lies in" % name)
    if name == HAND:
        check_hand(data, kinds)
    if name != "eldennet.dll":
        check_says_who(name, data)
        return
    if (SPECIAL_BUILD in data) != (kind == "play"):
        raise Refused("eldennet.dll is %s build" % ("the probe" if SPECIAL_BUILD in data else "the release"))
    for word in (b"MH_CreateHook", b"ImGui_ImplDX12", b"ImGui_ImplWin32"):  # GraceUI's alone (its G15)
        if word in data:
            raise Refused("eldennet.dll holds %s, which is GraceUI's alone" % word.decode())
    # What writes to the running game: the trials' file is a test package's of its own, and no play's (O268); the other
    # goes with a DLL that knows it, and never without. A loader has the name in Windows' wide letters.
    def knows(writer):
        return writer.encode() in data or writer.encode("utf-16-le") in data
    if knows("eldennet-trial"):
        raise Refused("eldennet.dll knows the trial that writes to the game (O268)")
    if knows("eldennet-hand") != bool(kinds):
        raise Refused("eldennet.dll %s the file that changes numbers in the game, and this package has %s" % (
            ("doesn't know", "it") if kinds else ("knows", "none")))
    if (ANSWERS in data) != chooses:
        raise Refused("eldennet.dll %s the game's own lists by keys, and its build says otherwise (O286)" % (
            "doesn't answer" if chooses else "answers"))
    if b"cloud-budget" not in data:
        raise Refused("eldennet.dll holds no presets (content/eldenring/models.toml)")
    check_says_who(name, data)


def check_says_who(name, data):
    """A program we ship says whose it is, in its version details, and its checksum is filled in. The owner's antivirus
    stopped the one file of ours that said nothing of itself (2026-12-26; WHY 2015)."""
    missing = [k for k in ("CompanyName", "FileDescription", "FileVersion", "LegalCopyright", "ProductName")
               if k.encode("utf-16-le") not in data]
    if missing:
        raise Refused("%s doesn't say whose it is: its version details hold no %s" % (name, ", ".join(missing)))
    pe = int.from_bytes(data[60:64], "little")
    if int.from_bytes(data[pe + 88:pe + 92], "little") != checksum(data):
        raise Refused("%s has a wrong checksum (is it linked with /RELEASE?)" % name)


def checksum(data):
    """What a Windows program's own checksum field should hold: its 16-bit words added up without that field, each carry
    added back in, and its length."""
    pe = int.from_bytes(data[60:64], "little")
    words = array.array("H", data[:pe + 88] + bytes(4) + data[pe + 92:] + bytes(len(data) % 2))
    if sys.byteorder == "big":
        words.byteswap()
    total = sum(words)
    while total >> 16:
        total = (total & 0xFFFF) + (total >> 16)
    return total + len(data)


def load_flags(data):
    """The program's own rule for where the libraries it is linked to are looked for (/DEPENDENTLOADFLAG, in its load
    configuration): 0x800 is Windows' folder alone. Beside the game lie other mods' libraries under Windows' names."""
    pe = int.from_bytes(data[60:64], "little")
    sections, optional = int.from_bytes(data[pe + 6:pe + 8], "little"), int.from_bytes(data[pe + 20:pe + 22], "little")
    at = int.from_bytes(data[pe + 24 + 112 + 10 * 8:pe + 24 + 112 + 10 * 8 + 4], "little")
    for n in range(sections):
        s = pe + 24 + optional + n * 40
        size, rva, raw, off = (int.from_bytes(data[s + k:s + k + 4], "little") for k in (8, 12, 16, 20))
        if at and rva <= at < rva + max(size, raw):
            return int.from_bytes(data[off + at - rva + 0x4E:off + at - rva + 0x50], "little")
    return None


def unreached(web):
    """The built page's files (web/assets) that neither index.html nor a file it reaches names. GraceUI's build copies its
    page into the folder and clears nothing, and each version's files have names of their own."""
    assets = {n: n.rsplit("/", 1)[1].encode() for n in web if "/assets/" in n}
    reached = {n for n in web if n.endswith("/index.html")}
    todo = list(reached)
    while todo:
        text = web[todo.pop()]
        new = {n for n, base in assets.items() if n not in reached and base in text}
        reached |= new
        todo += new
    return sorted(set(assets) - reached)


def built_from(source):
    """The commit a source tree stands at: its checkout's, or, where it has none, what a COMMIT file beside it names.
    GraceUI's reproduce.py leaves its tree without a checkout, and that file once all is built."""
    beside = os.path.join(os.path.dirname(os.path.abspath(source)), "COMMIT")
    if os.path.exists(os.path.join(source, ".git")) or not os.path.isfile(beside):
        return shared.git_commit(source)
    with open(beside, encoding="ascii", errors="replace") as f:
        named = f.read(100).strip()
    if not re.fullmatch("[0-9a-f]{40}", named):
        raise Refused("the COMMIT file beside GraceUI's tree names no commit")
    return named


def graceui_files(tree, repo=REPO):
    """GraceUI's folder as its build laid it out, held to its own graceui.toml and to EldenNet's pin."""
    cache = shared.cache(tree)
    if cache.get("CMAKE_BUILD_TYPE") != "Release" or "clang-cl" not in cache.get("CMAKE_TOOLCHAIN_FILE", ""):
        raise Refused("GraceUI's tree must be its clang-cl Release one")
    if cache.get("GRACEUI_TEST_EXPORTS", "OFF") == "ON":
        raise Refused("GraceUI's tree must be built without GRACEUI_TEST_EXPORTS")
    folder = os.path.join(tree, "GraceUI")
    with open(os.path.join(folder, "graceui.toml"), "rb") as f:
        raw = f.read()
    manifest = tomllib.loads(raw.decode("utf-8"))
    listed = manifest.get("files", {})
    found = set()
    for root, _, names in os.walk(folder):
        for n in names:
            found.add(os.path.relpath(os.path.join(root, n), folder).replace(os.sep, "/"))
    found = {n for n in found if n != "graceui.toml" and not n.startswith("user/")}  # user/ is a test run's (its D179)
    if any(n.startswith("user/") for n in listed) or found != set(listed):
        raise Refused("GraceUI's folder and its graceui.toml differ: %s" % sorted(found ^ set(listed)))
    files = [("GraceUI/graceui.toml", raw)]
    for name in sorted(listed):
        with open(os.path.join(folder, *name.split("/")), "rb") as f:
            data = f.read()
        if len(data) != listed[name]["size"] or hashlib.sha256(data).hexdigest() != listed[name]["sha256"]:
            raise Refused("GraceUI\\%s is not the file its graceui.toml lists" % name)
        files.append(("GraceUI/" + name, data))  # byte for byte: the launcher checks these very bytes
    old = unreached({n: d for n, d in files if n.startswith("GraceUI/web/")})
    if old:
        raise Refused("GraceUI's folder holds web files of an earlier build, which its page never asks for: %s. Empty the "
                      "folder and build GraceUI again" % old)
    fonts = [n for n, d in files if n.endswith(".woff2") and d[:4] == b"wOF2"]
    if len(fonts) < 9:  # its list is made of what its build left there, so a build without them lists none (WHY 1998)
        raise Refused("GraceUI's folder holds %d of the nine fonts of its browser view (web/assets/*.woff2)" % len(fonts))
    if b"GraceUI_Test_" in dict(files).get("GraceUI/graceui.dll", b"GraceUI_Test_"):
        raise Refused("GraceUI\\graceui.dll is missing or is a test build")
    check_says_who("GraceUI\\graceui.dll", dict(files)["GraceUI/graceui.dll"])
    version, commit = pin(repo)
    if manifest.get("graceui") != version:
        raise Refused("GraceUI's folder is %s, and EldenNet is pinned to %s" % (manifest.get("graceui"), version))
    built = built_from(cache["CMAKE_HOME_DIRECTORY"])
    if not (built.startswith(commit) or commit.startswith(built)):
        raise Refused("GraceUI's tree is at %s, and EldenNet is pinned to %s" % (built, commit))
    return files, version


def search_model(build):
    """The net that finds a character's memories (O284), as this checkout pins it."""
    with open(os.path.join(PINS, "cmake", "search_model.cmake"), encoding="utf-8") as f:
        pinned = re.search(r"^set\(EN_SEARCH_SHA256 ([0-9a-f]{64})\)$", f.read(), re.M).group(1)
    try:
        with open(os.path.join(build, "search", "search.model"), "rb") as f:
            data = f.read()
    except OSError:
        raise Refused("the build has no search model: configure it once with the network there") from None
    if hashlib.sha256(data).hexdigest() != pinned:
        raise Refused("the build's search model isn't the one this checkout pins")
    return data


def notices(build):
    """THIRD-PARTY-NOTICES.txt: the licence of each library the two programs hold, unchanged, and where GraceUI's own
    files keep theirs."""
    libs = [("inja 3.4.0 (https://github.com/pantor/inja)", os.path.join(REPO, "third_party", "inja", "LICENSE")),
            ("nlohmann/json 3.11.3 (https://github.com/nlohmann/json)",
             os.path.join(build, "_deps", "nlohmann", "LICENSE.MIT")),
            ("toml++ 3.4.0 (https://github.com/marzer/tomlplusplus)",
             os.path.join(build, "_deps", "tomlplusplus", "LICENSE")),
            ("Dear ImGui 1.93.0, its core (https://github.com/ocornut/imgui, tag v1.93.0)",
             os.path.join(build, "_deps", "imgui-1.93.0", "LICENSE.txt")),
            ("GraceUI's graceui-sys and ABI headers (GraceUI, MIT)",
             os.path.join(REPO, "third_party", "graceui-sys", "LICENSE")),
            ("libogg 1.3.5 (https://xiph.org/ogg/)", os.path.join(build, "_deps", "libogg-1.3.5", "COPYING")),
            ("libvorbis 1.3.7 (https://xiph.org/vorbis/)", os.path.join(build, "_deps", "libvorbis-1.3.7", "COPYING")),
            ("dr_mp3 0.7.4 (https://github.com/mackron/dr_libs)", os.path.join(build, "_deps", "dr_mp3-0.7.4", "LICENSE")),
            ("bge-small-en-v1.5 (https://huggingface.co/BAAI/bge-small-en-v1.5)",
             os.path.join(REPO, "third_party", "bge-small", "LICENSE"))]
    out = ["Third-party notices for EldenNet's programs", "============================================", "",
           "EldenNet.exe and eldennet-dashboard.exe hold nlohmann/json and toml++. eldennet.dll holds",
           "nlohmann/json, toml++, inja, Dear ImGui's core (with no backend) and GraceUI's graceui-sys headers, each",
           "under the MIT licence, and SQLite 3.54.1, which its authors gave to the public domain",
           "(https://www.sqlite.org/copyright.html). eldennet-devkit.exe holds nlohmann/json, and libogg and libvorbis",
           "by the Xiph.Org Foundation, under the BSD 3-clause licence: they decode the voices in your own game. It also",
           "holds dr_mp3, by David Reid, with minimp3, by lieff, in it, which their authors gave to the public domain: it",
           "reads the MP3 files that you hand in for a voice. search.model is bge-small-en-v1.5, a small neural net by the",
           "Beijing Academy of Artificial Intelligence, under the MIT licence, its numbers made shorter: it finds which of",
           "a character's memories your line is about, on your PC. The licence texts follow, unchanged. Dear ImGui's",
           "core includes stb_rect_pack, stb_textedit and stb_truetype, by Sean Barrett (taken under the MIT licence, of",
           "their choice of it or the public domain), and the ProggyClean and ProggyForever fonts (MIT licence);",
           "GraceUI\\NOTICE.txt names each copyright. The static Microsoft C runtime (/MT) is linked into each program as",
           "well; THIRD_PARTY.md lists every component.", "",
           "The files in the GraceUI folder are GraceUI's, under its own MIT licence, GraceUI\\LICENSE.txt, with the",
           "notices of everything they hold in GraceUI\\NOTICE.txt and GraceUI\\fonts.", ""]
    for title, path in libs:
        with open(path, encoding="utf-8") as f:
            text = f.read().rstrip("\n")
        out += ["-" * 72, title, "-" * 72, "", text, ""]
    return "\n".join(out) + "\n"


def readme(kind, label, grace_version, commit, talk="off", kinds=(), chooses=False):
    """README.txt from its template: `{{#play}}` ... `{{/play}}` stand in a play package alone, and `{{#dry}}` ... in one
    that makes its versions of the game's own talk and only logs them (EN_GAME_TALK, O267), `{{#turn}}` ... in one that
    turns somebody towards the player (EN_HAND_PLAY, O261), and `{{#answers}}` ... in one that answers the game's own
    lists for them (EN_ANSWERS, O286)."""
    with open(os.path.join(HERE, "README.txt.in"), encoding="utf-8") as f:
        text = f.read()
    for part, stands in (("play", kind == "play"), ("dry", talk == "dry"), ("turn", "turn" in kinds),
                         ("answers", chooses)):
        text = re.sub(r"\{\{#%s\}\}\n(.*?)\{\{/%s\}\}\n" % (part, part), r"\1" if stands else "", text, flags=re.S)
    title = "EldenNet %s" % label
    text = (text.replace("@TITLE@", title).replace("@UNDERLINE@", "=" * len(title)).replace("@COMMIT@", commit)
            .replace("@GRACE_VERSION@", grace_version))
    if re.search(r"@[A-Z_]+@|\{\{", text):
        raise Refused("README.txt has a placeholder left")
    return text


def talk_ready(engine, gal, kind):
    """lint --gal: whether a build of this kind could hold a conversation on this table."""
    ask = [engine, "lint", "--gal", gal, "--for", "talk"] + (["--release"] if kind == "player" else [])
    r = subprocess.run(ask, capture_output=True, text=True)
    if r.returncode != 0:
        raise Refused("the game's table is not ready for a conversation:\n" + (r.stdout + r.stderr).strip())


def text_ready(engine):
    """lint --knowledge --release: whether every text the package carries has been reviewed (PL12, O166)."""
    r = subprocess.run([engine, "lint", "--knowledge", os.path.join(REPO, "content", "eldenring"), "--states",
                        os.path.join(REPO, "tests", "fixtures", "flagstates"), "--release"],
                       capture_output=True, text=True, encoding="utf-8")
    if r.returncode != 0:
        errors = [line for line in r.stdout.splitlines() if re.match(r"(KN[0-9]+ )?error ", line)]
        raise Refused("the content is not ready for a release:\n" + "\n".join(errors or [r.stderr.strip()]))


def steps(label):
    """A play package's steps.toml: the list written for its label, no step over two minutes (the owner, 2026-12-25)."""
    name = label.split("-", 1)[1].replace(".", "-")  # prealpha.10: prealpha-10
    path = os.path.join(STEPS, name + ".toml")
    if not os.path.exists(path):
        raise Refused("no steps to test: %s.toml is not in tools/release/steps" % name)
    with open(path, "rb") as f:
        data = f.read()
    held = tomllib.loads(data.decode("ascii"))
    if held.get("schema") != 1 or held.get("id") != name or not held.get("step"):
        raise Refused("%s.toml is not the list of this build" % name)
    for n, step in enumerate(held["step"], 1):
        long = [k for k, most in STEP_LIMITS.items() if len(step.get(k, "")) > most]
        if long or not step.get("title") or ("wait" not in step and not (step.get("do") and step.get("where"))):
            raise Refused("step %d of %s.toml: %s" % (n, name, "too long: " + ", ".join(long) if long else
                                                      "it needs a title, a place and what to do"))
        if step.get("minutes", 1) > 2:
            raise Refused("step %d of %s.toml takes more than two minutes" % (n, name))
    return shared.crlf(data.decode("ascii"))


def package(kind, build, graceui, engine, out):
    label = check_tree(shared.cache(build), kind)
    kinds, chooses = hand_kinds(shared.cache(build)), answers(shared.cache(build))
    talk = shared.cache(build).get("EN_GAME_TALK", "off")
    commit = shared.git_commit()
    if kind == "player" and commit.endswith("+changes"):
        raise Refused("a player's package is built from a clean checkout")
    gal = os.path.join(REPO, "gal")
    if os.path.exists(os.path.join(gal, "patterns.toml")):
        raise Refused("gal/ must hold no patterns.toml (O102)")
    talk_ready(engine, gal, kind)
    if kind == "player":
        text_ready(engine)
    dll = ("probe", "eldennet.dll") if kind == "play" else ("eldennet.dll",)
    files = []  # what goes into the folder EldenNet
    programs = os.path.join(build, "src", "en-launcher")
    for name, path in (("eldennet-launcher.exe", os.path.join(programs, "eldennet-launcher.exe")),
                       ("eldennet-dashboard.exe", os.path.join(programs, "eldennet-dashboard.exe")),
                       ("eldennet-devkit.exe", os.path.join(build, "devkit", "eldennet-devkit.exe")),
                       ("eldennet.dll", os.path.join(build, "src", "eldennet", *dll)),
                       *([(HAND, os.path.join(build, *HAND_AT))] if kinds else [])):
        with open(path, "rb") as f:
            data = f.read()
        check_program(name, data, label, kind, kinds, chooses)
        files.append((name, data))
    files.append(("search.model", search_model(build)))
    files += shared.gal_files()
    grace, version = graceui_files(graceui)
    files += grace
    files.append(("README.txt", shared.crlf(readme(kind, label, version, commit, talk, kinds, chooses))))
    if kind == "play":
        files.append(("steps.toml", steps(label)))
    for name, source in (("LICENSE.txt", "LICENSE"), ("THIRD_PARTY.md", "THIRD_PARTY.md")):
        with open(os.path.join(REPO, source), encoding="utf-8") as f:
            files.append((name, shared.crlf(f.read())))
    files.append(("THIRD-PARTY-NOTICES.txt", shared.crlf(notices(build))))
    files = [(PROGRAM if name == "eldennet-launcher.exe" else name if name.startswith("GraceUI/") else HOME + name, data)
             for name, data in files]
    for name, data in files:
        if not name.startswith(TOPS) or name.startswith("GraceUI/user/"):
            raise Refused("%s has no place in the game's folder" % name)
        if name.endswith((".txt", ".md", ".toml", ".html", ".css", ".js", ".json")) and \
                shared.PERSONAL.search(data.decode("utf-8")):
            raise Refused("%s holds a path of this PC" % name)
    return shared.pack(files, DOWNLOAD, out, label, sums_in=HOME)


def released_tables(release):
    """gal/ as the release had it: {path in gal/: its bytes}."""
    if release.startswith("-"):
        raise Refused("this checkout holds no release %s" % release)
    listed = subprocess.run(["git", "-C", REPO, "ls-tree", "-r", "-z", "--name-only", release, "--", "gal"],
                            capture_output=True, text=True)
    if listed.returncode != 0 or not listed.stdout:
        raise Refused("this checkout holds no release %s" % release)
    return {n[len("gal/"):]: subprocess.run(["git", "-C", REPO, "show", "%s:%s" % (release, n)], capture_output=True,
                                            check=True).stdout for n in listed.stdout.split("\0") if n}


def builds_of(data):
    """The game's builds that a builds.toml holds: key -> the game's own version number, as players know it."""
    return {b["key"]: b["app"] for b in tomllib.loads(data.decode("utf-8"))["build"]}


DEBUGGED = (("src", "eldennet", "eldennet.dll"), ("src", "en-launcher", "eldennet-launcher.exe"),
            ("src", "en-launcher", "eldennet-dashboard.exe"), ("devkit", "eldennet-devkit.exe"))


def debug_file(name, data, folder):
    """A program's debug file, by the name and the mark its debug directory holds: (its name, its bytes)."""
    at = data.find(b"RSDS")
    if at < 0:
        raise Refused("%s names no debug file" % name)
    mark, path = data[at + 4:at + 20], data[at + 24:data.index(b"\0", at + 24)].decode("utf-8")
    if "/" in path or "\\" in path:
        raise Refused("%s names its debug file by a whole path" % name)
    with open(os.path.join(folder, path), "rb") as f:
        found = f.read()
    if mark not in found:
        raise Refused("%s is not the debug file of this %s" % (path, name))
    return path, found


def debug(build, out):
    cache = shared.cache(build)
    label = check_tree(cache, "play" if cache.get("EN_PROBE") == "ON" else "player")
    files = {}
    for parts in (*DEBUGGED, *([HAND_AT] if hand_kinds(cache) else [])):
        if parts[-1] == "eldennet.dll" and cache.get("EN_PROBE") == "ON":
            parts = (*parts[:-1], "probe", parts[-1])
        with open(os.path.join(build, *parts), "rb") as f:
            data = f.read()
        name, held = debug_file(parts[-1], data, os.path.join(build, *parts[:-1]))
        if name in files:
            raise Refused("two programs share the debug file %s" % name)
        files[name] = held
        files[parts[-1] + ".sha256"] = (hashlib.sha256(data).hexdigest() + "\n").encode()
    return shared.pack(list(files.items()), "EldenNet-debug", out, label)


UPDATE = """EldenNet %(label)s: new tables for the game
%(line)s

These files tell EldenNet %(label)s where to read in the game. They are for
that version of EldenNet alone; its programs stay as they are.

The game's versions EldenNet knows with them: %(apps)s.

1. Close the game.
2. In the game's folder, open EldenNet and delete the folder gal in it.
3. Put this folder gal in its place.

Your settings, keys and the characters' memories are not touched.
(Made from the source at %(commit)s.)
"""


def tables(release, engine, out):
    commit = shared.git_commit()
    if commit.endswith("+changes"):
        raise Refused("a release's tables are packed from a clean checkout")
    said = subprocess.run([engine, "version"], capture_output=True, text=True).stdout.split()
    label = said[1] if len(said) > 1 else ""
    if not re.fullmatch(PLAYER_LABEL, label):
        raise Refused("--engine is not a release's own: it calls itself %s" % (label or "nothing"))
    if release.lstrip("v") != label:
        raise Refused("--engine is the one of %s, not of %s" % (label, release))
    if os.path.exists(os.path.join(REPO, "gal", "patterns.toml")):
        raise Refused("gal/ must hold no patterns.toml (O102)")
    files = [(name[len("gal/"):], data) for name, data in shared.gal_files()]
    old, new = released_tables(release), dict(files)
    if old == new:
        raise Refused("gal/ is what %s holds already" % release)
    had, has = builds_of(old["builds.toml"]), builds_of(new["builds.toml"])
    gone = sorted(set(had) - set(has))
    if gone:
        raise Refused("a build that %s knew is gone: %s" % (release, ", ".join(gone)))
    talk_ready(engine, os.path.join(REPO, "gal"), "player")
    title = "EldenNet %s: new tables for the game" % label
    files.append(("UPDATE.txt", shared.crlf(UPDATE % {"label": label, "line": "=" * len(title), "commit": commit,
                                                      "apps": ", ".join(sorted(set(has.values())))})))
    for name, data in files:
        if shared.PERSONAL.search(data.decode("utf-8")):
            raise Refused("%s holds a path of this PC" % name)
    return shared.pack(files, "gal", out, label)


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("kind", choices=["player", "play", "debug", "tables"])
    p.add_argument("--build", help="EldenNet's clang-cl Release tree, with its label set")
    p.add_argument("--graceui", help="GraceUI's clang-cl Release tree at the pin, without test exports")
    p.add_argument("--release", help="for tables: the release they are for, by its tag")
    p.add_argument("--engine", help="a Linux eldennet-engine of the same commit, for its lints; for "
                                                   "tables, of the release they are for")
    p.add_argument("--out", required=True, help="the zip to write")
    a = p.parse_args(argv)
    takes = {"debug": {"build"}, "tables": {"release", "engine"}}.get(a.kind, {"build", "graceui", "engine"})
    if {n for n in ("build", "graceui", "release", "engine") if getattr(a, n)} != takes:
        p.error("%s takes --%s and --out" % (a.kind, ", --".join(sorted(takes))))
    try:
        if a.kind == "debug":
            return debug(a.build, a.out)
        if a.kind == "tables":
            return tables(a.release, a.engine, a.out)
        return package(a.kind, a.build, a.graceui, a.engine, a.out)
    except (Refused, OSError) as e:
        print("release: %s" % e, file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
