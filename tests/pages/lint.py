#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""tests/pages/lint.py: GraceUI's page lint on EldenNet's space, from the pinned GraceUI (PAGES §2; GraceUI's
eldennet-changes §19 item 2).

    python3 -I tests/pages/lint.py --graceui <a GraceUI checkout> src/en-overlay/pages/space.toml

It runs `tools/pages/build.py --lint` of the GraceUI checkout given, once its version and every file that lint reads are
the pinned commit's, by their SHA-256 (the pins below, GraceUI a88cc2f, graceui_pin.hpp's kCommit;
third_party/graceui-sys holds its ABI 1.24 headers, the minor EldenNet connects at). A checkout at another version fails
with the file that differs: move the pins with kCommit. Standard library only.
"""
import argparse
import hashlib
import pathlib
import subprocess
import sys

COMMIT = "a88cc2f"
PINS = {
    # Its version, first: the files below often stay the same from one version to the next, and the preview and the
    # browser check, which take the same checkout, would go on with the old one unsaid.
    "CMakeLists.txt": "5ff966d831da323868368b520613c43aea54f6b051316ebc52695252266b3fa2",
    "tools/pages/build.py": "e3bed419be187da9bb6352a0eb4729b4bc863a8f05c7ca2def502dfd14c85e69",
    "tools/protocol/generate.py": "56f07e5cfa331497e5294ff6dc4d08b884a4b0381289c1cac93a4402df6b79f7",
    "src/grace-protocol/protocol.toml": "5eaf975f19a3ed53deadd58e9afcac09ef7db216ec08f719d82afc653386ad21",
    # The built-in spaces, which the lint reads for the pages other spaces may link to ("graceui/<page>").
    "src/grace-pages/spaces/graceui/space.toml": "36596861d856b382d26ae2dfa50847f9e103b08d6b849e17545ec8290f128ed1",
    "src/grace-pages/spaces/demo/space.toml": "6b1310cf4a252d31591b791a86baa9c3930e73575ba8cf74cd7bc2e026a5049a",
}


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--graceui", required=True, type=pathlib.Path, help="a GraceUI checkout at the pinned commit")
    parser.add_argument("space", type=pathlib.Path)
    args = parser.parse_args(argv)
    for name, want in PINS.items():
        path = args.graceui / name
        try:
            have = hashlib.sha256(path.read_bytes()).hexdigest()
        except OSError:
            print(f"lint: the GraceUI checkout has no {name}", file=sys.stderr)
            return 1
        if have != want:
            print(f"lint: {name} is not GraceUI {COMMIT}'s (SHA-256 {have})", file=sys.stderr)
            return 1
    done = subprocess.run([sys.executable, "-I", str(args.graceui / "tools" / "pages" / "build.py"), "--lint",
                           str(args.space)], check=False)
    return done.returncode


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
