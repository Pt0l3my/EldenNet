# B26: the flame of frenzy and the great caravan

Reviewed by Lore, as the owner delegated (O194). Five units, one new entry and four parts, the two subjects kept
back from B21. Drafted on 2026-12-06 from the notes `docs/authoring/lore/powers/frenzy.md` and
`docs/authoring/lore/peoples/merchants.md` (their B26 sections), second-read, and landed on `feat/lore` on top of
the Engine session's merge of B22 to B25. The library stands at 117 entries in 72 files.

| Unit | Level | Opens when | Held by | Text |
|---|---|---|---|---|
| `lore.powers.frenzy.yellow_madness#teaching` | 2 | `runes >= 2 && reached('altus')` | the learned, as rumour | "The yellow flame is said to promise an end to every difference, with nothing left apart from anything else." |
| `lore.powers.frenzy.yellow_madness#first_man` | 2 | `runes >= 2 && reached('altus')` | the learned, as rumour | "It is told that the yellow madness had a first sufferer: a slanderer whose eyes were put out in punishment, and whom no one has forgiven." |
| `lore.powers.frenzy.three_fingers` | 3 | `flag('boss.morgott') && reached('depths')` | the learned, as rumour | "The Three Fingers lie far beneath the capital, below its sewers, where they were shut away; the yellow flame of frenzy is theirs to give." |
| `lore.peoples.merchants.road_traders#buried` | 3 | `flag('boss.morgott') && reached('depths')` | the traders, from inside; the learned, as rumour | "The road traders are what is left of one great caravan. It was charged with heresy, and its people were put under the ground living." Inside: "Your people are what is left of one great caravan. It was charged with heresy, and its people were put under the ground living." |
| `lore.peoples.merchants.road_traders#curse` | 3 | `flag('boss.morgott') && reached('depths')` | the same | "The tale is that the caravan's people cried out from the dark for the yellow flame, and it came." Inside: "The tale is that those of your people who were buried cried out from the dark for the yellow flame, and it came." |

## Ties

- Hyetta: a tie from inside to `lore.powers.frenzy.three_fingers`, opening at her stage `at_the_door`
  (`tracks.md` §12); until the stage exists, kept back. Her kinds give her neither level-2 part (she is not of the
  learned), so nothing points her at what the fruit is before she is told.
- Melina: kept back from the entry and from `#teaching`, `#first_man` and `#curse`. What she knows of the flame is
  her own road's, and hearsay about it in her mouth would be the thing she fears most, said lightly.
- Kalé holds the two caravan lines from inside by two ties of their own (his tie to the entry does not carry parts
  that name their own audience). Each tie's condition is `true`: the line's own criterion still gates it. Neither
  line makes him say more than he would. C11's arm copy of his file mirrors the two ties, as its test asks.

## What Lore checked

- Each line asks its floor and a place reached (O207, KN12). `depths` counts the capital's sewers. For the Three
  Fingers that is right: the sewers are their approach, and the way past them opens on the king's fall. For the two
  caravan lines it stands because the caravan's dead are met on that same way down; the lines themselves name no
  place.
- No line names the flame's voice, the door's condition, or what taking the flame does.
- The caravan's guilt is left open: "charged with", "the tale is".

## Second reading (2026-12-06)

Eight points, all taken; no unit stood as first drafted.

- **Too near the game's own texts.** The two caravan lines followed the traders' dress text clause by clause, and
  the first sufferer's line two item texts in order; the flame's teaching was close to a line spoken at the door.
  All four were reworded from the facts.
- **False on its face.** "The whole people were buried" cannot be said while traders are on every road, least of
  all by a trader: now "what is left of one great caravan".
- **False at a later state.** "Are shut away" fails once the door has been opened: now "lie … where they were shut
  away".
- **Two lines together.** The Three Fingers' line beside the caravan's tells a learned holder where the caravan was
  buried, which the note leaves out of each line alone. Accepted at level 3: both ask the king's fall and the
  depths. The first sufferer's line beside the caravan's would have given the flame two beginnings; "and it came"
  keeps the second from reading as an origin.
- **Holders.** Those the Fingers guide do not hold the Three Fingers' line: no one of the Hold speaks of them, and
  "theirs to give" in a guided mouth reads as an invitation. Melina is kept from four units, not one.

## Holders as landed (from the goldens)

- `yellow_madness#teaching`, `#first_man` and `three_fingers`: ten, all as rumour (corhyn, d, gideon_ofnir, gowry,
  iji, kenneth_haight, miriel, rogier, thops, varre). Melina and Hyetta hold none of the three.
- `road_traders#buried`: Kalé as fact, from inside; eleven as rumour (the ten, and Melina).
- `road_traders#curse`: Kalé as fact, from inside; the ten as rumour.
- At the test states they open at `after_mohg`, `erdtree_burned` and `ashen` (the king fallen and the depths
  reached); the two level-2 parts from `capital_reached` on.

## Two findings for the Engine session

- **A line given by a tie is still gated by its own criterion.** A trial tie with the condition `runes >= 2` opened
  the caravan's lines only at the states where the lines' own condition held. So a tie from inside need not repeat
  the line's condition, and Iji's tie to `trolls#lord` repeats it harmlessly.
- **A persona's tie cannot read a flag above level 0.** The derived segment a tie makes has spoiler 0, so a tie
  whose condition reads the king's fall fails KN5 ("lower than the flags its criteria read"), and a tie takes no
  `spoiler` key. No tie needs one today, because of the first finding; a stage-opened tie may, when the tracks land.
