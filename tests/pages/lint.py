#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""tests/pages/lint.py: GraceUI's page lint on EldenNet's space, from the pinned GraceUI (PAGES §2; GraceUI's
eldennet-changes §19 item 2).

    python3 -I tests/pages/lint.py --graceui <a GraceUI checkout> src/en-overlay/pages/space.toml

It runs `tools/pages/build.py --lint` of the GraceUI checkout given, once every file that lint reads is the pinned
commit's, by its SHA-256 (the pins below, GraceUI 6516e16, graceui_pin.hpp's kCommit; third_party/graceui-sys holds its
ABI 1.15 headers, the minor EldenNet connects at, from 31c74ab: what came after in them is windows, not taken). A
checkout at another commit fails with the
file that differs: move the pins with kCommit. Standard library only.
"""
import argparse
import hashlib
import pathlib
import subprocess
import sys

COMMIT = "6516e16"
PINS = {
    "tools/pages/build.py": "0deb4cabb26eca98bdb95de0b8b58b21c89f7d50a069d1631397b5dd87ba4a72",
    "tools/protocol/generate.py": "56f07e5cfa331497e5294ff6dc4d08b884a4b0381289c1cac93a4402df6b79f7",
    "src/grace-protocol/protocol.toml": "56cf732e92824c6a92c4cc8d50c5a24637ec5196cdf4204b4874780e97e25ea7",
    # The built-in spaces, which the lint reads for the pages other spaces may link to ("graceui/<page>").
    "src/grace-pages/spaces/graceui/space.toml": "c7021daef72410ca0d71c632120a950124cf4d5e55d24bd75ef1aa2a589b1a05",
    "src/grace-pages/spaces/demo/space.toml": "681a5e84a70232f75d3084c2f886997f5a70231196dcf873025f2a604571dce4",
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
