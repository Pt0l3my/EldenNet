#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""tests/pages/lint.py: GraceUI's page lint on EldenNet's space, from the pinned GraceUI (PAGES §2; GraceUI's
eldennet-changes §19 item 2).

    python3 -I tests/pages/lint.py --graceui <a GraceUI checkout> src/en-overlay/pages/space.toml

It runs `tools/pages/build.py --lint` of the GraceUI checkout given, once every file that lint reads is the pinned
commit's, by its SHA-256 (the pins below, GraceUI 1d1c1be, graceui_pin.hpp's kCommit; third_party/graceui-sys holds its
ABI 1.15 headers, the minor EldenNet connects at, from 31c74ab: what came after in them is windows, not taken). A
checkout at another commit fails with the
file that differs: move the pins with kCommit. Standard library only.
"""
import argparse
import hashlib
import pathlib
import subprocess
import sys

COMMIT = "1d1c1be"
PINS = {
    "tools/pages/build.py": "fdcd50e0ef315bbce3d710fc9d9775d4edd327b73ca13f282bb8c9a970127cc9",
    "tools/protocol/generate.py": "56f07e5cfa331497e5294ff6dc4d08b884a4b0381289c1cac93a4402df6b79f7",
    "src/grace-protocol/protocol.toml": "a22671ed011249a3588b9a81ea471eaff6e9f18dc4df4aeeba4c08edce95c0a6",
    # The built-in spaces, which the lint reads for the pages other spaces may link to ("graceui/<page>").
    "src/grace-pages/spaces/graceui/space.toml": "61afe9b90088b08ebc91711d9b41a25b533c062bd145ca23c097b45ce28c11ab",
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
