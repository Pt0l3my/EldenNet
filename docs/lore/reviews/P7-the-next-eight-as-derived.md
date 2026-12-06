# Review sheet: the next eight as derived, before their profiles (P7)

A record, not a request: Lore's own trial, as the owner delegated (O194). The lake's six (Iji, Thops, Miriel,
Hyetta, Rya, Boggart) and the rot country's two (Gowry, Millicent) have research notes and draft files written
for hand links, and no profile yet. Since the switch (sheet P6) a character's lore is derived, so each needs a
`[belongs]` table instead. This sheet holds the tables, tried against the shipped library, so that they can go
into the persona files the day the Engine session drafts them.

## How it was tried

Each of the eight was laid over the shipped content as a subject with a `[belongs]` and nothing else, in a
scratch layer outside the repository, and `eldennet-engine explain` listed what it would hold. That was set
against the links of the note's draft file (the hand's intent) and against the note's "Leaves out", read by
loose match and by eye (P6's lesson).

| Character | Hand links | Derived | Lost | Certainty differs |
| --- | --- | --- | --- | --- |
| `iji` | 30 | 159 | 0 | 2 |
| `thops` | 29 | 161 | 0 | 4 |
| `miriel` | 31 | 112 | 0 | 6 |
| `hyetta` | 15 | 140 | 0 | 7 |
| `rya` | 12 | 138 | 0 | 2 |
| `boggart` | 23 | 135 | 0 | 3 |
| `gowry` | 20 | 168 | 0 | 2 |
| `millicent` | 13 | 131 | 0 | 4 |

Nothing a note left out for a reason is held, but one line read again below.

## The tables

Each lives in Liurnia but the last two, who live in Caelid; `ground` is the persona's home where not given.

| Character | `[belongs]`: ground, been, kinds, also | Ties |
| --- | --- | --- |
| `iji` | folk crafter soldier settled learned; also race troll | the lake's queen; the stars and the moon's part of them; inside, kept back: the trolls |
| `thops` | been raya_lucaria; folk sorcery learned lowly | |
| `miriel` | faithful learned teacher sorcery settled | |
| `hyetta` | ground none; been liurnia; folk faithful traveller | |
| `rya` | ground none; been liurnia; folk traveller | |
| `boggart` | folk robber lowly | |
| `gowry` | folk learned sorcery teacher settled | |
| `millicent` | folk | inside, kept back: the battle in Caelid, how the rot came |

- **Iji** is openly the royal house's smith, so his ties to its queen and its sorcery are plain ties, open at
  once. His own people as others tell of them are kept back by a tie from inside until that entry has `inside`
  texts (P6's rule). Whom he serves by name, the towers and Blaidd are not held: no path gives them.
- **Miriel** has no `folk`: he keeps a church on the heights, and what the land says comes up with visitors.
  His learning and his ground give him the hearsay his note lists.
- **Hyetta and Rya** know no country as their own at the first meeting: one walks through, one hides where she
  is from. `been` gives them the lake as they have crossed it.
- **Millicent**'s tie to the one who brought the rot is the reveal (tracks rule 6), so the two lines that tell of
  it are kept back from inside.
- **Rya**'s house and its country, and **Hyetta**'s road, are held by no path: they come with a membership or a
  tie behind their stages.

## Audiences corrected

The trial showed four audiences wrong in their own right. They were corrected on `feat/lore` the same day; the
corrections move five shipped characters, as listed, and lose none of them a line they held by hand.

| Entry or part | Was | Is now | Why |
| --- | --- | --- | --- |
| `figures.carian.rennala` | sorcerers, the learned and the far, as rumour | also the lake country and the academy, as fact | the lake's own queen was unknown to those who live under her |
| `beasts.shore_and_marsh.shallows` | the lowly and the wild; folk as rumour | also the lake country, as fact | those who live on the lake know what lives in it |
| `places.liurnia.jarburg` | the place rule (its country as fact) | the lake country, as rumour | a hidden village is hearsay even to its country |
| `places.liurnia.academy_ways#key_where` | the place rule | the lake country and the academy, as rumour | the line itself says "is said to lie" |

Shipped characters moved: Rogier holds the queen and the lake's shellfish as fact; Sellen the shellfish as fact;
Sellen, Rogier and Blaidd hold the hidden village and where the key lies as rumour; Nepheli Loux and Gostoc no
longer hold those two at all (the place rule had given them to the castle next door).

## The certainty differences, by P6's rules

- **Ground is fact (23 of 30).** The manor, the lift, the highways, the red castle and the south road are hearsay
  in the notes and fact to one who lives in that country or has crossed it.
- **A calling's line is rumour outside it (3).** The moon's sorcery to the scholar and the pastor; grace's
  guidance to the blind girl who follows another light.
- **What no one lacks is fact (1),** and **learning and soldiering make a far lord's name fact (3).**

## One line read again, and one question

- **`boggart`, the poachers of jars, as rumour.** His note left it out because a hand link would have said more
  of him than our notes hold. As the road's common rumour, held by all folk alike, it says nothing of him. Held.
- **Knowing a country only as told.** Hyetta is blind, and Millicent lies sick and cannot walk: their notes have
  their countries as hearsay. `[belongs]` can say a country is one's own (`ground`) or seen at first hand
  (`been`), both fact, and nothing else; so the trial gives them 10 lines as fact that the notes have as heard.
  A third list, the countries known only as told (the place rule then gives rumour), would say it exactly. It is
  a change of format, so it is the owner's to decide; until then the tables above stand, and the difference is
  recorded here.

## When their profiles are drafted

- The Engine session's persona files carry these tables, written by Lore as before (only the table and its
  comments).
- The goldens of the eight are read against this sheet.
- The notes' draft files stay as the record of the hand's intent; no knowledge file is made for a character
  with no words of its own.

## The tables as tried

As they stood in the trial, to be copied into each persona file with a comment on each tie.

`iji` (at liurnia):

```toml
[belongs]
kinds = ["folk", "crafter", "soldier", "settled", "learned"]

[[belongs.also]]
race = "troll"

[[belongs.tie]]
to = "lore.figures.carian.rennala"

[[belongs.tie]]
to = "lore.powers.moon_and_stars.stars"

[[belongs.tie]]
to = "lore.powers.moon_and_stars.stars#moon"

[[belongs.tie]]
to     = "lore.peoples.giants.trolls"
when   = ["false"]
inside = true
```

`thops` (at liurnia):

```toml
[belongs]
been  = ["raya_lucaria"]
kinds = ["folk", "sorcery", "learned", "lowly"]
```

`miriel` (at liurnia):

```toml
[belongs]
kinds = ["faithful", "learned", "teacher", "sorcery", "settled"]
```

`hyetta` (at liurnia):

```toml
[belongs]
ground = []
been   = ["liurnia"]
kinds  = ["folk", "faithful", "traveller"]
```

`rya` (at liurnia):

```toml
[belongs]
ground = []
been   = ["liurnia"]
kinds  = ["folk", "traveller"]
```

`boggart` (at liurnia):

```toml
[belongs]
kinds = ["folk", "robber", "lowly"]
```

`gowry` (at caelid):

```toml
[belongs]
kinds = ["folk", "learned", "sorcery", "teacher", "settled"]
```

`millicent` (at caelid):

```toml
[belongs]
kinds = ["folk"]

[[belongs.tie]]
to     = "lore.history.shattering.caelid_battle"
when   = ["false"]
inside = true

[[belongs.tie]]
to     = "lore.powers.rot.scarlet_rot#coming"
when   = ["false"]
inside = true
```

## Later (2026-12-06): the smith's table, after his profile was read (P9)

Two changes to `iji`'s table: the `also` row for his race goes, since his persona's race tag says it (the trial
needed the row only because a stand-in has no tags); and his tie to his own people opens (`when = ["true"]`), now
that the trolls' entry has its `inside` texts (sheet I1's addition). He holds 162 units, 159 before.

## Later (2026-12-06): a country known only as told (O203, decided (a))

The owner chose the third list. `heard` names the countries a character knows only as it was told, and gives what
`been` would give, never surer than rumour (proposal 0009 §2.1). Two tables change, and both now agree with their
notes line for line.

`hyetta` (at liurnia): 140 units as before; 27 of the lake country's lines are rumour where the trial had fact, the
six her note has as heard among them. The one difference left is the line on guidance, as P7 held it.

```toml
[belongs]
ground = []
heard  = ["liurnia"]
kinds  = ["folk", "faithful", "traveller"]
```

`millicent` (at caelid): her note has two kinds of knowing. What she holds from where she lies (the rot, as one who
has it; the rot country; the church and the town below it) is fact, and the land she cannot walk (the swamp, the
south road, the general's host and its castle) is heard. So the country is `heard`, and what she holds at first
hand comes by four ties. 115 units, 131 before: the sixteen that go are the neighbouring countries' rumours, which
came of having ground, and no line of her note is among them. No difference from her note is left.

```toml
[belongs]
ground = []
heard  = ["caelid"]
kinds  = ["folk"]

# What she holds from where she lies: the rot country around her, the church and the town below it.
[[belongs.tie]]
to = "lore.places.caelid.rot_country"

[[belongs.tie]]
to = "lore.places.caelid.sellia"

# The rot, as one who has it.
[[belongs.tie]]
to = "lore.powers.rot.scarlet_rot#base"

[[belongs.tie]]
to = "lore.powers.rot.scarlet_rot#sick"

[[belongs.tie]]
to     = "lore.history.shattering.caelid_battle"
when   = ["false"]
inside = true

[[belongs.tie]]
to     = "lore.powers.rot.scarlet_rot#coming"
when   = ["false"]
inside = true
```

`ground = []` is needed in both: the persona's home is the country, and a home is ground unless the table says
otherwise; the checks refuse `heard` of a home without it.

## Later (2026-12-06): the eight's goldens, read against the trial

The Engine session landed the eight profiles with these tables (feat/engine d3286a77), and Lore changed Hyetta's
and Millicent's to the `heard` list in their persona files. Each character's unlock golden was then read against
the trial: every unit the golden opens at any of the ten fixture states, with its certainty, set against what the
engine's `explain` gave for the table.

| Character | Trial | Golden opens | In one and not the other | Certainty differs |
|---|---|---|---|---|
| `iji` | 159, and 3 by his tie to his own people | 162 | 0 | 0 |
| `thops` | 161 | 161 | 0 | 0 |
| `miriel` | 112 | 112 | 0 | 0 |
| `hyetta` | 140 | 140 | 0 | 0 |
| `rya` | 138 | 138 | 0 | 0 |
| `boggart` | 135 | 135 | 0 | 0 |
| `gowry` | 168 | 168 | 0 | 0 |
| `millicent` | 115, and 2 kept back behind `false` | 115 | 0 | 0 |

- **Nothing is lost and nothing is added.** The goldens hold exactly the trial's units. The smith's three more are
  the trolls' lines from inside, which his tie opens (two at every state, one with a Great Rune held).
  Millicent's two kept back never open, as they should until her stage track exists.
- **The certainty is the trial's**, but for a line with a news version: the lake's queen, the castle's lord, the
  stilled stars and the general each stand as fact until their news, and the news version comes as rumour. That
  is the version's own certainty (proposal 0006), the same as in the shipped twenty-five.
- **Counting.** The count here is of distinct units (an entry's part) over the ten states, a version counted
  once. It equals `explain`'s count for every one of the eight.

With this the eight are reviewed as profiles (P9) and as derived knowledge (P7), and thirty-three characters ship.
