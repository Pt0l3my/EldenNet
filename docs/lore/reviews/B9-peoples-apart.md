# Review sheet: peoples apart and the land at war (B9)

A record, not a request: Lore reviewed this batch itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step
7). B9 is general ground at spoiler 0 and 1, which needs no check in game: three peoples the land sets apart (the
academy's sorcerers, the omens, the albinaurics), how the hosts hold their ground, the spirit beasts a traveller sees,
and what is said of the stars.

What is here, all on `feat/lore`:

- six library entries (`content/eldenring/knowledge/lore/`), 15 units, from the research notes in
  `docs/authoring/lore/` (`peoples/sorcerers.md`, `peoples/omens.md`, `peoples/albinaurics.md`, `customs/war.md`,
  `beasts/spirit_beasts.md`, `powers/moon_and_stars.md`), each `review = "B9-peoples-apart"`, which is this sheet.
  Fifty-two entries in all now;
- two new alias tables (at the end);
- no character's file: **nobody links these lines yet**, so nothing a character says changes with this batch. Kalé
  stands at 114 of 128 and keeps his room for what is his own.

## The review (2026-12-04): Lore's

Each unit was read by the review's question (proposal 0006 §9.2: could a person of the land, at this state, know it
and say it?), and each clause by "what holds this?".

- **No one is named.** The lake country's royal house, the general who holds the stars and the Tarnished's steed are
  all spoken of without a name. "Albinauric" is that people's own name, as "misbegotten" is another's; the map carries
  it too, in a village's name (O191). It stands in the entry's lexicon.
- **Seven units are at spoiler 1** and wait for the first Great Rune: both lines of the omens, both of the
  albinaurics, why the academy shut, whose sorcery is the moon's, and that the stars stand still. Nothing is above
  spoiler 1. At the start the land says of the horned only what B6 holds (the faith scorns them).
- **Two lines were reworded in the review.** "A sorcerer of the academy wears a great stone crown" said it of all of
  them (now: "Many of the academy's sorcerers"). The stars "have stood still for an age" gave a length nothing holds
  (now: "the stars stand still").
- **Search words.** The camp's horn is found by "war horn", never by "horn" alone, which is said of the omens. "Fate"
  was left out of the stars' words as too common.
- **Left out on purpose** (each note's "Leaves out" has the list): the omens kept beneath the capital; what the
  albinaurics seek and what was done to their village; the royal house's name and the academy's head; the general's
  name and what waits on the stars; the steed's name and its giver; what the jellyfish are.
- **No doubt for the owner.** No first use of a character's name, nothing of spoiler 2 or more, no disputed lore
  stated as fact, no rule bent, no change of format or cap.

Three more lines changed after the review, on the Engine session's questions, each to what is seen or held:
the academy "sends few of them out" (a count; now "its gates are shut to strangers"); "Some Tarnished ride a horned
steed" (more than one rider is held by nothing; now only the steed and its whistle); and of the omens "Common folk
cast them out; noble houses have the horns cut away" (the casting out rests on nothing; now the cutting, and that
many do not live through it). The research notes record each check (Later).

**Nothing moves.** No file links these, so the unlock golden is unchanged, both job packs (C11, C14) are
byte-identical to B8's, and no prompt golden changes.

## beasts/spirit_beasts.toml

- `lore.beasts.spirit_beasts.spirits` (spoiler 0)
  > Pale jellyfish drift in the air over old graveyards and ruins, and leave alone whoever leaves them alone.
  Found by: jellyfish, floating spirit, drifting light.
- `lore.beasts.spirit_beasts.spirits#steed` (spoiler 0)
  > A horned steed comes at its rider's whistle, and is gone when it is not wanted.
  Found by: steed, horse, mount, whistle.

## customs/war.toml

- `lore.customs.war.hosts_at_war` (spoiler 0)
  > The hosts hold their ground behind stakes and barricades, with great bolt-throwers on their gates and walls.
  Found by: siege, barricade, ballista, defences.
- `lore.customs.war.hosts_at_war#horns` (spoiler 0)
  > A camp's sentry sounds a horn at the sight of a stranger, and the whole camp answers.
  Found by: war horn, sentry, alarm.
- `lore.customs.war.hosts_at_war#fields` (spoiler 0)
  > Old battlefields lie as they were left, thick with swords standing in the ground.
  Found by: battlefield, sword graves, old battle.

## peoples/albinaurics.toml

- `lore.peoples.albinaurics.made_folk` (spoiler 1, once the Tarnished holds a Great Rune)
  > Albinaurics are people made by hand, not born. The older kind lose the use of their legs.
  Found by: albinauric, made by hand, made folk.
- `lore.peoples.albinaurics.made_folk#scorned` (spoiler 1)
  > The Golden Order counts no albinauric as living rightly.
  Found by: living rightly, lifeless, not truly alive.

## peoples/omens.toml

- `lore.peoples.omens.horned` (spoiler 1, once the Tarnished holds a Great Rune)
  > Children born with horns are called omens. The horns are cut away soon after birth, and many do not live through it.
  Found by: omen, horned child, born with horns.
- `lore.peoples.omens.horned#hunters` (spoiler 1)
  > Hunters in grim masks make a trade of killing omens.
  Found by: omen hunter, omenkiller, masked hunter.

## peoples/sorcerers.toml

- `lore.peoples.sorcerers.academy_folk` (spoiler 0)
  > The academy trains sorcerers, and its gates are shut to strangers.
  Found by: sorcerer, scholar, student of the academy.
- `lore.peoples.sorcerers.academy_folk#crowns` (spoiler 0)
  > Many of the academy's sorcerers wear a great stone crown over the head, after the school within it that they
  > belong to.
  Found by: stone crown, stone head, stone mask.
- `lore.peoples.sorcerers.academy_folk#shut` (spoiler 1, once the Tarnished holds a Great Rune)
  > The academy shut its gates when the war began, and its own knights fought the royal house of the lake.
  Found by: academy's knights, royal house of the lake, why the academy shut.

## powers/moon_and_stars.toml

- `lore.powers.moon_and_stars.stars` (spoiler 0)
  > Sorcerers watch the stars, and hold that what is to come can be read there.
  Found by: stars, stargazer, astrologer.
- `lore.powers.moon_and_stars.stars#moon` (spoiler 1, once the Tarnished holds a Great Rune)
  > The royal house of the lake country draws its sorcery from the moon, and the academy from the stars.
  Found by: moon, moon sorcery, sorcery of the moon.
- `lore.powers.moon_and_stars.stars#stilled` (spoiler 1, once the Tarnished holds a Great Rune)
  > It is said the stars stand still, held there by a great general's strength.
  Found by: stars stood still, held the stars, stilled stars.

## knowledge/aliases.toml

Two new tables (for finding a line only, never shown):

- astrology, stargazing → stargazer
- catapult, bolt-thrower → ballista
