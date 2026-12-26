#!/usr/bin/env python3
"""clang-tidy over EldenNet's sources with the checked-in .clang-tidy (ARCH §2.4, R9), or over what a change touched.

    tidy.py --build DIR                 every source of the tree's compile_commands.json that is ours, no tests
    tidy.py --build DIR --since REF     the sources changed since REF, and those that include a header changed since it
    tidy.py --build DIR --deep          the costly checks as well (unchecked-optional-access, the analyzer): minutes a
                                        file, and what they say is to be read, for a caller holds most of it
    tidy.py --build DIR PLACE...        the sources whose path holds one of these

DIR is a tree configured with clang and -DCMAKE_EXPORT_COMPILE_COMMANDS=ON; it need not be built. The clang-cl tree
(cmake/clang-cl-xwin.cmake) holds every source of what we ship, the Windows-only ones too; a Linux tree (clang++) adds
the Linux sides. The check does not see a throw inside the C++ library's own binary, such as std::string's length_error.
Exit: 0 nothing found, 1 something, 2 usage, or a tree of another checkout or of older sources.
"""
import argparse
import concurrent.futures
import json
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OURS = ("src/", "devkit/")
DEEP = "bugprone-unchecked-optional-access,clang-analyzer-*,-clang-analyzer-optin.*"
INCLUDE = re.compile(r'^\s*#\s*include\s+["<]([^">]+)[">]', re.M)


def relative(path):
    return os.path.relpath(path, ROOT).replace(os.sep, "/")


def sources(build):
    with open(os.path.join(build, "compile_commands.json"), encoding="utf-8") as f:
        found = {os.path.normpath(os.path.join(c["directory"], c["file"])) for c in json.load(f)}
    names = {relative(p) for p in found}
    return sorted(n for n in names if n.startswith(OURS) and "/tests/" not in n)


def changed(ref):
    out = subprocess.run(["git", "-C", ROOT, "diff", "--name-only", ref], check=True, capture_output=True, text=True)
    return {n for n in out.stdout.split("\n") if n.startswith(OURS) and n.endswith((".cpp", ".hpp"))}


def touched(names, change):
    """The sources of `names` that changed, or that reach a changed header through ours, by the ends of their includes."""
    headers = {}
    for top in OURS:
        for folder, _, files in os.walk(os.path.join(ROOT, top)):
            for n in files:
                if n.endswith((".hpp", ".cpp")):
                    path = relative(os.path.join(folder, n))
                    with open(os.path.join(ROOT, path), encoding="utf-8") as f:
                        headers[path] = INCLUDE.findall(f.read())
    hit = set(change)
    while True:
        ends = {n.split("/include/", 1)[-1] for n in hit} | {n.rsplit("/", 1)[-1] for n in hit if "/include/" not in n}
        more = {p for p, inc in headers.items() if p not in hit and
                any(i in ends or i.rsplit("/", 1)[-1] in ends and "/" not in i.strip("./") for i in inc)}
        if not more:
            break
        hit |= more
    return [n for n in names if n in hit]


def run(tool, build, name, deep):
    cmd = [tool, "-p", build, "--quiet", "--header-filter=%s/(src|devkit)/.*" % re.escape(ROOT)]
    if deep:
        cmd.append("--checks=" + DEEP)
    r = subprocess.run(cmd + [os.path.join(ROOT, name)], capture_output=True, text=True, check=False)
    lines = [x.replace(ROOT + "/", "") for x in r.stdout.split("\n") if re.search(r": (?:warning|error): ", x)]
    if r.returncode != 0 and not lines:
        lines = ["%s: clang-tidy ended with %d: %s" % (name, r.returncode, r.stderr.strip()[-300:])]
    return lines


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--build", required=True)
    p.add_argument("--since")
    p.add_argument("--deep", action="store_true")
    p.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) - 1))
    p.add_argument("--tool", default=shutil.which("clang-tidy-18") or shutil.which("clang-tidy"))
    p.add_argument("places", nargs="*")
    a = p.parse_args()
    if not a.tool or not os.path.isfile(os.path.join(a.build, "compile_commands.json")):
        print("tidy: no clang-tidy here, or no compile_commands.json in the tree")
        return 2
    names = sources(a.build)
    if not names:
        print("tidy: the tree holds no source of this checkout: it was configured for another one")
        return 2
    gone = [n for n in names if not os.path.isfile(os.path.join(ROOT, n))]
    if gone:
        print("tidy: the tree is older than the sources (%s is gone): configure it again with cmake, or new sources "
              "are left out" % gone[0])
        return 2
    if a.since:
        change = changed(a.since)
        for n in sorted(change - set(names)):
            if n.endswith(".cpp") and "/tests/" not in n and os.path.isfile(os.path.join(ROOT, n)):
                print("tidy: %s isn't in this tree, so it is not looked at" % n)
        names = touched(names, change)
    if a.places:
        names = [n for n in names if any(x in n for x in a.places)]
    found = set()
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as pool:
        for lines in pool.map(lambda n: run(a.tool, a.build, n, a.deep), names):
            for x in lines:
                if x not in found:
                    print(x, flush=True)
                found.add(x)
    print("tidy: %d sources, %s" % (len(names), "%d findings" % len(found) if found else "nothing found"))
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
