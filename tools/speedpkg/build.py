#!/usr/bin/env python3
"""Builds the speed test's package for the owner's PC (O88, O229; ARCH §11.4): how soon the shipped cloud preset's models
answer from there. Run it with `python3 -I`, from anywhere:

    build.py --build build-cl-rel --engine build/src/en-tools/eldennet-engine --out EldenNet-Speed.zip

The build tree is a clang-cl Release one labelled 0.1.0-speed.N; `--engine` is a Linux eldennet-engine of the same
commit, which writes the two packs of prompts (X1's voices, Q9's shouts), each cut here to the most the command takes. In
one folder, EldenNet-Speed/: eldennet-engine.exe, the packs, speed-test.cmd, README.txt, the licences and SHA256SUMS. The
run asks for the provider's key, which it never shows or keeps, and leaves one file of numbers in send-back/. Nothing in
the package touches the game.

It holds nothing personal and no key: each text file is checked for a path of this PC, and the privacy sweep still runs
on the zip before it leaves. The zip is the same for the same inputs.
"""
import argparse
import importlib.util
import json
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
LABEL = re.compile(r"0\.1\.0-speed\.[0-9]+")
KEPT = 40  # kSpeedCountMax (src/en-tools/lib/speed.hpp)
PACKS = (("replies.jobpack.json", "x1/x1.toml", "x1-voice-1"), ("shouts.jobpack.json", "q9/q9.toml", "q9-callout"))


def _spikepkg():
    """The test packages' builder: the parts every kind of package shares are written once, there."""
    spec = importlib.util.spec_from_file_location("spikepkg_build", os.path.join(REPO, "tools", "spikepkg", "build.py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


shared = _spikepkg()


class Refused(Exception):
    """Why no package is written, in words."""


def cut(pack, most=KEPT):
    """A pack with at most `most` of its items, evenly over it, as the command itself would choose them."""
    items = pack["items"]
    n = min(most, len(items))
    return dict(pack, items=[items[i * len(items) // n] for i in range(n)])


def prompts(engine):
    """The two packs, as the engine writes them and cut."""
    out = []
    with tempfile.TemporaryDirectory() as work:
        for name, source, stem in PACKS:
            folder = os.path.join(work, stem)
            os.makedirs(folder)
            run = subprocess.run([engine, "eval", "--set", os.path.join(REPO, "tests", source), "--jobpack", folder],
                                 capture_output=True, text=True, check=False, timeout=300)
            found = sorted(f for f in os.listdir(folder) if f.startswith(stem) and f.endswith(".jobpack.json"))
            if run.returncode != 0 or len(found) != 1:
                raise Refused("the engine wrote no one pack %s from tests/%s" % (stem, source))
            with open(os.path.join(folder, found[0]), encoding="utf-8") as f:
                text = json.dumps(cut(json.load(f)), ensure_ascii=False, indent=1) + "\n"
            out.append((name, text.encode("utf-8")))
    return out


def test_cmd(label):
    """speed-test.cmd: from the package's own folder, the test with its two packs, then a pause."""
    return shared.crlf("\n".join([
        "@echo off",
        "rem EldenNet's package %s: how soon the cloud models answer from this PC. README.txt has the steps." % label,
        "rem The key you type goes to your provider alone. It is not shown, and it is written to no file.",
        "setlocal",
        "cd /d \"%~dp0\"",
        "if not exist send-back mkdir send-back",
        "if exist send-back\\speed.json del send-back\\speed.json",
        "eldennet-engine.exe speed --replies replies.jobpack.json --shouts shouts.jobpack.json "
        "--out send-back\\speed.json",
        "echo.",
        "if exist send-back\\speed.json echo Send back the file speed.json in the folder send-back.",
        "pause", ""]))


def package(build, engine, out):
    c = shared.cache(build)
    label = c.get("EN_VERSION_LABEL", "")
    if c.get("CMAKE_BUILD_TYPE") != "Release" or not LABEL.fullmatch(label):
        raise Refused("the build tree must be Release, with EN_VERSION_LABEL=0.1.0-speed.N")
    if "clang-cl" not in c.get("CMAKE_TOOLCHAIN_FILE", ""):
        raise Refused("the build tree must be the clang-cl one")
    with open(os.path.join(build, "src", "en-tools", "eldennet-engine.exe"), "rb") as f:
        program = f.read()
    if label.encode() not in program:
        raise Refused("eldennet-engine.exe does not carry the label %s" % label)
    if b"--shouts" not in program or b"cloud-budget" not in program:
        raise Refused("eldennet-engine.exe has no speed command, or no preset")
    files = [("eldennet-engine.exe", program), ("speed-test.cmd", test_cmd(label))] + prompts(engine)
    title = "EldenNet, how soon the cloud models answer (package %s)" % label
    with open(os.path.join(HERE, "README.txt.in"), encoding="utf-8") as f:
        readme = f.read().replace("@TITLE@", title).replace("@UNDERLINE@", "=" * len(title))
    readme = readme.replace("@COMMIT@", shared.git_commit())
    if re.search(r"@[A-Z]+@", readme):
        raise Refused("README.txt has a placeholder left")
    files.append(("README.txt", shared.crlf(readme)))
    for name, source in (("LICENSE.txt", "LICENSE"), ("THIRD_PARTY.md", "THIRD_PARTY.md")):
        with open(os.path.join(REPO, source), encoding="utf-8") as f:
            files.append((name, shared.crlf(f.read())))
    files.append(("THIRD-PARTY-NOTICES.txt", shared.crlf(shared.notices(build))))
    for name, data in files:
        if not name.endswith(".exe") and shared.PERSONAL.search(data.decode("utf-8")):
            raise Refused("%s holds a path of this PC" % name)
    return shared.pack(files, "EldenNet-Speed", out, label)


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--build", required=True, help="EldenNet's clang-cl Release tree, labelled 0.1.0-speed.N")
    p.add_argument("--engine", required=True, help="a Linux eldennet-engine of the same commit, for the prompts")
    p.add_argument("--out", required=True, help="the zip to write")
    a = p.parse_args(argv)
    try:
        return package(a.build, os.path.abspath(a.engine), a.out)
    except (Refused, OSError, subprocess.SubprocessError) as e:
        print("speedpkg: %s" % e, file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
