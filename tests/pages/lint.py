#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""tests/pages/lint.py: GraceUI's page lint on EldenNet's space, from the pinned GraceUI (PAGES §2; GraceUI's
eldennet-changes §19 item 2).

    python3 -I tests/pages/lint.py --graceui <a GraceUI checkout> src/en-overlay/pages/space.toml

It runs `tools/pages/build.py --lint` of the GraceUI checkout given, once its version and every file that lint reads are
the pinned commit's, by their SHA-256 (the pins below, GraceUI 3a9b9b6, graceui_pin.hpp's kCommit;
third_party/graceui-sys holds its ABI 1.30 headers, the minor EldenNet connects at). A checkout at another version fails
with the file that differs: move the pins with kCommit. Standard library only.
"""
import argparse
import hashlib
import pathlib
import subprocess
import sys

COMMIT = "3a9b9b6"
PINS = {
    # Its version, first: the files below often stay the same from one version to the next, and the preview and the
    # browser check, which take the same checkout, would go on with the old one unsaid.
    "CMakeLists.txt": "0a7bf0b450bd93b23999b3fa6d78f8d850c3ef8b6bdb098b1314350eb4895f79",
    "tools/pages/build.py": "f25fe120881d0b7ee59640697c06b6b5687e6e0f269bf01ecc182bed634edd8f",
    "tools/protocol/generate.py": "56f07e5cfa331497e5294ff6dc4d08b884a4b0381289c1cac93a4402df6b79f7",
    "src/grace-protocol/protocol.toml": "48b93538fd42b4fb2237a410e736b177fc669a280095b1c0abf067d19fd58614",
    # The built-in spaces, which the lint reads for the pages other spaces may link to ("graceui/<page>").
    "src/grace-pages/spaces/graceui/space.toml": "67cb39701573e0801dfda4842e9bccd3e8735b5f3301587c45a6f4f3d8c6d250",
    "src/grace-pages/spaces/demo/space.toml": "d413031dc57c6855e61c554d7d5d21cb08a31b85f75ac852f82ae5d9cd301ee4",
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
