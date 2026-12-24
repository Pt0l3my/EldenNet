#!/usr/bin/env python3
"""check.py on sample.cpp: it finds the four and leaves the two. Skipped (exit 77) with no clang-query."""
import pathlib
import re
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import check  # noqa: E402


def main():
    query = check.tool()
    if query is None:
        print("test_check: no clang-query here: skipped")
        return 77
    sample = HERE / "sample.cpp"
    want = [f"{sample}:{n}" for n, line in enumerate(sample.read_text().splitlines(), 1) if line.rstrip().endswith("// found")]
    found, bad = check.read(query, str(sample), ["-std=c++20"])
    ok = len(want) == 4 and found == sorted(want) and bad is None
    ok &= check.read(query, str(sample), ["-std=c++20", "-DPerson=="])[1] is not None  # a source it can't read is said
    cl = check.arguments("/usr/bin/clang-cl /nologo -Ia /EHsc /Fob.obj /Fdb.pdb -c -- b.cpp", "b.cpp")
    ok &= cl == ["--driver-mode=cl", "/nologo", "-Ia", "/EHsc"]
    gcc = check.arguments("/usr/bin/c++ -DA=1 -MD -MT b.o -MF b.d -o b.o -c b.cpp", "b.cpp")
    ok &= gcc == ["-DA=1"]
    print("test_check:", "ok" if ok else f"FAILED: {found} {bad} {cl} {gcc}")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
