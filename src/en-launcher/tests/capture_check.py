#!/usr/bin/env python3
"""The launcher and the pictures of the game's window (plan 19; the owner's O221, Engine's K264 and K268), run by
CTest in the Windows builds: only the launcher of a tree with the probe option on can take a picture, and no launcher
holds the call that would send the game's window a message for one.

- The sources: the capture's functions and the system's picture encoder are named in src/win/probe alone, and the
  CMake file adds that folder only under `if(EN_PROBE)`.
- The built launcher's imports, read with llvm-objdump: with --capture off (a release tree) it imports none of the
  capture's functions; with --capture on (the probe option's tree) it imports every one, so that the list here stays
  the capture's true list. With either, it does not import the print call, and no source names it.

    capture_check.py --source src/en-launcher --objdump llvm-objdump --exe eldennet-launcher.exe --capture on|off
"""
import argparse
import os
import re
import subprocess
import sys

# What only the capture calls: the copy, the picture in memory, the window in front, the windows above it, and the
# launcher's own panel left out of copies.
CAPTURE = ("StretchBlt", "CreateDIBSection", "CreateCompatibleDC", "GetForegroundWindow", "SetWindowDisplayAffinity",
           "DwmGetWindowAttribute", "DwmFlush")
# The call that would send the game's window a message (K268): in no launcher, with the option or without.
NEVER = ("PrintWindow",)
NAMED = re.compile(r"\b(%s|wincodec|IWIC\w+|BitBlt)\b" % "|".join(CAPTURE))
NEVER_NAMED = re.compile(r"\b(%s)\b" % "|".join(NEVER))


def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def check_sources(source):
    failures = []
    probe = os.path.join(source, "src", "win", "probe")
    seen = 0
    for folder, _, names in os.walk(os.path.join(source, "src")):
        for name in sorted(names):
            if not name.endswith((".cpp", ".hpp", ".h")):
                continue
            path = os.path.join(folder, name)
            code = strip_comments(open(path, encoding="utf-8").read())
            found = sorted(set(NAMED.findall(code)))
            for never in sorted(set(NEVER_NAMED.findall(code))):
                failures.append("%s names %s, which no launcher may call" % (os.path.relpath(path, source), never))
            if os.path.commonpath([probe, path]) == probe:
                seen += len(found)
            elif found:
                failures.append("%s names %s outside src/win/probe" % (os.path.relpath(path, source), ", ".join(found)))
    if seen == 0:
        failures.append("src/win/probe names none of the capture's functions: the list here is stale")
    cmake = open(os.path.join(source, "CMakeLists.txt"), encoding="utf-8").read()
    cmake = re.sub(r"#[^\n]*", "", cmake)
    blocks = re.findall(r"if\(EN_PROBE\)(.*?)endif\(\)", cmake, flags=re.S)
    inside = [b for b in blocks if "src/win/probe/" in b]
    outside = re.sub(r"if\(EN_PROBE\).*?endif\(\)", "", cmake, flags=re.S)
    if not inside or "EN_LAUNCHER_SHOTS" not in inside[0]:
        failures.append("CMakeLists.txt does not add src/win/probe and EN_LAUNCHER_SHOTS under if(EN_PROBE)")
    if "src/win/probe" in outside or "EN_LAUNCHER_SHOTS" in outside or "win/*/" in outside or "GLOB_RECURSE" in outside:
        failures.append("CMakeLists.txt names the capture outside if(EN_PROBE)")
    return failures


def imports(objdump, exe):
    out = subprocess.run([objdump, "-p", exe], capture_output=True, text=True, check=True).stdout
    names = set()
    for line in out.splitlines():
        m = re.match(r"^\s+(?:[0-9a-fA-F]+\s+)?\d+\s+([A-Za-z_]\w*)$", line)
        if m:
            names.add(m.group(1))
    return names


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", required=True)
    parser.add_argument("--objdump", required=True)
    parser.add_argument("--exe", required=True)
    parser.add_argument("--capture", required=True, choices=("on", "off"))
    args = parser.parse_args()
    failures = check_sources(args.source)
    names = imports(args.objdump, args.exe)
    if len(names) < 20:
        failures.append("%s: only %d imports read: the import table was not understood" % (
            os.path.basename(args.exe), len(names)))
    held = [n for n in CAPTURE if n in names]
    if args.capture == "off" and held:
        failures.append("a launcher without the probe option imports %s" % ", ".join(held))
    for never in NEVER:
        if never in names:
            failures.append("the launcher imports %s, which no launcher may call" % never)
    if args.capture == "on" and len(held) != len(CAPTURE):
        failures.append("the probe option's launcher does not import %s: the list here is not the capture's" % ", ".join(
            n for n in CAPTURE if n not in names))
    print("capture_check: %s: %d imports, %d of the capture's, capture %s" % (
        os.path.basename(args.exe), len(names), len(held), args.capture))
    for f in failures:
        print("FAIL: %s" % f)
    print("PASS" if not failures else "FAILED")
    return 0 if not failures else 1


if __name__ == "__main__":
    sys.exit(main())
