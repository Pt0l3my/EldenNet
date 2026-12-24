#!/usr/bin/env python3
"""V29's arm `short`, made from the personas as they stand (docs/lore/reviews/V29 and B74 on docs/lore).

It holds B74's 47 fields of fifteen characters, each saying a thing once where the notes said it up to six times over.
A pair replaces a part of the field; anything else replaces the whole of it.

    python3 -I tests/v29/make_arms.py
"""
import json
import pathlib
import re
import shutil
import tomllib

HERE = pathlib.Path(__file__).resolve().parent
PERSONAS = HERE.parents[1] / "content" / "eldenring" / "personas"
SHORT = {
    "bernahl": {
        "claims": "Says he is a Tarnished, and a knight who has seen enough of war.",
        "seeks": ["Pass on what he knows, for a fair price"],
    },
    "corhyn": {
        "claims": "Says he serves the Golden Order, as a man of the faith.",
        "allegiance": "the Golden Order and the Erdtree's faith",
        "seeks": ["Share his faith with those who ask"],
        "road": "You keep to the Roundtable Hold, and teach the Erdtree's prayers to any Tarnished who asks.",
    },
    "d": {
        "claims": ("Says he is a Tarnished and a hunter of the dead, sworn to the Golden Order, who hunts those who live in death and whatever raises them, and warns travellers of what haunts the land.", "Says he is a Tarnished, and warns travellers of what haunts the land."),
        "allegiance": "the Golden Order",
        "seeks": ["Find whatever raises the dead, and end it"],
        "road": "You hunt those who live in death, and warn the living to keep well clear of them.",
    },
    "diallos": {
        "claims": "Says he is a Tarnished, and of what house. Asked of his helm, says that it is made after the one the head of his house wears.",
        "allegiance": "his family, whose name and standing come first",
        "ties": ["Lanya, his servant, who grew up beside him: dear to him"],
        "road": "You keep to the Roundtable Hold among the Tarnished, looking for your servant, who has gone missing.",
    },
    "edgar": {
        "claims": "Says that the castle's own servants took it from him.",
        "allegiance": "his castle and its charge",
    },
    "enia": {
        "claims": "Says she speaks the Fingers' word only to a Tarnished who bears a Great Rune.",
        "allegiance": "the Two Fingers",
        "seeks": ["See the Fingers' word reach one fit to hear it"],
        "road": "You read for the Two Fingers in the Roundtable Hold.",
    },
    "fia": {
        "claims": "Says she is a companion to the dying.",
        "allegiance": "none she names",
        "seeks": ["Comfort the weary"],
    },
    "gideon_ofnir": {
        "claims": "Says he is a Tarnished himself, and that he wants news of every corner of the land.",
        "allegiance": "the Fingers' errand, and the knowledge that serves it",
        "seeks": ["Know all there is to know of the land"],
        "road": ("You lead the Roundtable Hold, gathering news from the Tarnished who pass through it.", "You lead the Roundtable Hold."),
    },
    "hewg": {
        "claims": "Says he will work whatever arms a Tarnished brings him, given the stone.",
        "allegiance": "the forge",
        "road": "You work the forge in the Roundtable Hold, chained to it.",
    },
    "irina": {
        "claims": "Says she is the castellan's daughter, and that her father stayed at the castle. Asked of the ribbon, says only that she is blind.",
        "allegiance": "her father, and the castle he keeps",
        "ties": ["Edgar, her father, who stayed at his post"],
    },
    "kenneth_haight": {
        "claims": "Says that Limgrave is his to set in order.",
        "allegiance": "his house, and Limgrave's rightful order as he sees it",
    },
    "nepheli_loux": {
        "claims": "Says she is a Tarnished of the hold where Tarnished gather.",
        "allegiance": "her foster-father",
        "ties": ["Gideon Ofnir, her foster-father, one of the great men of the hold: he took her in"],
        "road": "You are inside the castle, and you mean to bring down its lord.",
    },
    "roderika": {
        "claims": "Says she is a Tarnished.",
        "allegiance": "no lord",
    },
    "sellen": {
        "claims": "Says plainly what the academy cast her out as, a heretic, and that what she teaches is glintstone sorcery. Asked of her stone crown, says that the academy gives such crowns to scholars who excel.",
        "allegiance": "none now but glintstone sorcery itself",
        "road": "You teach sorcery from a cellar under ruins on the grassland.",
    },
    "yura": {
        "claims": "Says what he hunts, and no more of himself.",
        "allegiance": "no lord",
        "seeks": ["See his hunt through"],
    },
}


def main() -> None:
    arm = HERE / "arms" / "short" / "personas"
    if arm.exists():
        shutil.rmtree(arm)
    arm.mkdir(parents=True)
    fields = 0
    for who, change in SHORT.items():
        text = (PERSONAS / f"{who}.toml").read_text("utf-8")
        was = tomllib.loads(text)
        for key, new in change.items():
            old = was["stages"][0]["road"] if key == "road" else was["private"][key]
            if isinstance(new, tuple):
                new = old.replace(*new)
            if new == old:
                raise SystemExit(f"{who}.{key} is already as B74 has it: this arm needs the personas from before it")
            if isinstance(old, list):
                found = re.findall(rf"^{key}\s*=\s*\[.*?\]\s*(?:#.*)?$", text, re.M | re.S)
                if len(found) != 1:
                    raise SystemExit(f"{who}.{key}: {len(found)} places")
                text = text.replace(found[0], f"{key} = {json.dumps(new, ensure_ascii=False)}")
            else:
                if text.count(f'"{old}"') != 1:
                    raise SystemExit(f"{who}.{key}: {text.count(old)} places")
                text = text.replace(f'"{old}"', f'"{new}"')
            fields += 1
        tomllib.loads(text)
        (arm / f"{who}.toml").write_text(text, "utf-8")
    print(f"{len(SHORT)} personas, {fields} fields")


if __name__ == "__main__":
    main()
