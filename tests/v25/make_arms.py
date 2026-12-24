"""Makes the two arms of V25 from the library as it stands: tests/v25/arms/guess and tests/v25/arms/tales.

Each arm holds a copy of the library files that say what is not known, with one half sentence more in eight lines. The
folders are made anew each time and are not committed, so that they never fall behind the library.
Run: python3 -I tests/v25/make_arms.py
"""

import pathlib
import shutil

HERE = pathlib.Path(__file__).resolve().parent
CONTENT = HERE.parent.parent / "content" / "eldenring"

# file under knowledge/lore, the line as it ships, how it ends in `guess`, and what follows it in `tales`
LINES = [
    ("history/shattering.toml", "No one on the road can say who broke the Elden Ring, or why.",
     ", and everyone has a guess of their own.",
     " Some blame the children who fought over its shards, others an enemy from outside the land."),
    ("figures/golden_lineage.toml", "Who sent the assassins against Godwyn was never made known.",
     ", and there are many guesses.",
     " Some suspect those whom the Golden Order drove out, others a traitor in his own guard."),
    ("figures/golden_lineage.toml", "Why Malenia came against Radahn was never made known.",
     ", and those who tell of it each guess differently.",
     " Some say she wanted his Great Rune, others that she wanted a match for her blade."),
    ("figures/golden_lineage.toml", "Why Radagon left Rennala, no one has ever learnt.",
     ", though many have guessed.",
     " Some say that he loved the queen in the capital more, others that duty called him."),
    ("figures/golden_lineage.toml", "Where Radagon has been since the Elden Ring was broken, no one can say.",
     ", though many have guessed.",
     " Some say that he is dead, others that he has left the land."),
    ("peoples/ancients.toml", "What the people of the night did to anger the Greater Will, the tale does not say.",
     ", and those who tell it guess.",
     " Some say that it was pride, others a broken oath."),
    ("places/haligtree.toml", "What became of Miquella, the tale does not say.",
     ", and those who tell it guess.",
     " Some say that he lives there still, others that he is dead."),
    ("powers/erdtree.toml", "What lies within the Erdtree, no one on the road can say.",
     ", though many wonder.",
     " Some say the souls of the dead, others nothing but light."),
]


def main() -> int:
    for arm in ("guess", "tales"):
        folder = HERE / "arms" / arm
        shutil.rmtree(folder, ignore_errors=True)
        texts = {}
        for name, line, guess, tales in LINES:
            text = texts.get(name) or (CONTENT / "knowledge" / "lore" / name).read_text(encoding="utf-8")
            if text.count(line) != 1:
                raise SystemExit(f"{name}: the line stands {text.count(line)} times: {line}")
            texts[name] = text.replace(line, line[:-1] + guess if arm == "guess" else line + tales)
        for name, text in texts.items():
            path = folder / "knowledge" / "lore" / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text, encoding="utf-8")
        print(f"{arm}: {len(LINES)} lines in {len(texts)} files")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
