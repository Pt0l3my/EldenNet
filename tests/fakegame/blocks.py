# SPDX-License-Identifier: MIT
"""What grew in the process heap over the rounds of a long play, by the functions that asked for it.

    python3 -I tests/fakegame/blocks.py FILE.blocks FOLDER... [--from N] [--to N] [--top 25] [--deep 8]

FILE.blocks is what the fake game's --blocks wrote (blocks.cpp); a FOLDER holds a counted module and its .pdb, as a
clang-cl build leaves them (src/eldennet/probe for the tests' eldennet.dll, a GraceUI build's bin for graceui.dll). A
round is counted at some moment of the work, so what was only passing through stands in it too: without --from and --to
each stack's middle count in the first third of the rounds is held against that in the last third (the first two rounds
left out: everything is opened there), which such passing blocks don't move. With them, two rounds as they stand,
counted from 0. Needs llvm-symbolizer."""
import argparse
import collections
import os
import re
import statistics
import subprocess
import sys

# Frames that say nothing of who asked: the allocator, the containers, the calls' own machinery.
DULL = re.compile(r"^(operator new|_?(malloc|calloc|realloc|recalloc|free)|heap_|nlohmann::|sqlite3(Mem|_)?[mM]alloc|std::|(void|bool|auto) std::|"
                  r"(public|private|protected): .*std::|\?\?|`|__|<lambda|eldennet::`anonymous namespace'::allocate|\s*$)")


def rounds(path):
    out = []
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            p = line.split()
            if len(p) == 2 and p[0] == "round":
                out.append((int(p[1]), {}))
            elif out and len(p) > 2:
                key = tuple(p[2:])
                n, b = out[-1][1].get(key, (0, 0))
                out[-1][1][key] = (n + int(p[0]), b + int(p[1]))
    return out


def named(frames, folders):
    """The functions of each `module+0xoffset`, those put in line there included, the innermost first."""
    by_module = collections.defaultdict(list)
    for at in frames:
        module, _, off = at.partition("+")
        by_module[module].append((at, off))
    out = {}
    for module, all_of in by_module.items():
        file = next((f for f in (os.path.join(folder, module) for folder in folders) if os.path.isfile(f)), None)
        if file is None:
            continue
        # A frame is where the call returns to: one byte before is inside the call.
        ask = "".join("0x%x\n" % (int(off, 16) - 1) for _, off in all_of)
        said = subprocess.run(["llvm-symbolizer", "--obj=" + file, "--relative-address", "--demangle", "--inlines"],
                              input=ask, capture_output=True, text=True, check=True).stdout
        for (at, _), block in zip(all_of, said.split("\n\n")):
            rows = block.strip().split("\n")
            out[at] = [(rows[i], re.sub(r"^.*/(src|devkit|third_party|tests)/", r"\1/", re.sub(r"^.*/_deps/", "", rows[i + 1])))
                       for i in range(0, len(rows) - 1, 2)]
    return out


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("file")
    a.add_argument("folder", nargs="+")
    a.add_argument("--from", dest="first", type=int)
    a.add_argument("--to", dest="last", type=int)
    a.add_argument("--top", type=int, default=25)
    a.add_argument("--deep", type=int, default=8)
    o = a.parse_args()
    all_of = rounds(o.file)
    if len(all_of) < 2:
        sys.exit("fewer than two rounds")
    for frame, held in all_of:
        print("round at frame %d: %d KB in %d blocks" % (frame, sum(b for _, b in held.values()) // 1024,
                                                       sum(n for n, _ in held.values())))
    if o.first is not None or o.last is not None:
        first, last = [all_of[o.first or 0]], [all_of[-1 if o.last is None else o.last]]
    else:
        whole = all_of[2:] if len(all_of) > 7 else all_of
        third = max(len(whole) // 3, 1)
        first, last = whole[:third], whole[-third:]

    def middle(some, k, i):
        return int(statistics.median_low([held.get(k, (0, 0))[i] for _, held in some]))

    grown = {k: tuple(middle(last, k, i) - middle(first, k, i) for i in (0, 1))
             for k in {k for _, held in first + last for k in held}}
    apart = sum(f for f, _ in last) / len(last) - sum(f for f, _ in first) / len(first)
    names = named({x for k in grown for x in k}, o.folder)
    whose = collections.Counter()  # by the module that asked, the innermost
    for k, (_, b) in grown.items():
        whose[k[0].partition("+")[0]] += b
    # One line of the table a chain of our own functions, whatever the containers between them.
    sums = collections.defaultdict(lambda: [0, 0])
    for k, (n, b) in grown.items():
        chain = [(fn, at) for x in k for fn, at in names.get(x, ()) if not DULL.match(fn)]
        key = tuple("%s  %s" % (fn[:110], at) for fn, at in chain[:o.deep]) or ("(nobody of ours)",)
        sums[key][0] += n
        sums[key][1] += b
    print("%d and %d rounds, %d frames apart: %+d KB in %+d blocks" % (
        len(first), len(last), apart, sum(b for _, b in sums.values()) // 1024, sum(n for n, _ in sums.values())))
    for module, b in whose.most_common():
        print("  %s: %+d KB" % (module, b // 1024))
    for key, (n, b) in sorted(sums.items(), key=lambda x: -x[1][1])[:o.top]:
        if b <= 0:
            break
        print("%+9d bytes %+6d blocks" % (b, n))
        for line in key:
            print("      " + line)


if __name__ == "__main__":
    main()
