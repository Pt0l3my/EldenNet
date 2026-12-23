#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""tests/pages/lint.py: GraceUI's page lint on EldenNet's space, from the pinned GraceUI (PAGES §2; GraceUI's
eldennet-changes §19 item 2).

    python3 -I tests/pages/lint.py --graceui <a GraceUI checkout> src/en-overlay/pages/space.toml

It runs `tools/pages/build.py --lint` of the GraceUI checkout given, once its version and every file that lint reads are
the pinned commit's, by their SHA-256 (the pins below, GraceUI 3e6b743, graceui_pin.hpp's kCommit;
third_party/graceui-sys holds its ABI 1.22 headers, the minor EldenNet connects at). A checkout at another version fails
with the file that differs: move the pins with kCommit. Standard library only.
"""
import argparse
import hashlib
import pathlib
import subprocess
import sys

COMMIT = "3e6b743"
PINS = {
    # Its version, first: the files below often stay the same from one version to the next, and the preview and the
    # browser check, which take the same checkout, would go on with the old one unsaid.
    "CMakeLists.txt": "258b2234247511eaf7e1c96d7b60c66afeb77448ecb4e2a4fd1e947ef2086ae4",
    "tools/pages/build.py": "fdbeb1d82547e562d9481807a9d5ebb2cb4e36c8fbf9cfcf20980ed633b64e72",
    "tools/protocol/generate.py": "56f07e5cfa331497e5294ff6dc4d08b884a4b0381289c1cac93a4402df6b79f7",
    "src/grace-protocol/protocol.toml": "3a31bd95ac5aa0478a0d4f570d0d67e8074c08b80dadefebc43f6cd4b85d0e74",
    # The built-in spaces, which the lint reads for the pages other spaces may link to ("graceui/<page>").
    "src/grace-pages/spaces/graceui/space.toml": "4921b1465abff3e4640b067b5ba608dc2f664cfac00f75d36b0898b7fb314754",
    "src/grace-pages/spaces/demo/space.toml": "476eafe86375b41d1098cbdc17d6943ebda1ed07fd2704f7527e1fa7dba4f824",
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
