# Research note and draft: Alexander's knowledge file

For `knowledge/npcs/alexander.toml`. A draft kept here until his persona file exists (`personas/alexander.toml`, the
Engine session's; the other four personas wait there on O193). Rests on the primer's `questlines.alexander`. Ids are
`lore-note:npcs.alexander.<section>`. He is a living jar, so the library's account of the jars is not his to link: he
tells it from inside.

## What our documents hold

- [F ER04§2.2 s1] A great living jar stuck in the ground, calling for help. Freed, he is off to seek battles.
- [L ER07§4.7 s1] Met again at the back door of a tunnel in Caelid.
- [L ER07§4.7, GK s2] At the festival of the general and after it; stuck again in the lake country; hardening himself
  in the burnt mountain's heat.
- [GK s3] His last duel and what he leaves behind.
- Ties: the jar village and its small jar; the festival (ER07 §5).

## What he can hold now, with no stage track

A line here must be true of him at every one of his stages (the kit's rule for a persona without a track: `during()`
and `since()` read a persona's own stages). What changes with his steps is under "Waits".

### His own lines

`calling` (always): a warrior jar goes where the strong are, and tests itself against them (F: he is off to seek
battles; the library's `jars#warriors` from inside). `within` (by topic, spoiler 1, once the Tarnished holds a Great
Rune): a warrior jar carries fallen warriors within it (the primer's `peoples.jars`, GK s1). As Boc links nothing of
the demi-humans, he links none of `peoples/jars`.

### Links: what he holds as fact

What a warrior on the road knows for himself: how the hosts hold their ground and where the old battles lie
(`customs.war`), the hosts and the masterless (`soldiery`), the war that broke the land (`shattering#base`, `#wake`),
trolls, wolves and bears, what a Tarnished is, and the hill country and the grassland's road, where he is first met
(`stormhill.hill#base`, `limgrave.roads#base`).

### Links: what he has heard (rumour)

Where the strong are said to be: dragons, the castle and its lord, and Caelid with its rot, which he has not yet seen.

### Leaves out

- `jars#filled`, `jars#poachers`: his people as strangers tell it. The poachers join his file with the stage that
  meets them.
- The general, the festival and every later region: stages of his own track, after S6.
- What he means to become, and his end (levels 2 and 3).

### Waits (for the persona file's stage track, then for S6 where marked)

- That he is stuck and calling for help; that he is freed and gone: his first labelled step and what follows
  (S14.1.c).
- Caelid's lines as fact from his second step (ER07 §4.7, LIKELY: S6 first).

### Test questions (C9 and the review)

Where he is going next; what is inside him; whether he will win.

## The draft file

```toml
schema = 1
npc    = "alexander"
drafted = "assisted"
review  = "pending"

[[segment]]
id        = "calling"
when      = ["true"]
mode      = "always"
certainty = "fact"
priority  = 60
topics    = ["warrior", "battle", "jar"]
text      = "A warrior jar goes where the strong are, and tests itself against them."

# His people from inside: spoiler 1, as the library's own line of it is.
[[segment]]
id        = "within"
when      = ["runes >= 1"]
spoiler   = 1
certainty = "fact"
priority  = 60
topics    = ["inside a jar", "what a jar holds", "filled"]
text      = "A warrior jar carries fallen warriors within it, and is the stronger for each."

[[segment]]
id        = "known"
when      = ["true"]
certainty = "fact"
link      = ["lore.customs.war.hosts_at_war", "lore.peoples.soldiery.hosts", "lore.history.shattering.war#base",
             "lore.history.shattering.war#wake", "lore.peoples.giants.trolls#base",
             "lore.peoples.giants.trolls#wild", "lore.beasts.wolves_and_hounds.wolves", "lore.beasts.bears.bears",
             "lore.powers.grace.tarnished#base", "lore.places.stormhill.hill#base",
             "lore.places.limgrave.roads#base"]

[[segment]]
id        = "heard"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.beasts.dragons.dragons#base", "lore.places.limgrave.roads#dragon",
             "lore.places.limgrave.castle#base", "lore.places.limgrave.castle#lord",
             "lore.places.caelid.rot_country", "lore.powers.rot.scarlet_rot#base",
             "lore.figures.golden_lineage.godrick#lord", "lore.figures.redmane.radahn#general",
             "lore.history.shattering.caelid_battle"]
```

24 library units by these links (16 as fact, 8 as rumour). Every own line and every link is read again by the review's
questions when the file lands.

**Later (2026-12-05, B10).** The draft's `heard` gains the castle's lord by name, the general of the east and the
battle in the east: a warrior who goes where the strong are has heard of the strongest. The last two are level 1 by
their own entries and open with the first Great Rune.

**Landed (2026-12-05, P2).** The file is `content/eldenring/knowledge/npcs/alexander.toml`, reviewed on
`docs/lore/reviews/P2-four-on-the-grassland.md`. The always-line `calling` was cut: his persona file says the same in
its claims and its stage. `within` stays, with two more search words. This note stays as the record of what waits for
his stage track.

## What they gave (B217, 2027-01-01)

- [WIKI s3] In the lava of Mount Gelmir he gives a jar to wear over the head, as a token of friendship. His line waits
  for the stage `duel`, by which it is given.
- The segment `gave` is found only when the newest line speaks of the gift.
