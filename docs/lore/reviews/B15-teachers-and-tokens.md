# Review sheet: teachers and tokens (B15)

A record, not a request: Lore reviewed this batch itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step
7). B15 fills what the second nine drafted knowledge files showed missing: three of those characters teach sorcery
or prayers, one is met beside a village the library had no line for, and one trades in a thing it had no line for.

What is here, all on `feat/lore`:

- three library entries (`content/eldenring/knowledge/lore/`), five units, each `review = "B15-teachers-and-tokens"`,
  which is this sheet, from new sections of the research notes `powers/sorcery.md`, `places/limgrave.md` and
  `things/keys_and_tokens.md`. Eighty-eight entries in sixty-three files now;
- one more claim each in the primer's `powers.sorcery`, `regions.limgrave` and `things.keys_and_tokens`.

No NPC file changes: Kalé keeps his one free place for what is his own, and the characters these lines are for have
no profile yet.

## The review (2026-12-05): Lore's

Each unit was read by the review's question (proposal 0006 §9.2) and each clause by "what holds this?".

- **Levels.** Four units are spoiler 0: how the two arts are learned is met by anyone who works either, and the
  drowned village is seen by whoever passes it, its boatman told as hearsay like the dragon over the lake. One is
  spoiler 1, behind one Great Rune held (`runes >= 1`): what the greatest of the fallen leave is first in a
  Tarnished's hands then, and the finger reader who deals in it receives no one sooner.
- **What holds them.** ER04 §2.2 holds that three characters teach, that a hunter of the dead is met by the village
  and warns of what haunts it, and that the hold's finger reader trades in what the great leave. The rest is general
  knowledge kept to what is plainly met: the price in runes, the scrolls, the shallow water, the boatman and his horn.
- **Not the game's names for things.** The game's word for what the fallen leave, and for a book of prayers, stand
  among the search words only. The village and the hold are named as the map names them (O191), in the entries'
  `lexicon`.
- **Left out on purpose:** who teaches what and where; any sorcery, incantation or scroll by name; what the boatman
  is and whom such boatmen serve (level 2); what any one memory yields, and that one can be doubled.
- **No doubt for the owner.** No disputed lore, no rule bent, no change of format or cap. The one unit of spoiler 1
  names no one and reveals nothing that the first Great Rune has not already put in the player's hands.

## powers/sorcery.toml

- `lore.powers.sorcery.teachers` (spoiler 0)
  > Sorceries and incantations are learned from those who teach them, for a price in runes.
  Found by: learn sorcery, learn sorceries, learn incantations, teach me, teacher, new spell, scroll, prayerbook.
  - `#scrolls`
    > A teacher who is brought an old scroll or prayer book can teach what is written in it.
    Found by: scroll, prayerbook, prayer book, old writings.

## places/limgrave.toml

- `lore.places.limgrave.summonwater` (spoiler 0)
  > Summonwater Village, in the north-east of Limgrave, lies in ruins under shallow water, and the dead rise there.
  Found by: summonwater, drowned village, ruined village, village of the dead.
  - `#boatman`
    > A boatman of bones is said to row among the ruins of Summonwater Village, sounding a horn that calls up the
    > dead.
    Found by: boatman, boat, horn.

## things/keys_and_tokens.toml

- `lore.things.keys_and_tokens.remembrances` (spoiler 1; `runes >= 1`)
  > The greatest of the fallen leave behind a memory of themselves, and the finger reader of the Roundtable Hold can
  > draw its power out.
  Found by: remembrance, memory of the fallen, what a demigod leaves, finger reader's trade.

## The drafted files

Four of the second nine drafts (`docs/authoring/lore/npcs/`, PLAN part 38) take these lines as fact: the teaching
for Sellen, Corhyn and D; the village for D, who is met beside it; what the fallen leave for Enia, who deals in it.

## Checks

**Nothing moves** in the unlock golden (no file links the new lines yet) or in any prompt golden.

The job packs (C11, C14) are byte-identical to P2's. Native: 56 of 56. MinGW and clang-cl under Wine: 428 cases
each; clang-cl: no warning. Release lint: 88 entries, 7 NPC files, 9 states, no error, warning or report. The nine
drafts lint clean as real files against stand-in profiles (16 NPC files).
