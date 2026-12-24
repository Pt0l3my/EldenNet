#!/usr/bin/env python3
"""Finds a text view set from a text that ends with its statement: `ctx.name = persona.name_at(stage)`, where name_at
returns a new std::string. No compiler warns of it, and what is read afterwards is freed memory.

    python3 -I tools/views/check.py --build BUILD [--jobs N] [FILE...]

BUILD is a configured build folder (Unix Makefiles or Ninja, g++ or clang-cl): each source is read as that build
compiles it. With no FILE, every source of the build that lies in this repository, tests aside. Exits 1 on a finding, 2
where a source couldn't be read, and 3 with no clang-query, which the check needs (clang-tools; 18 here).
"""
import argparse
import concurrent.futures
import json
import pathlib
import re
import shlex
import shutil
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
DROPPED = re.compile(r"^([-/]c|[-/]Fo.*|[-/]Fd.*|-M[DP]?|--|[-/]showIncludes.*)$")
WITH_VALUE = {"-o", "-MT", "-MF", "-MQ"}


def tool():
    for name in ("clang-query", *(f"clang-query-{n}" for n in range(22, 14, -1))):
        if shutil.which(name):
            return name
    return None


def arguments(command, source):
    """A compile command's own arguments, without the compiler, the source and what it writes."""
    words, out, skip = shlex.split(command), [], False
    cl = "clang-cl" in pathlib.PurePath(words[0]).name
    for w in words[1:]:
        if skip:
            skip = False
        elif w in WITH_VALUE:
            skip = True
        elif not DROPPED.match(w) and w != source:
            out.append(w)
    return (["--driver-mode=cl"] if cl else []) + out


def of_ninja(build):
    said = subprocess.run(["ninja", "-C", str(build), "-t", "compdb"], capture_output=True, text=True, check=True)
    for row in json.loads(said.stdout):
        if row["file"].endswith(".cpp"):
            yield row["file"], arguments(row["command"], row["file"])


def of_make(build):
    for flags in sorted(build.rglob("CMakeFiles/*.dir/flags.make")):
        said = dict(re.findall(r"^(CXX_\w+) = ?(.*)$", flags.read_text(), re.M))
        words = shlex.split(" ".join(said.get(k, "") for k in ("CXX_DEFINES", "CXX_INCLUDES", "CXX_FLAGS")))
        for source in re.findall(r" -c (\S+\.cpp)$", (flags.parent / "build.make").read_text(), re.M):
            yield source, words


def sources(build, root):
    """Each source of the build in the repository, with the arguments of the first target that compiles it."""
    rows = {}
    for source, words in (of_ninja if (build / "build.ninja").is_file() else of_make)(build):
        path = pathlib.Path(source)
        if path.is_relative_to(root) and "third_party" not in path.parts:
            rows.setdefault(source, words)
    return rows


def read(query, source, words):
    """(findings, a problem or None) for one source."""
    run = subprocess.run([query, "-f", str(HERE / "views.query"), source, "--", *words, "-w"], capture_output=True, text=True)
    said = run.stdout + run.stderr
    bad = next((line for line in said.splitlines() if re.search(r"\b(fatal )?error:", line)), None)
    if bad is None and "Error parsing" in said:
        bad = "clang-query's own error: " + said.strip().splitlines()[0]
    found = sorted({m.group(1) for m in re.finditer(r'^(\S+?:\d+):\d+: note: "root" binds here', said, re.M)})
    return found, bad


def main():
    ask = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ask.add_argument("--build", required=True, type=pathlib.Path)
    ask.add_argument("--root", default=ROOT, type=pathlib.Path)
    ask.add_argument("--jobs", default=4, type=int)
    ask.add_argument("files", nargs="*")
    args = ask.parse_args()
    query = tool()
    if query is None:
        print("views: no clang-query here: nothing was read", file=sys.stderr)
        return 3
    rows = sources(args.build.resolve(), args.root.resolve())
    if args.files:
        wanted = {str(pathlib.Path(f).resolve()) for f in args.files}
        lost = sorted(wanted - rows.keys())
        if lost:
            print("views: not a source of this build: " + ", ".join(lost), file=sys.stderr)
            return 2
    else:
        wanted = {s for s in rows if "tests" not in pathlib.Path(s).parts}
    findings, problems = [], []
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        for source, (found, bad) in zip(sorted(wanted), pool.map(lambda s: read(query, s, rows[s]), sorted(wanted))):
            findings += found
            if bad:
                problems.append(f"{source}: {bad}")
    for line in findings:
        print(f"{line}: a view set from a text that ends with this statement")
    for line in problems:
        print(f"unread: {line}")
    print(f"views: {len(wanted)} sources, {len(findings)} findings, {len(problems)} unread")
    return 1 if findings else 2 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
