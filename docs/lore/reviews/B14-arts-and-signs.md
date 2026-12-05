# Review sheet: arts and signs (B14)

A record, not a request: Lore reviewed this batch itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step
7). B14 fills a gap the drafted knowledge files showed: two of the next nine characters trade in the arts of battle,
several are called to a fight by a sign, and the library had a line for neither.

What is here, all on `feat/lore`:

- three library entries (`content/eldenring/knowledge/lore/`), three units, each `review = "B14-arts-and-signs"`,
  which is this sheet, from the research notes `things/crafts.md` and `things/wayside.md` (a new section each) and
  `customs/oaths.md` (new). Eighty-five entries in sixty-three files now;
- the primer's `things.md`: one more wayside claim and two new sections (`crafts`, `signs`);
- Kalé's file, reviewed again as a whole: two new units, 127 of 128.

## The review (2026-12-05): Lore's

Each unit was read by the review's question (proposal 0006 §9.2) and each clause by "what holds this?".

- **Levels.** All three are spoiler 0: what anyone who carries arms, rides or is Tarnished meets from the start.
- **What holds them.** That the arts of battle are taught and traded is ER04 §2.2's (two characters do so); that
  they are set into a weapon, the gold signs and the rising winds are general knowledge, kept to what is plainly
  met. ER04 §4.7 holds, as likely, that named characters are called by such signs.
- **Not the game's names for things.** The game's name for what carries an art, and its name for the winds, stand
  among the search words only.
- **Left out on purpose:** the red signs and those who come uncalled (level 1, and `peoples.invaders` has them);
  what raises the winds; any art by name; who teaches where.
- **No doubt for the owner.** Nothing of spoiler 1 or more, no disputed lore, no rule bent, no change of format or
  cap.

## customs/oaths.toml

- `lore.customs.oaths.signs` (spoiler 0)
  > A sign of gold left on the ground calls the one who left it to fight at the finder's side, for that one fight.
  Found by: summon sign, summoning sign, gold sign, golden sign, sign of gold, sign on the ground.

## things/crafts.toml

- `lore.things.crafts.battle_arts` (spoiler 0)
  > The arts of battle are skills of arms that can be bought from those who teach them, and set into a weapon.
  Found by: arts of battle, battle art, ash of war, ashes of war, skill of arms, weapon skill.

## things/wayside.toml

- `lore.things.wayside.updraughts` (spoiler 0)
  > Here and there a wind rises out of the ground, strong enough to carry a steed and its rider up a cliff.
  Found by: updraught, updraft, rising wind, wind from the ground, spirit spring, up the cliff.

## Kalé's file, reviewed as a whole

Two new units: the arts of battle, as fact, with the works of the road (`road_ways`): a trader knows what else is
sold on the roads. The winds that lift a rider, as rumour, with the other wonders travellers speak of (`wonders`):
he rides nothing that could take one. The gold signs are a Tarnished's own matter and he does not link them. He has
one place left.

**Nothing moves** in the job packs (C11, C14: byte-identical to B13's). The unlock golden gains his two lines at
each state (36 lines in all) and loses none. No prompt golden changes.

## The drafted files

Four of the nine drafts of 2026-12-05 (`docs/authoring/lore/npcs/`) take these lines as fact: the arts of battle
for Rogier and Bernahl, who trade in them; the gold signs for Yura, Rogier, Nepheli Loux and Bernahl, as Tarnished.

## Checks

Native: 56 of 56. MinGW under Wine: 424 cases. clang-cl: no warning. Release lint: 85 entries, 3 NPC files,
9 states, no error, warning or report.
