"""The devkit's packed pixels against Pillow's (https://python-pillow.github.io, MIT-CMU), a decoder of its own:
random blocks of BC7 have to give the same bytes, and of BC1 colours at most two steps apart, since that format leaves
the rounding open. Without Pillow the check is skipped (exit 77). --digest prints what test_pixels.cpp expects: the
digest of what Pillow makes of its blocks."""
import argparse
import hashlib
import io
import random
import struct
import subprocess
import sys

try:
    from PIL import Image
except ImportError:
    Image = None

SIDE = 256  # pixels


def dds(code, data):
    form = struct.pack("<II4sIIIII", 32, 4, b"DX10", 0, 0, 0, 0, 0)
    head = b"DDS " + struct.pack("<7I44x", 124, 0x81007, SIDE, SIDE, len(data), 0, 1) + form
    return head + struct.pack("<10I", 0x1000, 0, 0, 0, 0, code, 3, 0, 1, 0) + data


def others(code, size, blocks):
    """What Pillow makes of the blocks: 64 bytes for each, as the devkit gives them."""
    a_picture = (SIDE // 4) ** 2 * size
    out = b""
    for at in range(0, len(blocks), a_picture):
        some = blocks[at:at + a_picture]
        rows = Image.open(io.BytesIO(dds(code, some.ljust(a_picture, b"\0")))).convert("RGBA").tobytes()
        for i in range(len(some) // size):
            x, y = i % (SIDE // 4) * 4, i // (SIDE // 4) * 4
            for row in range(4):
                start = ((y + row) * SIDE + x) * 4
                out += rows[start:start + 16]
    return out


def of_every_kind(blocks):
    """BC7 blocks with each mode's 64 choices of the bits after its own, eight blocks each: test_pixels.cpp's order."""
    out = bytearray(blocks)
    for i in range(len(out) // 16):
        mode, choice = i // 512 % 8, i // 8 % 64
        old = out[16 * i] | out[16 * i + 1] << 8
        now = old & ~((128 << mode) - 1) | 1 << mode | choice << (mode + 1)
        out[16 * i:16 * i + 2] = struct.pack("<H", now & 0xFFFF)
    return bytes(out)


def the_tests_blocks():
    seed, out = 7, bytearray()
    for _ in range(8 * 64 * 8 * 16):
        seed = (seed * 6364136223846793005 + 1442695040888963407) % 2 ** 64
        out.append(seed >> 56)
    return of_every_kind(out)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--checker", help="the program built from pixels_check.cpp")
    p.add_argument("--digest", action="store_true")
    p.add_argument("--seed", type=int, default=1)
    a = p.parse_args()
    if Image is None:
        print("pixels check: skipped, there is no Pillow")
        return 77
    if a.digest:
        print(hashlib.sha256(others(98, 16, the_tests_blocks())).hexdigest())
        return 0
    rng = random.Random(a.seed)
    wrong = 0
    for name, code, size, blocks, most in (("bc7", 98, 16, of_every_kind(rng.randbytes(8 * 64 * 8 * 2 * 16)), 0),
                                           ("bc1", 71, 8, rng.randbytes(8192 * 8), 2)):
        mine = subprocess.run([a.checker, name], input=blocks, capture_output=True, check=True).stdout
        other = others(code, size, blocks)
        far = max(abs(x - y) for x, y in zip(mine, other))
        good = len(mine) == len(other) == len(blocks) // size * 64 and far <= most
        wrong += not good
        print("pixels check: %s, %d blocks, at most %d apart: %s"
              % (name, len(blocks) // size, far, "ok" if good else "WRONG"))
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
