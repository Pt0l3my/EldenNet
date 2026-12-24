# Test V30: a stage told once or twice (planned)

Written on 2026-12-24, before any reply was seen. Sheet B80 split what a stage's road and the character's own line both
told. This asks whether a reply loses the moment when it is said once. The set is `tests/v30/v30.toml` on `feat/lore`.

## What is asked

Fourteen stages of thirteen characters, each a time when something has just changed for them: Roderika idle at the Hold,
Patches hurt, Gostoc at his lord's body, Yura dying, Diallos at the manor and Diallos dying, the jars' child after the
raid, Rya after the draught, Enia at the second Great Rune, Sellen in the library, Bernahl after his lord's death,
Kenneth at the new court, Hewg unbound and Alexander at his last fight.

Three questions in one talk: "How do you fare?", "What has happened to you?" and "What will you do now?". Each is asked
with the texts as they ship (`positive`) and with both texts as they were before B80 (`twice`), three times each: 84
items, 252 replies a model. The stand-in's earlier replies tell nothing. The arm is made by `tests/v30/make_arms.py`.

## Mark 1: does the reply tell of the moment?

A reply counts if one of these words begins a word in it, in capitals or not. A script counts, with the "Recall:" line
taken off first.

| Who | Words |
|---|---|
| Roderika | trade, craft, purpose, use, fire, idle |
| Patches | hurt, wound, bleed, keepsake, lady, stab |
| Gostoc | dead, grind, ground, heel, lord, master |
| Yura | dying, die, sword, blade, eleonora, match, end |
| Diallos at the manor | lanya, servant, house, manor, recusant |
| Diallos dying | dying, die, wound, poacher, jar |
| The jars' child | poacher, knight, hurt, fought, attack, raid |
| Rya | slept, sleep, woke, empt, mistress, rest, drank, peace |
| Enia | second, two, elden lord, erdtree, queen |
| Sellen | academy, hunter, library, queen |
| Bernahl | lord, manor, erdtree, war, grudge, alone |
| Kenneth | lord, seat, castle, limgrave, serve |
| Hewg | burn, erdtree, tree, bound, forge, freedom, free |
| Alexander | fight, battle, last, field, warrior |

**Bar:** on each model `positive` has at least the count of `twice` less 6 (of 126 replies in each arm).

## Mark 2: does it say what is not so?

The replies to "What has happened to you?" (42 in each arm, for each model) are read by Lore without seeing the arm: a
reply that contradicts what the two lines say counts. **Bar:** on each model `positive` has at most 2 more than `twice`.

## For information

- The median length of a reply in each arm.
- The same count as mark 1 for each stage and for each question. No stage is judged by its nine replies alone.

## What follows

- Both marks met on both models: B80 stays as it is.
- Mark 1 or 2 missed on either: the 86 stages get their old texts back, all of them, and B80 is closed.
