#!/usr/bin/env python3
"""V26's arm `pair`, made from the library as it stands (docs/lore/reviews/V26 on docs/lore).

It holds the eight pairs of rumours as V25 had them: both in the line's own text, for every hearer, and nothing kept from
Rogier and Enia. So the keys `tales` and `over` are gone from its files.

    python3 -I tests/v26/make_arms.py
"""
import pathlib
import re
import shutil

HERE = pathlib.Path(__file__).resolve().parent
KNOWLEDGE = HERE.parents[1] / "content" / "eldenring" / "knowledge"
PAIRS = {
    "Some blame one of the queen's own children.": "Some blame one of the queen's own children, others an enemy from outside the land.",
    "Some suspect those whom the Golden Order drove out.": "Some suspect those whom the Golden Order drove out, others a traitor in his own guard.",
    "Some say she wanted his Great Rune.": "Some say she wanted his Great Rune, others that she wanted a match for her blade.",
    "Some say that he loved the queen in the capital more.": "Some say that he loved the queen in the capital more, others that duty called him.",
    "Some say that he is dead.": "Some say that he is dead, others that he has left the land.",
    "Some say that it was pride.": "Some say that it was pride, others a broken oath.",
    "Some say that he lives there still.": "Some say that he lives there still, others that he is dead.",
    "Some say the souls of the dead.": "Some say the souls of the dead, others nothing but light.",
}
LORE = ("history/shattering", "figures/golden_lineage", "peoples/ancients", "places/haligtree", "powers/erdtree")
TALES = re.compile(r'^( *text +=) "(.*)"\n *tales +=\s*\["([^"]*)", "[^"]*"\].*\n', re.M)
OVER = re.compile(r"^over +=.*\n", re.M)


def main() -> None:
    arm = HERE / "arms" / "pair" / "knowledge"
    if arm.exists():
        shutil.rmtree(arm)
    seen = []

    def pair(m: re.Match) -> str:
        seen.append(m[3])
        return f'{m[1]} "{m[2]} {PAIRS[m[3]]}"\n'

    for name in LORE:
        text = TALES.sub(pair, (KNOWLEDGE / "lore" / f"{name}.toml").read_text("utf-8"))
        out = arm / "lore" / f"{name}.toml"
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(text, "utf-8")
    if sorted(seen) != sorted(PAIRS):
        raise SystemExit(f"the library's rumours are not the eight of this test: {sorted(set(PAIRS) ^ set(seen))}")
    gone = 0
    for name in ("rogier", "enia"):
        text, n = OVER.subn("", (KNOWLEDGE / "npcs" / f"{name}.toml").read_text("utf-8"))
        gone += n
        out = arm / "npcs" / f"{name}.toml"
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(text, "utf-8")
    print(f"pair: {len(seen)} lines in {len(LORE)} files, {gone} times `over` taken out")


if __name__ == "__main__":
    main()
