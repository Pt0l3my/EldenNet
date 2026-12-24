#!/usr/bin/env python3
"""V30's arm `twice`, made from the files as they stand (docs/lore/reviews/V30 and B80 on docs/lore).

It holds the road and the own line of fourteen stages as they were before sheet B80, where both told the whole.

    python3 -I tests/v30/make_arms.py
"""
import pathlib
import shutil
import tomllib

HERE = pathlib.Path(__file__).resolve().parent
CONTENT = HERE.parents[1] / "content" / "eldenring"
# Who, the stage, the segment, the road, the own line.
OLD = [
    ("roderika", "hold_idle", "by_the_fire",
     "You sit by the fire in the Roundtable Hold, with no trade yet and no notion of what you are "
     "for.",
     "You have come to the Roundtable Hold and sit by its fire, with no trade and no notion yet of "
     "what you are for."),
    ("patches", "wounded", "wounded",
     "You lie hurt in a castle on the plateau, sorry for yourself and in no state to rob anyone.",
     "You lie hurt in a castle on the plateau, and have asked this Tarnished to carry a keepsake to "
     "the lady of the manor for you."),
    ("gostoc", "lord_dead", "lord_dead",
     "Your lord is dead, and you have come to stand where he fell.",
     "Your lord is dead. You stand where he fell and grind what is left of him under your heel: you "
     "never bore him any love, and you need not hide it now."),
    ("yura", "dying", "dying",
     "You lie dying in a church on the Altus Plateau. The one you tracked so long was more than your "
     "match, and you mean this Tarnished to have your sword.",
     "You lie dying in a church on the Altus Plateau. Eleonora, whom you tracked so long, was more "
     "than your match, and you mean this Tarnished to have your sword."),
    ("diallos", "joined", "joined",
     "You came after the house that killed your servant, and it talked you round. You sit in the "
     "Volcano Manor's drawing room, one of its own.",
     "You came after the house that killed your servant Lanya, and it has talked you round: you are "
     "of the Volcano Manor now, and sit in its drawing room."),
    ("diallos", "dying", "dying",
     "Poachers raided Jarburg. You stood against them for the jars, and you are dying of your wounds.",
     "Poachers have raided Jarburg. You stood against them for the jars, and you are dying of your "
     "wounds."),
    ("jar_bairn", "raided", "raided",
     "Poachers attacked the village. The knight who tended it fought them, and was badly hurt.",
     "Poachers attacked the village. The knight who tended it fought them, and was badly hurt."),
    ("rya", "forgotten", "forgotten",
     "You drank what this Tarnished gave you, and slept. You have woken in your old room in an "
     "emptied house, your mind at rest, and wait for your mistress.",
     "You drank what this Tarnished gave you, and slept. You have woken in a house that has emptied, "
     "and your mind is at rest."),
    ("enia", "second_rune", "second_rune",
     "This Tarnished holds two Great Runes. As you read the Fingers, this Tarnished has earned the "
     "right to be Elden Lord, and should go to the Erdtree.",
     "This Tarnished holds two Great Runes. As you read the Fingers, this Tarnished has earned the "
     "right to be Elden Lord, and should go to the Erdtree and seek the queen."),
    ("sellen", "took_academy", "took_academy",
     "You have come back to take the academy. The hunter who came to stop you is dead, and you stand "
     "in its great library.",
     "You have come back to the academy to take it. The hunter who came to stop you is dead, and you "
     "stand in its great library, where its queen sat."),
    ("bernahl", "lord_fallen", "lord_fallen",
     "The Manor's lord is dead by this Tarnished's hand. You hold no grudge: the house is finished, "
     "and you mean to carry on its war against the Erdtree alone.",
     "The lord of the Volcano Manor is dead by this Tarnished's hand. You hold no grudge for it: the "
     "house is finished, and you mean to carry on its war against the Erdtree alone."),
    ("kenneth_haight", "new_court", "new_court",
     "You have found the grassland's true lord, and you stand behind her seat in the storm castle.",
     "You have found Limgrave the lord you were looking for, and you stand behind her seat in the "
     "storm castle."),
    ("hewg", "unbound", "unbound",
     "The Erdtree burns, and the hall with it. You know you are no longer bound here, and you mean to"
     " end your days at your forge.",
     "The Erdtree burns, and the hall with it. You know you are no longer bound here, and what "
     "staying means. You have no wish for freedom: you mean to end your days at your forge."),
    ("alexander", "duel", "duel",
     "You have come to the falling city for one last fight, and mean to have it.",
     "You have come to the falling city for one last fight, and you have asked this Tarnished, whom "
     "you count a true warrior, to give it to you. You do not mean to leave the field."),
]


def main() -> None:
    out = HERE / "arms" / "twice"
    shutil.rmtree(out, ignore_errors=True)
    texts = {}
    for who, stage, segment, road, line in OLD:
        for path, table, name, field, new in (
            (f"personas/{who}.toml", "stages", stage, "road", road),
            (f"knowledge/npcs/{who}.toml", "segment", segment, "text", line),
        ):
            text = texts.get(path) or (CONTENT / path).read_text(encoding="utf-8")
            now = [t[field] for t in tomllib.loads(text)[table] if t["id"] == name]
            quoted = f'"{now[0]}"' if len(now) == 1 else ""
            if now == [new] and field == "road":
                continue  # B80 left the road of one of them
            if not quoted or text.count(quoted) != 1 or now[0] == new:
                raise SystemExit(f"{path}: {name}: {field} is not as B80 left it")
            texts[path] = text.replace(quoted, f'"{new}"')
    for path, text in texts.items():
        (out / path).parent.mkdir(parents=True, exist_ok=True)
        (out / path).write_text(text, encoding="utf-8")
    print(f"{len(OLD)} stages, {len(texts)} files")


if __name__ == "__main__":
    main()
