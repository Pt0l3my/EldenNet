#!/usr/bin/env python3
"""EldenNet's icon from its drawing: draw.js in a browser gives eldennet.png, and that picture, scaled down and nothing
else (O275: no size is drawn more simply), gives every size in eldennet.ico.

    python3 -I make.py            draws and writes both
    python3 -I make.py --check    eldennet.ico is what eldennet.png gives, without a browser

Needs Pillow, and for the drawing Node with Playwright.
"""
import io
import os
import struct
import subprocess
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
SIZES = (16, 20, 24, 32, 40, 48, 64, 96, 128, 256)  # Windows' own at 100 to 250 per cent
PICTURE = 512
SHOT = """
const { chromium } = require("playwright");
const fs = require("fs");
(async () => {
  const browser = await chromium.launch();
  const page = await browser.newPage();
  await page.setContent("<canvas id=c width=%d height=%d></canvas>");
  await page.addScriptTag({ content: fs.readFileSync(process.argv[1], "utf8") });
  const url = await page.evaluate(() => { const c = document.getElementById("c"); draw(c); return c.toDataURL(); });
  fs.writeFileSync(process.argv[2], Buffer.from(url.split(",")[1], "base64"));
  await browser.close();
})();
"""


def scaled(picture, size):
    """The picture at a smaller size: colours weighed by how much of them is there, so that the rounded corners stay
    clean."""
    return picture.convert("RGBa").resize((size, size), Image.LANCZOS).convert("RGBA")


def as_bitmap(image):
    """A 32-bit bitmap as an icon holds it: its lines from the bottom up, then a mask that nothing reads."""
    size = image.width
    head = struct.pack("<IiiHHIIiiII", 40, size, size * 2, 1, 32, 0, size * size * 4, 0, 0, 0, 0)
    red, green, blue, alpha = image.transpose(Image.FLIP_TOP_BOTTOM).split()
    return head + Image.merge("RGBA", (blue, green, red, alpha)).tobytes() + bytes((size + 31) // 32 * 4 * size)


def as_png(image):
    out = io.BytesIO()
    image.save(out, "PNG", optimize=True)
    return out.getvalue()


def icon(picture):
    images = [(as_png if s >= 96 else as_bitmap)(scaled(picture, s)) for s in SIZES]
    out = struct.pack("<HHH", 0, 1, len(SIZES))
    at = 6 + 16 * len(SIZES)
    for size, data in zip(SIZES, images):
        out += struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(data), at)
        at += len(data)
    return out + b"".join(images)


def main(args):
    png = os.path.join(HERE, "eldennet.png")
    ico = os.path.join(HERE, "eldennet.ico")
    if args not in ([], ["--check"]):
        sys.exit(__doc__)
    if not args:
        drawn = png + ".drawn"
        subprocess.run(["node", "-e", SHOT % (PICTURE, PICTURE), os.path.join(HERE, "draw.js"), drawn], check=True)
        with Image.open(drawn) as p:
            p.convert("RGBA").save(png, "PNG", optimize=True)
        os.remove(drawn)
    with Image.open(png) as p:
        made = icon(p.convert("RGBA"))
    if args:
        with open(ico, "rb") as f:
            if f.read() != made:
                sys.exit("eldennet.ico isn't what eldennet.png gives: run make.py")
        print("the icon is its picture's, %d sizes" % len(SIZES))
        return
    with open(ico, "wb") as f:
        f.write(made)
    print("eldennet.ico: %d sizes, %d bytes" % (len(SIZES), len(made)))


main(sys.argv[1:])
