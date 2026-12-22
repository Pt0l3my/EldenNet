"""The devkit's RSA public operation against Python's own arithmetic, on random numbers of every length it takes."""
import argparse
import random
import subprocess
import sys


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--checker", required=True)
    p.add_argument("--seed", type=int, default=1)
    a = p.parse_args()
    rng = random.Random(a.seed)
    asked, expected = [], []

    def ask(size, n, e, c):
        length = (e.bit_length() + 7) // 8 or 1
        asked.append("%0*x %0*x %0*x" % (2 * size, n, 2 * length, e, 2 * size, c))
        fits = n >> (8 * size - 1) == 1 and n & 1 and e & 1 and 3 <= e < n and c < n
        expected.append("%0*x" % (2 * size, pow(c, e, n)) if fits else "refused")

    for size in (128, 256, 384, 512):
        top = 1 << (8 * size - 1)
        for i in range(40):
            n = rng.getrandbits(8 * size) | top | 1
            for e in (3, 5, 17, 257, 65537, rng.getrandbits(64) | 1, rng.getrandbits(8 * size - 1) | 1):
                ask(size, n, e, rng.randrange(n))
        # The edges: the smallest and largest moduli, numbers at both ends, and what is refused.
        for n in (top + 1, 2 * top - 1, top | 0xffffffffffffffff):
            for c in (0, 1, 2, n - 1, n - 2, n, 2 * top - 1):
                ask(size, n, 65537, c)
            ask(size, n, 2, 5)
            ask(size, n, 1, 5)
            ask(size, n - 1, 3, 5)
    out = subprocess.run([a.checker], input="\n".join(asked) + "\n", capture_output=True, text=True)
    got = out.stdout.split()
    if out.returncode != 0 or len(got) != len(expected):
        sys.exit("power_check: the checker stopped after %d of %d (exit %d)" % (len(got), len(expected), out.returncode))
    wrong = sum(g != e for g, e in zip(got, expected))
    print("power_check: %d numbers, %d refused as they should be, %d wrong" % (len(got), expected.count("refused"), wrong))
    sys.exit(1 if wrong else 0)


if __name__ == "__main__":
    main()
