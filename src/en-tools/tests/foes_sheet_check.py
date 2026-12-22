#!/usr/bin/env python3
"""Only a tool built with the probe option carries the foes watch's contact sheet (Engine's K289).

The command's sources are in src/en-tools/probe alone, compiled into eldennet-engine only where EN_PROBE is on. This
check holds a built tool to it by its bytes, on every toolchain: with the option the tool names the command and the
page; without it, neither. It runs nothing.
"""
import argparse
import os
import sys

WORDS = (b"foes-sheet", b"foes-sheet.html")


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--exe", required=True)
    p.add_argument("--source", required=True, help="src/en-tools")
    p.add_argument("--foes-sheet", choices=("on", "off"), required=True)
    a = p.parse_args()
    failures = []
    with open(a.exe, "rb") as f:
        data = f.read()
    for word in WORDS:
        if (word in data) != (a.foes_sheet == "on"):
            failures.append("the tool %s %r with the option %s" % (
                "holds" if word in data else "does not hold", word.decode(), a.foes_sheet))
    # The sources: the command is named in probe/ and in main.cpp's guarded lines, nowhere else under src/ or lib/.
    for folder in ("src", "lib"):
        for name in sorted(os.listdir(os.path.join(a.source, folder))):
            path = os.path.join(a.source, folder, name)
            if not os.path.isfile(path):
                continue
            with open(path, encoding="utf-8") as f:
                lines = f.read().split("\n")
            guarded = False
            for n, line in enumerate(lines, 1):
                if line.strip() == "#ifdef EN_TOOLS_FOES_SHEET":
                    guarded = True
                elif line.strip() == "#endif":
                    guarded = False
                elif not guarded and ("foes_sheet" in line or "foes-sheet" in line):
                    failures.append("%s/%s:%d names the contact sheet outside the option's guard" % (folder, name, n))
    for f in failures:
        print("FAIL: %s" % f)
    print("PASS" if not failures else "FAILED")
    return 0 if not failures else 1


if __name__ == "__main__":
    sys.exit(main())
