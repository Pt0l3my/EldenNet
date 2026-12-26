#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""tests/pages/lint.py: GraceUI's page lint on EldenNet's space, from the pinned GraceUI (PAGES §2; GraceUI's
eldennet-changes §19 item 2).

    python3 -I tests/pages/lint.py --graceui <a GraceUI checkout> src/en-overlay/pages/space.toml

It runs `tools/pages/build.py --lint` of the GraceUI checkout given, once its version and every file that lint reads are
the pinned commit's, by their SHA-256 (the pins below, GraceUI 84acff4, graceui_pin.hpp's kCommit;
third_party/graceui-sys holds its ABI 1.24 headers, the minor EldenNet connects at). A checkout at another version fails
with the file that differs: move the pins with kCommit. Standard library only.
"""
import argparse
import hashlib
import pathlib
import subprocess
import sys

COMMIT = "84acff4"
PINS = {
    # Its version, first: the files below often stay the same from one version to the next, and the preview and the
    # browser check, which take the same checkout, would go on with the old one unsaid.
    "CMakeLists.txt": "f44c8ed3d6259b02dd806dc33d830251f6f99a0347cb2e49fa8bb28ad865117e",
    "tools/pages/build.py": "cefca78b9a205aa93de781fb1dc2f6ccdf8ab9811a82b95bade60da4142d551a",
    "tools/protocol/generate.py": "56f07e5cfa331497e5294ff6dc4d08b884a4b0381289c1cac93a4402df6b79f7",
    "src/grace-protocol/protocol.toml": "ceea47290f553195a6d8709b944c04f3c11b0ff96fbeef64df226fb633ae8424",
    # The built-in spaces, which the lint reads for the pages other spaces may link to ("graceui/<page>").
    "src/grace-pages/spaces/graceui/space.toml": "36596861d856b382d26ae2dfa50847f9e103b08d6b849e17545ec8290f128ed1",
    "src/grace-pages/spaces/demo/space.toml": "e5ab013c5a120caec2a456e1e543bfca5be4cf198a78b3152884050b94d0854c",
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
