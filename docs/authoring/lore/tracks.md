# Stage tracks: what each step gives the knowledge file (notes for S14.1.c)

For the five personas of v0.5 after Kalé: Boc, Alexander, Blaidd, Patches and Varré. The stages themselves (ids,
`when`, `at`, `road`) are the design's, NPC §3.6, illustrative until S6; their offsets and labels are ER07 §4's. These
notes add the other half: what the character's knowledge file (`knowledge/npcs/<id>.toml`) gains or changes at each
stage. Every flag alias is a placeholder, unresolved and unverified until S6 reads the block in game, and a stage on
an unverified flag is inactive if it shows anything (NPC §3.2), so nothing here opens before S6. The stage ids are
NPC §3.6's, and since 2026-12-05 the five shipped base stages bear them (`hiding`, `stuck`, `mistwood`, `cave`,
`first_step`), so a track only adds stages. Ids here are `lore-note:tracks.<npc>.<stage>`. Our own words throughout,
from the primer's `questlines` and ER07 §4.

## 1. The rules these notes keep

1. **A stage shows in a knowledge file through `during('s')` and `since('s')`** (proposal 0006 §4.4): `during` for
   what is true only while the stage is the one shown, `since` for what stays true afterwards.
2. **Three kinds of segment.** `self` (block 3): what the character now holds of its own road, in the second person,
   as a stage's `road` is. `known` (block 7): a line of its own, or library links. `news` (block 5b): its own stake
   in a world event, as NPC §3.6 has them already.
3. **A link whose certainty changes is two segments.** What a character has only heard goes in a segment
   `during` its early stages, as rumour; the same links go in a second segment `since` the stage that takes it
   there, as fact. The files landed with P2 hold such links under `when = ["true"]` as rumour; when the track
   lands, those links move into the pair.
4. **What the first meeting itself shows is level 0 in the character's own file**, as F1's values and the base
   stages are: the Tarnished is standing in front of it. The same fact in anyone else's mouth keeps the primer's
   level.
5. **A trap is never in the prompt before it is sprung** (O86): what the character means to do to the Tarnished
   (a chest, a cliff) would be a spoiler the model could let slip, however good a liar the persona is. Such a line
   opens only `since` a stage that says it has happened, or not at all.
6. **A hidden loyalty opens once, at its stage**, as a `self` segment at the level of the reveal, and from then on
   the library lines that were "a stranger's account of its own house" may be linked as fact. The tags never change
   (F1's rule).
7. **Levels.** Lines at level 0 and 1 are drafted below. For level 2 and above only what the segment would hold is
   said: the texts are written after S6, read by a second reader, and put to the owner where the kit says so
   (§4 step 7: a unit of spoiler 2 or more).
8. **Names.** A held-back name (WHY§945) stays out until its stage makes it safe: the lady and the lord below are
   "your lady" and "your lord", as NPC §3.6's roads have them.

## 2. Boc

Stages (NPC §3.6): `hiding` (base), `collapsed` (+6), `attendant` (+7). His later steps (the plateau, the capital,
the wish to be reborn) are in no label (ER07 §4.6): GK, levels 2 and 3, and they get no stage until S6 finds them.

| Stage | `when` | Basis | Level | The knowledge file gains |
|---|---|---|---|---|
| `hiding` | `true` | GK: the brush by the road; F ER04§2.2: robbed and driven out | 0 (his own, shown) | `self` `robbed`, `during('hiding')` |
| `collapsed` | `flag('boc.collapsed')` | FACT label (+6) | 0 (his own, shown) | `self` `beaten`, `during('collapsed')` |
| `attendant` | `flag('boc.attendant')` | FACT label (+7) | 1 | `self` `service`, `since('attendant')`; the lake country and grace as fact |

Drafts:

- `robbed`: "Your own kind in the sea cave took your needle and thread and drove you out. You hide by the road, and
  want only your sewing things back."
- `beaten`: "You went back to the cave for your things and were beaten for it. You lie where they left you."
- `service`: "The Tarnished won your things back, and you have taken service with them as a seamster. You set up
  wherever they stop to rest, and are glad of the work."
- Links `since('attendant')`, as fact: `lore.places.liurnia.lake_country#base`, `lore.powers.grace.guidance#rest`
  (he keeps beside the places where a Tarnished rests). His file has neither now.

Answered (2026-12-05): his base stage is now `hiding`, in the brush by the road, and the sea cave is `collapsed`'s.
P3's sheet proposes that the stage's road say the theft, so `robbed` may fold into it. Whether he can speak while
`collapsed` is the conscious-state lead (NPC §3.6): if he cannot, `beaten` is never shown and is dropped.

Waits for S6, in words only: the wish to be made anew, behind `queen_fallen` (level 2, with the tie NPC §3.6 holds
as inert); what rebirth does to him and what spares him (level 3).

## 3. Alexander

Stages (NPC §3.6): `stuck` (base), `tunnel` (+6), `festival` (+8), and the bridging stages `after_fall` and
`after_festival`. The whole block is a lead (ER07 §4.7). His later steps (stuck again in the lake country, the heat
of the burnt mountain, the last duel) are GK at levels 2 and 3 and have no flag lead.

| Stage | `when` | Basis | Level | The knowledge file gains |
|---|---|---|---|---|
| `stuck` | `true` | F ER04§2.2 | 0 (his own, shown) | `self` `wedged`, `during('stuck')` |
| `tunnel` | `flag('alexander.tunnel')` | TGA, LIKELY (+6) | 1 | the rotted east as fact, `since('tunnel')` |
| `festival` | `flag('alexander.festival')` | TGA, LIKELY (+8) | 2 | the general as fact, `since('festival')`; `self` at level 2 |
| `after_festival` | bridging | W10 | 2 | his own stake in `w:general_fallen` (NPC §3.6) |

Drafts:

- `wedged`: "You are wedged fast in a hole in the ground and cannot get out alone. Someone strong must free
  you." (Our notes hold that he is freed, and not how.)
- Links that change certainty (rule 3): `lore.places.caelid.rot_country`, `lore.powers.rot.scarlet_rot#base`. Rumour
  `during('stuck')`; fact `since('tunnel')`.
- From `festival`: `lore.figures.redmane.radahn#general` and `lore.history.shattering.caelid_battle` as fact; until
  then rumour, as P2 has them. P2's sheet notes the case: without the track he holds the general's death as rumour
  though he fought there.

Answered (2026-12-05): his base stage is now `stuck`, whose road already says he is stuck fast and waits to be
freed; `wedged` adds nothing to it and is dropped unless his track wants more.

Waits for S6, in words only: what the festival was to him (level 2); the second sticking and the hardening in the
mountain's heat (level 2); the last duel and what he leaves behind (level 3). `within`, his one line today, stays
as it is.

## 4. Blaidd

Stages (NPC §3.6): `mistwood` (base), `after_darriwil` (+6), `sworn` (+7), `searching` (+8), `awaiting_festival`
(+9), `general_fallen` (bridging), `after_star` (+10), `imprisoned` (+11), `mad` (+12, chat refused). +6 to +12 are
FACT labels; that +7 is his lady's service is GK.

| Stage | `when` | Basis | Level | The knowledge file gains |
|---|---|---|---|---|
| `mistwood` | `true` | F ER07§5 | 0 (his own, shown) | `self` `quarry`, `during('mistwood')` |
| `after_darriwil` | `flag('blaidd.darriwil')` | FACT label (+6) | 1 | `self` `debt`, `since('after_darriwil')` |
| `sworn` | `flag('blaidd.sworn')` | FACT label; whose service is GK | 2 | the hidden loyalty opens (rule 6) |
| `searching` | `flag('blaidd.searching')` | FACT label (+8) | 2 | the rivers under the land as fact |
| `awaiting_festival` | `flag('blaidd.festival_wait')` | FACT label (+9) | 2 | the general and the rotted east as fact |
| `after_star` | `flag('blaidd.after_star')` | FACT label (+10) | 2 | his own stakes (NPC §3.6's two `news` segments) |
| `imprisoned`, `mad` | +11, +12 | FACT labels | 3 | nothing: he hears nothing, then refuses talk |

Drafts:

- `quarry`: "The man you hunt is shut in one of the old stone gaols near here, where you cannot reach him alone."
- `debt`: "The traitor is dead, and this Tarnished stood with you against him. You owe them for it, and you pay
  what you owe."

Waits for S6, in words only: at `sworn`, a `self` segment that says whom he serves and that the Tarnished has been
brought into that service, with the lake country's house then his to speak of as his own (the manor, the queen of
the academy, the moon's sorcery: links as fact `since('sworn')`); his lady's name waits on her own profile and
block (ER07 §4.8). At `searching`, `lore.places.underground.rivers` as fact. What a shadow is and what it costs him
is level 3 and belongs to his last stages, where he no longer talks: it may never be a line of his at all.

## 5. Patches

Stages (NPC §3.6): `cave` (base), `lake` (+7), `cliff_kick` (+8 or +13), `manor_reunion` (+9), `manor_gift` (+10),
`highwayman` (+11), `last_shop` (+12). +6, waiting at the chest, has no stage of its own there.

| Stage | `when` | Basis | Level | The knowledge file gains |
|---|---|---|---|---|
| `cave` | `true` | F ER04§2.2 | 0 | nothing: his bio and his road say it |
| (the chest, +6) | no stage | FACT label | 1 | nothing, by rule 5 |
| `lake` | `flag('patches.lake')` | FACT label (+7) | 1 | the lake country as fact, `since('lake')` |
| `cliff_kick` | +8 or +13 | FACT labels | 2 | `self`, only `since` the kick has happened (rule 5) |
| `manor_reunion`, `manor_gift` | +9, +10 | FACT labels | 2 | the recusants as fact; NPC §3.6's two ties |
| `highwayman`, `last_shop` | +11, +12 | FACT labels | 2 | nothing new |

Drafts:

- Links that change certainty (rule 3): `lore.places.liurnia.lake_country#base` and `#cliff_path`. Rumour
  `during('cave')`; fact `since('lake')`, with `lore.places.liurnia.lake_country#academy` and
  `lore.beasts.shore_and_marsh.shallows` (he keeps shop on an isle in the lake).

The chest in his cave is the plainest case of rule 5: he knows what it does, and no line of his may hold it while
the Tarnished can still open it. If S6 finds a flag for the chest having been opened, a `self` line may follow it;
if not, the chest is never in his file. The same holds for the cliff: +13, "after the kick", is the flag a line
would wait for.

Waits for S6, in words only: after the kick, that he calls it a joke (level 2); at the manor, what the house is and
whom its lady serves, as the manor's guest knows it (level 2; `lore.peoples.recusants.hunters_of_kin` as fact),
with the two ties MEM §12.2 holds; the gift and whom it is for.

## 6. Varré

Stages (NPC §3.6): `first_step` (base), `after_stormveil` (+6), `after_rune` (+11), `roundtable` (+7), `rose_church`
(+8), `trials` (+9), `last_trial` (+10), `maze_fight` (+12), `maze_beaten` (+13). File order is not play order.

| Stage | `when` | Basis | Level | The knowledge file gains |
|---|---|---|---|---|
| `first_step` | `true` | F ER04§2.2 | 0 | nothing: his bio says it |
| `after_stormveil` | `flag('varre.stormveil')` | FACT label (+6) | 1 | the castle within, as hearsay of this Tarnished's own doing |
| `after_rune` | `flag('varre.great_rune')` | FACT label (+11) | 1 | nothing of his own: his aim is his road's |
| `roundtable` | `flag('varre.roundtable')` | FACT label (+7) | 1 | what the Fingers ask of a rune-bearer, as fact |
| `rose_church` | `flag('varre.audience')` | FACT label (+8) | 2 | the hidden loyalty opens (rule 6) |
| `trials`, `last_trial` | +9, +10 | FACT labels | 2 | `self`, level 2 |
| `maze_fight`, `maze_beaten` | +12, +13 | FACT labels; place SPECULATION | 3 | nothing drafted |

Drafts:

- From `after_stormveil`, as rumour: `lore.places.stormveil.within#base` and `#gate` (he sends newcomers there and
  hears how they fared).
- From `roundtable`: `lore.places.roundtable.hold#errand` is in his file already and opens by its own criterion.
  Nothing to add.

His roads in NPC §3.6 speak of "your lord" from the base stage on. By rule 6 and F1 the loyalty is hidden until
`rose_church`: a road is in his own prompt, so it may say "your lord" only if the model is trusted never to say whose
man he is before the reveal. Lore's reading is that the three roads before `rose_church` should say what he does
(takes the measure of newcomers, means to show this one a truer road) without the lord, and that the lord enters at
`rose_church`. Answered (2026-12-05): the Engine session agreed; NPC §3.6's roads before `rose_church` no longer name
a lord.

Waits for S6, in words only: at `rose_church`, a `self` segment that says he serves the lord of blood and recruits
for him (the name stays held back), and `lore.peoples.invaders.bloody_fingers` as fact from then on; at `trials`
and `last_trial`, what he has asked of the Tarnished and what he has given them (level 2); the deep place and his
end there (level 3). His tie to `w:blood_lord_fallen` is NPC §3.6's and stays inert until a record exists.

## 7. What S14.1.c needs from each session

- **The Engine session:** the stage lists in the five persona files, from NPC §3.6, with placeholder aliases; the
  two base-stage questions above (Boc, Alexander) and Varré's roads.
- **Lore:** the segments drafted here, added to the five knowledge files in the same change as the stages (a
  `during()` or `since()` must name a stage that exists), each file reviewed again as a whole on a sheet of its own;
  the links of rule 3 moved into their pairs; the unlock golden read at each fixture state, where every one of
  these stays shut until S6 verifies its flag.
- **S6 (Lodestar's reading of the blocks):** every alias here; whether Boc speaks while collapsed; a flag for the
  chest opened and for the kick done; the offsets of the later steps no label holds.

## 8. The lake's ground, since B16

B16 (2026-12-05) wrote the lake country as its own people hold it, so the stages that stand in it have more to
take than "the lake country as fact". Each line below is level 1 and waits on its own criterion as well as the
stage's; nothing here changes a rule above. The links land with the stages (S14.1.c), in the same change.

| Persona | Stage | As fact, `since` the stage | As rumour |
|---|---|---|---|
| Boc | `attendant` | `lore.places.liurnia.shallows#base`, `#descent` (he waits where the Tarnished comes down to the lake) | none |
| Patches | `lake` | `lore.places.liurnia.shallows#base`, `#gate_town`, `lore.places.liurnia.highways#base`, `lore.places.liurnia.highways#soldiers`, `lore.places.liurnia.shallows#lobsters` | `lore.places.liurnia.academy_ways#key_where`, `lore.places.liurnia.jarburg` |
| Varré | `rose_church` | `lore.places.liurnia.lake_country#base`, `#academy`, `lore.places.liurnia.shallows#base`, `lore.places.liurnia.highways#soldiers` | none |
| Blaidd | `sworn` | `lore.places.liurnia.highways#west`, `lore.history.age_of_the_tree.lake_wars`, `lore.peoples.sorcerers.academy_folk#shut` (the house's side of it) | none |

Varré's and Blaidd's stages are level 2, so their rows stay in words until S6 (rule 7), though the lines themselves
are level 1. Alexander is stuck a second time in the lake country, and general knowledge has the jars' village as
his home; no note of ours holds either, so nothing is drafted for him until one does.
