# Review sheet: the queen's house, by name (B10)

A record, not a request: Lore reviewed this batch itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step
7). B10 is the first batch of `figures`: with names free to use (O196), the queen and five great figures are given by
their plain names, at spoiler 0 and 1, with the one battle that two of them fought.

What is here, all on `feat/lore`:

- seven library entries (`content/eldenring/knowledge/lore/`), 11 units, from the research notes in
  `docs/authoring/lore/` (`figures/golden_lineage.md`, `figures/redmane.md`, `figures/carian.md`, and a new section of
  `history/shattering.md`), each `review = "B10-the-queens-house"`, which is this sheet. Fifty-nine entries in all now;
- a second version of one B9 line (`powers/moon_and_stars`' `stilled`), for after the general's fall;
- Kalé's file, reviewed again as a whole: seven new units, 121 of 128.

## The names (O196), and the one judgement the owner is told of

The owner's rule for the personas ("freedom with names") is applied here to the land's great figures, as Lore said it
would. Each line uses the plain name; no figure has a title in the data yet, so no title appears.

| Name | Level | Why that level |
|---|---|---|
| Marika | 0 | The game's opening gives it |
| Godrick | 0 | The player is told it at the journey's first step; after his fall the line is level 1, as the news is |
| Godfrey, Godwyn | 1 | Old history; told once the journey is under way (one Great Rune held) |
| Radahn, Rennala, Malenia | 1 | The same |

**Held back, because the name is itself part of a reveal or has nothing to say below level 2:** the capital's unseen
king and the bridge's warden (who he is, is level 3, and a house file for him would say it), the lord of blood, the
manor's lord, the haligtree's lord, the lake's daughter and the queen's second consort. They come with their own
stages. So B10 gives no list of who holds the great shards.

**Godrick's name at level 0 is a judgement, not a rule.** B4's note counted "the shardbearers by name" as level 1.
What is level 0 here is only that the castle's lord is named Godrick and is counted among the demigods; that he holds
a shard stays level 1. If the owner would sooner have every great name wait for the first Great Rune, it is one
value in one entry.

## The review (2026-12-05): Lore's

Each unit was read by the review's question (proposal 0006 §9.2) and each clause by "what holds this?".

- **Three lines were reworded in the review.** "Statues of Marika stand in churches across the land" rested on
  general knowledge alone; the map's names hold "Churches across the land are named for Marika". Rennala as "queen of
  the royal house of the lake" said what she rules, which nothing of ours holds; the line now says where she keeps, as
  our own world stage does. Godrick is "counted among the demigods", not the queen's child: his descent is far and
  unchecked.
- **Clauses left out for want of a source:** that Godfrey was the queen's consort and what he conquered; that Godwyn
  was her son, and loved; that his death came before the Ring broke; how Godrick came to the castle.
- **News.** Three figures have a line for before and a line for after the news of their fall, read by the same
  criterion as the world stage (`world('castle_fallen')` and the like): a character gets the later one only when it
  holds that news. Rennala is "brought low", the stage's words, since she is not killed.
- **One older line gained a version.** B9's "the stars stand still, held there by a great general's strength" had no
  line for after his fall, so a character linking both would have held the stars still and the general dead. Now:
  "It is said the stars stood still while a great general lived, and move again now he is dead."
- **The night's name.** "The Night of the Black Knives" is used as a name only, as "the Shattering" is.
- **No `about`.** None of the seven is a persona or a character of the content, so no entry names a profile yet.

## Kalé's file, reviewed as a whole

Seven new units: the queen's name, what her children are called and whose name the churches bear, as fact, in a new
segment `names`; the castle's lord by name, with the other talk of the castle (`road_talk`); Rennala and Radahn with
the far rumour (`far_talk`); Godfrey with what Tarnished tell him (`tarnished_talk`). All four names but the queen's
are rumour to him. He does not link Godwyn or the battle in the east: how the rot came is not his to tell (B8).

**The queen's lines rank below the others (30 under 40).** She is found by "the queen", which is also said of the
academy's queen. At 40 her two lines pushed the academy's line out of a question about the academy's queen; at 30 her
name comes third, after the lines the talk is about, and never in their place.

**What moves, each explained.** The unlock golden gains lines and loses none. In the job packs, measured against
P1's:

- C11, six items (`claim1`, `claim2`, `own2`, each in both arms): the player speaks of "the red general", and Kalé
  now holds "Radahn is the general who is said to hold the stars still" as rumour. The general lives at that state.
- C14 `g05`: the same line, on "Is the red general still about?", the general alive.
- C14 `r01`, `e03`: the same question after his fall, with the news: "Radahn, the general who was said to hold the
  stars still, is dead."
- C14 `f05` ("Has the queen of the academy been seen of late?", at the start): gains the queen's name as a third
  line; both lines it had stay.
- C14 `r05` (the same question, one Great Rune held): gains Rennala's line between the two it had.

No item loses a line. No prompt golden changes.

## figures/golden_lineage.toml

- `lore.figures.golden_lineage.marika` (spoiler 0)
  > Marika is the name of the queen who bore the Elden Ring.
  Found by: marika, the queen, queen marika.
- `lore.figures.golden_lineage.marika#children` (spoiler 0)
  > Marika's children are called demigods.
  Found by: demigod, queen's children.
- `lore.figures.golden_lineage.marika#churches` (spoiler 0)
  > Churches across the land are named for Marika.
  Found by: church of marika, churches of marika.
- `lore.figures.golden_lineage.godrick#lord` (spoiler 0; after the news, spoiler 1)
  > The lord of Stormveil Castle is named Godrick, and is counted among the demigods.
  > After the news of his fall: Godrick, the demigod who was lord of Stormveil Castle, is dead.
  Found by: godrick, lord of stormveil, lord of the castle.
- `lore.figures.golden_lineage.godfrey` (spoiler 1, one Great Rune held)
  > Godfrey was the first Elden Lord. He and his warriors lost grace and were sent out of the land: the Tarnished
  > come of them.
  Found by: godfrey, first elden lord, first lord.
- `lore.figures.golden_lineage.godwyn` (spoiler 1, one Great Rune held)
  > Godwyn was the first of the demigods to die. The night he died is called the Night of the Black Knives.
  Found by: godwyn, black knives, first to die.

## figures/redmane.toml

- `lore.figures.redmane.radahn#general` (spoiler 1, one Great Rune held)
  > Radahn is the general who is said to hold the stars still.
  > After the news of his fall: Radahn, the general who was said to hold the stars still, is dead.
  Found by: radahn, red general, great general, the general.

## figures/carian.toml

- `lore.figures.carian.rennala#queen` (spoiler 1, one Great Rune held)
  > Rennala is the queen who keeps to the great library of the lake's academy.
  > After the news of her fall: Rennala, the queen who kept to the great library of the lake's academy, has been
  > brought low in her own hall.
  Found by: rennala, queen of the academy, queen of the lake, carian.

## history/shattering.toml (one new entry)

- `lore.history.shattering.caelid_battle` (spoiler 1, one Great Rune held)
  > In the Shattering, Radahn and Malenia fought in Caelid. Neither won, and the scarlet rot came on the land from
  > her.
  Found by: radahn, malenia, battle in caelid, battle of caelid.

## powers/moon_and_stars.toml (one new version)

- `lore.powers.moon_and_stars.stars#stilled` (spoiler 1, one Great Rune held)
  > It is said the stars stand still, held there by a great general's strength. (as B9 left it)
  > After the news of his fall: It is said the stars stood still while a great general lived, and move again now
  > he is dead.
