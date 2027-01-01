#!/usr/bin/env python3
"""Builds a release's own programs from a commit so that anybody gets the same bytes (DESIGN §16.2; ARCH §12.1's
`build-release`). Run it with `python3 -I`, on Linux with the tools of BUILD.md, from anywhere in the checkout:

    reproduce.py build   --label 0.1.0 [--commit REF] [--probe [--talk dry] [--hand turn] [--answers]] [--jobs N]  # and prints each program's SHA-256
    reproduce.py twice   --label 0.1.0 [--commit REF] [--probe [--talk dry] [--hand turn] [--answers]]  # two times, and holds the two together
    reproduce.py compare <build tree or folder> <another>                    # where two builds differ, if they do

A program holds a trace of where its sources lay: Clang names the types of an unnamed namespace after a hash of the
source file's path as it was given, and a PDB, whose hash every program carries, holds the paths of its parts. CMake
gives whole paths. So a release is built at one place whatever the PC: `build` clones the commit into
/tmp/eldennet-release/src, points /tmp/eldennet-release/xwin at the SDK, and builds in src/build-release. The versions
of the compiler, the linker, the CRT and the SDK are pinned elsewhere (BUILD.md, cmake/xwin.lock).

`tools/release/build.py player --build /tmp/eldennet-release/src/build-release` packs what was built, or `build.py play`
after `--probe`. Nothing here is uploaded, and no key is asked for. The folder is this script's own: `build` refuses one
that it did not make, and empties its own before it starts. Its file COMMIT names the commit of the programs there, and
stands only once all of them are built.
"""
import argparse
import hashlib
import os
import shutil
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
PLACE = "/tmp/eldennet-release"  # one place on every PC: the programs' bytes follow it
MARK = "made-by-eldennet-reproduce"
COMMIT = "COMMIT"  # there once a build is through: the commit its programs are of
TARGETS = ("eldennet", "eldennet-launcher", "eldennet-dashboard", "eldennet-devkit-child", "en_devkit_library")
PROGRAMS = ("src/eldennet/eldennet.dll", "src/en-launcher/eldennet-launcher.exe",
            "src/en-launcher/eldennet-dashboard.exe", "devkit/eldennet-devkit.exe", "devkit/eldennet-devkit.dll")
# A test build's DLL is a target of its own, and lies in a folder of its own: `build.py play` takes it from there. The
# release's isn't built beside it, so that no tree holds the two by accident.
PROBE_TARGET, PROBE = "eldennet_probe", "src/eldennet/probe/eldennet.dll"
# The file that changes numbers in the running game goes with a test build alone, and only when it is asked for by the
# kind of change (EN_HAND_PLAY, src/en-hand).
HAND_TARGET, HAND = "eldennet-hand-play", "src/en-hand/play/eldennet-hand.dll"
HAND_KINDS = ("turn",)


class Refused(Exception):
    """Why nothing is built or compared, in words."""


def make_place(place=PLACE):
    """The empty folder of this script's own."""
    if os.path.lexists(place):
        if os.path.islink(place) or not os.path.isfile(os.path.join(place, MARK)):
            raise Refused(f"{place} is there and is not this script's: move it away first")
        shutil.rmtree(place)
    os.makedirs(place, mode=0o700)
    with open(os.path.join(place, MARK), "w", encoding="utf-8"):
        pass


def run(command, log=None, env=None):
    if log is None:
        done = subprocess.run(command, env=env, check=False)
    else:
        with open(log, "ab") as f:
            done = subprocess.run(command, stdout=f, stderr=subprocess.STDOUT, env=env, check=False)
    if done.returncode != 0:
        raise Refused(f"{os.path.basename(command[0])} failed ({done.returncode})" + (f": see {log}" if log else ""))


def named(commit, repo=REPO):
    """The commit's whole number. A branch or HEAD can move on while something is built, so it is looked up once."""
    found = subprocess.run(["git", "-C", repo, "rev-parse", "--verify", "--quiet", "--end-of-options",
                            commit + "^{commit}"], capture_output=True, text=True, check=False)
    if found.returncode != 0:
        raise Refused("this checkout holds no such commit")
    return found.stdout.strip()


def targets(probe, hand=""):
    return tuple(PROBE_TARGET if probe and t == "eldennet" else t for t in TARGETS) + ((HAND_TARGET,) if hand else ())


def say_commit(commit, place=PLACE):
    with open(os.path.join(place, COMMIT), "w", encoding="ascii") as f:
        f.write(commit + "\n")


def options(label, probe, talk="off", hand="", answers=False):
    """What the build is told. A release never follows the game's own talk by itself (EN_GAME_TALK, O267), changes no
    number in the game (EN_HAND_PLAY), and answers none of the game's lists (EN_ANSWERS, O286)."""
    if talk != "off" and not probe:
        raise Refused("--talk is a test build's alone")
    if hand and not probe:
        raise Refused("--hand is a test build's alone")
    if answers and not probe:
        raise Refused("--answers is a test build's alone")
    return ["-DEN_HAND=" + ("ON" if hand else "OFF"), "-DEN_HAND_PLAY=" + hand,
            "-DEN_ANSWERS=" + ("ON" if answers else "OFF"),
            "-DEN_WITH_CURL=OFF", "-DEN_BUILD_TESTS=OFF", "-DEN_PROBE=" + ("ON" if probe else "OFF"),
            "-DEN_GAME_TALK=" + talk, "-DEN_VERSION_LABEL=" + label]


def build(label, commit="HEAD", probe=False, jobs=0, place=PLACE, talk="off", hand="", answers=False):
    """The build tree of the commit at the one place. `commit` must be in this checkout; what is not committed is no
    part of it."""
    told = options(label, probe, talk, hand, answers)
    root = os.environ.get("XWIN_ROOT") or os.path.expanduser("~/.cache/xwin")
    if not os.path.isdir(os.path.join(root, "crt")):
        raise Refused("XWIN_ROOT names no splat of the CRT and the SDK (BUILD.md)")
    commit = named(commit)
    make_place(place)
    source, sdk = os.path.join(place, "src"), os.path.join(place, "xwin")
    tree, log = os.path.join(source, "build-release"), os.path.join(place, "build.log")
    os.symlink(os.path.realpath(root), sdk)
    run(["git", "clone", "--quiet", "--no-checkout", REPO, source])
    run(["git", "-C", source, "checkout", "--quiet", "--detach", commit])
    env = {k: v for k, v in os.environ.items() if k not in ("CFLAGS", "CXXFLAGS", "LDFLAGS", "CPPFLAGS")}
    env["XWIN_ROOT"] = sdk
    run(["cmake", "-S", source, "-B", tree, "-G", "Ninja",
         "-DCMAKE_TOOLCHAIN_FILE=" + os.path.join(source, "cmake", "clang-cl-xwin.cmake"), "-DCMAKE_BUILD_TYPE=Release",
         *told], log, env)
    run(["ninja", "-C", tree] + (["-j", str(jobs)] if jobs else []) + list(targets(probe, hand)), log, env)
    say_commit(commit, place)
    return tree


def programs(folder):
    """Each program's path under a build tree, or beside one another in a folder; those that are there. The test build's
    DLL goes by `probe/eldennet.dll`, so that it is never taken for the release's."""
    out = {}
    for name, short in [(p, os.path.basename(p)) for p in (*PROGRAMS, HAND)] + [(PROBE, "probe/" + os.path.basename(PROBE))]:
        for path in (os.path.join(folder, name), os.path.join(folder, short)):
            if os.path.isfile(path):
                out[short] = path
                break
    return out


def read(path):
    with open(path, "rb") as f:
        return f.read()


def sections(data):
    """A Windows program's sections: (name, first byte in the file, bytes); none where it is no such program."""
    if len(data) < 0x40 or data[:2] != b"MZ":
        return []
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe:pe + 4] != b"PE\0\0":
        return []
    count, extra = struct.unpack_from("<H", data, pe + 6)[0], struct.unpack_from("<H", data, pe + 20)[0]
    out = []
    for i in range(count):
        at = pe + 24 + extra + 40 * i
        size, first = struct.unpack_from("<II", data, at + 16)
        out.append((data[at:at + 8].rstrip(b"\0").decode("ascii", "replace"), first, size))
    return out


def differences(a, b):
    """Where two programs differ, in words; nothing where they are the same."""
    if a == b:
        return []
    if len(a) != len(b):
        return [f"{len(a)} bytes and {len(b)}"]
    found = {}
    parts = sections(a)
    for i, (x, y) in enumerate(zip(a, b)):
        if x != y:
            name = next((n for n, first, size in parts if first <= i < first + size), "the header")
            found[name] = found.get(name, 0) + 1
    return [f"{n} bytes in {name}" for name, n in found.items()]


def compare(first, second, out=None):
    """Holds two builds together; true where every program is there twice and the same."""
    a, b = programs(first), programs(second)
    if not a or sorted(a) != sorted(b):
        raise Refused("the two hold different programs, or none")
    same = True
    for name in a:
        where = differences(read(a[name]), read(b[name]))
        same = same and not where
        print(f"{name}: " + ("the same" if not where else "differs: " + ", ".join(where)), file=out)
    return same


def tell(tree, out=None):
    for name, path in programs(tree).items():
        print(f"{hashlib.sha256(read(path)).hexdigest()}  {name}", file=out)


def twice(label, commit, probe, talk="off", hand="", answers=False):
    """Two builds one after the other, the second with another number of jobs, so that the order in which the parts are
    made is another one. Both are of the commit that `commit` names now."""
    commit = named(commit)
    print(f"commit {commit}", flush=True)
    first = os.path.join("/tmp", f"eldennet-release-first-{os.getpid()}")
    os.makedirs(first, mode=0o700)
    try:
        for name, path in programs(build(label, commit, probe, talk=talk, hand=hand, answers=answers)).items():
            os.makedirs(os.path.dirname(os.path.join(first, name)), exist_ok=True)
            shutil.copyfile(path, os.path.join(first, name))
        tree = build(label, commit, probe, jobs=max(1, (os.cpu_count() or 2) - 1), talk=talk, hand=hand,
                     answers=answers)
        tell(tree)
        return compare(first, tree)
    finally:
        shutil.rmtree(first, ignore_errors=True)


def main(argv=None):
    parser = argparse.ArgumentParser(description="EldenNet's programs from a commit, the same bytes on every PC")
    sub = parser.add_subparsers(dest="command", required=True)
    for name in ("build", "twice"):
        p = sub.add_parser(name)
        p.add_argument("--label", required=True, help="the version, as EN_VERSION_LABEL takes it")
        p.add_argument("--commit", default="HEAD")
        p.add_argument("--probe", action="store_true",
                       help="the test build of eldennet.dll in the release's place (EN_PROBE)")
        p.add_argument("--talk", choices=("off", "dry", "after", "over"), default="off",
                       help="what the test build does with the game's own talk by itself (EN_GAME_TALK)")
        p.add_argument("--hand", choices=HAND_KINDS, default="",
                       help="what the test build may change in the running game, by a file of its own (EN_HAND_PLAY)")
        p.add_argument("--answers", action="store_true",
                       help="the test build answers the game's own lists and questions for the player (EN_ANSWERS)")
        if name == "build":
            p.add_argument("--jobs", type=int, default=0)
    p = sub.add_parser("compare")
    p.add_argument("first")
    p.add_argument("second")
    a = parser.parse_args(argv)
    try:
        if a.command == "compare":
            return 0 if compare(a.first, a.second) else 1
        if a.command == "twice":
            return 0 if twice(a.label, a.commit, a.probe, a.talk, a.hand, a.answers) else 1
        commit = named(a.commit)
        print(f"commit {commit}", flush=True)
        tell(build(a.label, commit, a.probe, a.jobs, talk=a.talk, hand=a.hand, answers=a.answers))
        return 0
    except Refused as e:
        print(f"reproduce: {e}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
