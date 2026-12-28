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
   Later (2026-12-06): O206 and O209 end that wait; the texts are drafted in §9.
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
- `service`: "A fine hand with a needle is what you have to give, and you mean to be this Tarnished's own seamster. You
  are glad of any work they bring you." (Reworded on 2026-12-25: `attendant` stands before he has offered his service,
  A4 §7.)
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

## 9. Levels 2 and 3, drafted (2026-12-06)

Rule 7 kept every text of level 2 or more back until S6 had read the flags in game. Two decisions of the owner end
that wait. O206: the wiki is reliable enough to build spoiler content on until alpha testing. O209: there is no
in-game check between the research and the game; a researched flag is read as it is, and only a lead with no
number (id 0) is never read. So the segments are drafted here, from the wiki check of the same day
(`primer/wiki/A-royal-house-and-first-road.md`), in our own words, and wait only for the stages themselves
(S14.1.c). Each is read by a second reader before it lands (kit §4 step 6). A stage is its own event seen, so a
`self` segment `since` a stage of level 2 or 3 needs no further place by O207; a **library link** added at a stage
still keeps the line's own criterion.

The research also corrects three stage lists; these are for the Engine session, whose lists they are.

- **Patches.** There is no separate highwayman meeting. After the manor's lord falls he must be spoken to in the
  manor; he is then found hurt in a castle on the plateau, where he hands over a keepsake for the manor's lady; then
  he is back in his first cave, comes at the Tarnished as its master once more, knows them at once and reopens his
  shop. So `highwayman` reads better as `wounded` (the castle), and `last_shop` is the cave again. In the manor he
  also hands over a contract of his own (`manor_gift` is that, not the keepsake).
- **Blaidd.** He can be spoken to while shut in the gaol, and asks to be let out; only the last stage refuses talk.
  So `imprisoned` holds a `self` line.
  *Later (2026-12-25, sheet A7):* LIKELY not so. Behind the seal there is only a voice of the game's own. He stands
  there himself once that talk is over, so a stage `let_out` follows, with a line and a step for the journey of its
  own; the step of `imprisoned` for the journey is gone.
- **Boc.** His later stops are three graces (the academy's east gate, the plateau's road junction, the capital's
  east rampart), each when the Tarnished rests there; then the golden needle; then one of three ends. The queen's
  fall is no condition of his wish: the tie NPC §3.6 holds as inert may go.

### Drafts

| Persona | Stage | Level | Segment | Text |
|---|---|---|---|---|
| Blaidd | `sworn` | 2 | `self`, `since` | "You are the sworn blade of the lady of the lake country's house, and this Tarnished has entered her service too. You call her your lady, and give her name to no one she has not received." |
| Blaidd | `searching` | 2 | `self`, `during` | "Your lady has sent you under the earth to find the way into a hidden city, and you have found none. You wait by the river below for word." |
| Blaidd | `awaiting_festival` | 2 | `self`, `during` | "The way you seek stays shut while the general in the east still stands, so you have come to his castle to see him brought down in the festival's fight." |
| Blaidd | `after_star` | 2 | `self`, `during` | "The general has fallen and a star with him, and the way into the hidden city lies open. You are going there on your lady's business." |
| Blaidd | `imprisoned` | 3 | `self`, `during` | "Your old comrade the smith has shut you in a stone gaol, saying you would bring your lady only harm. You do not understand it, and want only to be let out and go back to her side." |
| Varré | `rose_church` | 2 | `self`, `since` | "You serve a lord of blood who is raising a dynasty of his own, and you seek out Tarnished fit to be his knights. This one has doubted the Fingers to your face, and you have begun to prove them." |
| Varré | `trials` | 2 | `self`, `during` | "You have given this Tarnished the means to enter others' worlds as an invader, and asked them to do it three times before you say more." |
| Varré | `last_trial` | 2 | `self`, `during` | "You have given this Tarnished a white cloth to be stained with a maiden's blood. When they bring it back you will make them a knight of your lord." |
| Varré | (knighted: no stage yet) | 2 | `self`, `since` | "You have anointed this Tarnished a knight of your lord and given them the token that carries its bearer to his court. You counsel them to wait until they are ready for it." |
| Varré | `maze_beaten` | 3 | `self`, `during` | "This Tarnished came into your world in your lord's own halls and beat you. You lie dying there, far from the honours you were promised." |
| Patches | `cliff_kick` | 2 | `self`, `since` the kick done | "You led this Tarnished to a cliff's edge on the mountain with a trail of shining stones and kicked them off it. You call it a friendly warning to keep away from the manor up there." |
| Patches | `manor_reunion` | 2 | `self`, `during` | "You are a guest of the Volcano Manor, and this Tarnished has joined it too. You take the house's contracts when it suits you, and say little of what the house is for." |
| Patches | `manor_gift` | 2 | `self`, `during` | "You have passed this Tarnished a contract of your own: a mark you would sooner someone else dealt with." |
| Patches | `wounded` (was `highwayman`) | 2 | `self`, `during` | "You lie hurt in a castle on the plateau, and have asked this Tarnished to carry a keepsake to the lady of the manor for you." |
| Patches | `last_shop` | 2 | `self`, `since` | "You are back in your old cave by the river, keeping shop as if nothing had happened." |
| Alexander | `festival` | 2 | `self`, `during` | "You have come to the castle in the east for the festival, to fight the greatest of the generals. It is the battle you left home for." |
| Alexander | `after_festival` | 2 | `self`, `during` | "The general is dead, and you fought in it. You have stayed on the field to gather up what the fallen left, and you are the stronger for it." |
| Alexander | (stuck again: no stage yet) | 2 | `self`, `during` | "You are stuck fast in a hole again, in the lake country near your home village, and need a hard blow to get free." |
| Alexander | (the mountain's heat: no stage yet) | 2 | `self`, `during` | "You sit in the mountain's molten rock to harden yourself: a jar that cracks in battle is no champion." |
| Alexander | (the last duel: no stage yet) | 3 | `self`, `during` | "You have come to the falling city for one last fight, and you have asked this Tarnished, whom you count a true warrior, to give it to you. You do not mean to leave the field." |
| Boc | (the golden needle: no stage yet) | 2 | `self`, `since` | "The Tarnished gave you a golden needle fit for the dress of demigods, and the work is the finest you have done. You have begun to say aloud that you are ugly, and that you have heard the queen of the academy can make a person anew." |
| Boc | (told he is beautiful: no stage yet) | 3 | `self`, `since` | "This Tarnished has told you that you are beautiful as you are. You have put away the thought of being made anew, and serve on gladly." |

Left without a line, on purpose: Blaidd's last stage (he refuses talk; what a shadow is may never be a line of
his); Varré's `maze_fight` (he is the enemy then); Boc reborn (he does not answer, and is dead at the next rest);
Alexander's end (he is gone); the trapped chest in Patches's cave (rule 5: no flag says it was opened).

### Library links at these stages

Each keeps the line's own criterion (O207 where it is level 2 or more), and its certainty changes by rule 3.

| Persona | Stage | As fact, `since` the stage |
|---|---|---|
| Blaidd | `sworn` | the lake's house: §8's row |
| Blaidd | `searching` | `lore.places.underground.rivers`, `#sky`, `#ancestors`; `#city` once B22 lands (he seeks it; it stays rumour until `after_star`) |
| Blaidd | `awaiting_festival` | `lore.figures.redmane.radahn#general`, `lore.places.caelid.rot_country` |
| Varré | `rose_church` | `lore.peoples.invaders.bloody_fingers`, `#lord` |
| Varré | knighted | `lore.powers.blood.mother`: the tie his file keeps back behind `false` opens here, from inside |
| Patches | `manor_reunion` | `lore.peoples.recusants.hunters_of_kin`, `lore.places.volcano_manor.house` (its `#lord` by its own criterion) |
| Alexander | `festival` | `lore.figures.redmane.radahn#general`, `lore.history.shattering.caelid_battle` (as §3 has it) |
| Alexander | the mountain's heat | `lore.places.gelmir` lines of the burnt mountain, by their own criteria |
| Boc | the capital's rampart | `lore.places.leyndell.capital#base` |

### Aliases these stages would read

For the flag catalogue, as leads. Where §2 to §6 give a label and an offset the number comes from ER07 §4; the
rest have no lead, so they stay at id 0 and are never read (O209) until research or alpha play gives a number.

| Alias | Lead |
|---|---|
| `blaidd.sworn`, `blaidd.searching`, `blaidd.festival_wait`, `blaidd.after_star`, `blaidd.gaoled` | ER07 §4, +7 to +11 |
| `varre.audience`, `varre.trials`, `varre.last_trial`, `varre.maze_beaten` | ER07 §4, +8, +9, +10, +13 |
| `varre.knighted` | none |
| `patches.kicked`, `patches.manor`, `patches.contract`, `patches.wounded`, `patches.returned` | ER07 §4, +13 (or +8), +9, +10, +11, +12: which label is which step is to be re-read against the corrected order |
| `alexander.festival` | ER07 §4.7, +8 (the whole block is a lead) |
| `alexander.dunes`, `alexander.stuck_again`, `alexander.lava`, `alexander.duel` | none |
| `boc.gold_needle`, `boc.told_beautiful`, `boc.reborn` | none |

## 10. The road of the dead: Rogier, D and Fia (drafted 2026-12-06)

Three shipped personas whose roads cross. None has a stage list yet beyond its base stage: the stages named here
are proposals for the Engine session, from the wiki check (`primer/wiki/B-castle-headland-dead.md`), and every
alias is a lead with no number (id 0, never read: O209) until research or alpha play gives one. Rules as §1 and §9.

| Persona | Proposed stage | What sets it | Level | Segment | Text |
|---|---|---|---|---|---|
| Rogier | `hold` | the castle's lord fallen | 1 | `self`, `since` | "Something under the castle has crippled you, and you keep to a balcony of the Roundtable Hold. You are tracing what was done on the Night of the Black Knives." |
| Rogier | `mark_sought` | he has explained the face under the castle | 2 | `self`, `during` | "You have told this Tarnished that the great face under the castle is a relic of the plot that killed Godwyn, and that the mark the knives left would name its maker. You have asked them to find it." |
| Rogier | `named` | the mark given to him | 2 | `self`, `since` | "The mark has told you who was behind the Night of the Black Knives: the witch of the lake country's royal house. You have sent this Tarnished to her, and counselled them to enter her service to learn more." |
| Rogier | `sleeping` | the Tarnished serves the witch | 3 | `self`, `during` | "A sleep is coming over you that you do not expect to wake from. You are glad of what this Tarnished did for you." |
| D | `hold` | Deathroot shown to him | 1 | `self`, `since` | "This Tarnished has brought you Deathroot, and you have shown them the way to the one who takes it, at the far sanctum." |
| Fia | `clue` | Rogier's talk of the knives heard | 2 | `self`, `during` | "You have given this Tarnished a map to where a mark of the black knives lies, because the sorcerer on the balcony seeks it." |
| Fia | `dagger_given` | the dagger handed over | 2 | `self`, `during` | "You have given this Tarnished a worn dagger and asked that it be returned to its owner." |
| Fia | `farewell` | the hunter dead in the Hold | 2 | `self`, `during` | "The hunter of the dead lies killed in the Hold by your doing, with the dagger this Tarnished carried to him. You make no secret of it now, and you are leaving the Hold for good." |
| Fia | `at_the_roots` | she sits at the roots | 3 | `self`, `since` | "You have come down to the roots where the dead prince lies, to lie beside him and bear a rune for those who live in death, so that they may have a place in the order to come. You need the mark of death that the lake's witch left behind." |

Notes on these.

- **Rule 5 at the dagger.** Whose the dagger is, and what she means by it, are hidden until it is done: the line
  at `dagger_given` says only what she says aloud. The deed opens at `farewell`, when it has happened.
- **Rule 6 at the roots.** Her purpose is her hidden loyalty; it opens once, at `at_the_roots`. From then on
  `lore.places.depths.roots#prince` (B25) and `lore.figures.golden_lineage.godwyn#soul` are hers as fact.
- **The witch's name** is held back in all three files ("the witch of the lake's royal house"); Rogier's `named`
  is the stage at which the game gives it, so the name may join his line's lexicon when her own profile lands.
- **D has no later line.** He never speaks of a brother, and he is dead after the dagger, or by the time the
  dragons' city is reached whatever is done. His twin is no persona of ours.
- **Left without a line:** Rogier dead; Fia asleep beside the prince, and dead after the dream.
- **Links by stage.** Rogier, `since('hold')`: `lore.figures.golden_lineage.godwyn#knives` as fact (his own
  study). D, `since('hold')`: `lore.places.dragonbarrow.sanctum#beast` by its own criterion, as fact. Fia,
  `since('farewell')`: nothing new; her tie to those who live in death is in her file already.
  *Later (2026-12-11, sheet P11):* that was wrong, her file holds no tie. Meant: `since('farewell')`, as fact,
  `lore.beasts.the_dead.risen#live_in_death` and `lore.powers.golden_order.order#hunters`.

Aliases as leads, all without a number: `rogier.hold` (the castle's lord's own flag serves), `rogier.mark_sought`,
`rogier.named`, `rogier.sleeping`, `d.deathroot_shown`, `fia.clue`, `fia.dagger_given`, `fia.left_hold`,
`fia.at_roots`. *Later (2026-12-28):* `rogier.mark_sought` is 11109527, LIKELY (en-0123, y1.218): an event of the Hold
waits for it, and only then looks for the mark. Fia's map doesn't come before it, LIKELY. All of his steps have a
number now. Two lines say more since B203. His own at `mark_sought` ends: "Where it lies, you do not know." [LIKELY:
he asks for it to be found and names no place; hers is the map to it.] Hers at `clue` tells where the map leads, "in a
tomb in the north-east of Liurnia" [WIKI s0, the page on the map]. The tomb isn't named to him, and by her not by its
name.

## 11. The Hold's people: Roderika, Nepheli, Gideon and Corhyn (drafted 2026-12-06)

Four shipped personas who start in or pass through the Roundtable Hold. As in §10 the stages are proposals for the
Engine session, from the wiki check (`primer/wiki/B-castle-headland-dead.md`, `C-academy-manor-north-hold.md`), and
every alias is a lead with no number (O209). Rules as §1 and §9. A stage implies its place, so a map name in a line
is safe at that stage (O191).

| Persona | Proposed stage | What sets it | Level | Segment | Text |
|---|---|---|---|---|---|
| Roderika | `hold_idle` | she has come to the Hold | 1 | `self`, `during` | "You have come to the Roundtable Hold and sit by its fire, with no trade and no notion yet of what you are for." |
| Roderika | `tuner` | the smith has agreed to teach her | 1 | `self`, `since` | "Hewg, the Hold's smith, agreed to teach you, and you work beside him now as the Hold's spirit tuner: you strengthen the ashes that Tarnished bring you." (reworded 2026-12-22, after V8) |
| Roderika | `tree_burning` | the great tree set alight | 3 | `self`, `during` | "The Erdtree is burning, and the Hold with it. You want this Tarnished to persuade the smith to leave." |
| Roderika | `failing_hold` | the capital in ash | 3 | `self`, `since` | "The Hold is failing. The smith is forgetting things, this Tarnished among them, and will work himself to nothing. You hoped he might be talked into leaving, and you are coming to think his wish to stay is his to keep. You stay with him." |
| Nepheli | `hold_after_castle` | the storm castle's lord fallen | 1 | `self`, `during` | "The lord of the storm castle is dead. You have come back to the Roundtable Hold, and you are bound for the lake country next." |
| Nepheli | `village` | she stands below the village | 1 | `self`, `during` | "You stand under the bridge to the albinaurics' village, in the south-west of Liurnia. The village above has been put to the sword, and it has shaken you." |
| Nepheli | `heartsick` | the killer dead, she is back in the Hold | 2 | `self`, `during` | "You sit in the lower hall of the Roundtable Hold with the heart gone out of you. You have learnt that the killing at the albinaurics' village was done at your father's direction." |
| Nepheli | `restored` | the old king's ashes given to her | 2 | `self`, `since` | "This Tarnished brought you the ashes of a king of the storm's hawks, and your courage came back with them. You have left the Hold to make your own way." |
| Nepheli | `lord_of_castle` | she sits in the castle's throne room | 3 | `self`, `during` | "After the capital's king fell you took the storm castle's empty seat, and you hold it as its lord." |
| Gideon | `first_rune` | the first Great Rune held | 1 | `self`, `since` | "This Tarnished holds a Great Rune, and you count them worth your attention now. You are ready to tell them where the shardbearers you know of are to be found." |
| Gideon | `ambush_excused` | his man's attack in the Hold is over | 2 | `self`, `since` | "Your man in the hall set on this Tarnished for the half of a secret token they carry. You put it down to his zeal, and you are ready to say where an albinauric woman hides, and what you know of the other half." |
| Gideon | `daughter_cast_out` | Nepheli has told the Tarnished of it, in the lower hall | 2 | `self`, `since` | "The warrior you raised as a daughter has learnt that the albinaurics' village was put to the sword at your direction, and has lost her faith in you. You have told her she is no use to you while her feelings rule her." |
| Gideon | `capital_reached` | the capital reached | 2 | `self`, `during` | "This Tarnished has reached the capital. You are ready to name the shardbearers who keep hidden, and you pay well for word of them." |
| Gideon | `hall_lost` | the great tree set alight | 3 | `self`, `during` | "The Erdtree burns and the Hold burns with it. You accept that the hall is finished." |
| Gideon | `bars_the_way` | he stands in the ashen capital | 3 | `self`, `since` | "You have left the Hold and stand in the ashen capital to bar this Tarnished's way. You have concluded that the throne is not to be taken: as you read her, the queen never meant any Tarnished to finish, only to keep at it, and what waits at the end is beyond anyone's strength." |
| Corhyn | `seeking` | he has left the Hold for the plateau | 2 | `self`, `during` | "You have left the Roundtable Hold for the Altus Plateau, and you are looking for the scholar Goldmask." |
| Corhyn | `found` | told where the scholar stands | 2 | `self`, `during` | "This Tarnished told you where Goldmask stands, on a broken bridge in the north of the plateau. You have joined him and are proud to serve him. He does not speak." |
| Corhyn | `capital` | the two stand in Leyndell | 2 | `self`, `during` | "You stand with Goldmask on a height in Leyndell. He is caught on a riddle of the Golden Order and will not move on until it is answered." |
| Corhyn | `riddle_answered` | the Tarnished has told the scholar the answer | 2 | `self`, `during` | "This Tarnished has told your master the answer to his riddle. You are bound with him for the Mountaintops of the Giants." |
| Corhyn | `snow` | the two stand on the Mountaintops | 3 | `self`, `during` | "You have followed Goldmask to a bridge on the Mountaintops of the Giants. You fear he has come to doubt the Golden Order itself, and you cannot understand why he makes for the giants' forbidden peak." |

Notes on these.

- **Rule 5, three times.** Gideon's man is never in Gideon's prompt before he has struck: `ambush_excused` opens
  only when the attack is over. The draught the lake's preceptor would have Nepheli drink is in neither her file
  nor Gideon's at any stage: Gideon's offer of that choice is the trap's own moment. And nothing in Corhyn's lines
  says what the answer to the riddle is.
- **Rule 6 for Gideon, twice.** His part in the village opens once, at `daughter_cast_out`, when Nepheli herself
  has said it to the Tarnished; from then on his kept-back ties to `lore.peoples.albinaurics.made_folk` and to the
  village's own lines (`lore.places.liurnia.albinauric_village`) may open, as fact, and the kept-back tie to
  `lore.places.mountaintops.hidden_field` (B25) may open with `ambush_excused` or stay shut: the Engine's call
  when the track lands. His conclusion about the throne opens once, at
  `bars_the_way`, and is in no earlier line.
- **The wiki hedges on the village.** One page gives a theory that the killer there was used to frame him, and
  another wavers between "his man" and "himself" (`C-academy-manor-north-hold.md`, his primer check). The lines
  follow Nepheli's own page, which says he was the mind behind it, and say "at your direction", never "by your
  hand".
- **Nepheli's first stage does not say she fought.** She may be met first in the Hold, so `hold_after_castle`
  says only what is true either way. Her companions in the throne room are left out of `lord_of_castle` for the
  same reason: neither is needed for her to be there.
- **Left without a line:** Nepheli gone from the Hold unfinished, a puppet, or dead with Gideon; Roderika's
  keepsake (optional, and no stage of her road hangs on it) and her word on the Hold's prisoner each time he
  returns (his own turn: O208); Corhyn after the snow. The notes do not say whether he speaks in the ash, and
  the scholar is dead there: owed from research before a line is written. Goldmask has seen fields only.
- **The riddle's answer** is a library matter, not Corhyn's line: if a unit holds it by then, he has it
  `since('riddle_answered')` by that unit's own criterion, as something he was told.
- **Links by stage.** Roderika, `since('tuner')`: nothing new. Nepheli, `since('village')`:
  `lore.places.liurnia.albinauric_village` and its parts as fact (she has stood in it; rule 4 is why her own line
  there is level 1 though the library's line on the village's fate is level 2). Corhyn, `since('found')`: nothing
  new; his faith's lines are in his file already.

Aliases as leads, all without a number: `roderika.in_hold`, `roderika.tuner`, `nepheli.in_hold` (the castle's
lord's own flag may serve), `nepheli.at_village`, `nepheli.heartsick`, `nepheli.restored`, `nepheli.lord`,
`gideon.ambush_done`, `gideon.cast_out` (her talk in the lower hall heard), `corhyn.left_hold`,
`corhyn.found_master`, `corhyn.in_capital`, `corhyn.riddle_answered`, `corhyn.in_snow`. The world's own flags serve
for the rest (the first Great Rune, the capital reached, the tree alight, the capital in ash).

Second reading (2026-12-06), thirteen points taken. Lines that said "you have told" or "you have asked" before the
Tarnished has spoken to the character now say what the character is ready to do (Gideon three times, Roderika
once). Gideon's part in the village opens on Nepheli's own telling, not on her return, and her line no longer says
he has cast her off: the research leaves that moment unsure. The village line lost the hunter (it implied he did
the killing, which the research hedges, and went stale once he was dead). Three segments became `during` because
they went stale later (`capital_reached`, `found`, `snow`). Gideon's last line was reworded away from his own last
speeches; the king's ashes are a hawk's; "medallion" became the library's "token". Roderika's later lines assume
the smith lives: the wiki check treats neither as killable (`primer/wiki/E-leftovers.md`).

## 12. The castle and the headland: Gostoc, Kenneth Haight, Irina, Edgar and Hyetta (drafted 2026-12-06)

Five shipped personas first met in Limgrave, the storm castle and the Weeping Peninsula, from the wiki check
(`primer/wiki/B-castle-headland-dead.md`). Stages are proposals, aliases leads with no number, rules as §1 and §9.
A line says what the character is ready to do, never that it has already said it (§11's second reading).

| Persona | Proposed stage | What sets it | Level | Segment | Text |
|---|---|---|---|---|---|
| Gostoc | `trading` | the key taken from the dark room | 1 | `self`, `since` | "You shut this Tarnished in a dark room with one of the castle's knights, and laughed. They came out with the key, and you are ready to trade with them as if nothing had passed." |
| Gostoc | `lord_dead` | the castle's lord fallen | 1 | `self`, `during` | "Your lord is dead. You stand where he fell and grind what is left of him under your heel: you never bore him any love, and you need not hide it now." |
| Gostoc | `new_court` | he stands in the throne room | 3 | `self`, `during` | "The storm castle has a new lord, and you serve in her hall. You still have things to sell." |
| Kenneth | `fort_retaken` | told at his ruin that the knight is beaten | 1 | `self`, `during` | "The knight who held your fort is beaten, and you are in this Tarnished's debt. You would have them pledge you their service." |
| Kenneth | `at_fort` | he is back on his fort | 1 | `self`, `during` | "You are back in your fort. You cannot make anyone a knight yet: Limgrave has no true lord for you to serve, and you mean to find one." |
| Kenneth | `new_court` | he stands in the throne room | 3 | `self`, `during` | "You have found Limgrave the lord you were looking for, and you stand behind her seat in the storm castle." |
| Irina | `letter_taken` | the letter taken | 0 | `self`, `during` | "This Tarnished is carrying your letter to your father at the castle, and you wait by the road for word of him." |
| Edgar | `letter_read` | the letter given to him | 0 | `self`, `during` | "This Tarnished brought you your daughter's letter. You cannot go to her yet: your duty is to keep the castle's sword out of the hands of the misbegotten who have risen." |
| Edgar | `released` | the castle's beast dead | 1 | `self`, `during` | "The great misbegotten that held the castle is dead and the castle's sword is out of the misbegotten's reach, by this Tarnished's doing. You count yourself in their debt, and free at last to go to your daughter." |
| Edgar | `bereaved` | he stands by her body | 1 | `self`, `during` | "Your daughter is dead by the road where she waited for you. You have sworn to be revenged for her." |
| Hyetta | `following` | the first fruit given | 1 | `self`, `during` | "This Tarnished gave you the fruit you asked for. It lets you see a far light, and you are following that light across the lake country; you need more of the fruit to go on." |
| Hyetta | `told` | told what the fruit is | 1 | `self`, `since` | "This Tarnished has told you what the fruit is: human eyes. It sickened you. Then you took it as the reason you can follow the light, and as the price of becoming a maiden of the Fingers." |
| Hyetta | `another_fruit` | she is at Bellum Church | 1 | `self`, `during` | "The light has brought you to Bellum Church. The fruit you need here is of another kind, and only this Tarnished can bring it." |
| Hyetta | `at_the_door` | she waits beneath the capital | 3 | `self`, `during` | "You wait before a door far beneath the capital. Beyond it are the Three Fingers, whose flame you are to serve as maiden. Whoever goes in to them must first lay aside all they wear." |
| Hyetta | `maiden` | the flame taken | 3 | `self`, `since` | "This Tarnished has taken the flame from the Three Fingers, and you are maiden to its bearer. You have one last thing to say to this Tarnished, and then your part is done." |

Notes on these.

- **Rule 5 for Gostoc.** The dark room is a trap: it is in his prompt only `since('trading')`, when it has been
  sprung and survived. That he takes a share of the runes of those who die in the castle is a hidden deed of the
  same kind and is in no stage line; his profile keeps it or leaves it, the Engine's reading. His contempt for
  his lord opens at `lord_dead` and not before.
- **Rule 6 for Hyetta.** Whom she is to serve opens once, at `at_the_door`. Before it her lines say only "a far
  light" and "a maiden of the Fingers", which is all she knows. She does not know what the fruit is until the
  Tarnished tells her; no earlier line of hers, and no library line she holds, may say it.
- **The likeness between Irina and Hyetta** is in neither's lines: the wiki states it and treats what it means
  as unproven.
- **The new court.** Gostoc's and Kenneth's last lines name only the lord, who must be there; each leaves the
  other out, since neither needs the other.
- **Left without a line:** Irina dead; Edgar as the avenger met in Liurnia (hostile, and past talk); Kenneth
  still at his fort if the lord's road fails (`at_fort` goes on serving); Gostoc's lurking at fixed spots (a
  matter of where he stands, not of what he knows).
- **Owed from research:** what sets Hyetta's first appearance (Irina dead, or only spoken to: pages differ),
  and whether Gostoc's shop needs a word at the gate first. Neither changes a line above.
- **The flame of frenzy's own powers** are the subject kept back from B21 for the character whose road they are:
  Hyetta's. The library's lines on the Three Fingers and the flame are written as a batch of their own (B26) to
  open at her last two stages, and for those who hold them by their own ties.
- **Links by stage.** Edgar, `since('letter_read')`: the rising at the castle as fact (his file has it). Hyetta,
  `since('at_the_door')`: B26's lines as fact, by their own criteria.

Aliases as leads, all without a number: `gostoc.key_taken`, `gostoc.in_court`, `kenneth.fort_retaken`,
`kenneth.at_fort`, `kenneth.in_court`, `irina.letter_taken`, `edgar.letter_read`, `edgar.released`,
`edgar.at_body`, `hyetta.first_fruit`, `hyetta.told`, `hyetta.at_bellum`, `hyetta.at_door`, `hyetta.maiden`. The
castle's lord's own flag serves for `lord_dead`.

Second reading of §12 (2026-12-06), seven points taken. Gostoc's shop is "ready to trade" (whether it needs a word
at the gate first is unsure). Kenneth's `fort_retaken` opens when he is told, not when the knight falls. Edgar's
line no longer makes the castle's beast the rising's leader. Hyetta's fourth place stays true after the fruit is
given, and her last two lines say whose maiden she is: the flame's, then its bearer's. The three court lines
(Gostoc, Kenneth, and Nepheli's in §11) are `during`, not `since`: the research says the lord dies if her father is
killed and does not say whether his last fight counts. Owed from research before a stage follows them.

## 13. The academy's people: Sellen, Thops and Miriel (drafted 2026-12-06)

From the wiki check (`primer/wiki/C-academy-manor-north-hold.md`). Stages are proposals, aliases leads with no
number, rules as §1, §9 and the two second readings above. Her hunter is one of the six mid-game profiles still to
be drafted; his own lines wait for it.

| Persona | Proposed stage | What sets it | Level | Segment | Text |
|---|---|---|---|---|---|
| Sellen | `first_master` | told that the first master is found | 2 | `self`, `during` | "This Tarnished has found the first of your old masters, on the volcano. The second was sealed away in Caelid." |
| Sellen | `true_body` | she asks the Tarnished to come to her body | 2 | `self`, `during` | "The teacher this Tarnished knows in the Limgrave cellar is a sending of yours. Your body is chained to a cellar wall on the Weeping Peninsula, and cannot be freed. You want this Tarnished to carry your glintstone, which holds what you are, to a new body." |
| Sellen | `new_body` | the stone set in the puppet | 2 | `self`, `during` | "You live again in a new body, a puppet's, in a hidden cellar behind the royal manor of the lake country." |
| Sellen | `took_academy` | the Tarnished fought for her | 2 | `self`, `during` | "You have come back to the academy to take it. The hunter who came to stop you is dead, and you stand in its great library, where its queen sat." |
| Sellen | `ruined` | after it, she is changed | 3 | `self`, `since` | "Your reaching went wrong. You are no longer a woman but a mass of sorcerers' heads grown together, at the side of the library. You can still teach." |
| Thops | `key_given` | the second key given to him | 1 | `self`, `during` | "This Tarnished has given you a key to the academy of your own. You are going back to it, and to your studies." |

Notes on these.

- **Rule 6 for Sellen, twice.** That the teacher is a sending opens once, at `true_body`, which begins with her
  own telling in the Limgrave cellar and holds at the body too; her base stage and
  `first_master` say nothing of where her body is. That she means to take the academy opens once, at
  `took_academy`: the notes say it comes out only at the library's door, so no earlier line holds it.
- **Whose cellar the new body is in** is not in her line: the puppets are their maker's secret, and his profile is
  one of the six still to come. The line says what the Tarnished sees there.
- **`ruined` is level 3 by what it tells**, though no late gate bars it: it is the end of her road. Whether she is
  given a voice at all in that state is the Engine's call when the track lands; the line is here so that, if she
  is, the prompt does not describe a woman.
- **Left without a line:** the second master found (it may come before or after her body, and the guides disagree);
  the side entry from the witch's road (nothing moves); Sellen dead if the Tarnished fights for her hunter; Thops
  dead at his desk.
- **Miriel has no stages.** He does not move, and the notes hold no reaction of his to the capital's riddle or
  its answer, so none is written; the book may be given to him without a line changing. Owed from research: his
  own page, which no search returned.
- **Owed from research:** what opens `true_body` (the general's fall on one page; unnamed on another).
- **Links by stage.** Sellen, `since('true_body')`: nothing new. `since('first_master')`: the library's lines on
  the old masters, if a batch writes them, as fact.

Aliases as leads, all without a number: `sellen.first_master_told`, `sellen.at_body`, `sellen.in_puppet`,
`sellen.took_academy`, `sellen.changed`, `thops.key_given`.

Second reading of §13 (2026-12-06), four points taken. `first_master` keeps only what stays true once the second
master is sent for and found. `true_body` opens at her asking, in the Limgrave cellar, so her prompt holds what
she has just said. `new_body` no longer says she teaches there (that ends with the academy's queen's fall, which
may come first). Thops goes back to his studies: his discovery is known only from what he is found with.

Later (2026-12-11, sheet P16, the track as built). Three things the reading added. Her chained body can be found
and spoken to before she asks the Tarnished to come to it (her page, read again): before `true_body` it is not
her persona and not a meeting, which is for the binding of her rows. `true_body` is spoken in two places, so its
`road` and `where` name both. And Lore now advises that `ruined` is `mute`: the page gives the changed form no
word, and the owner's rule for the voiceless (§25) points the same way; the lines stay for the page.

## 14. The Manor's people: Rya, Diallos and Bernahl (drafted 2026-12-06)

From the wiki check (`primer/wiki/C-academy-manor-north-hold.md`, the Manor's road, rya, diallos;
`B-castle-headland-dead.md`, bernahl). Patches is in §5 and §9; the Manor's lady is one of the six mid-game
profiles still to be drafted. Stages are proposals, aliases leads with no number, rules as before.

| Persona | Proposed stage | What sets it | Level | Segment | Text |
|---|---|---|---|---|---|
| Rya | `invited` | the necklace returned | 1 | `self`, `during` | "This Tarnished got your necklace back, and you have given them an invitation to your mistress's house. You are going on ahead of them." |
| Rya | `on_plateau` | she waits on the plateau | 2 | `self`, `during` | "You wait on the Altus Plateau, ready to carry this Tarnished to the Volcano Manor if they will come." |
| Rya | `at_home` | the house joined | 2 | `self`, `during` | "You are at home in your room at the Volcano Manor, and this Tarnished is of the house now." |
| Rya | `hidden_way` | she is ready to hint at it | 2 | `self`, `during` | "You are ready to hint to this Tarnished that the house has a hidden way." |
| Rya | `true_shape` | she has shown what she is | 2 | `self`, `since` | "You have shown this Tarnished what you are: a serpent in a girl's shape, whose true name is Zorayas. Only your mistress and this Tarnished know it." |
| Rya | `asks_death` | the thing from the altar given to her | 2 | `self`, `during` | "This Tarnished brought you what lay on the temple's altar, and from it you have learnt how you were born. You cannot bear it, and you want this Tarnished to end your life." |
| Rya | `forgotten` | she wakes after the draught | 2 | `self`, `during` | "You drank what this Tarnished gave you, and slept. You have woken in the drawing room of a house that has emptied, and your mind is at rest." |
| Diallos | `found_her` | he stands by his servant's body | 1 | `self`, `during` | "You have found your servant dead, here in the lake country. Someone killed her, and you have sworn to make them answer for it." |
| Diallos | `learned` | back at the Hold | 1 | `self`, `during` | "You have learnt who killed your servant: the recusants. You are set on revenge." |
| Diallos | `joined` | he sits in the Manor | 2 | `self`, `during` | "You came after the house that killed your servant, and it has talked you round: you are of the Volcano Manor now, and sit in its drawing room." |
| Diallos | `jar_keeper` | he is in the jars' village | 2 | `self`, `during` | "You have left the Volcano Manor. You live in Jarburg now, among the living jars, and look after them." |
| Diallos | `dying` | the village raided | 2 | `self`, `during` | "Poachers have raided Jarburg. You stood against them for the jars, and you are dying of your wounds." |
| Bernahl | `at_manor` | the Tarnished has joined the house | 2 | `self`, `during` | "This Tarnished has joined the Volcano Manor and finds you there: you are one of its recusants, and no newcomer among them. You still trade in battle arts." |
| Bernahl | `hunt_offered` | two of the house's requests done | 2 | `self`, `during` | "You have a hunt of your own for this Tarnished: two Tarnished in the capital, to be taken together, you and they against the pair." |
| Bernahl | `hunt_done` | the hunt in the capital done | 2 | `self`, `during` | "You and this Tarnished have hunted two Tarnished in the capital, side by side." |
| Bernahl | `lord_fallen` | the Manor's lord fallen | 2 | `self`, `during` | "The lord of the Volcano Manor is dead by this Tarnished's hand. You hold no grudge for it: the house is finished, and you mean to carry on its war against the Erdtree alone." |

Notes on these.

- **Rule 6 for Rya, twice over.** Her shape and her name open once, at `true_shape`; before it she is the girl the
  Tarnished met, and the Manor is "your mistress's house" until the plateau, where the game names it. What the
  thing from the altar told her is not in her line even at `asks_death`: it says only that she has learnt how she
  was born, which is all she says of it.
- **Rule 6 for Bernahl; rule 5 for his end.** His place among the recusants opens once, at `at_manor`; the shack
  stage says nothing of the house (his tags keep no faction, for good). That he comes for the Tarnished in the
  dragons' city is in no line: it is a trap until it is sprung, and then he is past talk.
- **Diallos hides nothing**, so each line is what he says at that stage. `found_her` does not name the killers:
  the notes have him learn of the recusants only back at the Hold. Whether the third request's target is his kin
  is not told by the research (the same house name only), and is in no line.
- **`asks_death` and `dying`** are hard matter said plainly and briefly, as the game has it; neither line dwells.
- **Left without a line:** Rya killed, or spared and gone; Rya asleep (no talk); Diallos dead; Bernahl as the
  invader; the Manor's requests themselves (the lady's, with her profile).
- **Owed from research:** which request brings Rya's hint (one answer: the second); where she is found at the
  last choice; when exactly Diallos leaves the Manor (the second letter accepted, or the lord's fall).
- **Links by stage.** Bernahl, `since('at_manor')`: `lore.places.volcano_manor.house` and its parts as fact, by
  their own criteria (now a stranger's account in his file). Rya, `since('at_home')`: the same. Diallos,
  `since('joined')`: the house's line as fact; `since('jar_keeper')`: the jars' village lines as fact.

Aliases as leads, all without a number: `rya.invited`, `rya.on_plateau`, `rya.at_home`, `rya.hint_ready`,
`rya.true_shape`, `rya.asks_death`, `rya.forgotten`, `diallos.at_body`, `diallos.learned`, `diallos.joined`,
`diallos.in_jarburg`, `diallos.dying`, `bernahl.at_manor`, `bernahl.hunt_offered`, `bernahl.hunt_done`. The Manor's
lord's own flag serves for `lord_fallen`.

Second reading of §14 (2026-12-06), five points taken. Rya only hints at the hidden way: where it is was the
wiki's direction, not hers. Diallos's `learned` no longer glosses what the recusants are (the house's business,
before the plateau). Rya's waking line does not tell her there was a grief. Bernahl's hunt line holds before and
after his letter is handed over. "Your mistress" stands: her profile has the word.

## 15. The thief and the rot's road: Boggart, Gowry and Millicent (drafted 2026-12-06)

From the wiki check (`primer/wiki/C-academy-manor-north-hold.md`: boggart, gowry, millicent). Stages are
proposals, aliases leads with no number, rules as before.

| Persona | Proposed stage | What sets it | Level | Segment | Text |
|---|---|---|---|---|---|
| Boggart | `prawn_seller` | the necklace's business done | 1 | `self`, `during` | "The business of the necklace is settled, and you sell boiled shellfish from your shack to anyone who pays." |
| Boggart | `at_moat` | he has moved to the capital's moat | 2 | `self`, `during` | "You have set up in the capital's outer moat, and trade there. You knew a man in gaol whom you dread, the one called the Dung Eater, and you are ready to warn this Tarnished of him." |
| Gowry | `needle_mended` | the broken needle handed to him | 1 | `self`, `during` | "This Tarnished brought you the broken needle. You have told them the sealed town's secret in return, and the needle, mended, is for the sick girl in the church above the town." |
| Gowry | `girl_healed` | the girl has the mended needle | 1 | `self`, `during` | "The girl has the needle, and you are grateful to this Tarnished." |
| Gowry | `girl_healed` | the same, and ever after | 1 | `self`, `since` | "You call the girl one of your daughters: you found her as an infant in the rot's swamp, and say so freely." |
| Gowry | `back_trading` | the girl has gone north | 1 | `self`, `during` | "The girl is well enough to walk, and has gone north. You are back in your shack, and you teach sorcery to this Tarnished for a price." |
| Gowry | `back_trading` | the same | 1 | `self`, `during` | "The girl is more to you than a patient: you are as proud of her as a grower of his best plant, before it has come to what it can be, and you say so." |
| Gowry | `weeping` | the choice at the tree is open | 3 | `self`, `during` | "You weep in your shack. You found the girl and her four sisters as infants in the rot's swamp and raised them to bloom as Malenia once did; she is the likeliest. You want this Tarnished to join her sisters and kill her: you believe betrayal by one she trusts will make her bloom." |
| Gowry | `bereft` | the girl dead, by any road | 1 | `self`, `since` | "You weep in your shack. The girl you tended is dead." |
| Millicent | `healed` | the needle given to her | 1 | `self`, `during` | "This Tarnished brought you a needle that holds the rot in you in check. You can stand again, and you mean to leave the church." |
| Millicent | `at_the_shack` | she stands in the sage's place | 1 | `self`, `during` | "You have come to a shack in Caelid that you half know, though you cannot say from when, and nobody is there. You are going north." (reworded 2026-12-22: she does not know whose it is) |
| Millicent | `on_plateau` | she is met on the plateau | 2 | `self`, `during` | "You have come north as far as the Altus Plateau." |
| Millicent | `armed` | the made arm given to her | 2 | `self`, `since` | "This Tarnished brought you a made limb in place of the one you lack, and you can fight again." |
| Millicent | `windmill` | she is at the windmill village | 2 | `self`, `during` | "You are at the windmill village on the plateau's heights. The apostle in flayed skin who held it is dead." |
| Millicent | `snows` | she is met on the Mountaintops | 3 | `self`, `during` | "You have come as far as the Mountaintops of the Giants, and you are bound further north still: there is one there to whom you mean to give something back." |
| Millicent | `at_the_tree` | she waits in the tree's city | 3 | `self`, `during` | "You have reached the Haligtree, and wait in a prayer room in the city about its trunk." |
| Millicent | `after_sisters` | the Tarnished fought for her | 3 | `self`, `during` | "Your four sisters came to kill you, and this Tarnished stood with you against them. You mean to take the needle out yourself: you would rather end as yourself than live on as something the rot has changed." |

Notes on these.

- **Rule 6 and rule 5 for Gowry.** What he is to the girl, and what he wants done to her, open once, at `weeping`:
  it is the notes' own stage for it, and until then he is the kindly sage of his base stage. That he is one of the
  rot's own kindred is not in the line even then: the notes say it shows when he is struck down, not that he says
  it. His wish is a trap laid for her, not for the Tarnished, and by `weeping` he says it outright, so the line
  holds it.
- **Millicent hides nothing and knows less.** No line of hers says what the sage is or intends, nor names the one
  she goes north for: the notes say she works that out as she goes.
- **Rule 5 for Boggart.** His death is another's trap, and no line of his knows it is coming; `at_moat` holds only
  the warning he gives.
- **`after_sisters`** is hard matter said plainly and briefly, as the game has it.
- **Left without a line:** Boggart dying (a stage of its own all the same, so that `at_moat` closes when the man
  he fears is let out); Gowry away while the girl stands in his shack; Millicent dead, or
  fought against; what becomes of her needle afterwards (a thing of the Tarnished's road, and of the flame's).
- **Owed from research:** when Gowry first admits his part (the searches give the weeping stage; earlier hints
  were not checked); whether Millicent's stop at the windmill village is needed before the snows.
- **Links by stage.** Millicent, `since('on_plateau')` and after: the places she stands in, by their own criteria.
  Gowry, `since('weeping')`: `lore.powers.rot.scarlet_rot`'s deeper lines as fact (now rumour in his file, if held).

Aliases as leads, all without a number: `boggart.prawn_seller`, `boggart.at_moat`, `gowry.needle_in`,
`gowry.back`, `gowry.weeping`, `gowry.bereft`, `boggart.dying`, `millicent.healed`, `millicent.at_shack`,
`millicent.on_plateau`, `millicent.armed`,
`millicent.at_windmill`, `millicent.in_snows`, `millicent.at_tree`, `millicent.sisters_beaten`.

Second reading of §15 (2026-12-06), six points taken. Gowry's `weeping` is `during` and shorter, and names the one
the girls were raised to follow; a stage `bereft` follows her death by any road, and says no more than that she
is dead, because she may die early, before anything of his part has come out. His needle line holds after the
needle is handed back. Boggart's `at_moat` closes when the man he fears is let out. Millicent's needle "holds the
rot in check", and her made limb is not said to be an arm: the research does not say which.

Later (2026-12-11, his page and Boggart's read again ahead of the batch; second reading, batch 14). Gowry owns his
part by degrees, not all at `weeping` (wiki/C, his Later note), so two things are added: a stage `girl_healed`, set
when the girl has the mended needle and ended when she stands in his shack, where he thanks the Tarnished and calls
her one of his daughters, a foundling of the swamp (the daughter line stays for good); and a second segment at
`back_trading`, his pride in her as in something he is growing. Neither says what the sisters are for, what he wants
done to her, or what he is: `weeping` still opens those. His talk of Malenia after his last spell is bought gets no
stage (a purchase is too fine a thing to hang one on) and stays in `weeping`'s line; that she may outdo her sisters is
left out by choice. `needle_mended` stands: the page's summary says the town's secret is given on agreeing, but its
record of his talk, and the note's own page, have it given when the needle is brought. On the road where the Tarnished
fought against the girl his page has him found dead and another page has him alive: unsettled, owed to play, so no
stage and no line rest on it. Boggart's `prawn_seller` said "boiled prawn", two words that together are an item's
name: it says "boiled shellfish" now, as his profile does. Millicent's stop at the windmill village is needed before
the snows (wiki/C, her Later note): the owed point is settled. One more lead: `gowry.girl_healed`.

Later (2026-12-11, sheet P23, the track as built). Gowry's second segment at `back_trading` reads "before it has
come to what it can be" where the draft had "which has not yet come to": the lint's list of words that go stale
refused "not yet", the Engine session reworded it, and the sheet takes it. The table above holds the new wording.

## 16. The smith, the reader and the jars' child: Hewg, Enia, Jar Bairn; and Kalé (drafted 2026-12-06)

From the wiki check (`primer/wiki/C-academy-manor-north-hold.md`: hewg, enia;
`A-royal-house-and-first-road.md`: kale, jar_bairn). Stages are proposals, aliases leads with no number, rules as
before. Roderika's lines beside the smith are in §11.

| Persona | Proposed stage | What sets it | Level | Segment | Text |
|---|---|---|---|---|---|
| Hewg | `task_named` | the first great foe fallen | 1 | `self`, `since` | "You have a charge from Queen Marika: to forge a weapon that can kill a god. It is your life's aim." |
| Hewg | `task_named` | the same, until the capital is in ash | 1 | `self`, `during` | "This Tarnished has brought down a great foe, and you will smith for them as long as they pursue the end you work for." |
| Hewg | `unbound` | the great tree set alight | 3 | `self`, `during` | "The Erdtree burns, and the hall with it. You know you are no longer bound here, and what staying means. You have no wish for freedom: you mean to end your days at your forge." |
| Hewg | `forgetting` | the capital in ash | 3 | `self`, `since` | "The hall has changed, and you do not understand how, nor why a girl in the hall grieves. You no longer know who this Tarnished is. You suspect your memory is failing you. You go on smithing." |
| Enia | `second_rune` | two Great Runes held | 2 | `self`, `during` | "This Tarnished holds two Great Runes. As you read the Fingers, this Tarnished has earned the right to be Elden Lord, and should go to the Erdtree and seek the queen." |
| Enia | `refused` | the tree's thorns have turned the Tarnished away | 2 | `self`, `during` | "The Erdtree has refused this Tarnished. The Fingers are still: they consult the Greater Will, and as you read them no guidance will come again for a very long time." |
| Enia | `refused` | the same, if the burning is raised | 3 | `self`, `during` | "If this Tarnished speaks of burning the Erdtree's thorns, you are appalled: to you nothing is more forbidden, though you grant that what is forbidden need not be so for ever." |
| Enia | `refused` | the same, if the way is asked | 3 | `self`, `during` | "If this Tarnished asks how the thorns could be burnt, you know: only the flame of the giants' forge on the highest peak can do it, and that flame must be fed with a life, given by one to whom the flame has shown itself." |
| Enia | `waiting` | the great tree set alight | 3 | `self`, `during` | "The Erdtree burns. You are a reader of the Fingers, and you will stay where you are until their silence ends." |
| Jar Bairn | `asked` | he has looked at the Tarnished's hands | 1 | `self`, `during` | "You asked whether this Tarnished would be the one to tend the village's jars, and looked at their hands: too rough for it. You are still hoping for someone." |
| Jar Bairn | `keeper_come` | the young knight has come to the village | 2 | `self`, `during` | "The village has someone to tend it now, a young knight. You would have liked a big, strong one." |
| Jar Bairn | `raided` | the village attacked, the knight wounded | 2 | `self`, `during` | "Poachers attacked the village. The knight who tended it fought them, and lies badly hurt." |
| Jar Bairn | `after_raid` | the knight dead | 2 | `self`, `during` | "Poachers attacked the village. The knight who tended it fought them and died, and you sit by what is left of him." |
| Jar Bairn | `setting_out` | the great jar's innards given to him | 3 | `self`, `during` | "This Tarnished brought you what was left inside the great warrior jar, and you have taken it in. You are setting out to become a warrior jar yourself." |

Notes on these.

- **Hewg's charge** is the one thing he keeps back, and it opens at `task_named`, where the notes put it. That
  he is of the misbegotten, and chained, the first meeting shows (rule 4). At `forgetting` the line says only what
  he himself notices: he does not know what he has lost.
- **Enia hides nothing** and knows only what the Fingers give her: each line is her reading, said as a reading.
  After the capital is in ash she has no more to say: a stage of its own with no line, so that `waiting` closes.
  What she counsels about the burning itself was asked of the wiki and not returned: no line says it.
- **Jar Bairn's title for the village's keeper** is the game's own word and is not used: "the one to tend the
  village's jars". `setting_out` implies the great jar's end; it is level 3 because that end needs the giants'
  mountain. `lore.peoples.jars.living_jars#handed_on` is his from inside by his race already.
- **Kalé** has his one later stage in his file (the howl in the woods), and B26 gave him his people's fate by
  ties; nothing is added here.
- **Left without a line:** Hewg and Roderika's talk about her apprenticeship (hers, §11); Enia silent; Jar Bairn
  asleep before the great jar is met (his base stage's business) and gone after `setting_out`.
- **Owed from research:** what sets off the raid on the jars' village (the general's fall and the great jar's
  talk, or the hidden snowfield reached: pages differ); Hewg's last two stages rest on one search.

Aliases as leads, all without a number: `hewg.task_named`, `enia.second_rune`, `enia.refused`, `enia.silent`,
`jar_bairn.asked`, `jar_bairn.keeper_come`, `jar_bairn.raided`, `jar_bairn.after_raid`, `jar_bairn.setting_out`. The
world's own flags serve for the tree alight and the capital in ash.

Second reading of §16 (2026-12-06), six points taken. Hewg's charge stays for good, and his promise to this
Tarnished is a segment of its own that closes when his memory goes. His `unbound` no longer says he has been
warned (that comes through the Tarnished), and the girl is "in the hall", not beside him. Enia's `second_rune`
is plainer and further from her speech, and `refused` is level 2, as the library's own line on the still Fingers
is. Jar Bairn has a `raided` stage for the time the knight lies hurt, so that `keeper_come` closes at the attack.

Later (2026-12-11, Enia's and Hewg's pages read again ahead of the batch; second reading, batch 15). Enia's
counsel on the burning is returned (wiki/C, her Later note), and `refused` gains two segments for it, each said
only if the Tarnished raises the matter: her horror at it, and the way it could be done. They are level 3, as
Melina's own segment at the door is, and like hers they need a floor that is met at this stage, or they would be
missing just when she can be asked. Her talk of the Rune of Death there is left out. And she is not silent at
once when the capital is in ash: by the page she has one last word there, and only then no more. That stage,
`death_loosed`, has no `self` line and `chat` closed, as the Engine session judged for her silence: the game
speaks her last word itself, and the line for the player holds it (§20). Hewg's last two stages are confirmed
by a second read. Jar Bairn asks at the first meeting, as drafted (his page, read again; wiki/A's "First met"
line had it wrong): only after that first talk does the child sleep, until the great jar is met, a stage with
no line and `chat` closed; lead `jar_bairn.asleep`. One more lead: `enia.death_loosed` (the world's own flag for
the ash serves).

Later (2026-12-11, sheet P25, the track as built). Hewg's promise reads "as long as": §27.

## 17. The royal house's smith and the hunter: Iji and Yura (drafted 2026-12-06)

From the wiki check (`primer/wiki/A-royal-house-and-first-road.md`: iji, yura). Stages are proposals, aliases
leads with no number, rules as before. The lady is "your lady" in Iji's lines (rule 8), as in Blaidd's.

| Persona | Proposed stage | What sets it | Level | Segment | Text |
|---|---|---|---|---|---|
| Iji | `sent_by_wolf` | told that Blaidd sent the Tarnished | 1 | `self`, `since` | "The half-wolf Blaidd sent this Tarnished to you, and for his sake you have more to sell them." |
| Iji | `in_service` | the Tarnished serves his lady | 2 | `self`, `since` | "This Tarnished has entered your lady's service, and you no longer hide from them that you are her war counsellor, one of her three." |
| Iji | `wolf_gaoled` | he has shut Blaidd in the gaol | 3 | `self`, `during` | "You have shut the half-wolf Blaidd in a gaol: you fear what he is." |
| Iji | `wolf_freed` | told that the Tarnished let Blaidd out | 3 | `self`, `during` | "This Tarnished has told you that they let Blaidd out of the gaol. You are shaken: you count the gaoling a bad mistake of your own, and you mean to go after him and hope to be forgiven." |
| Iji | `told_of_death` | told that Blaidd is dead | 3 | `self`, `during` | "This Tarnished has brought you word that Blaidd is dead." |
| Yura | `dragon_dead` | the lake's dragon killed, while he is still under the overpass | 1 | `self`, `during` | "The dragon of the lake is dead by this Tarnished's hand, and you respect them for it. You are ready to tell them of a church of dragon communion." |
| Yura | `after_gully` | the invader has come by the river | 1 | `self`, `during` | "A Bloody Finger set on this Tarnished in the river gully. Hunting their kind is your business." |
| Yura | `at_gate` | the fight at the academy's gate won | 1 | `self`, `during` | "This Tarnished came into your fight at the academy's gate and helped you bring down one of the Bloody Fingers you hunt. You owe them thanks." |
| Yura | `at_gate` | the same | 1 | `self`, `during` | "Among those you hunt there is one you have followed above all, and for a long time: a knight who keeps her pride even now that the blood has her." |
| Yura | `dying` | he lies in the church on the plateau | 2 | `self`, `during` | "You lie dying in a church on the Altus Plateau. The one you tracked so long was more than your match, and you mean this Tarnished to have your sword." |
| Yura's body | `taken` | the body stands on the Mountaintops | 3 | `self`, `during` | "You are not the hunter whose body this is: he died, and gave it up to you. Your name is Shabriri. You urge this Tarnished to seek the Three Fingers beneath the capital, take the flame of frenzy from them, and be its lord." |

Notes on these.

- **Rule 6 for Iji.** His place as his lady's war counsellor opens once, at `in_service`; before it he is the
  smith by the road, and `sent_by_wolf` says nothing of whom the two serve. What exactly he fears in Blaidd is
  Blaidd's own secret (§4, §9): Iji's line says only that he fears it, not for whom. The two gaol stages are
  level 3, as Blaidd's own `imprisoned` is, and `wolf_freed` opens when Iji is told, not when it happens.
- **Rule 5 for Iji's end and Yura's.** Iji does not know what comes for him after the news; `told_of_death` holds
  the news and nothing else. Yura's `dying` does not say who cut him down or that she is near: the research did
  not return what he says of her, and her coming is a trap sprung on the Tarnished. That he is dying there
  rests on one page and on comments. `dragon_dead` closes when he leaves the overpass: the talk is lost then.
- **The voice in Yura's body is another speaker.** `taken` is written in case the Engine's track keeps one file
  for the body; a file of its own for the voice would be the cleaner way, and is the Engine's call. Either way
  this is the one line in the library and the tracks that gives the flame's voice a name, and it opens only at
  its stage (B26 holds the name back everywhere else). That the flame would spare someone is not in the line:
  the searches did not return it.
- **Left without a line:** Iji dead at his anvil; Yura dead; the body gone once the flame is taken.
- **Second reading (2026-12-06).** Six lines passed as drafted. Changed: `in_service` reworded (it read as a
  deeper nature hidden); `wolf_gaoled` lost "by the road" (not held) and "for your lady's sake" (it gave the
  direction of the fear, half of Blaidd's secret); `wolf_freed` waits for the telling and lost a phrase too
  near the research's; `dragon_dead` closes with the overpass. The reader agrees the voice wants a file of its
  own: in one file Yura's base profile would sit in the same prompt as the voice's denial of him.
- **Owed from research:** Iji's first words to a stranger; whether he dies if the news is never brought; whether
  the voice appears when Yura's road was never begun.
- **Links by stage.** Iji, `since('in_service')`: the royal house's lines as fact (his file holds them already as
  his own house's); `lore.peoples.giants.trolls#lord` is his from inside already. Yura, base stage on:
  `lore.peoples.invaders.bloody_fingers` as fact (his trade). The voice, `during('taken')`:
  `lore.powers.frenzy.three_fingers` and `yellow_madness#teaching` as fact.

Later (2026-12-11, Yura's page read again ahead of the batch; second reading, batch 16). What he says of the one
he hunts is returned (wiki/A, his Later note): at the gate he speaks of one he has followed above all, a knight,
and `at_gate` gains a segment for it, `during`, so that it cannot stand in the prompt of the voice that later
has his body; `dying` carries the tie itself ("the one you tracked so long", where it said "the one you
hunted"). Neither names her, says where she is, or that she will come. His last words in the church are to her,
not to the Tarnished, and are in no line. Blaidd's last scene, by his page, follows the fall of the star-beast
at the end of the rot's lake: a third reading beside the shadow's fall and the pledge, owed to play.

Aliases as leads, all without a number: `iji.sent_by_wolf`, `iji.in_service`, `iji.wolf_gaoled`, `iji.wolf_freed`,
`iji.told_of_death`, `yura.dragon_dead`, `yura.after_gully`, `yura.at_gate`, `yura.dying`, `yura.body_taken`.

**Later (2026-12-24, sheet B67):** `wolf_freed` is gone from Iji's track. No source tells of a talk on the release, and
the shock, the mistake owned and the hope to be forgiven belong to `told_of_death`, which holds them now.

## 18. The witch and the guide: Ranni and Melina (drafted 2026-12-06)

From the wiki check (`primer/wiki/A-royal-house-and-first-road.md`: ranni, melina). Stages are proposals, aliases
leads with no number, rules as before. These two hold more back than anyone on the roster, so rule 6 leads: each
hidden thing opens once, at the stage where the game opens it, and nothing here says what the research did not
return (what the treasure is for, the guide's parentage, the words she passes on at the churches).

| Persona | Proposed stage | What sets it | Level | Segment | Text |
|---|---|---|---|---|---|
| Ranni | `in_tower` | met at the top of her tower | 2 | `self`, `since` | "You have received this Tarnished in your tower under your own name, Ranni." |
| Ranni | `in_tower` | the same, and the bell was taken from her at the church | 2 | `self`, `since` | "The witch who gave this Tarnished a bell at the ruined church was you." |
| Ranni | `sent_away` | the Tarnished came on another's errand | 2 | `self`, `during` | "This Tarnished came to your tower on another's errand, and you have sent them away." |
| Ranni | `sent_away` | the same, and ever after | 3 | `self`, `since` | "This Tarnished came to you seeking death's brand. You owned your part in the Night of the Black Knives, and you told them the brand lies on the body you cast off, not on you." |
| Ranni | `in_service` | she has taken the Tarnished into her service | 2 | `self`, `since` | "You have taken this Tarnished into your service, beside your three: Blaidd the half-wolf, Iji the smith and Seluvis the preceptor." |
| Ranni | `in_service` | the same, until the blade is brought | 2 | `self`, `during` | "This Tarnished's task is to find the treasure of a hidden city under the earth. You have not said what it is for." |
| Ranni | `star_fallen` | in her service, the general dead, the blade not yet brought | 2 | `self`, `during` | "The general in the east has fallen and a star with him, and the way into the hidden city lies open. You wait in your tower for the treasure." |
| Ranni | `body_seen` | the Tarnished has climbed the tower over the lake | 3 | `self`, `since` | "You gave this Tarnished the means to climb the tower over the lake. Your first body lies dead at its top, and bore death's brand." |
| Ranni | `doll` | the doll found by the second river, until the pledge | 3 | `self`, `during` | "You travel with this Tarnished in the shape of a small doll." |
| Ranni | `doll` | the same, until the shadow falls | 3 | `self`, `during` | "A shadow waits further along the river under the earth, and you want this Tarnished to destroy it." |
| Ranni | `past_told` | the doll spoken to at the eternal city's grace | 3 | `self`, `since` | "You have told this Tarnished your past. Two Fingers of your own marked you out as one who might take the queen's place and be god of the next age, and you would not be theirs. To be free of them you killed the body you were born in, with a piece of the Rune of Death, which you had stolen, and left it behind. You and the Fingers have been enemies ever since." |
| Ranni | `past_told` | the same | 3 | `self`, `since` | "The shadows are the Fingers' creatures." |
| Ranni | `wolf_told` | the doll spoken to again at the next grace, by the waterfall | 3 | `self`, `since` | "Blaidd was made for you by the Fingers, to serve as they meant; they failed in him, for he has been yours." |
| Ranni | `shadow_dead` | the shadow has fallen | 3 | `self`, `since` | "This Tarnished destroyed the shadow that waited under the earth." |
| Ranni | `pledged` | the ring put on her finger | 3 | `self`, `since` | "This Tarnished came to you on the moonlit height and put the ring on your finger. You have taken them as your consort, and promised that the two of you will meet again." |
| Ranni | `drugged` | the draught given to her | 3 | `self`, `during` | "This Tarnished gave you a draught that was meant for you. You woke grieved and angry, and you have ordered them out of your tower." |
| Melina | `accord` | the bargain taken | 0 | `self`, `since` | "This Tarnished has agreed to your bargain: you make strength of their runes, as a maiden would, and they are to bring you to the Erdtree. You gave them the whistle that calls the horned steed." |
| Melina | `hold_shown` | she has brought them to the Hold | 1 | `self`, `since` | "You have brought this Tarnished to the Roundtable Hold." |
| Melina | `plateau_told` | she has spoken at a grace on the plateau | 2 | `self`, `since` | "You have told this Tarnished something of yourself: it was your mother, long ago and within the Erdtree, who set you your task, and that task is all that keeps you in the world, for you were burnt and have no body of your own. You do not say who she was." |
| Melina | `parted` | the capital reached, her leave taken | 2 | `self`, `during` | "In the capital you have taken your leave of this Tarnished's company. They keep the steed and what you do with their runes, but you no longer travel at their side." |
| Melina | `parted` | from the parting until the flame is taken or the forge reached | 2 | `self` | "If this Tarnished speaks of seeking the flame of frenzy beneath the capital, you ask them to leave it be: to you it is ruin without limit, which spares neither the living nor their minds." |
| Melina | `door_refused` | the king fallen and the door tried | 2 | `self`, `during` | "The Erdtree has refused this Tarnished at its door. You have come back to them, and given them the token that works the second great lift." |
| Melina | `door_refused` | the same | 3 | `self`, `during` | "You have asked this Tarnished to bring you to the fire the giants kept, in the high mountains beyond the capital: you mean the Erdtree to burn." |
| Melina | `own_choice` | the voice in the mountains heard, then her talk at a grace | 3 | `self`, `during` | "You have told this Tarnished that what the giants' fire needs you will provide; and that, whoever first set you on this road, you walk it now because you choose to, for the world it leads to." |
| Melina | `at_forge` | at the forge, the flame of frenzy not taken | 3 | `self`, `during` | "At the giants' forge you mean to ask this Tarnished to take on themselves the wrong of burning the Erdtree, and to give yourself to the fire so that it catches." |
| Melina | `forsaken` | the flame of frenzy taken before the forge | 3 | `self`, `during` | "This Tarnished has taken the flame of frenzy into themselves. You are leaving them, and you have sworn to bring them their death, as that flame's lord." |

Notes on these.

- **Rule 6 for Ranni.** Her name opens at `in_tower`, never at the church (her base stage calls her only a
  witch with a gift), and the church is owned to only if the bell was taken there: missing her harms nothing, and
  the hour is disputed, so the line names neither. Her first body opens at `body_seen` (on Rogier's road
  earlier, at `sent_away`, with her part in the night: §19); how she killed it, and what was plotted that night,
  are not in any line: the searches confirmed the body and the mark and no more. The line does not say she knows
  of the climb: it was out of her sight. What the treasure is for is in no line either; the task's line says in
  so many words that she has not said.
- **Rule 5 for Ranni.** The draught is a trap for her: nothing of it is in her file before `drugged`, and the
  line does not name its maker (she could know him only by inference). Blaidd's turning and Iji's gaol are their
  own files' matter (§9, §17); her lines do not look ahead to them. The first `sent_away` line does not name the
  errand; the second holds what she herself says of it there (§19), in the name Rogier's lines use (§10).
- **Rule 6 for Melina.** That she gives herself opens at `at_forge` and nowhere before (but see the Later note below:
  where the voice in the mountains was heard, she says this much, veiled, at `own_choice`). The burning opens with the
  token, in a level-3 segment of `door_refused` (§19: the pages hold that she asks it there). It is level 2, as the
  library's line on the barred tree and Enia's `refused` are. The four units B26 keeps from her stay kept back at
  every stage; `forsaken` holds what she needs of the flame by itself.
- **`since` and `during`.** Her name, the service, the body, the shadow's fall and the pledge are facts that stay
  true. The task ends when the blade is handed over, and `star_fallen` with it; the doll's line ends at the
  pledge and the shadow's at its fall; `drugged` ends at absolution; `parted` ends at `door_refused`, which ends
  at the forge.
- **Left without a line:** Ranni gone from the church once the bell is given (or never taken); away from her
  tower while the festival runs; gone alone once the blade is hers; shielding her mother in the academy's fight;
  the ending she is called to. Melina at the churches (see below); called as a helper against the capital's king;
  burnt at the forge; gone after `forsaken`; the last scene of that ending.
- **Owed from research:** what Melina says at the three churches, and whose words they are; whether she names
  the forge with the token; the exact rule of her first coming; whether the needle changes anything for her (so
  `forsaken` does not say she leaves for good); what Ranni says to a Tarnished sent by Rogier; whether the
  shadow's fall or the pledge sets off Blaidd's turning (§9 has the same doubt).
- **Second reading (2026-12-06).** Three lines passed as drafted; no line broke rule 5 or 6. Changed: the church
  split from `in_tower` and made conditional; the task split from the service as `during`; `star_fallen` asks for
  the service; `body_seen` lost her knowing of the climb and a phrase two words from an item's name; the doll's
  line split from the shadow's, and the shadow is no longer said to wait for her (not held); `drugged` lost its
  maker. Melina's lines lost three phrases that are her own in the game (her word for the bargain, her phrase for
  what she does with runes, twice, and the word the game uses for her at the forge); `at_forge` says what she
  means to ask, not that she asks; `door_refused` went from level 3 to 2; `forsaken` names whose death she swears.
- **Links by stage.** Ranni, `since('in_service')`: `lore.places.underground.rivers#city` as fact (she sends
  them there; it stays rumour to her three until their own stages). `since('star_fallen')`:
  `lore.figures.redmane.radahn#fate` as fact (it opens with the news in any case).
  Melina: none; the library's lines on the Erdtree and the capital are hers by her calling already.

Later (2026-12-11, Ranni's page read again ahead of the batch; second reading, batch 17). Three things the
searches had not returned (wiki/A, her Later note). **Her sleep:** between her warning, once the Tarnished has
spoken with those who serve her, and the bringing of the blade, she sleeps and cannot be spoken to: a stage
`asleep` with no `self` line and `chat` closed; `star_fallen`'s line stays as her state and is not spoken from.
Whether she gives the warning to one who entered her service after the general's fall is owed. **Her past:**
as the doll, at the eternal city's grace, she tells why she killed her own body, and that is a stage
`past_told` with two segments; the line is level 3 as `doll` and `body_seen` are, and is not tied to the body on
the tower, which may still be unclimbed. It keeps away from her three verbs in her order, and from the game's
word for those chosen. **Blaidd:** one grace later she says what he was made for, and that is a segment of its
own, set on that second talk (`wolf_told`), so that she never tells it a talk early; it does not call him a
shadow, which no line of anyone's does (§4, §9, §21). More leads: `ranni.asleep`, `ranni.past_told`,
`ranni.wolf_told`.

Later (2026-12-23, O242, proposal 0016). The stage `doll` opens on her first answer, `flag('ranni.doll_answered')`,
and no longer on the doll's finding: until the Tarnished has tried several times she keeps silent, and the first
answer can come at any of three graces under the earth. `past_told` and `wolf_told` prove it (`proved_by`), and it
proves `doll_found`. From that answer she can be talked to anywhere, until the shadow falls, and again after the
ring. Her place follows: `at` is `here` and `where` is the doll, at `doll`, `past_told` and `pledged` (§26, P26
before). Melina's `door_refused` and `at_forge` take `here` and "beside this Tarnished, at grace" as well, and her
greetings from `accord` on suit a Tarnished who only walks by.

Later (2026-12-24, O244). The doll's finding has a number by now, 400394, and her first answer has none. Asked
whether she may talk from the moment she is found until that number turns up, the owner said no: "I would wait for
her first miniature dialogue to finish (the one where the player has to interact with the doll 3 times before the
doll begins dialogue)." So the stage `doll` stays on `ranni.doll_answered` alone and opens once that dialogue is
over. Until the step can be read she is silent in the game, but for the time after the ring.

Later (2026-12-24, KN16). Ranni's stage `asleep` now stands after `star_fallen`. Her sleep still wins over the
fallen star while it lasts, by the order of the file, and `star_fallen` no longer asks "not asleep", which has no
number and kept the stage shut in the game. `drugged` sets her awake again. A line that asks `since('star_fallen')`
could now open while she sleeps before the star has fallen; no talk reaches her then, and the tie on the stilled
stars asks `knows()` as well.

Later (2026-12-23, K542). A stage whose next step has no number asks `passed()`, so that the character keeps the
last step seen and doesn't fall back to the first (sheet B59). Melina's `parted` asks for the accord and for the
capital stood in, `reached('leyndell')`; her `forsaken` and `burnt` are each made of two flags.

Later (2026-12-11, Melina's page read again ahead of the batch; second reading, batch 18). Four things the
searches had not returned (wiki/A, her Later note). **On the plateau** she tells who set her task and what she
is: a stage `plateau_told`, keyed on that talk and on nothing else (a player may rest in the capital first), and
the line says in so many words that she does not name her mother, so that no model supplies a name. **Her
pleas** against the flame of frenzy: one segment, said only if the Tarnished raises it, holding from `parted`
until the flame is taken or the forge reached; level 2, since that road can be walked before the capital's king
falls. **Her own choice:** where the voice in the mountains has been heard she says, veiled, that she will
provide what the fire needs, and that she goes on by her own will: a stage `own_choice`, never reached by one
who did not hear the voice. **The echoes** stay out of every line, now with the reason: the words she passes on
are the queen's, game text that we never carry, and a line saying she passes them on would invite a model to
make them up. The three new lines keep clear of her own sentences, which the first drafts followed too nearly.
More leads: `melina.plateau_told`, `melina.own_choice`.

Later (2026-12-11, the 80-word cap). The table above is replaced by §26 for both characters: the same matter, with
the state in each stage's road and the `self` lines kept under the cap, one new stage (`ranni.gone_ahead`, on the
lead `ranni.blade_given`), her five ties by stage and her name's line. The notes above stand.

Aliases as leads, all without a number: `ranni.bell_given`, `ranni.met_in_tower`, `ranni.sent_away`,
`ranni.in_service`, `ranni.blade_given`, `ranni.body_seen`, `ranni.doll_found`, `ranni.shadow_dead`,
`ranni.pledged`, `ranni.drugged`, `ranni.absolved`, `melina.accord`, `melina.hold_shown`, `melina.parted`,
`melina.token_given`, `melina.at_forge`, `melina.forsaken`.

## 19. The owed points, settled by page (2026-12-06)

The "Owed from research" lines of §12 to §18 were put to the wiki's pages themselves (`primer/wiki/F-owed-points.md`,
twenty points). What that changes here, by character; a point not listed changed nothing.

**Lines changed or added** (each read again by the second reader, who held all four to the research and moved
Melina's further from her own words, made Ranni own her part, not merely not deny it, and made Hewg's girl "a girl"):

- **Melina, `door_refused`** gains a second segment at level 3: with the token she asks to be taken to the
  giants' flame so that she can set the Erdtree alight (F3). So the burning opens here, and what `at_forge` alone
  opens is that she gives herself. §18's note on rule 6 is corrected by this. A second talk there touches whose
  purpose it first was; no line is written from it (her parentage stays in no line).
- **Ranni, `sent_away`** gains a `since` segment at level 3: sent by Rogier, the Tarnished hears from her own
  mouth that she had a part in the night, and where the mark lies (F5). So on that road her first body opens
  here, before `body_seen`; §18's note that the errand's matter is Rogier's alone is corrected by this.
- **Yura, `dying`** gains what he knows of his defeat (F9): the one he hunted proved the stronger. It still does
  not say she is near.
- **Hewg, `forgetting`** gains that he no longer knows the Tarnished (F18). For the Engine session: this stage
  forgets, so what his memory holds of the player must not be told to him as his own from then on.

**What sets a stage, now firmer** (no line changes):

- Hyetta first appears once Irina has been spoken to as far as the letter; the castle and the letter's delivery
  play no part (F10).
- Gostoc's shop opens three ways: the key taken, his lord fallen, or he is caught following the Tarnished. The
  `trading` line belongs to the first only; the other two need no line (F11).
- Sellen's `true_body` opens with the general's fall (F12).
- Rya's `hidden_way` follows the second request; her last choice is made in her room in the Manor's depths (F13).
- Diallos leaves the Manor at the second letter or at its lord's fall, whichever comes first, and reaches the
  jars' village only once the jars' child has spoken of poachers (F14).
- Gowry hints early and asks outright only once Millicent has been spoken to at the tree; what he is himself he
  never owns to (F15). His `weeping` stage stands.
- Millicent's stop at the windmill village is treated as needed before the snows (F16).
- The raid on the jars' village needs the general's fall, the great jar's talk in the arena, and Diallos settled
  there; the hidden snowfield plays no part (F17).
- Hewg's forgetting follows the crumbling city's end, which is the capital in ash (F18).
- Kenneth's return to his fort is not tied to the castle's lord; Nepheli needs nothing from him to take the
  seat, though one page says otherwise (F19).
- The voice in Yura's body stands at the ruins on the Mountaintops whatever became of Yura's road (F8): one more
  reason for a file of its own.
- Iji, to a stranger, is a smith who once served the royal house, and warns them off the manor; he owns to his
  office only once the Tarnished serves his lady (F7). `in_service` stands as written.
- Blaidd's turning is tied by his own page to the fall of the thing in the rot's lake, not to the ring (F6).

**Still owed** (the pages do not settle them; alpha play will): how many graces bring Melina's first coming;
whether the needle changes anything for her; whether Iji lives if never told; whether Gostoc needs a first word
at the gate; whether the second old master must be found before Sellen's body.

## 20. The lines for the player (O213, 2026-12-06)

O213: each quest stage gets a second short line, written for the player, for the journey's chains (O212). The stage's
`self` line is written to the character, for its prompt, and may hold what it has not told the Tarnished; it is never
shown. The line here is what the page shows when a step is opened. Each chain below is one person's, in the order of
its stages, so that it reads as a sequence.

The rules these lines keep:

1. **As seen.** Third person, past tense, one sentence: only what the game showed or told the player at that step.
   The character is "he", "she" or "it" (the chain bears its name); the player is "the Tarnished".
2. **Nothing the character kept back.** What a `self` line holds unsaid (a reason, a purpose, a name, a counsel)
   stays in the prompt. Nothing learnt only at a later step, and nothing of another's road (SP2).
3. **True on every path.** A line assumes only that the player met the character while the stage was the one shown.
   What only some players would have seen at that stage (a helper called or not, an answer given one way) is left
   out, or the stage is said to open on it.
4. **Our own words**, as everywhere: no game text, no item names. A map name appears only where the player stands
   in that place at the step (O191); held-back names stay descriptions unless the step itself gives the name.
5. **A stage with nothing of its own to show has no line and is no step** (Varré's three flag stages before the
   church of roses). That is a proposal for the Engine session, whose chains they are.
6. **A stage with no `self` line may still have a line here**: the character no longer talks, but is seen (Blaidd
   at the tower door). Base stages have one too: the first meeting.
7. **Stages in brackets** are ones the track does not have yet (§9 and later name them "no stage yet"), or an end
   the road itself shows (found dead, an invader). Whether an end is a stage or the chain's own "death, if seen"
   step is the Engine's; the line serves either.
   *(2026-12-24: an end is a last stage, `dead`, whose line is written when the body is seen: Rya, Diallos and the
   Dung Eater by B89, D, Thops and Seluvis by B90. The other ends in brackets are still held.)*
8. **Titles.** Each line has a title of two to four words, should the page want one for the step; a title holds no
   more than its line. They are titles within a chain: "The end" and "The festival" recur across chains.
9. Each line was read by a second reader against its `self` line, under a brief of its own (as seen; no spoiler
   beyond the step; true on every path; our own words; fact).

### Boc

| Stage | Title | The line for the player |
|---|---|---|
| `hiding` | By the road | He was found by the road in the shape of a small tree, and said he had been robbed of his sewing things and driven out by his own kind. |
| `collapsed` | At the sea cave | He lay beaten at the mouth of the sea cave, where he had gone back for his things. |
| `attendant` | The seamster | Given back his sewing things, he took service with the Tarnished as a seamster, and was found afterwards beside the places where they rest. |
| (the golden needle) | The golden needle | Given a golden needle, he could alter the dress of demigods, and afterwards called himself ugly and spoke of a queen said to make people anew. |
| (told he is beautiful) | As he is | Told that he was beautiful as he was, he put away the thought of being made anew, and served on. |
| (reborn) | Made anew | Given the means, he had himself made anew, and sat afterwards at the academy queen's side in a new shape, giving no answer. |

### Alexander

| Stage | Title | The line for the player |
|---|---|---|
| `stuck` | Stuck fast | He was wedged fast in a hole in the ground, and called for someone strong to knock him free. |
| `tunnel` | The road east | He waited behind a tunnel on the edge of the rotted east, and spoke of the festival to come. |
| `festival` | The festival | He stood among the fighters in the castle in the east, come to fight the greatest of the generals. |
| `after_festival` | The dunes | After the general fell, he stayed on the dunes to gather up what the dead had left, and said it made him stronger. |
| (stuck again) | Stuck again | He was stuck fast in a hole again, in the lake country, and asked to be oiled and then struck free. |
| (the mountain's heat) | In the fire | He sat in molten rock on the mountain, to harden himself against cracking in battle. |
| (the last duel) | The duel | In the falling city he asked the Tarnished, as one warrior of another, for a duel. |
| (his end) | The end | Beaten in the duel he had asked for, he broke, and left behind what he had carried within him. |

### Blaidd

| Stage | Title | The line for the player |
|---|---|---|
| `mistwood` | The howl in the wood | He leapt down from the ruin where he had been howling, and said he was hunting a man. |
| `after_darriwil` | The debt | The man he hunted was dead in one of the old stone gaols, and he thanked the Tarnished and paid what he owed. |
| `sworn` | His lady's blade | In his lady's tower he stood as her sworn blade, and greeted the Tarnished as one more in her service. |
| `searching` | Under the earth | He waited by the river under the earth, having found no way into the hidden city his lady had sent him to seek. |
| `awaiting_festival` | The festival | He stood among the fighters at the general's castle in the east, waiting to see the general brought down. |
| `after_star` | The way open | After the general fell and a star with him, he said the way to the hidden city lay open and that he was going there. |
| `imprisoned` | In the gaol | He was shut in an old stone gaol, put there, he said, by the smith who served beside him, and asked to be let out. |
| `mad` | At the tower door | He stood at the door of his lady's tower speaking to himself, and then turned on the Tarnished. |

### Patches

| Stage | Title | The line for the player |
|---|---|---|
| `cave` | The cave's master | He came at the Tarnished as the master of a thieves' cave, and begged off when the fight went against him. |
| `lake` | The isle | He was found keeping shop on an isle in the shallows of the lake country. |
| `cliff_kick` | The cliff | He drew the Tarnished to a cliff's edge on the mountain with a trail of shining stones, kicked them off it, and called down a warning to keep away from the manor. |
| `manor_reunion` | The manor's guest | He was found in the hall of the Volcano Manor as its guest, after the Tarnished had joined the house. |
| `manor_gift` | A contract passed on | He passed on to the Tarnished a contract that had been sent to him. |
| `wounded` | The errand | He lay hurt in a castle on the plateau, and asked the Tarnished to carry something of his to the lady of the manor. |
| `last_shop` | Home again | Back in his first cave, he came at the Tarnished as its master once more, knew them, and went back to keeping shop. |

### Varré

| Stage | Title | The line for the player |
|---|---|---|
| `first_step` | The first step | He met the Tarnished at their first steps in the land, told them they had no maiden to guide them, and pointed them to the castle on the cliffs. |
| `rose_church` | The church of roses | Outside a church on an island in the lake, he asked what the Tarnished had made of the Two Fingers and, hearing doubt, owned that he sought knights for a lord of blood. |
| `trials` | The first proof | He gave the Tarnished the means to enter others' worlds as an invader, and asked them to do it three times. |
| `last_trial` | The white cloth | He gave the Tarnished a white cloth to be stained with a maiden's blood. |
| (knighted) | The knighting | He took the stained cloth, anointed the Tarnished a knight of his lord, and gave them the token that carries its bearer to that lord's court. |
| `maze_fight` | On his lord's ground | The Tarnished entered his world on his lord's own ground, and he fought them there. |
| `maze_beaten` | The end | Beaten, he lay dying close by, on his lord's own ground. |

### Rogier

| Stage | Title | The line for the player |
|---|---|---|
| `in_the_chapel` | The chapel | He kept to the chapel of the storm castle, a sorcerer who said he was looking for something there, and traded with the Tarnished. |
| `hold` | The balcony | After the castle's lord fell he sat crippled on a balcony of the Roundtable Hold, his fighting done. |
| `mark_sought` | The buried face | He told the Tarnished that the great face under the castle was a relic of the plot that killed Godwyn, and asked them to find the mark the knives had left. |
| `named` | The name | Shown the mark, he named the witch of the lake country's royal house as the one behind the Night of the Black Knives. |
| `sleeping` | The sleep | He said a sleep was coming over him that he did not expect to wake from, and thanked the Tarnished for what they had done. |

### D

| Stage | Title | The line for the player |
|---|---|---|
| `by_the_village` | The hunter's warning | He stood on the road by a ruined village in Limgrave, a hunter of the dead, and warned the Tarnished off what haunted it. |
| `hold` | The far sanctum | Shown Deathroot, he pointed the Tarnished the way to the one who takes it, at a far sanctum. |
| (dead) | Killed in the Hold | After the Tarnished brought him a worn dagger, he was found killed in a room of the Hold. |

### Fia

| Stage | Title | The line for the player |
|---|---|---|
| `at_the_hold` | Her chamber | She kept a chamber of the Roundtable Hold, and offered the Tarnished a moment in her arms. |
| `clue` | The map | She gave the Tarnished a map to where a mark of the black knives lay, having heard that it was sought. |
| `dagger_given` | The dagger | She gave the Tarnished a worn dagger, and asked that it be returned to its owner. |
| `farewell` | The farewell | She stood over the hunter of the dead, killed in the Hold with that dagger, owned the deed, and left the Hold for good. |
| `at_the_roots` | At the roots | She had come down to the roots where the dead prince lay, meaning to lie beside him, and asked the Tarnished for death's brand. |
| (asleep) | The long sleep | Given the brand, she lay down beside the dead prince and slept. |

### Roderika

| Stage | Title | The line for the player |
|---|---|---|
| `in_the_shack` | The shack | She sat alone in a shack on the storm hill, her companions gone ahead to the castle, and had not the heart to follow them. |
| `hold_idle` | By the fire | She had come to the Roundtable Hold and sat by its fire, unsure what she was for. |
| `tuner` | A trade found | She learnt from the Hold's smith to strengthen the ashes that call spirits, and took it up as her trade. |
| `tree_burning` | The burning | With the Erdtree alight and the Hold burning, she asked the Tarnished to persuade the smith to leave. |
| `failing_hold` | The failing Hold | In the failing Hold she said the smith was forgetting things, and that she would stay with him. |

### Nepheli

| Stage | Title | The line for the player |
|---|---|---|
| `in_the_castle` | In the castle | She was met in the storm castle, a warrior come to bring down its lord, and offered to fight beside the Tarnished. |
| `hold_after_castle` | Back at the Hold | With the castle's lord dead she was back in the Roundtable Hold. |
| `village` | Below the village | She stood under the bridge to a village in the south-west of Liurnia that had been put to the sword, and was shaken by it. |
| `heartsick` | In the lower hall | She sat in the lower hall of the Hold with the heart gone out of her, and said the killing at the village had been done at her father's direction. |
| `restored` | The king's ashes | Given the ashes of a king of the storm's hawks, she found her courage again and left the Hold to make her own way. |
| `lord_of_castle` | Lord of the castle | She sat in the storm castle's throne room as its new lord. |

### Gideon

| Stage | Title | The line for the player |
|---|---|---|
| `at_the_hold` | The study | He kept a study in the Roundtable Hold, and had little time for a Tarnished without a Great Rune. |
| `first_rune` | A rune-bearer | Once the Tarnished held a Great Rune he counted them worth his notice, and offered what he knew of where the shardbearers were to be found. |
| `ambush_excused` | The ambush | After his man set on the Tarnished in the Hold for the half of a secret token, he put it down to zeal, and offered to say where an albinauric woman hid. |
| `daughter_cast_out` | The daughter | He spoke coldly of the warrior he had raised as a daughter, whose faith in him was gone. |
| `capital_reached` | The hidden shardbearers | Once the Tarnished had reached the capital, he offered to name the shardbearers who kept hidden, and to pay for word of them. |
| `hall_lost` | The hall lost | With the Erdtree and the Hold alight, he said the hall was finished. |
| `bars_the_way` | In the ashen capital | He stood in the ashen capital to bar the Tarnished's way, and told them the throne was not to be taken. |

### Corhyn

| Stage | Title | The line for the player |
|---|---|---|
| `at_the_hold` | The Hold's cleric | He sat at the Hold's table, a cleric of the Golden Order, and taught its prayers for a price. |
| `seeking` | Seeking a scholar | He was met on the Altus Plateau, having left the Hold to look for the scholar Goldmask. |
| `found` | The master found | Told where Goldmask stood, on a broken bridge in the north of the plateau, he joined him there, proud to serve a master who did not speak. |
| `capital` | The riddle | He stood with Goldmask on a height in Leyndell, and said his master was caught on a riddle of the Golden Order. |
| `riddle_answered` | The answer | After the Tarnished gave his master the answer to the riddle, the two set out from the capital. |
| `snow` | The doubt | On a bridge on the Mountaintops of the Giants, he feared his master had come to doubt the Golden Order itself. |

### Gostoc

| Stage | Title | The line for the player |
|---|---|---|
| `at_the_gate` | The gatekeeper | He stood by the storm castle's gate, and advised the Tarnished to take the side way in rather than the main gate. |
| `trading` | The dark room | A door shut behind the Tarnished on a dark room and one of the castle's knights, to the sound of a laugh; afterwards he was ready to trade as if nothing had passed. |
| `lord_dead` | The lord's body | He stood where his lord had fallen and ground what was left of him under his heel. |
| `new_court` | The new court | He served in the hall of the storm castle's new lord, and still had things to sell. |

### Kenneth

| Stage | Title | The line for the player |
|---|---|---|
| `atop_the_ruin` | The claimant | He hailed the Tarnished from the top of a ruin, called himself Limgrave's rightful ruler, and asked them to take back his fort from the knight who held it. |
| `fort_retaken` | The fort retaken | Told that the knight was beaten, he owned himself in the Tarnished's debt, and asked for their service. |
| `at_fort` | Back at the fort | Back in his fort, he said he could knight no one until Limgrave had a true lord, and that he meant to find one. |
| `new_court` | The new court | He stood behind the seat of the storm castle's new lord, the lord he had been looking for. |

### Irina

| Stage | Title | The line for the player |
|---|---|---|
| `by_the_road` | By the road | She sat by the road, blind and alone, fled from a castle whose servants had risen, and asked the Tarnished to carry a letter to her father there. |
| `letter_taken` | The letter | She waited by the road for word of her father, her letter in the Tarnished's keeping. |
| (dead) | By the road still | She lay dead by the road where she had waited. |

### Edgar

| Stage | Title | The line for the player |
|---|---|---|
| `at_his_post` | The castellan | He held the walls of a castle overrun by the misbegotten, and would not leave it while its sword could fall into their hands. |
| `letter_read` | The letter | Given his daughter's letter, he said he could not go to her until the castle's sword was safe from the misbegotten. |
| `released` | The castle won | With the great misbegotten dead, he counted himself in the Tarnished's debt, and free at last to go to his daughter. |
| `bereaved` | The father | He was found by his daughter's body at the roadside, and swore to be revenged for her. |
| (the avenger) | The avenger | He was met again at a shack in the lake country, where he came at the Tarnished as an invader. |

### Hyetta

| Stage | Title | The line for the player |
|---|---|---|
| `by_the_cliffs` | The blind traveller | She stood by a ruin on the lake's cliffs, blind, and asked the Tarnished for a certain fruit. |
| `following` | The far light | Given the fruit, she said it let her see a far light, and that she was following it across the lake country. |
| `told` | The fruit | Told that the fruit was human eyes, she was sickened, and then took it as the price of becoming a maiden of the Fingers. |
| `another_fruit` | Another fruit | At Bellum Church she asked for a fruit of another kind. |
| `at_the_door` | The door | She waited before the door of the Three Fingers, far beneath the capital, and said that whoever went in must first lay aside all they wore. |
| `maiden` | The flame's maiden | After the Tarnished took the flame from the Three Fingers, she spoke to the Tarnished as their maiden, one last time. |

### Sellen

| Stage | Title | The line for the player |
|---|---|---|
| `in_the_cellar` | The teacher | She sat in a cellar under a ruin in Limgrave, a sorceress, and took the Tarnished as a pupil. |
| `first_master` | The first master | Told that one of her old masters had been found on the volcano, she said a second had been sealed away in Caelid. |
| `true_body` | The true body | She said the teacher in the cellar was a sending of hers, that her body was chained in a cellar on the Weeping Peninsula, and asked the Tarnished to come to it. |
| (at the body) | The glintstone | At her chained body she asked the Tarnished to carry her glintstone, which held what she was, to a new body. |
| `new_body` | A new body | She lived again in a puppet's body, in a hidden cellar behind the royal manor of the lake country. |
| `took_academy` | The academy | She came back to take the academy, and after the Tarnished fought for her against the hunter who came to stop her, she stood in its great library. |
| `ruined` | What she became | She was found at the side of the library as a mass of sorcerers' heads grown together, and could still teach. |

### Thops

| Stage | Title | The line for the player |
|---|---|---|
| `in_the_church` | The scholar outside | He sat in a church in the lake country, a scholar shut out of the academy, and asked for a spare key if the Tarnished found one. |
| `key_given` | The key | Given a key to the academy of his own, he set off back to his studies. |
| (dead) | At his desk | He was found dead at a desk in the academy. |

### Miriel

| Stage | Title | The line for the player |
|---|---|---|
| `at_the_church` | The church's keeper | A great tortoise in a mitre kept a church in the lake country, taught sorceries and prayers alike, and told of the absolution to be had there. |

### Rya

| Stage | Title | The line for the player |
|---|---|---|
| `on_the_lake` | The necklace | She stood by the shore of the lake, and asked the Tarnished to get back a necklace that had been stolen from her. |
| `invited` | The invitation | With her necklace returned, she gave the Tarnished an invitation to her mistress's house, and went on ahead. |
| `on_plateau` | On the plateau | She waited on the Altus Plateau, and offered to carry the Tarnished to the Volcano Manor. |
| `at_home` | At the Manor | She was at home in her room at the Volcano Manor, after the Tarnished had joined the house. |
| `hidden_way` | The hint | She hinted that the house had a hidden way. |
| `true_shape` | Her true shape | She showed what she was, a serpent in a girl's shape, and gave her true name, Zorayas. |
| `asks_death` | The altar | Given what lay on the temple's altar, she learnt from it how she was born, could not bear it, and asked the Tarnished to end her life. |
| `forgotten` | The draught | She woke in the drawing room of the emptied house after the draught the Tarnished gave her, with her mind at rest. |

### Diallos

| Stage | Title | The line for the player |
|---|---|---|
| `at_the_hold` | The young noble | He stood in the Roundtable Hold, a young man of a noble house, asking after a servant of his who had gone missing. |
| `found_her` | The servant | He stood over his servant's body in the lake country, and swore to make her killer answer for it. |
| `learned` | The killers | Back at the Hold, he said the recusants had killed her, and was set on revenge. |
| `joined` | The Manor | He sat in the drawing room of the Volcano Manor, talked round by the house he had come after. |
| `jar_keeper` | The jars' keeper | He had left the Manor for Jarburg, where he looked after the living jars. |
| `dying` | The raid | After poachers raided Jarburg he lay dying of his wounds, having stood against them for the jars. |

### Bernahl

| Stage | Title | The line for the player |
|---|---|---|
| `in_the_shack` | The shack | He sat in a shack on the storm hill, an old soldier who traded in battle arts. |
| `at_manor` | The recusant | At the Volcano Manor he proved to be one of its recusants, and no newcomer among them, and traded there still. |
| `hunt_offered` | The hunt offered | He offered the Tarnished a hunt of his own: two Tarnished in the capital, to be taken together. |
| `hunt_done` | The hunt | He and the Tarnished hunted two Tarnished in the capital, side by side. |
| `lord_fallen` | The lord's fall | After the lord of the Manor fell, he held no grudge for it, and said he would carry on the house's war against the Erdtree alone. |
| (the invader) | In the falling city | He came into the Tarnished's world in the falling city as an invader. |

### Boggart

| Stage | Title | The line for the player |
|---|---|---|
| `in_the_shack` | The shack by the lake | He was found in a shack by the lake, a rough man boiling shellfish. |
| `prawn_seller` | The prawn seller | With the stolen necklace sold back, he had boiled shellfish to sell from his shack. |
| `at_moat` | The moat | He had set up in the capital's outer moat, and warned the Tarnished of a man he had known in gaol and dreaded. |
| (dying) | In the moat | He lay dying in the moat, at the hands of the man he had dreaded. |

### Gowry

| Stage | Title | The line for the player |
|---|---|---|
| `in_the_shack` | The old sage | He sat in a shack in the rotted east, an old man who asked the Tarnished to find a needle of gold for a girl sick with the rot. |
| `needle_mended` | The needle | Brought the broken needle, he told the secret of the sealed town in return, and mended the needle for the sick girl in the church above it. |
| `girl_healed` | A daughter | With the needle given to the girl, he thanked the Tarnished and called her one of his daughters, whom he had found as an infant in the rot's swamp. |
| `back_trading` | The sage's trade | With the girl gone north, he was back in his shack, teaching sorcery for a price. |
| `weeping` | The sage's design | He wept in his shack and, asked why, begged the Tarnished to side with the girl's sisters and kill her, saying that betrayal would make her bloom. |
| `bereft` | The girl dead | He wept in his shack: the girl he had tended was dead. |

Later (2026-12-11, second reading, batches 14 and 15), for Boggart, Gowry and Enia. Boggart's first step stands
when he is first seen, by a player who may know nothing of the necklace and may never buy it: its old line
("The necklace": found "with the stolen necklace, and gave it up for a price") is replaced by one that holds on
every path, and `prawn_seller` names the necklace itself and no item. Gowry's first line says "a needle of
gold" (Boc's road has a golden needle of its own); `girl_healed` is new; and `weeping` lost "owned that he had
raised the girl and her four sisters to bloom as Malenia once did", which his talk at that stage does not hold
(an item's text does): it now says what he asked and the reason he gave. Enia's `death_loosed` is new.

### Millicent

| Stage | Title | The line for the player |
|---|---|---|
| `in_the_church` | The sick girl | She lay in a church above the sealed town, far gone with the rot, and warned the Tarnished away. |
| `healed` | The needle | Given a needle that held the rot in her in check, she could stand again, and meant to leave the church. |
| `at_the_shack` | Setting out | She stood in the old sage's shack while he was away, and said she was going north. |
| `on_plateau` | On the plateau | She was met on the Altus Plateau, come that far north. |
| `armed` | The made arm | Given a made limb in place of the one she lacked, she could fight again. |
| `windmill` | The windmill village | She stood in the windmill village on the plateau's heights, after the apostle in flayed skin who held it was dead. |
| `snows` | In the snows | She was met on the Mountaintops of the Giants, bound further north to give something back to someone there. |
| `at_the_tree` | At the tree | She waited in a prayer room in the city about the Haligtree's trunk. |
| `after_sisters` | The sisters | After the Tarnished stood with her against her four sisters, she said she would take the needle out herself, and end as herself. |

### Hewg

| Stage | Title | The line for the player |
|---|---|---|
| `at_the_forge` | The smith | He worked at a forge in the Roundtable Hold, a prisoner there, and smithed for the Tarnished. |
| `task_named` | The charge | After the Tarnished brought down a great foe, he spoke of his charge from Queen Marika: to forge a weapon that could kill a god. |
| `unbound` | The burning | With the Erdtree alight and the hall burning, he said he had no wish to leave, and meant to end his days at his forge. |
| `forgetting` | His memory gone | In the changed hall he no longer knew the Tarnished, and went on smithing. |

### Enia

| Stage | Title | The line for the player |
|---|---|---|
| `at_the_hold` | The reader | She sat before the Two Fingers in the Roundtable Hold, and read their will to the Tarnished. |
| `second_rune` | Two runes | When the Tarnished held two Great Runes, she read that they had earned the right to be Elden Lord, and sent them to the Erdtree. |
| `refused` | The Fingers still | After the Erdtree refused the Tarnished, she said the Fingers were still, consulting the Greater Will, and that no guidance would come for a very long time. |
| `waiting` | The reader waits | With the Erdtree alight, she stayed where she was, to wait out the Fingers' silence. |
| `death_loosed` | The reader's last word | After the Rune of Death was loosed, she said that death's shadow lay over the land, and that the Tarnished would still come to be Elden Lord. |

### Jar Bairn

| Stage | Title | The line for the player |
|---|---|---|
| `in_the_village` | The jars' child | A small living jar sat on the steps of the jars' village, and asked whether the Tarnished had come to tend its jars. |
| `asked` | Rough hands | They looked at the Tarnished's hands, found them too rough for the work, and went on hoping for someone. |
| `keeper_come` | The keeper | The village had someone to tend it, a young knight, though they said they would have liked a big, strong one. |
| `raided` | The raid | Poachers had attacked the village, and the knight who tended it lay badly hurt from fighting them. |
| `after_raid` | After the raid | They sat by what was left of the knight, who had died of fighting the poachers. |
| `setting_out` | Setting out | Given what was left inside the great warrior jar, they set out to become a warrior jar themselves. |

Later (2026-12-11, batch 16 as built): the lines say "they", as the persona's pronoun and sheet P21's `claims` do;
the first drafts said "he". The wiki's page uses both.

### Kalé

| Stage | Title | The line for the player |
|---|---|---|
| `at_the_church` | The merchant | He kept shop by a fire in a ruined church beside the road in Limgrave. |
| `howl_told` | The howl | Asked about the howling in the wood, he spoke of a half-wolf, and taught the Tarnished a way to call him down. |

### Iji

| Stage | Title | The line for the player |
|---|---|---|
| `at_the_anvil` | The smith by the road | A troll smith worked by the road below the royal manor of the lake country, said he had once served its house, and warned the Tarnished off the manor. |
| `sent_by_wolf` | The wolf's word | Told that the half-wolf Blaidd had sent the Tarnished, he had more to sell them for his sake. |
| `in_service` | The counsellor | Once the Tarnished had entered his lady's service, he named himself her war counsellor, and asked pardon for the warning that had misled them. |
| `wolf_freed` | The gaoling owned | Told that the Tarnished had let Blaidd out of the gaol, he was shaken, called the gaoling a bad mistake of his own, and hoped to be forgiven. |
| `told_of_death` | The wolf's death | Brought word that Blaidd was dead, he said he would soon follow. |
| (dead) | At the anvil | He was found dead at his anvil. |

### Yura

| Stage | Title | The line for the player |
|---|---|---|
| `by_the_lake` | The hunter's warning | He sat under a ruined overpass by the lake in Limgrave, and warned the Tarnished off the dragon there. |
| `dragon_dead` | The dragon dead | With the lake's dragon dead, he gave the Tarnished his respect, and told them of a church of dragon communion. |
| `after_gully` | The invader | A Bloody Finger set on the Tarnished in the river gully; he was found close by afterwards, and said hunting that kind was his business. |
| `at_gate` | The academy's gate | The Tarnished came into his fight at the academy's gate, helped him bring down one of the Bloody Fingers he hunted, and had his thanks. |
| `dying` | The hunter's end | He lay dying in a church on the Altus Plateau, beaten by the one he had hunted, and left the Tarnished his sword. |
| `taken` (Yura's body) | In another's body | On the Mountaintops a man stood who named himself Shabriri, said that the one whose body he wore was dead and had given it up to him, and urged the Tarnished to seek the Three Fingers beneath the capital and take their flame. |

Later (2026-12-11, research K): the line and title of `taken` are redrafted. The body stands on the Mountaintops
whether or not Yura was ever met, so "his body" told a player who never met him nothing; the new line says only
what the speaker says of himself at that step, and reads true on both paths. Read by the second reader (batch
13), whose wording it is: "the hunter" was cut, since a player who never met Yura is not shown what he was.

### Ranni

| Stage | Title | The line for the player |
|---|---|---|
| `church_by_night` | The witch at the church | By night a witch sat on the wall of a ruined church in Limgrave, asked whether the Tarnished could call the horned steed, and gave them a bell that calls spirits. |
| `in_tower` | Her tower | She received the Tarnished at the top of her tower under her own name, Ranni. |
| `sent_away` | Sent away | The Tarnished came to her tower on another's errand, and she sent them away. |
| `in_service` | In her service | She took the Tarnished into her service beside her three, and set the Tarnished to find the treasure of a hidden city under the earth. |
| `asleep` | The witch sleeps | Once the Tarnished had spoken with those who serve her and come back, she warned that she would soon enter a long sleep, and would not speak with the Tarnished for some time. |
| `gone_ahead` | The treasure given | Brought the treasure of the hidden city, she gave the Tarnished a gift in return, and left her tower to go on alone. |
| `body_seen` | The body in the tower | The Tarnished climbed the tower over the lake by the means she gave, and found a body lying dead at its top, bearing death's brand. |
| `doll` | The doll | By the second river under the earth she travelled with the Tarnished in the shape of a small doll, and asked them to destroy a shadow that waited further on. |
| `past_told` | The witch's past | Travelling as the doll, she told her past: marked out by Two Fingers of her own as one who might take the queen's place, she had refused them, stolen the Rune of Death, and with it killed her own body and cast it off. |
| `shadow_dead` | The shadow destroyed | The Tarnished destroyed the shadow that waited under the earth. |
| `pledged` | The ring | On the moonlit height the Tarnished put the ring on her finger, and she took them as her consort and promised that the two would meet again. |
| `drugged` | The draught | Given a draught that was meant for her, she woke grieved and angry, and ordered the Tarnished out of her tower. |

### Melina

| Stage | Title | The line for the player |
|---|---|---|
| `at_grace` | The offer | She came to the Tarnished at a place of grace and offered a bargain: she would make strength of their runes, as a maiden would, if they brought her to the Erdtree. |
| `accord` | The bargain | The Tarnished took her bargain, and she gave them the whistle that calls the horned steed. |
| `hold_shown` | The Hold | She brought the Tarnished to the Roundtable Hold. |
| `plateau_told` | Her task | On the plateau she said that her mother had set her task long ago within the Erdtree, and that the task alone kept her in the world, burnt and without a body of her own. |
| `parted` | The parting | In the capital she took her leave of the Tarnished's company, leaving them the steed and the use of their runes. |
| `door_refused` | The thorns | After the Erdtree refused the Tarnished at its door she came back to them, gave them the token that works the second great lift, and asked to be brought to the fire the giants kept, by which she meant the Erdtree to burn. |
| `own_choice` | Her own choice | After the Tarnished had heard the voice in the mountains, she said that she would provide what the fire needed, and that she went on by her own choice, whatever her mother had meant for her. |
| `at_forge` | The forge | At the giants' forge she asked whether the Tarnished was ready to take on the wrong of burning the Erdtree. |
| (burnt) | The fire | She gave herself to the giants' fire, and the Erdtree caught. |
| `forsaken` | Left behind | After the Tarnished took the flame of frenzy into themselves she left them, swearing to bring death to that flame's lord. |

### Notes on these

- **Counts.** 190 lines in 34 chains: every stage drafted in §2 to §18 that shows the player something, each
  base stage, and the bracketed rows.
- **No line, on purpose.** Varré's `after_stormveil`, `after_rune` and `roundtable` (he stands where he stood);
  Iji's `wolf_gaoled` and Ranni's `star_fallen` (whether either shows the player anything of its own at that
  stage is owed: alpha play); the lantern keeper (no road).
- **Varré's `rose_church`** holds only if the stage opens on the doubting answer, as its `self` line assumes.
- **Ranni's chain must not bear her name before `in_tower` is seen** (the second reader's main finding): at the
  ruined church the player is given another name, and a chain headed with her own would tell who the witch is
  before the tower does. Until then the chain is "the witch" (or the name she gave). For the Engine session,
  with the page's other names: Yura's chain after `taken`, and Rya's before `true_shape`, raise no such
  trouble, because their lines keep to the name the player has.
- **Melina's chain has two ends** (`(burnt)` and `forsaken`), and Boc's three: they are alternatives, and read
  rightly because the page shows only the steps the player saw.
- **One name for one thing across the page:** "death's brand" (Fia's and Ranni's chains), "the horned steed",
  "the hidden city", "the falling city", "the storm castle".
- **What the lines leave to the prompt** (rule 2), as the second reader checked it: where Blaidd's quarry is
  and his lady's name; the smith's reason for the gaoling; what the Manor is for; Varré's counsel to wait;
  Fia's rune and its purpose; Gideon's hand in the village and his reasoning in the ash; the name of the man
  Boggart dreads; whom Millicent goes north for; whose body lies in the tower over the lake; the price at the
  forge before it is paid.
- **Second reading (2026-12-06).** Batch 1 (the first five chains): 11 findings, all taken. Batches 2 to 4: 33
  points, all taken but two, which stand on the wiki's word (`primer/wiki/F-owed-points.md`, point 7): Iji asks
  pardon for his first warning once the Tarnished serves his lady, and says he will soon follow when told of
  Blaidd's death. The kinds of fault found: a clause only some players would have seen (a helper called, an
  answer given one way, a telling that comes at a later visit); the `self` line's thought carried over as if
  shown (a plan, a reading of what went wrong, who shut the door); present tense; titles of one word or bearing
  an item's name.
- **Owed, for the `self` lines.** The second reader places Rogier's counsel to enter the witch's service after
  the Tarnished has been to her and been sent away, not at `named`: if so, the second half of his `self` line
  at `named` wants a stage of its own. Sellen's request to carry her glintstone is made at the chained body,
  after `true_body` opens in the Limgrave cellar: the bracketed row `(at the body)` holds it here. Both go to
  alpha play with the other owed points (§19).

### How each step stands (settled with the Engine session, 2026-12-07)

The lines live in the persona files, on `[[stages]]`: `journey` (at most 48 words) and `journey_title` (at most
five), both or neither, never rendered in a prompt (NPC §3.1, PAGES §4.6.4, WHY§1136, WHY§1138). A stage with a
line shows something of its own, so it is never active on an Unknown `when`. The 35 lines whose stages exist were
moved by script on 2026-12-07 (the 34 first meetings and Kalé's `howl_told`); the rest land with their stages
(S14.1.c). A base stage's line is the "First meeting" item on the person's card, never a step.

A step stands in one of four ways, and each row above is one of them:

| Kind | Key | The step stands | Rows |
|---|---|---|---|
| Met | none (the default) | before the first meeting at which the stage was the current one | every row not named below |
| Fell | `journey_fell` on the stage current at the death, no title | in the details of the chain's "fell" step, when the Tarnished perceived the death (SP7) | Alexander `(his end)`, on the duel's stage |
| Seen | `journey_on = "seen"` | at the first sighting while the stage was current, or a meeting if one comes first | Blaidd `mad`, Boc `(reborn)`, Fia `(asleep)` |
| Event | `journey_on = "event"` | when the stage itself becomes current in play | Melina `(burnt)`, Ranni `body_seen`, Ranni `shadow_dead` |

- **The rule for a fell line (Lore's, in review):** one is written only where every death at that stage is the
  road's own end, so that it cannot be false of a character struck down for another reason.
- **The rule for an event stage (Lore's, in review; the engine cannot check what a `when` means):** its `when`
  reads only an act of the Tarnished's own or a scene they are in, never a flag that can be set out of their
  sight. Melina's burning plays to the player; the body in the tower is found by climbing to it; the shadow is
  destroyed by the Tarnished's hand. Blaidd's `imprisoned` is the counter-case: it is set when the dunes are
  left, so it stays a stage that is met.
- **Held until Lodestar's research says whether the engine can perceive them:** the bodies found (D, Irina,
  Thops and Iji `(dead)`), and the three who come as invaders (Varré `maze_fight`, Bernahl `(the invader)`,
  Edgar `(the avenger)`). If it can, they become `seen` stages with no change of format.
- **Ordinary met stages that the tracks do not have yet:** Boc's golden needle and his being told; Alexander
  stuck again, in the mountain's heat and asking for the duel; Varré's knighting; Boggart `(dying)`; Sellen
  `(at the body)`.

## 21. Four owed points settled by page, and what they change (2026-12-11)

Section 20's notes left four points owed. They were read from the wiki's own pages (`primer/wiki/G-four-points.md`),
as §19's twenty were. Three change stage lines; one confirms a stage with no step.

| Persona | Proposed stage | What sets it | Level | Segment | Text |
|---|---|---|---|---|---|
| Rogier | `named` (changed) | he has named her: the mark given, the place left and come back to, and his talk heard again | 2 | `self`, `since` | "The mark has told you who was behind the Night of the Black Knives: the witch of the lake country's royal house. You have asked this Tarnished to find her." |
| Rogier | `counsel` (new) | told that the witch sent the Tarnished away | 2 | `self`, `during` | "This Tarnished found the witch and was sent away. You have counselled them to enter her service all the same, and to learn what they can from within it." |
| Sellen | `true_body` (changed) | she asks the Tarnished to come to her body | 2 | `self`, `during` | "The teacher this Tarnished knows in the Limgrave cellar is a sending of yours. Your body is chained to a cellar wall on the Weeping Peninsula, and cannot be freed. You have asked this Tarnished to come to it." |
| Iji | `wolf_gaoled` (changed) | the Tarnished has spoken with Blaidd in the gaol | 3 | `self`, `during` | "You have shut the half-wolf Blaidd in a gaol. Asked why, you say the Two Fingers gave him to your lady, and his wish does not settle whom he serves." |

Notes on these.

- **Rogier.** The page puts his counsel after the witch has sent the Tarnished away and he has been told of it,
  as the second reader of §20 held. So `named` ends at his asking that she be found, and the counsel is a stage of
  its own. `sleeping` follows as before.
- **Sellen.** In the Limgrave cellar she says where her body lies and asks the Tarnished to come to it; the
  glintstone is handed over at the body. The bracketed row `(at the body)` of §20 becomes `stone_given`, a step
  for the player only: while it lasts she is a stone in the Tarnished's keeping, and no one is there to speak.
- **Iji.** He does show the player something while Blaidd is gaoled: asked why, he gives the reason. The stage
  therefore opens on the Tarnished having spoken with Blaidd in the gaol (the page ties the question to it), not
  on the gaoling alone, and its line may hold the reason as what he is ready to say. This is the half of
  Blaidd's secret that the first reading cut from the line because nothing then held that he said it; the page
  holds it. What a shadow is, and what it does to Blaidd, stays in no line of Iji's.
- **Ranni.** Once the Tarnished has spoken to her three and come back, she says she will soon sleep and cannot
  speak for a time; she is then past talk until the blade is brought. So `star_fallen` shows the player nothing
  of its own, and has no step: confirmed. Her warning of the sleep falls inside `in_service` and needs no line.
- **Later (2026-12-11, sheet P11): Rogier's lines must fit beside his always-open one.** At `counsel` three of
  his lines came to 89 words, over the 80 the selection keeps. So `named` is `during`, and the counsel's line
  stands without it (second-read): "By the mark you know that the witch of the lake country's royal house was
  behind the Night of the Black Knives. This Tarnished found her and was sent away, and you have counselled them
  to enter her service all the same, to learn more from within." It replaces the table's text for `counsel`.
- **Later (2026-12-11, sheet P12): Rogier's sleep loses its second sentence.** The sleep comes with the
  witch's service whether or not his road was followed, so "You are glad of what this Tarnished did for you" is
  untrue for one who entered her service before he asked. `sleeping`'s line is now: "A sleep is coming over you
  that you do not expect to wake from." Its line for the player loses its thanks likewise (table below).
- **Later (2026-12-11, sheet P12): first meetings at later stages.** A character first met at a later stage
  gets that stage's line as the step of the meeting, so every stage at which a first meeting can fall needs a
  line that is true of a first meeting. Two of Varré's three stages before the church therefore take a line
  after all (his own page holds what he says once the Hold is reached and once a Great Rune is held; §20 had
  them as showing nothing new), and D's first-meeting line no longer names the road by the village, since he
  may be met first in the Hold with nothing to tell the two apart. Rows in the table below; second-read.
- **Later (2026-12-11, sheet P13): the same rule read through all of §20.** Five more lines leaned on an
  earlier meeting at a stage where a first meeting can fall (Nepheli back at the Hold, Bernahl at the Manor, Iji
  once the Tarnished serves his lady, Hewg in the changed hall, Gostoc at the new court): reworded, second-read,
  rows below. What is lost for those who did meet them earlier is Iji's asking pardon and Hewg's not knowing the
  Tarnished; neither is true on every path. The sheet also lists the steps that no meeting can reach, which
  should stand as events (Patches' kick, Ranni's ring and draught, Sellen's stone, and Melina's scenes).
- **Still owed** (alpha play): how many graces bring Melina's first coming (the page says only "a certain
  number"); what the needle changes for her; whether the asking at Iji's anvil can be read by a flag.

Lines for the player that change with these (they replace §20's rows of the same stage):

| Persona | Stage | Title | The line for the player |
|---|---|---|---|
| Rogier | `named` | The name | Shown the mark, he named the witch of the lake country's royal house as the one behind the Night of the Black Knives, and asked the Tarnished to find her. |
| Rogier | `counsel` | The counsel | Told that the witch had sent the Tarnished away, he counselled them to enter her service and learn what they could from within it. |
| Sellen | `stone_given` | The glintstone | At her chained body she gave the Tarnished her glintstone, which held what she was, to be carried to a new body. |
| Rogier | `sleeping` | The sleep | He said a sleep was coming over him that he did not expect to wake from. |
| Varré | `roundtable` | To belong there | He praised the Tarnished for reaching the castle, spoke slightingly of those who sat at the Roundtable Hold, and said that to belong there they must win a Great Rune from the castle's lord and ask an audience of the Two Fingers. |
| Varré | `after_rune` | Sent to the Fingers | He praised the Tarnished for winning a Great Rune, and sent them to the Roundtable Hold for an audience with the Two Fingers. |
| D | `by_the_village` | The hunter of the dead | He named himself a hunter of the dead, sworn to the Golden Order, whose quarry was those who live in death. |
| Nepheli | `hold_after_castle` | At the Hold | With the castle's lord dead she was met in the Roundtable Hold, a warrior. |
| Bernahl | `at_manor` | The recusant | At the Volcano Manor he was one of its recusants, of long standing among them, and traded in the arts of battle. |
| Iji | `in_service` | The counsellor | Once the Tarnished had entered his lady's service, the troll smith at his anvil named himself her war counsellor. |
| Hewg | `forgetting` | His memory failing | With the capital in ash and the Roundtable Hold changed, its smith kept at his forge, his memory failing. |
| Gostoc | `new_court` | The new court | He served in the hall of the storm castle's new lord, and sold things there. |
| Iji | `wolf_gaoled` | Why the gaol | Asked why Blaidd was in the gaol, he said the Two Fingers had given Blaidd to his lady as a follower, and that what Blaidd himself wanted did not settle whom he served. |

Later (2026-12-11, sheet P25, the track as built). Iji's line at `wolf_gaoled` is the shorter one the Engine
session built, now in the table above: §27.

## 22. Eight more characters, drafted ahead (2026-12-11)

The six mid-game characters whose personas the Engine session is to draft (Seluvis, Latenna, Albus, Jerren,
Gurranq, Tanith), the Hold's prisoner (whose persona waits on O208's safety probes) and the scholar Goldmask (who
never speaks: seen fields only, so lines for the player and no `self` line). As in §10 to §18 the stages are
proposals for the Engine session, from the wiki check (`primer/wiki/A` to `C`), and every alias is a lead with no
number (O209). Rules as §1, §9 and §20.

| Persona | Proposed stage | What sets it | Level | Segment | Text |
|---|---|---|---|---|---|
| Seluvis | `potion_given` | he has handed over the potion | 2 | `self`, `during` | "You have given this Tarnished a draught, and asked as a favour that Nepheli Loux, a warrior of the Roundtable Hold, be given it to drink. You have not said what it does." |
| Seluvis | `cellar_owned` | asked about his hidden cellar | 2 | `self`, `since` | "This Tarnished has found your hidden cellar of puppets and asked you about it. You have owned it, and offered them one of your puppets." |
| Seluvis | `scheme` | he has spoken of his scheme | 3 | `self`, `during` | "You have told this Tarnished your scheme: a draught that would make a puppet even of a demigod. You need a fallen star of amber light for it, to be found on the Altus Plateau. You have not said whom it is for." |
| Seluvis | `draught_made` | the draught handed over | 3 | `self`, `since` | "This Tarnished brought you the starlight, and you made of it a draught meant for your mistress: drunk, it would make her your puppet. You have given it to this Tarnished to give her." |
| Latenna | `trusting` | shown half of the secret token | 2 | `self`, `since` | "This Tarnished showed you half of the secret token, entrusted to them by an elder of your people, and you trust them for it. You have taken leave of your wolf, and you travel with this Tarnished as a spirit: you have asked to be carried to the haven your people seek, far in the north." |
| Latenna | `trusting` | the same | 2 | `self`, `since` | "Without your wolf you cannot move from the place where you are called." |
| Latenna | `on_the_mountaintops` | called up on the Mountaintops | 3 | `self`, `during` | "You are ready to tell this Tarnished where the other half of the token was kept when you set out: a castle in the north of the Mountaintops of the Giants." |
| Latenna | `errand_done` | what she carried passed on in the hidden snowfield | 3 | `self`, `since` | "In the hidden snowfield you gave what you carried to a great sister of your people: a droplet meant to give your people new life. Your errand is done, and you go on with this Tarnished." |
| Albus | `token_given` | he has handed over his half | 2 | `self`, `during` | "You have given this Tarnished your half of the secret token, the key to the haven your people seek, and asked that it be given to Latenna, a young woman of your people, if they meet her. You are old, and near your end." |
| Jerren | `herald` | the festival is on | 2 | `self`, `during` | "The festival is on, and you are its herald. You tell the fighters who have gathered what has become of your general: the rot destroyed his mind, and he wanders without purpose. The festival is a festival of war, held to give him his last battle." |
| Jerren | `after_festival` | the general fallen | 2 | `self`, `during` | "Your general has had his last battle and is dead, and the festival is over. You sit in his castle." |
| Jerren | `at_the_body` | he stands over the sorceress's body | 2 | `self`, `during` | "You are a hunter of witches, and you stand over the dead body of the sorceress Sellen, in a cellar on the Weeping Peninsula. You do not believe she is finished, and you mean to go to the academy after her." |
| Jerren | `hunt_done` | the Tarnished fought beside him at the library | 2 | `self`, `during` | "This Tarnished fought beside you against the sorceress Sellen at the academy's great library, and she is dead. You stand at the library's door, and you are in their debt." |
| Gurranq | `fed` | the first Deathroot given | 1 | `self`, `since` | "This Tarnished has brought you Deathroot, and you have repaid it. You hunger for more." |
| Gurranq | `calmed` | his fit after the fourth has passed | 2 | `self`, `during` | "After the fourth Deathroot a fit of hunger took you, and you set on this Tarnished. It passed, and you came to yourself. You take Deathroot from them as before." |
| Tanith | `joined` | the Tarnished has taken a place in the house | 2 | `self`, `since` | "This Tarnished has taken a place in your house." |
| Tanith | `joined` | the same, until her lord falls | 2 | `self`, `during` | "You set the house's champions to hunt their own kind, other Tarnished, each named in a letter, and you reward the work yourself." |
| Tanith | `audience_offered` | the house's three hunts done | 3 | `self`, `during` | "This Tarnished has done the three hunts you set them. You have offered to bring them before your lord." |
| Tanith | `lord_fallen` | her lord fallen; spoken to at the Manor | 3 | `self`, `during` | "Your lord is dead by this Tarnished's hand." |
| Tanith | `at_the_body` | she is with her lord's remains | 3 | `self`, `since` | "You are where your lord fell, with what is left of him, and you eat of it: you mean to take him into yourself. Nothing will move you from him." |
| The Hold's prisoner | `key_given` | shown a curse of his kind | 2 | `self`, `during` | "This Tarnished has shown you a curse of your kind, and you count them worth a word. You have given them a gaol key, and told them your body is held under the capital." |
| The Hold's prisoner | `asks_curses` | beaten at the moat; back at the Hold | 3 | `self`, `since` | "This Tarnished beat you at the capital's moat, and you count them fit for your design. You mean your curse to fall on everyone born hereafter. You have asked them to bring more curses of your kind to your body, which sits bound in its cell, until a rune of the curse forms there." |

Notes on these.

- **Rule 5 at Seluvis's potion.** What the draught does is his to hide until it is done: `potion_given` says only
  what he says aloud, and no line of his says what became of the one who drank it. That is left for the player
  to find in his cellar, which is a place, and no stage of his.
- **Rule 6 for Seluvis.** His design against his mistress opens once, at `draught_made` (level 3). `scheme` says
  what the draught would do and not whom it is for. Her name stays "your mistress". His own page orders the
  road otherwise than the first check did (`primer/wiki/G-four-points.md`): the first puppet is offered when he
  is asked about his hidden cellar, and the scheme is told after a second puppet is bought.
- **Rule 6 for Jerren.** That he hunts one sorceress in particular shows only at `at_the_body`; his base stage,
  `herald` and `after_festival` say nothing of it. His past as a guest of the lake's royal house is his
  persona's, not a stage's.
- **Gurranq's other name and office are in no line of his**, at any stage (level 3, and the name held back): he
  asks only to be fed. The foe met in the falling city is a boss's row of its own.
- **Tanith and rule 5.** What her lord has become, and what lies behind the house's false wall, are in no line
  before the Tarnished is taken to the one or finds the other; `audience_offered` says only that she offers.
  The tonic she gives for Rya's sake belongs with Rya's `asks_death`, and waits for her persona.
- **The Hold's prisoner.** The shape of his road only, as the primer keeps it: no line describes his deeds
  (O208). His design is said plainly at `asks_curses` because he says it plainly himself; it is level 3 as the
  ending it opens is. Later (2026-12-12): his lines are read against his own page and replaced in §30.
- **Albus's end** is said by the stage itself ("near your end"); the wiki gives old age, on one line.
- **Left without a `self` line:** Seluvis dead in his tower; Latenna never joined; Jerren dead if the Tarnished
  fights for the sorceress; Gurranq in his fit (he is the enemy then) and at his leaving (he says it and is
  gone in the same talk); Tanith's knight; the prisoner let out of his cell (he is gone until the moat), at the
  moat (an invader) and finished; Goldmask throughout. Each still has its line for the player below.
- **Levels.** Seluvis's `scheme` and `draught_made` and the prisoner's `asks_curses` are level 3 for what they
  tell, yet can open at the plateau or before the capital's king falls. A stage is its own event seen (§9), so
  its `self` line needs no further place; the level is for anyone else who would speak of it.
- **For the Engine session's drafts:** Jerren's own page gives him first as the castle's castellan, which the
  first check had not found; and it holds that he does not think the sorceress finished (`G-four-points.md`).
- **Aliases as leads, all without a number:** `seluvis.potion_given`, `seluvis.cellar_owned`, `seluvis.scheme`,
  `seluvis.draught_made`, `latenna.trusting`, `latenna.on_the_mountaintops`, `latenna.errand_done`,
  `albus.token_given`, `jerren.herald`, `jerren.at_the_body`, `jerren.hunt_done`, `gurranq.fed`, `gurranq.calmed`,
  `gurranq.leaving`, `tanith.joined`, `tanith.audience_offered`, `tanith.at_the_body`, `prisoner.key_given`,
  `prisoner.freed`, `prisoner.asks_curses`. The world's own flags serve for the general's fall and the Manor's
  lord's.

Later (2026-12-11, read against each one's own page). §29 replaces lines here for Seluvis, Latenna, Albus,
Jerren, Gurranq and Tanith, and adds stages and lines for the player; where the two differ, §29 holds.

### The lines for the player, for these eight

Kinds as §20's "How each step stands": met unless marked.

### Seluvis

| Stage | Title | The line for the player |
|---|---|---|
| (base) | The preceptor | He was met as one of his lady's three, a preceptor with a tower of his own, and made no secret of his contempt for a newcomer. |
| `potion_given` | The favour | He gave the Tarnished a draught, and asked as a favour that a warrior woman of the Roundtable Hold be given it to drink. |
| `cellar_owned` | The hidden cellar | Asked about his hidden cellar of puppets, he owned it, and offered the Tarnished one of his puppets. |
| `scheme` | The scheme | He told of a scheme to make a draught that would make a puppet even of a demigod, and asked for a fallen star of amber light to be found for it on the Altus Plateau. |
| `draught_made` | The second draught | He handed over the draught he had made of the star, and asked the Tarnished to give it to his own mistress. |
| (dead; a body found) | In his tower | He was found dead in his tower. |

### Latenna

| Stage | Title | The line for the player |
|---|---|---|
| (base) | The archer | An archer of the albinaurics, she sat in a shack by the lake beside her dead wolf, and would have nothing to do with a stranger. |
| `trusting` | The token | Shown half of the secret token, she begged pardon for her hostility, took leave of her wolf, and asked to be carried north as a spirit. |
| `on_the_mountaintops` | The other half | Called up on the Mountaintops of the Giants, she said the other half of the token was kept in a castle to the north. |
| `errand_done` | The errand done | Called up before a great woman of her people in the hidden snowfield, she passed on what she had carried, and her errand was done. |

### Albus

| Stage | Title | The line for the player |
|---|---|---|
| (base) | The elder | He was found hiding in the slaughtered village of his people in the shape of a large pot, an old man of the albinaurics. |
| `token_given` | Half a token | He gave the Tarnished half of a secret token, said it was a key that led to a far city, and asked that it be given to a young woman of his people named Latenna. |
| (his end; fell, on `token_given`) | The end | He died where he had hidden, in the village of his people. |

### Jerren

| Stage | Title | The line for the player |
|---|---|---|
| (base) | The old swordsman | He received the Tarnished in the red castle in the east, an old swordsman in its lord's service. |
| `herald` | The herald | He proclaimed the festival, told the gathered fighters what the rot had made of his general, and opened the way to the fight. |
| `after_festival` | After the festival | After the general fell he sat in the castle, the festival over. |
| `at_the_body` | Over the body | He stood over the dead body of a sorceress, chained in a cellar on the Weeping Peninsula, and said he did not think her finished. |
| `hunt_done` | The hunt done | After the Tarnished fought beside him against the sorceress at the academy's great library, he stood at its door and gave his thanks. |

### Gurranq

| Stage | Title | The line for the player |
|---|---|---|
| (base) | The beast in robes | A great beast in a cleric's robes kept a far sanctum, and asked only to be fed Deathroot. |
| `fed` | The first feeding | Fed Deathroot, he repaid it, and hungered for more. |
| (in his fit; seen) | The fit | After the fourth Deathroot a fit of hunger took him, and he turned on the Tarnished. |
| `calmed` | The fit passed | Beaten back, he came to himself, and was ready to take Deathroot as before. |
| `leaving` | The ninth | Fed for the ninth time, he said his hunger had not eased and that he would go hunting himself, and was gone from the sanctum. |

### Tanith

| Stage | Title | The line for the player |
|---|---|---|
| (base) | The Manor's lady | She received the Tarnished in the hall of the Volcano Manor, its lady, and offered them a place in the house. |
| `joined` | The letters | With the Tarnished in the house, she set them to hunt other Tarnished named in letters, for pay from her own hand. |
| `audience_offered` | The audience | After the house's third hunt she offered to bring the Tarnished before her lord. |
| `lord_fallen` | The lord fallen | After her lord fell she spoke to the Tarnished once more at the Manor, and then was gone from it. |
| `at_the_body` | With her lord | She was found where her lord had fallen, eating what was left of him. |

### The Hold's prisoner

| Stage | Title | The line for the player |
|---|---|---|
| (base) | The locked room | A red phantom sat in a locked room of the Roundtable Hold, hateful to all comers, and sent the Tarnished away. |
| `key_given` | The gaol key | Shown a curse of his kind, he gave the Tarnished a gaol key and said his body was held under the capital. |
| `freed` | The cell | The Tarnished found his body in a cell under the capital and let him out. |
| (at the moat; an invader) | The moat | At the capital's outer moat he came at the Tarnished as an invader, and was beaten. |
| `asks_curses` | The curses | Back at the Hold he asked the Tarnished to bring more curses of his kind to his body in its cell, until a rune of the curse should form there. |
| (finished; a body found) | The rune | Given the fifth curse, he was finished, and a rune of his curse was left on his body. |

### Goldmask

| Stage | Title | The line for the player |
|---|---|---|
| (base) | The silent scholar | A scholar in a golden mask stood at the end of a broken bridge in the north of the plateau, and answered nothing. |
| `in_the_capital` | The riddle | He stood on a height in Leyndell with the cleric who served him, caught on a riddle of the Golden Order. |
| `answered` | The answer | The Tarnished told him the answer to the riddle, and he took it without a word. |
| `in_the_snow` | In the snow | He stood on a bridge on the Mountaintops of the Giants, as silent as before. |
| (dead; a body found) | In the ash | He was found dead in the ashen capital, and a rune of his making was left on his body. |

Notes on these lines.

- **Kinds.** A row marked "(base)" is the first meeting. Seen: Gurranq in his fit; Tanith with her lord's
  remains. Fell: Albus's end, on `token_given`. Held with the bodies and the invaders (§20): Seluvis and
  Goldmask found dead, the prisoner finished, and the prisoner at the moat. The rest are met.
- **Steps with no `self` line** (no one is there to speak): Sellen's `stone_given` (§21), the prisoner's
  `freed`, Gurranq's `leaving`, and all of Goldmask's.
- **Second reading (2026-12-11).** 33 points on §21 and §22 together, of the same kinds as before and two new
  ones: a stage set a step too early for what its line says (Rogier's naming, Seluvis's second draught), and a
  present-tense habit in a `since` line that a later stage ends (Tanith's letters, Gurranq's repaying). Nine
  points turned on facts the earlier files did not hold; each was read from the character's own page
  (`primer/wiki/G-four-points.md`), which bore out six, corrected Seluvis's order of steps, and left two
  unheld: those clauses were cut (Tanith calling the house finished; Albus calling Latenna an archer).

## 23. The royal house's servant, and the Hold's silent sellers (2026-12-11)

From `primer/wiki/H-bosses-merchants.md`. The Engine session named these as next in road order after §22's eight.

**Pidia.** One stage, the base: he is found in a storeroom of the royal manor in the lake country, reached by a
hidden way over its roofs once the manor has been passed through. He has no road of his own and no later line:
late in the witch's road he is found dead there, killed by the puppets he kept, with no one left to speak. No
stage line is needed beyond his profile's own fields. A guess the wiki records, that he worked another's
strings, is in no line. Level 1: he is behind the manor.

| Stage | Title | The line for the player |
|---|---|---|
| (base) | The puppets' keeper | He was found in a storeroom of the royal manor in the lake country, a stammering servant who said he was charged with the manor's puppets, and offered to sell the better things kept there. |
| (dead) | Among the puppets | He lay dead in a storeroom of the royal manor in the lake country, among its puppets. |

The row "(dead)" is a body found, held with the others of §20 for Lodestar's finding; it names the place again
because a player may come on the body without having met him. Both lines second-read.

**The Hold's silent sellers.** Two shrouded figures who never speak, never move and cannot be fought; they sell
what is brought to them. With no talk there is no meeting, so they have no chain and no line for the player, and
no stage line; their profile is seen fields only, the Engine session's.

## 24. The great foes: the journey's main road (drafted 2026-12-11)

The owner, 2026-12-11, asked how bosses fit the journey page: "As for journey page, yes they definitely need a place
and processing." O212 already gives the great foes felled one chain of their own, the journey's main road; this
section drafts what a step of it shows. The Engine session recorded the question as O216 (open on one point: which
foes) and builds the chain as roadmap S14.3.f. That bosses speak in their fights is O42 and DESIGN §9.10, settled
before; it needs no line from here beyond the `road` lines noted at the end.

**What a step is.** One step for each foe. It stands from the first facing (the fight first begun, the foe's bar
first shown), with a title and a line **as faced**; when the foe falls the step is marked felled and takes a second
line, **as felled**. The tries between the two are the Engine's to count. The step's name is the foe's own, shown by
the page from the player's game as the fight showed it; no line holds it.

**The rules**, beside §20's (third person, past tense, one sentence, at most 48 words, "the Tarnished", our own
words, no game titles or item names, only what was shown):

1. **As faced** holds only what is seen and heard as the first fight begins: nothing a later part of the fight
   shows, and nothing the fall shows. A player who lost at once must find it true.
2. **As felled** may hold what the whole fight showed and what the game showed at once on the fall. It is left
   empty where the fall showed nothing more; the page's own mark is enough.
3. **A hidden identity opens where the game opens it.** The serpent's face, the beast's blade, the old warrior's
   other name and the beast of stars are in the lines as felled, never as faced. No line says that two foes are
   one, or that a foe is someone met elsewhere: the lines for the omen at the bridge and the king at the thrones
   describe what was seen at each, and the page draws no link the game does not.
4. **The substance of what a foe said, never its sentence.** Where a first wording ran close to a spoken line the
   second reader faulted it, and it was loosened.

**Which foes** (my recommendation for O216's open point; membership is data, so the owner's answer changes only
which rows are used): a foe is on the main road if its fall is a region's gate in `knowledge/floors.toml`, or the
road to the ending requires it, or it leaves a remembrance. That is nineteen in the base game, and the column "On
the road by" says which holds. Bounding the first clause by the floors file keeps it to gates the project has
already decided (O207); other foes that stand in a doorway (the wolf in the academy, the knights at the royal
manor and the Haligtree's town, the sentinel at the capital's gate, the commander in the snow, the pair of
gargoyles, the mimic) are on the second chain, "Other foes felled", with the Engine's plain step and no line of
mine. The expansion's foes wait for the expansion's own research.

| Foe (our name for it) | On the road by | Title | As faced | As felled |
|---|---|---|---|---|
| The omen who bars the storm castle | gate (the castle) | The one on the bridge | On the bridge before the storm castle a tall, horned figure with a staff barred the way, and scorned the Tarnished as one more upstart with designs on lordship. | Beaten, he vanished from the bridge, and made it plain the matter was not ended. |
| The storm castle's lord | remembrance; world stage | The castle's lord | In a court at the far end of the storm castle its lord, a huge man with many more arms than his own, knelt before a dead dragon, then rose to face the Tarnished. | Midway he cut off his own arm and set the dead dragon's head in its place, and it did not save him. |
| The academy's queen | remembrance; world stage | The academy's queen | In the great library of the academy a queen hung in the air cradling an amber egg, above young scholars who crawled about the floor and sang. | Brought down, she was met again on moonlit water, a sorceress in her full power; beaten there, she spoke only to a daughter who was not there. |
| The general in the east | remembrance; world stage | The general | On the dunes beyond the castle in the east the general waited alone, a giant in armour on a small horse, and shot great arrows at all who came. | He fell on the dunes, and with his fall a star came down out of the sky. |
| The manor's lord on the mountain | remembrance; world stage | The great serpent | In a hall of fire on the mountain a great serpent rose to meet the Tarnished, and a long spear lay by a dead man at the door. | When the serpent fell a man's face showed in its body, and offered the Tarnished a place at his side in a war on the gods; then he fell in his turn. |
| The capital's warrior of gold light | required | The warrior of light | In a hall high in the capital a huge warrior made all of golden light, bearing a great axe, stood in the Tarnished's way. | Beaten, it faded, and the way on and upward lay open. |
| The capital's king | remembrance; gate; world stage | The capital's king | By the thrones at the foot of the Erdtree a horned omen in a ragged cloak stood waiting, scorned the Tarnished as a plunderer come for the thrones, and named himself king. | He fell beside the thrones and lay there, beaten but not yet dead. |
| The giant at the forge | remembrance; gate | The giant at the forge | On the snow before the great forge a red-haired giant with a face in his chest, one leg bound up in his own hair, rose against the Tarnished. | He tore away part of his own bound leg as an offering, and an eye opened in the face on his chest and fire with it; he fell before the forge all the same. |
| The two in the falling city | required | The hooded pair | In a temple hall of the falling city two hooded figures fought as one, a tall thin one and a huge fat one, throwing black fire. | Whichever fell was called up again, until both were down for good. |
| The beast at the falling city's end | remembrance; world stage | The beast on guard | At the far end of the falling city a great beast in a ragged robe and hood kept guard, and met the Tarnished as one come to take what he held. | Hard pressed, he drew a black blade out of his own hand and fought on in black armour; when he fell, what he had guarded was loosed, and the Tarnished found themselves in a capital buried in ash. |
| Gideon, in the ashen capital | required | (his own chain's) | (his own chain's `bars_the_way` line) | He fell there, still certain of it. |
| The first lord, returned | remembrance; required | The old warrior | Before the Erdtree in the ashen capital a huge old warrior with a broken axe and a spectral lion at his back laid down the body of the king who fell there, watched it turn to gold dust, and turned to the Tarnished as to a fellow warrior. | Midway he killed the lion at his back, threw off his armour and fought on with bare hands under another name; beaten, he gave the Tarnished a warrior's praise. |
| The two within the Erdtree | remembrance; the end | Within the Erdtree | Within the Erdtree a broken figure hanging from a great arc of light came down and rose as a red-haired man with a hammer, his body cracked through like stone. | When he fell, a beast made of stars took up his body as a sword and fought on in a place of mist and still water; when it fell too, nothing stood between the Tarnished and the Elden Ring. |
| The antlered spirit under the east | remembrance | The antlered carcass | Under the earth, once fires were lit on the pillars of the woods there, a way opened at the carcass of a great antlered beast into a dark place apart, where it rose and fought, treading the air. | (none) |
| The creature past the lake of rot | remembrance | The thing in the cavern | In a cavern far under the earth, past the lake of rot, a vast creature with a skull for a head, an insect's wings and a long tail strung with shining stones came down out of the dark. | (none) |
| The dragon of the dead prince's dream | remembrance | The dragon in the dream | In a dream entered at the side of the woman who lay beside the dead prince, among the great roots under the earth, a vast black dragon came down in lightning. | When it fell, the dream ended. |
| The omen of the blood palace | remembrance; world stage | The lord under the earth | At the top of a palace under the earth, before a great cocoon with a withered arm hanging from it, a horned omen in dark robes spoke fondly to what lay within, then bade the Tarnished welcome to the house he was founding. | Dying, he still spoke of the reign he meant to found. |
| The swordswoman of the Haligtree | remembrance | At the Haligtree's roots | At the roots of the Haligtree a red-haired woman in a winged helm, with a blade for a right arm, rose from her seat and spoke of a long dream. | Beaten once, she rose again out of a scarlet bloom with wings of rot; beaten twice, she owned the Tarnished's strength. |
| The old dragon in the storm | remembrance | The dragon in the storm | At the still heart of the storm about the falling city a huge old dragon with two heads, and the stumps of others, sat motionless, and rose in lightning when the Tarnished came near. | (none) |

**Notes on the rows.**

- **Gideon** has his own chain (§20), and his facing is its `bars_the_way` step, already a seen step (P13). On the
  main road the same step is shown, by the telling link of O212; only the line as felled is new, and it leans on
  the line above it ("told them the throne was not to be taken").
- **Others who are also people met.** The academy's queen is met calm after her fall; that is her own chain's
  matter (her profile, the Engine's), and the main road's step ends at her fall. The beast at the falling city's
  end may be known to the player from a far sanctum (§22); neither chain's lines say so. Personas who turn hostile
  (Patches, Blaidd, Alexander, Varré) are on their own chains only: none is a great foe by the rule.
- **The page's names.** Six of these foes are named by the game in two stages (the serpent and then the man; the
  beast and then the blade; the old warrior and then his other name; the red-haired man and then the beast of
  stars), or stand beside another step under a different name (the bridge and the thrones; the warrior of light
  and the old warrior). For the Engine session: a step shows the name of the bar first seen until a later bar is
  seen in play, and never a name from the roster ahead of the fight.
- **A known edge.** A fight ended in very few blows can skip what a line as felled tells (the castle lord's arm,
  the pair's rising again). Left as it is: the lines tell the fight as the game stages it.
- **The last step** is one step for two fights, since a death in the second sends the player back to the first.
- **Sources.** `primer/wiki/H-bosses-merchants.md` for the eleven who speak, `primer/wiki/I-great-foes.md` for the
  rest and for looks. Some details rest on general knowledge of the fights and are owed to play: the bridge and
  the horns of the omen there; the cocoon and the arm before the omen of the blood palace; the head and wings of
  the creature past the lake of rot; the robe, hood, blade and armour of the beast at the falling city's end; the
  seat and helm of the swordswoman.
- **Second reading.** Two passes (batch 10): 24 points on the first, all taken or answered from the research; on
  the second every changed line passed but Gideon's, which was rewritten.

**Still to write, as a sheet for the Engine session (K99):** the `road` line for each state of a boss with more
than one (the omen at the bridge and the king at the thrones; the queen before and after her fall; the beast in
its sanctum and at the city's end; Gideon), and the substance of the seen fields, from H. Seeds are the Engine's.

### Later (2026-12-11): the owner's answer, and twenty-four more foes

The owner settled O216's open point the same day: "The ones that are part of quests and progression and story."
That is wider than the rule above, and replaces it. A foe is on the main road on any one of three grounds:

- **progression**: its fall opens a way onward (a region, or a place the road or a character's road must pass),
  or the road to the ending requires it;
- **quests**: a character's road sends the Tarnished against it, runs through its fight, or turns on its fall;
- **story**: it leaves a remembrance.

The nineteen above stand, each on the first or the third ground. The research run of `primer/wiki/J-more-foes.md`
(49 pages) read the foes the other grounds add and looked for more; twenty-four are added, forty-three in all.
The column says whose road each is on. Rules as above; every line rests on what J holds, and the second reader
(batch 12) checked each against it: twelve lines and four titles reworded, six details kept that J does hold.

| Foe (our name for it) | On the road by | Title | As faced | As felled |
|---|---|---|---|---|
| The wolf in the academy | progression | The red wolf | In a hall of debate within the academy a giant red wolf barred the way further in, leaping about and casting sorcery. | It fought with a blade of gold light held in its jaws; when it fell, the way on to the courtyard lay open. |
| The knight at the royal manor | progression; quest (Ranni) | The knight of the manor | On a round court floored with water behind the royal manor in the lake country, the ghostly figure of a mounted knight with a polearm barred the way, casting sorcery. | Beaten, the figure was gone, and a door led on from the court to the land behind the manor. |
| The wyrm on the climb | progression | The wyrm on the precipice | At the top of a cliff of ruins and caves north of the lake country a great wyrm came against the Tarnished with fire and a great blade. | It fell, and from the far mouth of its cave a way led up to the plateau. |
| The sentinel at the capital's gate | progression; quest (Corhyn, Goldmask) | The sentinel at the gate | On the road before the gate of the capital a huge knight in golden armour sat a huge horse, with mace and shield, unmoving until it saw the Tarnished. | Hard pressed, it called down red lightning; when it fell, the road to the capital's gate was clear. |
| The one in the manor's temple | progression; quest (Rya) | The one in the temple | Halfway through a temple in the depths of the manor on the mountain a figure appeared, with a thin sword and black fire. | Midway he swelled up and rolled his whole body at the Tarnished; when he fell, something lay on the altar where he had appeared. |
| The omen in the sewers | progression; quest (Hyetta) | The omen under the capital | In a cathedral at the bottom of the sewers under the capital an omen with a three-pronged spear came against the Tarnished. | (none) |
| The commander in the snow | progression | The commander in the snow | High in a castle on the snowbound mountaintops a tall old knight in heavy armour, with a false leg and a halberd that was also a standard, raised the standard, and two ghostly knights came to fight for him. | With the two gone he came on himself, in frost and lightning; when he fell, the way to the castle's far tower was open. |
| The knight below the Haligtree's town | progression | The knight below the town | Below the town in the Haligtree's boughs a mounted knight with a polearm barred the way down, loosing great arrows of sorcery from the first. | The knight fell, and the way down to the Haligtree's lower part lay open. |
| The gargoyles at the falls | progression; quest (D's twin) | The gargoyle at the falls | In a great hall with a waterfall, deep under the earth, a gargoyle with a greatsword leapt down the falls at the Tarnished. | A second joined it midway, with a twin blade; when both had fallen, a coffin stood at the back of the hall. |
| The silver double | progression; quest (Ranni) | The silver double | In a ruined temple of the city under the earth a silver puddle lay still, and rose as the Tarnished's own double when they came near, armed as they were. | When it fell, a bridge lay beyond to the woods of that city. |
| The beast at the headland castle | quest (Irina, Edgar) | The beast with the sword | At the far end of the castle on the southern headland a wild man-beast with a crimson mane came at the Tarnished with a great sword. | It fell, and left a great sword behind. |
| The prisoner of the hound's gaol | quest (Blaidd) | The prisoner of the gaol | Within an old stone gaol in the south of the grassland the Tarnished faced the prisoner kept there. | (none) |
| The mariner at the drowned village | quest (D) | The mariner on the pond | On the pond of a drowned village in the east of the grassland a hunched skeleton dressed in lace rode a ghostly boat, with a long horn, and skeletons rose to fight for it. | It could fade and come back elsewhere; when it fell, it left Deathroot behind. |
| The champions among the roots | quest (Fia) | The warrior among the roots | In a hollow among the great roots under the earth a lone ghostly warrior, nameless, stood out against the Tarnished. | Others followed: a ghostly sorcerer under Rogier's name, then a knight who cast skulls and a deathly mist, with two more nameless ones, until all were down. |
| The lord of the shaded castle | quest (Patches) | The shaded castle's keeper | In the hall at the top of a shaded castle between the mountain and the plateau a fierce man with a great sword and a shield of briars waited. | He made his sword fly and strike of itself, and fell in his own hall all the same. |
| The witch's dragon | quest (Ranni) | The dragon of sorcery | A dragon that fought with sorcery came against the Tarnished. | It bit a blade of cold light into being, and fell before a cathedral on a moonlit plateau far above the lake country. |
| The commander in the swamp | quest (Gowry, Millicent) | The commander in the swamp | In a clearing ringed by gnarled trees at the heart of the rotting swamp in the east a man with a standard for a halberd called up ghostly soldiers and hung back behind them. | He called up larger ones before the end; when he fell, he left a needle of gold behind. |
| The assassin in the catacombs | quest (Rogier) | The assassin in the catacombs | Behind a false wall in catacombs of the lake country a quick, dodging knife-fighter set on the Tarnished. | It fell, and left behind the mark of a blade. |
| The shadow under the earth | quest (Ranni) | The shadow in the cave | In a cave under the earth, on the witch's errand, a wolf-like swordsman in the very likeness of Blaidd set on the Tarnished. | (none) |
| The keeper of the cellar | quest (Sellen) | The keeper of the cellar | In the cellar of ruins in the grassland a huge man in a helm shaped like a pumpkin barred the way. | He fell, and a room lay open beyond. |
| The chiefs in the sea cave | quest (Boc) | The sea cave's chiefs | In a sea cave on the grassland's shore two demi-human chiefs with knives set on the Tarnished. | They fell, and among what they left were someone's sewing things. |
| The knight in the crystal cave | quest (Latenna) | The crystal cave's knight | In the last chamber of a crystal cave under the lake country's southern ridge a man who went on all fours, with a large curved sword, set on the Tarnished. | He fell, and the cave's far end opened on a shack. |
| The one with the cleavers | quest (Nepheli) | The one with the cleavers | Up the hill from a village in the south-west of the lake country, over a stone bridge, a figure with two saw-toothed cleavers set on the Tarnished. | (none) |
| The one above the windmills | quest (Millicent) | The one above the windmills | At the very top of a village of windmills on the plateau a figure set on the Tarnished with a twin blade and black fire. | (none) |

**Notes on the added rows.**

- **Left off, and why.** The two omens on the bridge to the tower east of the capital (no one's road, and the
  tower only wakes runes: the research itself calls the ground weak). The two constructs under the manor on the
  mountain (no one is found there and no road waits on their fall). The other three mariners (only the one where
  D stands is on a road; the rest leave Deathroot and no more). The first foe of all, in the chapel where the
  game begins (a fight meant to be lost, on no road). Each has the plain step of the second chain.
- **On their own chains, as Gideon is.** Patches in his cave is the first step of his own chain (§20), and the
  other personas' fights are theirs. Named invaders stay held with bodies found, for Lodestar's finding.
- **Two places, one foe.** The dragon can be first faced among the towers behind the royal manor, where it flies
  off when hard pressed, or only at the cathedral; its line as faced names no place and its line as felled names
  the only place it can fall.
- **The same knight twice.** The ghostly knight at the royal manor and the knight below the Haligtree's town are
  two steps; the game's bars give them one name, and no line says more.
- **Names in lines.** Two lines name a person, each because the fight itself shows it: Rogier's name stands on the
  bar of the sorcerer among the champions (the line does not say he is dead: he may still sit in the Hold), and
  the shadow under the earth wears Blaidd's likeness, which any player on the witch's errand knows.
- **What was left behind** is told where a character's road turns on it (the needle, the sewing things, the mark
  of a blade, Deathroot, the thing on the altar), in plain words and never by its name.
- **Owed to play.** Most pages are guides to the fights and give no opening moment, so several lines as faced
  say only where the foe stood and what it was.

## 25. The bosses who speak: a `road` line for each state (drafted 2026-12-11)

For the Engine session (K99 c): DESIGN §9.10 prepares a boss's short combat lines ahead of its fight from a block
that holds its identity, its voice and "the active stage's `road`". These are those `road` lines for the bosses who
speak (`primer/wiki/H-bosses-merchants.md`, section A), in the second person like the personas'. The states are
proposals, as in §22; their `when`, the seeds and every other field are the Engine session's.

What the lines keep, beyond §1's rules:

1. **Whatever is in a line may come out in the fight.** So a line holds only what the boss knows and would voice
   at that state. The omen at the bridge is never told he is the capital's king, nor the king that he fought at
   the bridge: the game shows the likeness and says nothing, and so do we. The beast at the city's end is tied to
   the sanctum only in the one line the game itself opens on (the ninth feeding).
2. **Stance, not speech.** Each line gives the boss's stance in our own words; where a first wording ran close to
   a spoken line, the second reader faulted it and it was loosened.
3. **Only what the research holds.** Three clauses that rested on memory of the game were cut (the king's charge
   against the Tarnished, who raised the Haligtree, the old warrior naming the dead king his son).

| Foe (our name) | State | What sets it | `at` | Talk | `road` |
|---|---|---|---|---|---|
| The omen who bars the storm castle | `at_the_bridge` | (base) he bars the castle's approach | `stormhill` | refuse | "You hold the bridge before the storm castle against all who come seeking lordship. This Tarnished is one more of them, and you mean to end their climb here." |
| The omen who bars the storm castle | `at_the_outer_wall` | the capital's outskirts reached; he waits there in a commoner's shape | `altus` | refuse | "You wait below the capital's outer wall in a common man's shape, for any who come near with designs on the city. This Tarnished has, and you turn on them." |
| The capital's king | `at_the_thrones` | (base) he stands before the thrones | `leyndell` | refuse | "You are king of the capital and the Erdtree's defender. This Tarnished has come for the thrones you guard; you hold their kind unworthy, and the demigods traitors." |
| The capital's king | `beaten` | he has fallen and lies by the thrones, until spoken to | `leyndell` | open | "You lie beaten and dying beside the thrones you guarded. You hold that the Erdtree admits no one, and that this Tarnished, a fool, will fail before it." |
| The storm castle's lord | `in_his_court` | (base) | `stormveil` | refuse | "You are lord of the storm castle and count yourself heir of the golden line, mighty by limbs taken from others. You mean to crush this worthless Tarnished." |
| The storm castle's lord | (second part) | he has taken the dragon's head for an arm | `stormveil` | refuse | "You have cut off your own arm and set a dragon's head in its place, and you exult in it, and praise the dragon whose head it was." |
| The academy's queen | `among_her_scholars` | (base) she drifts in the great library | `raya_lucaria` | refuse | "You drift in the academy's great library with the amber egg, among young scholars you bring to birth anew. You hush the intruder among them as you would a child." |
| The academy's queen | `after_the_fight` | she has been beaten; she sits in the library and fights no more | `raya_lucaria` | open | "You sit in the academy's great library, cradling the amber egg. You take this Tarnished for a child who might be born again of it, and you offer that gently." |
| The general in the east | `at_the_festival` (story only, never voiced) | (base) the festival is on | `caelid` | refuse | "The rot has taken your mind and your speech. You roam the dunes beyond your castle on your small horse, and you fall on whatever comes against you." |
| The manor's lord on the mountain | `in_the_serpent` | (base); he speaks only once his face has shown | `gelmir` | refuse | "You are the manor's lord on the mountain, one body with a great serpent. You mean to swallow the gods, and would take this Tarnished into your household for it." |
| The omen of the blood palace | `at_the_palace` | (base) | `underground` | refuse | "You stand atop your palace under the earth, before the cocoon of the one you mean to raise to godhood and reign beside. You welcome this Tarnished as a host." |
| The swordswoman of the Haligtree | `at_the_roots` | (base) | `haligtree` | refuse | "You have sat long at the roots of the Haligtree, as in a dream, waiting. You are your twin's blade, and you rise against this Tarnished." |
| The swordswoman of the Haligtree | (second part) | beaten once, she has risen in bloom | `haligtree` | refuse | "Beaten down once, you have risen again in a bloom of scarlet rot, and you turn the rot itself on this Tarnished." |
| The old warrior | `returned` | (base) he stands before the Erdtree in the ashen capital | `leyndell` | refuse | "You were the first lord, driven out long ago, now come back to the Erdtree. You have laid this city's dead king to rest. The crown goes to the stronger." |
| The old warrior | (second part) | he has killed the lion at his back | `leyndell` | refuse | "You have thanked and killed the beast that rode your back and held your fury down, and cast off your armour. You fight bare-handed now, under your old name." |
| The beast at the falling city's end | `guarding` | (base) he guards at the city's end | `farum_azula` | refuse | "You guard the death entrusted to you, at the falling city's end. Part of it was stolen from you once, and you mean to keep the rest from every hand." |
| The beast at the falling city's end | `guarding`, a second line | the same, once the Tarnished has fed him for the ninth time in his sanctum | `farum_azula` | refuse | "You know this Tarnished: they fed you in your sanctum. You cannot understand why they of all people have come to take what you guard." |
| The beast at the falling city's end | (second part) | he has drawn the blade | `farum_azula` | refuse | "You have cast off your guise and drawn the blade of death, and you fight now as its keeper, in earnest." |

**Notes.**

- **Talk.** Only two states are calm: the king as he lies beaten (he speaks once, and dies when spoken to: the
  Engine session's to decide whether that is a talk or his scripted lines alone), and the queen after her fight
  (O45: she is met calm, and offers rebirth; her further states, moved aside during the sorceress's road, are not
  drafted).
- **Second parts.** Four foes speak again when the fight turns, and a line for each is given, marked "(second
  part)". Whether the block can change with the fight (by the bar shown, or a part reached) is the Engine
  session's; if it cannot, the opening line still fits and the second is dropped.
- **The queen's second fight is not hers** by the research (a guard set over her, in which another speaks): her
  block should not feed it. **The manor's lord** speaks only once his face has shown, on the second bar.
- **The general, and the owner's rule on voices (2026-12-11).** Asked whether the general should speak in words,
  the owner answered: "Does Radahn even have a voice? If it doesn't have a voice sample then it can't speak. We
  are not going to make bosses speak that do not have any voice sample to work with." And then: "but if it's
  otherwise a conscious entity, that would be capable to speak, it can still be allowed to have lines as
  memory/story." The wiki's page for him lists no voice actor and no line of his own, only roars
  (`primer/wiki/I-great-foes.md`). So his row stays, marked story only: it is never voiced. Lore's reading of
  "lines as memory/story", told to the owner and open to correction: written lines only, for the journey page's
  record and for what is remembered of him. The line still gives him no speech, because the story's own people
  say the rot took his mind (Jerren's line, §22). Every other boss with a row above is voiced in the game by the
  research (H, section A).
- **Other silent foes who could speak** (the first of the two within the Erdtree, the knights and commanders of
  §24, the shaded castle's keeper, the hooded ones) may be given story lines by the same rule. None is drafted
  until the Engine session settles what shape an unvoiced line takes; the research gives them no words.
  *Later the same day (K106):* the rule is O217, for bosses only, and no new kind of line is needed. A silent
  foe's written lines are the ones that exist already: its step on the main road (§24), its profile's story and
  what others remember of it. A text line shown in a fight counts as speaking and is not shown. So nothing more
  is drafted for the silent foes until a need shows.
- **Gideon** is not here: his own chain's `bars_the_way` stage (§11, P13) is his state as a foe, and its `self`
  line stands.
- **No line at all:** beasts, dragons, giants and constructs (the giant at the forge, the second of the two
  within the Erdtree, the four great beasts of §24), as the note of 2026-11-09 has them; and, until story lines
  are drafted, the capital's warrior of gold light, the two in the falling city and the lesser omen under the
  capital.
- **The cap.** A `road` is capped at 30 words by the content rule (the Engine session, K102). Eleven lines first
  ran longer and were cut to it the same day, by trimming only: nothing was added after the second reading.
- **Second reading** (batch 11): fourteen lines read against H; nine reworded, and the second parts added on its
  finding and read in their turn (batch 11b): three reworded to what the research holds.

## 26. The 80-word cap: Ranni and Melina reshaped; the voice's file (2026-12-11)

For the Engine session (K134, B, C, A and D). The engine keeps a character's open `self` lines to 80 words at any
one stage (lint KN7), and past that the newest are dropped. As §18 drafted them, Ranni's lines came to 106 words at
`in_service` and 278 by her last stage, and Melina's to 97 at `plateau_told` and 185 at the tree's door. The cap
stands. This section replaces §18's table for the two; its notes and rules stand, and §20's lines for the player
are not under the cap and do not change.

**The rule of the reshaping.** A stage's `road` is in every prompt of that stage, beside the `self` lines. So:

1. **The road holds the state:** where the character is now and what is happening now.
2. **The `self` lines hold what was told or done and must stay known,** each as short as it can be and still
   true, and each ended where a later line restates it.
3. **A stage set by an optional talk owns no road** (`past_told`, `wolf_told`, `plateau_told`): the talk may come
   late, and the road must stay the road of the state it falls in.
4. **A road has no level and no lexicon guard,** so each road is safe at its own stage by itself.

The roads below are Lore's proposals, each within the thirty-word cap; where none is given the Engine session
writes it from the line, as before.

### Ranni

Stages in file order: the church, `in_tower`, `sent_away`, `in_service`, `asleep`, `star_fallen`, `gone_ahead`,
`body_seen`, `doll`, `past_told`, `wolf_told`, `shadow_dead`, `pledged`; `drugged` falls among the tower's stages.

**A new stage, `gone_ahead`,** set when the blade is handed over (the lead `ranni.blade_given`): she gives a
gift in return, leaves her own tower and is not met again until the doll. Without it the
stage after the handover would still say that she waits in her tower for the treasure.

| Stage | Road |
|---|---|
| `in_tower` | "You have received this Tarnished in your tower under your own name." |
| `sent_away` | "This Tarnished came to your tower on another's errand, and you have sent them away." |
| `in_service` | from the service line |
| `asleep` | "You sleep in your tower, as you warned this Tarnished you would." |
| `star_fallen` | "The general in the east has fallen and a star with him, and the way into the hidden city lies open. You wait in your tower for the treasure." |
| `gone_ahead` | "This Tarnished brought you the hidden city's treasure. You have left your tower, and gone on alone." |
| `body_seen` | none: it takes `gone_ahead`'s |
| `doll` | "You travel as a small doll with this Tarnished, who serves you. A shadow waits further along the river under the earth, and you want them to destroy it." |
| `past_told`, `wolf_told` | none: they take `doll`'s, or `shadow_dead`'s if the talk comes late |
| `shadow_dead` | "You travel as a small doll with this Tarnished, who serves you. They destroyed the shadow that waited under the earth." |
| `pledged` | "This Tarnished came to you on the moonlit height and put the ring on your finger. You have taken them as your consort, and promised to meet them again." |
| `drugged` | "This Tarnished gave you a draught that was meant for you. You woke grieved and angry, and you have ordered them out of your tower." |

| Line | Level | Open | Text | Words |
|---|---|---|---|---|
| the bell | 2 | from `in_tower` until `gone_ahead`, if the bell was taken at the church | "The witch who gave this Tarnished a bell at the ruined church was you." | 14 |
| the errand | 3 | during `sent_away` | "This Tarnished came to you seeking death's brand. You owned your part in the Night of the Black Knives, and you told them the brand lies on the body you cast off, not on you." | 35 |
| the Night, kept | 3 | from `in_service` on, for good, if she had sent the Tarnished away | "You owned to this Tarnished your part in the Night of the Black Knives." | 14 |
| the service | 2 | from `in_service` until `gone_ahead` | "You have taken this Tarnished into your service, beside your three: Blaidd the half-wolf, Iji the smith and Seluvis the preceptor." | 21 |
| the task | 2 | from `in_service` until `gone_ahead` | "This Tarnished's task is to find the treasure of a hidden city under the earth. You have not said what it is for." | 23 |
| the body | 3 | from `body_seen` until `past_told` | "You gave this Tarnished the means to climb the tower over the lake. Your first body lies dead at its top, and bore death's brand." | 25 |
| her past | 3 | since `past_told` | "You told this Tarnished your past: Two Fingers of your own meant you to be god after the queen, and you refused them; you killed your first body with a stolen piece of the Rune of Death. The Fingers have been your enemies since; the shadows are theirs." | 48 |
| the wolf | 3 | since `wolf_told` | "The Fingers made Blaidd to serve you as they meant; they failed, for he has been yours." | 17 |

Open together on the longest path (the bell taken, sent away first, every talk held): `in_tower` 14, `sent_away`
49, `in_service` to `star_fallen` 72, `gone_ahead` 14, `body_seen` and `doll` 39, `past_told` 62, `wolf_told` to
`pledged` 79.

- **Now only in a road:** her name's line, the first `sent_away` line, `star_fallen`, the doll and the shadow she
  wants destroyed, the shadow's fall, the pledge, the draught.
- **Shortened:** her past (74 words to 48, with the shadows' sentence joined to it; "To be free of them" was a
  gloss the record does not hold, and goes), the wolf (22 to 17).
- **Lost, knowingly:** after `past_told` no line says where her first body lies or that the Tarnished saw it; after
  `gone_ahead` her three are not named in her lines, and the bell is not owned to; the shadow's fall is known at
  `pledged` only by what the lived journey keeps of earlier roads.
- **Kept on purpose:** her part in the Night, once owned to this Tarnished, stays owned for good: with the
  errand's line ended she could otherwise deny it.
- **`drugged`** leaves the service and the task open beside a road that orders the Tarnished out, as before.

**Her name (D).** From `in_tower` every stage carries the identity line "You are Ranni." and nothing more: the bell's
line owns the church, and the roads say the rest.

**Her five hidden ties (C).** Each opens once, from inside; the entry's own criteria still apply.

| Tie | Opens | Why there |
|---|---|---|
| the manor (`lore.places.liurnia.manor`) | `since('in_tower')` | she is met under her own name on the manor's own ground |
| the moon (`lore.powers.moon_and_stars.stars#moon`) | `since('in_tower')` | the same |
| her mother (`lore.figures.carian.rennala`) | `since('in_service')` | her counsellor names her the first heir of the royal line while she is served (his page); the kinship itself is shown in the academy's fight |
| the people of the night (`lore.peoples.ancients.night_folk`) | `since('in_service')` | she sends the Tarnished to their city, whose line §18 opens there |
| the stilled stars (`lore.powers.moon_and_stars.stars#stilled`) | `since('star_fallen')` | while her own servant searches in vain she does not tell the cause; it opens with the general's fate |

### Melina

Stages in file order: the grace, `accord`, `hold_shown`, `plateau_told`, `parted`, `door_refused`, `own_choice`,
`at_forge`, `forsaken`.

| Stage | Road |
|---|---|
| `accord`, `hold_shown` | from the accord's line |
| `plateau_told` | none: it takes the road of the state the talk falls in |
| `parted` | "In the capital you took your leave of this Tarnished's company. They keep the steed and what you do with their runes, but you no longer travel at their side." |
| `door_refused` | "The Erdtree has refused this Tarnished. You came back with the token for the second great lift, and ask to be brought to the giants' fire: the Erdtree must burn." |
| `own_choice` | "You have told this Tarnished that you will provide what the giants' fire needs; and that, whoever set you on this road, you walk it now by your own choice." |
| `at_forge`, `forsaken` | from their lines |

| Line | Level | Open | Text | Words |
|---|---|---|---|---|
| the accord | 0 | from `accord` until `parted` | "This Tarnished has agreed to your bargain: you make strength of their runes, as a maiden would, and they are to bring you to the Erdtree. You gave them the whistle that calls the horned steed." | 36 |
| the Hold | 1 | during `hold_shown` | "You have brought this Tarnished to the Roundtable Hold." | 9 |
| what she told | 2 | since `plateau_told` | "You have told this Tarnished that your mother, long ago within the Erdtree, set you your task, and that it alone keeps you in the world: you were burnt, and have no body. You do not say who she was." | 40 |
| the plea | 2 | from `parted` until the flame is taken or the forge reached | "If this Tarnished speaks of seeking the flame of frenzy beneath the capital, you ask them to leave it be: to you it is ruin without limit, which spares neither the living nor their minds." | 35 |
| the forge | 3 | during `at_forge` | "At the giants' forge you mean to ask this Tarnished to take on themselves the wrong of burning the Erdtree, and to give yourself to the fire so that it catches." | 31 |
| forsaken | 3 | during `forsaken` | "This Tarnished has taken the flame of frenzy into themselves. You are leaving them, and you have sworn to bring them their death, as that flame's lord." | 27 |

Open together: `accord` 36, `hold_shown` 45, `plateau_told` 76, `parted` to `own_choice` 75, `at_forge` 71,
`forsaken` 67.

- **Now only in a road:** the parting; the door, the token and the asking for the giants' fire (level 3, safe at
  that stage: it needs the capital's king fallen, and she asks it there); her own choice (level 3).
- **Shortened:** what she told on the plateau (52 words to 40), still saying that she does not name her mother.
- **Lost, knowingly:** from `parted` on no line states the first bargain (the roads say what stands now, and keep
  the steed and the runes); `own_choice` loses "for the world it leads to".

### The voice in Yura's body

The Engine session gives the voice a file of its own (K134 A). It exists at one stage, `taken`: the body stands by
the ruins on the Mountaintops, and is gone once the Tarnished has taken the flame of frenzy. Every field is read at
that stage alone, level 3. Its `self` line is §17's and its line for the player §20's. He looks exactly like the
hunter, so the appearance is the hunter's; a player who never met the hunter is told only that the body is a dead
man's. His refrain, his words for the hardship and the lordship, and what he says of sparing someone are kept out
of every field.

| Field | Value |
|---|---|
| what it is (O193) | one who speaks from a dead man's body, an envoy of the flame of frenzy |
| whom it serves (O193) | the flame of frenzy |
| `what_they_are` | "One who calls himself Shabriri, speaking from a dead man's body: fervent, courteous, and sure of his cause." |
| `role` | "an envoy of the flame of frenzy, in a dead man's body" |
| `appearance` | "A warrior in the arms and armour of a far country." |
| `summary` | "One who calls himself Shabriri, met on the Mountaintops in a dead man's body, who urges the Tarnished towards the flame of frenzy." |
| `personality` | "Fervent, courteous and persuasive. Speaks with a preacher's certainty, and no doubt of his cause." |
| `honesty` | "truthful: says outright that the body is another's and what it would have the Tarnished do; that the body was given is its own account" |
| `claims` | "Says his name is Shabriri, and that the man whose body this was is dead and gave the body up to him." |
| `seeks` | "See this Tarnished take the flame of frenzy, and be its lord" |
| `ties` | "The dead man whose body he wears" |
| `allegiance` | "the flame of frenzy, and the Three Fingers beneath the capital" |
| `subjects` | "the flame of frenzy, and what it would burn away"; "the Three Fingers, shut away beneath the capital"; "the way down under the capital" |
| `stirs` | "talk of the flame of frenzy"; "a Tarnished on the road to the giants' fire" |
| `deflections` | "That is a small matter. The flame is not."; "Leave that. There are greater things to speak of."; "Ask me rather of the flame." |
| `greet` | "Ah. You have come."; "There you are, Tarnished."; "Come closer, Tarnished." |
| `beckon` | "Tarnished. A word."; "Hear me, Tarnished."; "A moment, Tarnished." |
| voice | register formal; `cadence` "Warm and unhurried, rising to fervour when he speaks of the flame."; `diction` "Courteous, formal words, with a preacher's weight on them."; `deflection` "Sets the question aside as a small thing, and returns to the flame."; `openers` "Ah", "Now"; tic "The flame waits for you"; `address_forms` "Tarnished"; pronoun "he" |
| `[belongs]` | no ground, no kinds; ties from inside to `lore.powers.frenzy.yellow_madness` (its own line and the part on what the flame promises) and to `lore.powers.frenzy.three_fingers`. The part on the first sufferer is not tied: that he is that man is an item's word, not his |

### Second reading (batches 19 and 19b)

The reshaped lines, the roads and the profile were read against the research and the wiki's pages. Taken: the
three talk stages own no road; the shadows' sentence went back into a `self` line; "To be free of them" went; the
Night is kept for good; the stilled stars moved from `in_service` to `star_fallen`; the profile lost "glad to be
found at last", a claim to speak for the flame, a subject of lordship that no line grounds, and the tie to the
first sufferer, and says "a dead man" where it said "a dead hunter". The last sentence of her past is in the
perfect, since her own Fingers may be gone by the pledge. Checked on the page and kept: the mother's tie at
`in_service` (the counsellor's own page holds the reason; `primer/wiki/A`, iji, Later). One line for the player
is new, for `gone_ahead` (§20, Ranni), in the second reader's wording: it calls what she gives a gift, since its
use is learnt only at the tower.

Later (2026-12-11, sheet P26, the batch as built). §28 changes Melina's lines on herself and four roads, and
Ranni's road after the shadow, her greetings by stage and one tie.

## 27. Batches 16 and 17 as built: what sheet P25 changes (2026-12-11)

Hewg, Enia and Jar Bairn (§16) and Iji and Yura (§17) are built, and sheet P25 read them. What it changes here:

- **Two lines reworded by the Engine session for the cap, and taken.** Hewg's promise reads "as long as" where
  the draft had "for as long as", to come to 80 words exactly at `unbound`. Iji's line at `wolf_gaoled` is the
  shorter one now in §21's table, which is also the stage's road: the draft's 47 words came to 90 beside his two
  open lines. Nothing it said is lost: that the reason is given when asked, whose gift Blaidd was, and that his
  own wish does not settle it. Both tables above hold the new wording.
- **The cap, stage by stage.** The lint counts the open `self` lines at its test states only, and a stage on a
  step that has no number yet is in none of them. Walked by hand over every stage of every file, two stages pass
  80 words, and each silently loses its last line in play:
  - Enia `refused`: 106 words; the answer to how the thorns could be burnt is dropped. Her line "The Erdtree has
    refused this Tarnished. The Fingers are still..." is word for word the stage's road, so as a `self` line it
    ends: the road holds it (§26's rule), and the two answers come to 76.
  - Gowry `back_trading`: 84 words; his pride in the girl is dropped. "The girl is well enough to walk, and has
    gone north..." is word for word the stage's road, and ends as a `self` line the same way: 57.
- **Hewg's greeting by stage.** "Hm. Another Tarnished." is right on the first day and at `forgetting`, and wrong
  between them, where he has promised this Tarnished his work. `task_named` sets `greet` to "What d'you want?" /
  "Hm. You again." / "Got arms for the anvil?", kept at `unbound`; `forgetting` sets the profile's own again.
- **Where they are.** A stage's `where` is not kept by the stages after it. Iji never leaves his anvil, so his
  five later stages each say "at the anvil by the road to Caria Manor"; Yura at `dragon_dead` is still "under a
  ruined road by the lake".
- **Iji's first line for the player stands.** By his page he gives his name at the first meeting and says he
  once served the royal house; that he serves it still, and whom, he keeps until `in_service`.
- **"Since" reads the file's order** (added the same day). `since('stage')` holds at every later stage in the
  file whether or not that stage was ever reached, so a line that tells of something done with this Tarnished
  takes the stage's own flag as well wherever a later stage can be reached past it. Four built lines gain it:
  Iji's `sent_by_wolf` and `in_service`, Blaidd's `sworn`, and Boc's `as_he_is`, which becomes
  `during('told_beautiful')`. A rule for every later draft: each "from this stage on" in the tables above means
  "once it has happened", and is built so.

## 28. Batch 18 and the voice's file as built: what sheet P26 changes (2026-12-11)

Ranni and Melina (§26) and the voice in the hunter's body are built, and sheet P26 read them with a second
reader (batches 21 and 21b), who held every stage against the wiki's pages again. The pages showed more than
the earlier readings had taken from them.

### What the Engine session built differently from §26, and why (all taken)

- The half-wolf's talk is a flag on a line, not a stage: it shows nothing of its own. Ranni has 13 stages, Melina
  10; a file may hold 16.
- `star_fallen` holds only while she is not asleep, and sets her awake again for the stages after it.
- Steps that stand at their change and not at a meeting: the sleep, the treasure given, the body found, the
  shadow destroyed.
- Its own roads: Ranni `in_service`; Melina `accord`, `at_forge`, `forsaken`; and a last stage `burnt` for §20's
  line "The fire", with talk refused.
- The voice has one stage and no race tag. Melina's tie to the fire monks' watch opens during `door_refused`,
  `own_choice` and `at_forge` only.

### Melina: three talks, where §26 had two

Her page has an early talk about herself, chosen by the player at a grace before the first castle; the
plateau's; and the one after the voice in the mountains. §26's line "what she told" put the early talk's matter
on the plateau, and its `own_choice` road held a promise she makes elsewhere.

| What | Level | Open | Text | Words |
|---|---|---|---|---|
| her story, if asked | 1 | from `accord` until the plateau talk | "If this Tarnished asks about you, you say that you are looking for a task your mother gave you inside the Erdtree, ages past, and for why you remain in the world, burnt and with no body. You do not say who she was." | 44 |
| what she told (replaces §26's) | 2 | once the plateau talk is had | "You have told this Tarnished that the Erdtree's foot is where you were born and your mother set you your task, and that you have yet to learn why you live on, burnt and without a body. You do not say who she was." | 44 |

| Stage | Road |
|---|---|
| `at_grace` | "You have come unasked to a Tarnished resting at grace, offering an accord: strength from their runes, for passage to the Erdtree's foot." |
| `hold_shown` | "You travel with this Tarnished towards the Erdtree, and come to them when they rest at grace. You have brought them to the Roundtable Hold." |
| `own_choice` | "What the giants' fire needs, you will provide. You have told this Tarnished that your mother set you on this road, but you walk it now by your own choice." |

| Stage | The line for the player (replaces §20's) |
|---|---|
| `plateau_told` | On the plateau she said that she had been born at the foot of the Erdtree, where her mother set her task, and that she had yet to learn why she lived on, burnt and without a body of her own. |
| `own_choice` | After the Tarnished had heard the voice in the mountains, she said that she went on by her own choice, whatever her mother had meant for her. |

- The Hold's `self` line ends: the stage's road says it, and the room goes to her story.
- Open together: `accord` 80, `hold_shown` 80, `plateau_told` 80, `parted` to `own_choice` 79, `at_forge` 75,
  `forsaken` 71.
- The first road loses "near the gate" (she comes at any of several graces) and the steed (given after the
  bargain is taken, not offered with it).
- `where` for `hold_shown`, `plateau_told`, `own_choice` and `forsaken`: "beside this Tarnished, at grace".
- **Owed to the cap:** after the finger reader's talk of the burning she tells the Tarnished to give no thought
  to what the fire must be fed. No line holds it at `door_refused`: there is no room there. Her road holds it
  from `own_choice`, and the forge's line after that.

### Ranni: after the shadow, after the ring, and her greetings

- **The shadow destroyed.** By her page she thanks the Tarnished, gives a key, says farewell and leaves the doll.
  §26's road had her still travelling. `shadow_dead`'s road: "This Tarnished destroyed the shadow that waited
  under the earth. You thanked them, gave them a key, and left the doll to go on alone." No `where`: she is not
  met again until the ring.
- **Her talks as the doll cannot come late.** Both are at graces before the shadow, and after it she is gone.
  §26's "or `shadow_dead`'s if the talk comes late" falls away.
- **After the ring** she is spoken to only through the small doll, at the top of her tower. `pledged`'s `where`:
  "at the top of your tower, speaking through the small doll".
- `past_told`'s `where`: "under the earth, with this Tarnished".
- **The stilled stars** open with the star's fall itself, `since('star_fallen') && world('star_fallen')`: the
  draught can be given before the general falls, and `drugged` comes after `star_fallen` in the file.
- **Greetings by stage** (`greet`; her beckonings stay):

| Stage | Lines |
|---|---|
| `sent_away` | "Thy errand is done here, Tarnished." / "Thou hast my answer." / "Still here, Tarnished?" |
| `in_service` (kept at `star_fallen`) | "Thou hast come, then." / "Ah. Tarnished." / "Well met, Tarnished." |
| `drugged` | "I have no word for thee." / "Thou art not welcome here." / "Leave my tower, Tarnished." |
| `doll` (kept at `past_told`) | "Well? Speak." / "What now, Tarnished?" / "Be brief." |
| `pledged` | "Thou art welcome, always." / "Ah. It is good to see thee." / "Thou hast come, then." |

  As the doll she answers only once spoken to several times, and is annoyed to be found out; the set is right
  from her first answer.

### The voice

His `self` line says "the man whose body this is" where §17's said "the hunter": the same change his profile
had in §26, for the same reason. "You are not the man whose body this is: he died, and gave it up to you. Your
name is Shabriri. You urge this Tarnished to seek the Three Fingers beneath the capital, take the flame of frenzy
from them, and be its lord."

Later (2026-12-11, sheet P26 §7, as applied). The stilled stars' tie is built as
`since('star_fallen') && knows('star_fallen')`: a tie is the character's own and reads what she knows of the
news. Everything else in this section is in the files as written.

## 29. The mid-game six, read against their own pages before they are built (2026-12-11)

§22's lines for Seluvis, Latenna, Albus, Jerren, Gurranq and Tanith were drafted from the first wiki check. Before
the Engine session builds them, each character's own page was read in order (the rule since sheet P26), and a
second reader held every line against the page for its stage (batches 22 and 22b). The lines below replace
§22's wherever they share a stage; a line of §22 not named here stands. Shaped as §26 has it: state in the
stage's road, told matter in `self` lines, counted by spaces.

| Persona | Stage, or what sets it | Kind | Words | Text |
|---|---|---|---|---|
| Seluvis | potion_given | road | 30 | "You have set this Tarnished an errand: a potion of yours is to reach a woman named Nepheli and be drunk by her. You have not said what it does." |
| Seluvis | pupil (new) | road | 17 | "This Tarnished has told you that Nepheli drank the potion, and in return you teach them sorcery." |
| Seluvis | cellar_owned | road | 27 | "This Tarnished found your hidden cellar of puppets and asked you about it. You owned it, and offered them one of your puppets. You teach them sorcery." |
| Seluvis | flag: the letter given (new) | `self`, level 2 | 40 | "Asked about the hidden city, an errand left to this Tarnished and the half-wolf, you sent them with a letter to Sellen, a sorceress in Limgrave who is in your debt and whom you had already set to the question." |
| Seluvis | scheme (set on interest shown) | `self`, during, level 3 | 39 | "You have let this Tarnished into a scheme to trick your lady herself: a draught that would make a puppet even of a demigod. You have asked them to find you a rare starlight of amber colour for it." |
| Latenna | trusting (set on her joining) | road | 27 | "You travel with this Tarnished as a spirit, called up where they call you, towards the far northern land you set out from, where you must return." |
| Latenna | trusting | `self`, since, level 2 | 32 | "This Tarnished showed you half of the secret token, given into their keeping by an elder of your people, and you trust them for it. You have taken leave of your wolf." |
| Latenna | trusting | `self`, since, level 2 | 11 | "Without your wolf you stay rooted wherever you are called up." |
| Latenna | trusting, until the errand is done | `self`, level 3 | 29 | "You have told this Tarnished where the other half of the token is said to lie: in a castle on the Mountaintops of the Giants, beyond the forbidden lands." |
| Latenna | errand_done | `self`, since, level 3 | 37 | "In the hidden snowfield you gave a great sister of your people the droplet you carried, to renew your people. Your errand is done. You fight on beside this Tarnished, and would lie by your wolf afterwards." |
| Albus | token_given | `self`, during, level 2 | 62 | "You have given this Tarnished your half of the secret token, the key to the haven your people seek. You asked that it be kept from those who destroyed your village, and given to Latenna, a young woman of your people, if they meet her. Your legs are giving out, as with all your kind, and you will die of it soon." |
| Jerren | (base: before the festival) (new) | `self`, during, level 1 | 38 | "The castle's gate is shut and no festival is on. The castle keeps a festival of war for your general's last battle, when the heavens are right for it; until then you send a Tarnished on their way." |
| Jerren | herald | `self`, during, level 2 | 50 | "The festival is on, and you are its herald. You tell the fighters who have gathered what has become of your general: Malenia's rot ate his mind, and he wanders the shore, feeding on the dead. The festival is a festival of war, held to give him his last battle." |
| Jerren | after_festival | `self`, during, level 2 | 35 | "Your general has had his last battle and is dead, and the festival is over. You sit in his castle, free of your duty to it, with a matter of long standing to take up." |
| Jerren | at_the_body | `self`, during, level 2 | 44 | "You are a hunter of witches, and you stand over the dead body of the sorceress Sellen, in a cellar on the Weeping Peninsula. You do not believe she is finished: you found the body empty, and expect her to appear again in another." |
| Jerren | hunt_done | `self`, during, level 2 | 37 | "This Tarnished fought beside you against the sorceress Sellen at the academy's great library, and she is dead: an old promise of yours is kept. You stand at the library's door, and you are in their debt." |
| Gurranq | fed | `self`, since, level 1 | 20 | "This Tarnished has fed you Deathroot, which you call only Death, and you have repaid it. You hunger for more." |
| Gurranq | calmed | `self`, during, level 2 | 42 | "After the fourth feeding a fit of hunger took you and you set on this Tarnished, until enough hurt brought you to yourself. You asked them to stop, and said you would not forget again. You speak of a sin of yours." |
| Tanith | joined | road | 9 | "This Tarnished has taken a place in your house." |
| Tanith | the first letter read and spoken of, until her lord falls | `self`, level 2 | 23 | "You set the house's champions to hunt their own kind, other Tarnished, each named in a letter, and you reward the work yourself." |
| Tanith | lord_told (new; after the second hunt) | `self`, since, level 2 | 50 | "You have told this Tarnished who truly rules the house, your lord Rykard: he scorned to contend with others for the little grace the Erdtree deals out, and raised the house against it, heresy or no. One who keeps to the house's path will one day be brought before him." |
| Tanith | audience_offered | road | 19 | "This Tarnished has done the three hunts you set them. You have offered to bring them before your lord." |
| Tanith | lord_fallen | road | 29 | "This Tarnished has beaten your lord. You hold that he cannot die and will return the stronger; you have thanked them, and said you will soon leave the house." |

The lines for the player (third person, past tense, as §20):

| Persona | Stage | The line for the player |
|---|---|---|
| Seluvis | potion_given | He set the Tarnished an errand: a potion of his was to reach a woman named Nepheli and be drunk by her. |
| Seluvis | pupil (new) | Told that Nepheli had drunk the potion, he took the Tarnished as a pupil in sorcery. |
| Seluvis | the letter (new) | Asked about the hidden city, he gave the Tarnished a letter to carry to a sorceress in Limgrave who was in his debt. |
| Seluvis | scheme | He let the Tarnished into a scheme to deceive his own lady, a draught that would make a puppet even of a demigod, and asked for a rare starlight of amber colour to be found for it. |
| Latenna | (base) | An archer of the albinaurics, she sat before a shack by the lake beside her dead wolf, and would have nothing to do with a stranger. |
| Latenna | trusting | Shown half of the secret token, she begged pardon for her hostility; promised her passage north, she said where the other half was kept, took leave of her wolf, and came with the Tarnished as a spirit. |
| Latenna | on_the_mountaintops | On the Mountaintops of the Giants her voice told the Tarnished that the castle holding the other half lay close by, to the north. |
| Latenna | in the snowfield (new) | On reaching the hidden snowfield her voice said that this was the land she and her wolf had set out from. |
| Latenna | (dead before she was met; untried) | She had died, and only the ashes that call her spirit remained. |
| Jerren | (base) | He was met in the red castle in the east, an old warrior who called himself a witness. |
| Gurranq | (base) | A great beast in a cleric's robes kept a far sanctum, and answered the Tarnished with growls alone. |
| Gurranq | fed | Fed Deathroot, he spoke at last: he repaid it, and asked for more. |
| Gurranq | leaving | Fed for the ninth time, he said his hunger was no less and that nothing was left for him to do there, bade farewell, and was gone from the sanctum. |
| Tanith | lord_told (new) | After the second hunt she told the Tarnished who truly ruled the house, the lord Rykard, and of his rising against the Erdtree. |
| Tanith | lord_fallen | After her lord fell she thanked the Tarnished, said that he would rise again, and that she would soon leave the Manor. |

What changed, and what each page holds.

- **Seluvis.** The first errand is set to an inferior, not asked as a favour, and he names the woman and says no
  more of her. Told the potion was drunk he teaches, whoever drank it and even if it was thrown away: he takes it
  that she drank it (new stage `pupil`). Asked about the hidden city, which he calls an errand left to the
  Tarnished and the half-wolf, he sends them to the sorceress with a letter: a `self` line on a flag of its own,
  and a line for the player if the step gets a stage. `scheme` is set only when interest is shown: refused, he
  passes the offer off as a test of loyalty, and no line holds it. He says at that talk that the scheme is to
  deceive his lady, so §22's "You have not said whom it is for" was false and is gone; where the starlight is
  found is not his to say. Rule 6 still holds what it must: that the draught is to be given to her, and what it
  would make of her, opens at `draught_made`. Sums: `scheme` 39 and the letter 40 make 79; `draught_made` 74.
- **Latenna.** She says where the other half lies at the shack, when her request is taken up, and so
  `on_the_mountaintops` keeps a line for the player only; `trusting` is set on her joining, not on the showing.
  She is not seeking her people's haven: she set out from that land and must go back, so the road says so. The
  line about her wolf is reworded away from the wiki's quoted description. Her wish to lie by her wolf joins
  `errand_done`. Two new lines for the player: her voice on reaching the snowfield (the page says neither voice
  always sounds), and her death if the other half was taken before she was met: the page says only her ashes
  are left then (one statement, to be tried in play). She sits before the shack, not in it. Sums: `trusting`
  72, `errand_done` 80.
- **Albus.** He says himself what he is dying of: his legs are failing, as his kind's do. So the cause is his
  own word, not old age and not wounds. He asks that the token be kept from the village's destroyers.
- **Jerren.** Before the festival the gate is shut, he is surprised at a comer and sends them off, and he tells
  of the festival to come: a line for that time, and "received" leaves his first line for the player, which
  takes his own word for himself. At the festival he names whose rot it was (the library names her at level 1).
  After it he says only that his duty is done and old business waits (rule 6). Over the body he thinks her soul
  fled and due to show in another body; that he means to go to the academy was not on the page. The library's
  fight keeps an old promise of his.
- **Gurranq.** Before he is first fed he has no words at all, so his first stage should refuse talk (`chat =
  "refuse"`: a notice, no speech) until `fed`. He calls what he eats by the short word only. The fit does not
  pass of itself: enough hurt ends it, from whatever hand. From then on he speaks of a sin of his; what he
  says of it at the fifth feeding leans on his office and is in no line, so his persona needs a deflection for
  it (sheet P27). At the ninth he says nothing is left for him to do
  there; "hunting" was the page's gloss.
- **Tanith.** Her line on the letters opens with the first letter's talk, not with the joining. After the second
  hunt she names her lord and his cause, and says that one who keeps to the path will be brought before him: a
  new line and a new step. After his fall she does not hold him dead:
  she says he cannot die and will return, thanks the Tarnished and means to leave. Her persona must therefore
  not take the library's line that her lord is dead as a fact of her own (for sheet P27 and her ties).
- **Owed to ids:** `seluvis.pupil`, `seluvis.letter_given`, the first letter's talk and `tanith.lord_told`,
  Latenna's joining (not the showing), her two voices and her body: leads without a number, as §22's.

Later (2026-12-12, the Hold's prisoner; `npcs/dung_eater.md`, the first-meeting fields). His first line for the
player in §22 said "a locked room": the room is shut until the plateau is reached and open when he is met. It now
reads "A red phantom kept to a room of the Roundtable Hold that had stood locked, hateful to all comers, and sent
the Tarnished away." His `key_given` line says "shown" where he scents the curse on one who carries it: for his
track's sheet.

## 30. The Hold's prisoner, read against his own page before his track is built

Method rule (j) applied to the last of the eight: §22's lines for him came from the first wiki check, and are
read here against his page in the order of his own talk (2026-12-12). The first meeting is in his note
(`npcs/dung_eater.md`, the fields); this section is the rest of his road. O208 bounds every line: no deed is
described, in any stage.

### What the page corrects

- **He is not shown the curse; he scents it.** A comer who carries one is stopped as they go, told that he can
  smell it on them, handed the key and bidden to free his body from the gaol beneath the capital. §22 said
  "shown" and "told them your body is held".
- **Why he asks for the curses.** Beaten at the moat, he concludes that this Tarnished is his like, and that
  it is therefore his own body that must take the curse, many times over, until a rune of it forms; he hopes
  the Golden Order can be tainted by it in time. §22 had "you count them fit for your design", which said less
  and other than he does. His reason for the likeness (no one had withstood him before) stays out of the line:
  it is the one clause that would tell a model there were others before this one (O208).
- **How far the curse is to reach.** At this talk he speaks of growing numbers down the generations, not of
  everyone born; §22's "on everyone born hereafter" was too wide.
- **"Bound in its cell" is the page's description, not his word.** He says only where his body lies. The line
  no longer says it is bound.
- **He leaves word.** After the body is let out, the shade is gone from the Hold and a message there calls the
  Tarnished to the outer moat. The line for the player now says so.
- **The fifth curse.** He gives the rune up himself; §22 had it "left on his body".
- **A second end.** A potion a sorcerer meant for another can be given to his body in its chair: it falls
  senseless and his road ends there. §22 held no line for it.

### The lines

Roads (state, inherited from the stage that sets them):

| Stage | Road | Words |
|---|---|---|
| `key_given` | "A red shade in a room of the Roundtable Hold, you wait for this Tarnished to free your body from its gaol. The Hold's truce binds you too." | 28 |
| `asks_curses` | "A red shade in a room of the Roundtable Hold, you wait for this Tarnished to do to your body what you have asked. The Hold's truce binds you too." | 30 |

`where` at both: "in a room of the Roundtable Hold". `mood`: `key_given` "curt, expectant"; `asks_curses`
"exultant, fervent".

Lines of his own (`self`):

| Stage | Level | Opens | Line | Words |
|---|---|---|---|---|
| `key_given` | 2 | `during` | "You have scented on this Tarnished the curse you revere as a blessing, the one the whole world shrinks from, and count them worth a word after all. You have given them a gaol key and bidden them free your body, which is held in a gaol beneath the capital." | 50 |
| `asks_curses` | 3 | `during` | "This Tarnished beat you at the capital's moat, and you hold that they are your like. You have asked them to lay the curse you revere as a blessing on your own body, kept in its cell under the capital, over and over, until a rune of it forms, by which you hope the Golden Order can in time be tainted. You mean the curse to run on down the generations without end." | 73 |

Each stands alone at its stage: the first meeting's own line is the base stage's only, so each of these says
again what the curse is to him. Both are `during`: nothing of his speaks after `asks_curses`. Read by the second
reader against his page (batches 25, 25b), each finding checked on the page: three phrases that kept too near his own
talk are reworded, and the end of his road says only what is shown.

Lines for the player:

| Stage | Title | The line for the player | Kind |
|---|---|---|---|
| `key_given` | The gaol key | He scented a curse of his kind on the Tarnished, gave them a gaol key, and bade them free his body from a gaol under the capital. | seen |
| `freed` | The cell | The Tarnished found his body in a cell under the capital and let him out. | seen |
| (at the moat; an invader) | The moat | He left word at the Hold to meet him at the capital's outer moat, came at the Tarnished there as an invader, and was beaten. | event |
| `asks_curses` | The curses | Back at the Hold he called the Tarnished his like, and asked them to lay curses of his kind on his body in its cell, over and over, until a rune of the curse should form. | seen |
| (finished) | The rune | Cursed for the fifth time, his body gave up a rune of the curse; afterwards only his armour was left there. | event |
| (the potion) | The potion | Given a potion that was meant for another, his body fell senseless where it sat. | event |

### Not wording

- **The body in its cell takes no generated speech.** It is met twice: before it is let out, when it raves and
  does not know who stands at its door, and in its chair afterwards, when it mutters as each curse is laid on
  it. A stage holds one place (`stages.at`), and both times the Hold's shade is the persona's place or the
  persona is gone. No line here is written for the body: if the game's own entity for it resolves to this
  persona, it refuses talk there; if it resolves to none, nothing is needed. For the Engine session and S1.
- **No companion lines, in either form.** Let out of his cell, he can be called as an ally to a fight under
  the capital (the page's head names a second, against the capital's king; its account of his road names only
  the first: untried). On the potion's path a spirit of him is sold by the sorcerer, a second companion form.
  Lore writes him no companion block for either: he fights silent, unless probes of their own are run for
  that too.
- **Stage seeds.** The first meeting's three greets are dismissals and are false from `key_given` on. For
  `key_given`: "Well? Is it done?", "My body waits.", "Go. You know where." For `asks_curses`: "You. Good.",
  "Is it done?", "My body waits on you."
- **For the track's sheet, added to the fields' list** (second reader, batch 25): at `asks_curses` the address
  form "stranger", the first two deflections, `subjects`' "named and never explained" and `claims`' threat by
  the Hold's peace are false or at odds with the stage, and he has given his name by then. After the key is
  handed over he still threatens; no line holds it.
- **The moat.** Before he comes, a bound man is shown there (the thief of §15, if his own road reached it;
  otherwise another victim). That belongs to the thief's track and to §20's bodies; the prisoner's line for the
  player leaves it out.
- **`freed`:** no one is at the Hold to speak; `summary`, `role` and `where` are false there while he is gone
  (the fields' list for this sheet).
- **Held with the bodies and the invaders (§20):** the moat, the fifth curse, the potion, and his body killed
  in its cell (no line: the Tarnished's own act, and the journey's foes are the main road's).
- **Untried:** whether the shade is still at the Hold after the fifth curse, or between the potion and the end
  of the game; whether the key is handed over only on a second talk when the curse is carried at the first
  meeting.
- **Aliases as leads, without a number:** `prisoner.key_given`, `prisoner.freed`, `prisoner.asks_curses` (§22),
  and new: `prisoner.finished`, `prisoner.potion`.

Later (2026-12-18, the owner's line on his diction; sheet P29). On 2026-12-13 the owner had one line added to
the prisoner's diction: he speaks of the curse only as a blessing and a mark of worth, never of how it passes or
whom it reaches (WHY§1303). The voice block is read at every stage, so §30's own line at `asks_curses` loses its
last sentence, which said how far the curse was to reach. It now reads (61 words):

> This Tarnished beat you at the capital's moat, and you hold that they are your like. You have asked them to lay the
> curse you revere as a blessing on your own body, kept in its cell under the capital, over and over, until a rune of
> it forms, by which you hope the Golden Order can in time be tainted.

The stage's line for the player is unchanged: it tells what he asked, not his design. Neither later stage has
been probed: `key_given` and `asks_curses` want turns of their own in O208's set before the track ships.

## 31. Tanith's talk about her daughter, and the letters as a stage

Missing from her track until sheet P28's read found it (2026-12-12): five talks of hers about Rya, each opened
by what has happened on Rya's own road (§17), none of them a stage of Tanith's. Read against her page and Rya's,
in the order of the talk (2026-12-18), and by the second reader (batches 27 and 27b), each finding checked on
the pages. Fitting them under the 80-word count showed two things in her track as built that change with them.

### What the pages give

- At the first meeting she speaks of Rya only as one of the house who spoke well of the Tarnished. Rya calls
  her mistress and lady until she shows her true shape, and says "mother" first in that talk; so nothing at
  Tanith's base stage says "daughter".
- **The true shape seen** (Rya has shown herself and given her true name): she asks, as the girl's adoptive
  mother, that the Tarnished treat her gently and look after her.
- **The daughter's troubles** (the Tarnished has told Rya what lies behind the house's wall): she says there
  are things better not learnt, and that birth is no one's fault.
- **The daughter gone** (Rya has left her room): she wonders whether the girl has gone after answers, asks
  the Tarnished's help as a mother and hands over a draught, to be given if the answer hurts her; she owns
  that it wrongs the girl.
- **After the draught is given:** she reproaches herself as a mother.
- **After the girl is killed:** she thanks the Tarnished for their plainness and asks to be alone.
- Once the Tarnished has been carried to her lord these talks close; the draught can still be had after the
  lord falls, by talking to her again, and if she has left by then it lies on her chair.
- Rya's page disagrees with itself on which of the house's hunts each of Rya's steps follows, and Tanith's
  names none. The flags below are keyed on the talks themselves, not on hunts.

### Two faults in the track as built

- **A library line tells her she is a recusant.** Her two ties to the hunters' entries are written from inside,
  to hold them back until the first letter's talk. From inside, the entry
  `lore.peoples.recusants.hunters_of_kin` reads "You are a recusant: you turned on your own kind, the
  Tarnished, and hunt them", which is written for a recusant and false of her: she sets the hunts and is no
  Tarnished. She holds both entries from outside, as fact, opened by the same flag. No other path gives them
  to her earlier: their audiences are hunters, Tarnished and the far-travelled, and she is none of them.
  The same fault stands in one other file, found by listing every open tie from inside beside the text it
  would give: Gideon's tie to `lore.peoples.albinaurics.made_folk`, written from inside to keep a hidden deed
  back until its stage, would tell him "You are an albinauric". A tie from inside does two things in the
  engine, holds the part back on every other path and gives the text written for one who is of the thing; it
  is right only for a character who is of the thing. The other 43 open ties from inside are true of their
  characters or have no inside text. Both faults mend in content, with nothing new in the engine. Hers: the
  two ties from outside, on the flag. His: the tie goes, or stands from outside. What the made folk are is
  level 1 and reaches him as one of the learned from the start, which is true of him and gives nothing away;
  the hidden deed is the village's entry, which has no inside text, and its tie from inside stands.
- **The letters are state, and belonged in a road.** Her own line on the letters (23 words) is what she does,
  not what she has told; under rule (e) of the tracks it is a road's matter. The first letter's talk is a step
  of her road and not an optional one, so it becomes a stage, `first_letter`, whose road carries it. The own
  line `letters` ends. The stage also gives the letters' line for the player the place it was waiting for.

### The new stage

`first_letter`, after `joined`, on the flag `tanith.first_letter` (already an alias); `where` and `mood` as at
`joined`. Untried: whether the first hunt can be done from the letter alone, without her talk about it. If it
can, the flag is also set by her talk when she pays for that hunt, where she speaks of the task again.

| Field | Value |
|---|---|
| road | "This Tarnished is of your house. You set its champions to hunt other Tarnished, each named in a letter, and reward the work yourself." |
| journey_title | "The letters" |
| journey | "She said the letter waiting on the table set out the house's task, the hunting of another Tarnished, and that she would pay for it." |

The road is inherited at `lord_told`; `audience_offered` and `lord_fallen` have their own. The two ties to the
hunters' entries: `when = ["flag('tanith.first_letter')"]`, from outside, as fact.

### The daughter's lines

One private tie, read at every stage: `ties = ["Rya: a girl of the house, its scout"]`.

Lines of her own (`self`, level 2), each open from its flag until the next of them opens, and none at
`at_the_body`:

| Flag (a lead, no number) | Line | Words |
|---|---|---|
| `tanith.daughter_seen` | "Rya is your adopted daughter, Zorayas by her true name. This Tarnished has seen her true shape; you have asked them to deal gently with her." | 26 |
| `tanith.daughter_troubles` | "You have told this Tarnished, whom your daughter Rya trusts, that some truths are kinder left alone, and that no one answers for their birth." | 25 |
| `tanith.draught_given` | "You think your daughter Rya has gone seeking an answer. You gave this Tarnished a draught for her, should it hurt her, knowing it wrongs her." | 26 |
| `tanith.daughter_forgot` | "This Tarnished gave your daughter Rya the draught you sent, to make her forget. You reproach yourself, and doubt you were fit to be her mother." | 26 |
| `tanith.daughter_dead` | "This Tarnished has told you your daughter Rya is dead by their hand. You thanked them for the plain word, and asked to be left alone." | 26 |

Lines for the player, which wait: a talk with a flag and no stage has no place on the journey page yet.

| Talk | The line for the player |
|---|---|
| the true shape seen | She asked the Tarnished, as the girl's adoptive mother, to deal gently with Rya now that they had seen her true shape. |
| the daughter's troubles | She said there were truths it was kinder not to learn, and that no one was to blame for their birth. |
| the daughter gone | She gave the Tarnished a draught for her daughter, to be given if what the girl learnt should hurt her. |
| after the draught | After the draught was given, she reproached herself as a mother. |
| after the girl's death | Told that her daughter was dead, she thanked the Tarnished for saying so, and asked to be alone. |

### The count

With the letters in a road, her open own lines are the lord's two (32 and 22 words, sheet P28): 54 at
`lord_told` and `audience_offered`, 32 at `lord_fallen`, none before. One daughter's line is open at a time,
at most 26 words, so no stage passes 80.

## 32. Met in a place the stage does not name: the sweep of all the tracks

A stage's `road`, `where` and `at` are told to the character as true now, and the stage that holds is the last
in file order whose `when` is true. D showed the fault (2026-12-18): his first stage places him beside the
village, but he can be met in the Hold while that stage still holds. The second reader then read all 43 built
tracks against each character's wiki page for the same thing (batch 28), and Lore checked each finding on the
page before taking it. Method rule (o): for every stage, list the places the character can be met while it
holds, and read `road`, `where` and `at` in each.

Three kinds of fault came out, and three questions for the Engine session (e179): a value of `at` for one who
is met wherever the Tarnished is; whether a body that is spoken to is the persona's at all; and whether talk
can open at a new place before the game's own first talk there has set the stage.

### Two places under one step

**D.** By his page he is on the road by the village; at the village's edge once its boatman has fallen; and in
the Hold, if he was never spoken to in Limgrave or once the Tarnished has gone far enough. Deathroot can be
shown to him in either place; the offer that follows can be refused; taken, he marks the way, again in either
place; and once the Tarnished has met the one who takes Deathroot he counts them a fellow hunter and teaches
them (the page names the Hold for that, but its account of what moves him there is for a D never spoken to in
Limgrave, so both places stay open). So place and step are two axes, the showing and the taking are two steps,
and one step was missing.

| Stage | Field | Value |
|---|---|---|
| `by_the_village` | `road` | "You are a hunter of the dead of the Golden Order: you hunt those who live in death, and warn the living to keep well clear of them." |
| `by_the_village` | `where` | "by a ruined village on the grassland, or seated in the Roundtable Hold" |
| `hold` | `road` | "This Tarnished has shown you Deathroot they cut, and you have offered to send them to the one who takes it. You have business of your own now." |
| `hold` | `where` | "by the ruined village still, or seated in the Roundtable Hold" |
| `hold` | `journey_title`, `journey` | "Deathroot shown"; "Shown Deathroot, he offered to send the Tarnished to the one who takes it." |
| `way_marked` (new) | `when` | `flag('d.way_marked')`, a new lead: the offer taken |
| `way_marked` | `where`, `mood` | as at `hold`; no road of its own |
| `way_marked` | `journey_title`, `journey` | "The way marked"; "He marked on the Tarnished's map a hidden gate that leads to the one who takes Deathroot." |
| own line `deathroot` | `when` | `flag('d.way_marked')`, not `since('hold')`: he marks the way only if the offer is taken, and the sanctum can be found without him |
| `comrade` (new) | `when` | `flag('d.comrade')`, a new lead: his first talk after the Tarnished has met the one at the sanctum |
| `comrade` | `where`, `mood` | "seated in the Roundtable Hold, or still out by the ruined village"; "earnest, approving" |
| `comrade` | `road` | "This Tarnished has met the one who takes Deathroot. You count them a fellow hunter now, and teach them the Order's prayers." |
| `comrade` | `journey_title`, `journey` | "Fellow hunters"; "After the Tarnished had met the beast at the far sanctum, he named them a fellow hunter and gave them something of his Order's for the work." |

"Those who live in death" is the world's name for them and stays, as his built summary has it. `at` at all
four: the ground of the meeting, if the Engine session gives such a value; else as built.

**Iji.** Once the Tarnished serves his lady, a sending of him stands in her tower with her other two, and he
is spoken to there. `in_service`, `where`: "at the anvil by the road to Caria Manor, or as a sending in your
lady's tower".

**Yura.** After his talk at the ruin north of the river gully he goes back to his camp by the lake.
`after_gully`, `where`: "under a ruin north of the river gully, or back at your camp by the lake". And two
stages inherit the grassland as their ground: `at_gate` takes `at = "liurnia"`, `dying` takes `at = "altus"`.

**Gostoc.** If the Tarnished took his side way in, he follows them, and can be come upon at one of three
spots inside the castle; he passes it off with a small gift, and trades from then on. That can fall before the
dark room, so `trading`'s road ("as if the dark room had never been") cannot serve it. A stage of its own,
between `at_the_gate` and `trading`:

| Field | Value |
|---|---|
| `id`, `when` | `caught`; `flag('gostoc.caught')`, a new lead |
| `road` | "This Tarnished has come on you inside the castle, where you were following them. You passed it off with a small gift, and you trade with them now." |
| `where` | "inside the castle" |
| `mood` | "fawning, shifty" |
| `journey_title`, `journey` | "On the trail"; "Come upon inside the castle, where he had been following the Tarnished, he made them a small gift and hurried them on." |

`trading`, `where`: "inside the castle" (the page does not say where he trades from once caught). If the key is
taken before he is come upon, `trading` already holds and `caught` never does; its line for the player then
never stands, which is right only if the journey can do without it.

### A place with no stage, or the wrong one

**Millicent.** After the fight with her sisters she is not in the prayer room: she sits by a pool of rot near
where the fight was. `after_sisters`, `where`: "sitting by a pool of rot in the city about the Haligtree's
trunk".

**Rya.** Given the draught she only sleeps, in the room in the depths; she wakes, back where she first was in
the house, once its lord is dead and the house has emptied. The page holds no drawing room. With every hunt
done the draught can be had only after the lord's fall, so the waking cannot hang on that fall: it takes a lead
of its own. The draught and the waking are two stages:

| Stage | Field | Value |
|---|---|---|
| `asleep` (new, before `forgotten`) | `when` | `flag('rya.forgotten')`: the draught given |
| `asleep` | `chat` | `refuse` |
| `asleep` | `road` | "You drank what this Tarnished gave you, and you sleep." |
| `asleep` | `journey_title`, `journey`, `journey_on` | "The draught"; "She drank the draught the Tarnished gave her, and slept."; `event` |
| `forgotten` | `when` | `flag('rya.woken')`, a new lead: her return to her room, not her first talk there |
| `forgotten` | `road` | "You drank what this Tarnished gave you, and slept. You have woken in your old room in an emptied house, your mind at rest, and wait for your mistress." |
| `forgotten` | `where` | "in your old room at the Volcano Manor, the house emptied" |
| `forgotten` | `journey_title`, `journey` | "The waking"; "She woke in the emptied house after the draught, her mind at rest, and said she would wait for her mistress." |
| own line `forgotten` | `text` | "You drank what this Tarnished gave you, and slept. You have woken in a house that has emptied, and your mind is at rest." |

She does not know why the house is empty, and no value says. Her own line `true_shape` is still open at
`forgotten`; whether she remembers that talk the page does not show (untried).

Her leaving, if she is neither killed nor given the draught (she says the Tarnished will not do it, and is gone
at the next visit, with a letter left behind), has no stage; it is held with the bodies and things found (§20).

**Corhyn.** His road does not end with the first talk on the bridge in the snow. What follows the falling city
turns on whether the Tarnished offered him the draught there (he laughs it off, and the Tarnished keeps it).
Never offered it, he is in the ashen capital, sitting below the height where he once stood, sure that his
master was mad, and laughing at the burning tree. Offered it, he is still on the bridge, calling for his master,
and speaks to no one else.

| Stage | Field | Value |
|---|---|---|
| own line (new), `self`, level 3 | `when`, `text` | `during('snow') && flag('corhyn.draught_offered')`; "This Tarnished has offered you a draught that makes one forget. You laughed, and said you only wished it were so easy." |
| `in_the_ash` (new) | `when`, `at` | `flag('corhyn.in_ash')`, a new lead; `leyndell` |
| `in_the_ash` | `road` | "You sit in the capital's ashes, sure your master was mad and meant a creed of his own to take the Golden Order's place. You laugh as the Erdtree burns." |
| `in_the_ash` | `where`, `mood` | "sitting in the ashes of the capital, below the height where you once stood"; "bitter, laughing" |
| `in_the_ash` | `journey_title`, `journey` | "In the ashes"; "In the ashen capital he said that his master had been mad, an enemy of the Golden Order after all, and laughed as the Erdtree burned." |
| `lost` (new, last) | `when`, `at`, `chat` | `flag('corhyn.lost')`, a new lead: the falling city done and the draught offered; `mountaintops`; `refuse` |
| `lost` | `road` | "This Tarnished offered you a draught to forget your doubts. You are still on the bridge in the snow, calling for your master, and you answer no one." |
| `lost` | `where` | "on the bridge in the snow" |
| `lost` | `journey_title`, `journey`, `journey_on` | "The lost scribe"; "On the bridge in the snow he called for his master, and gave the Tarnished no answer."; `seen` |

A line for the player that waits, with no stage: "Offered a draught to make him forget his doubts, he laughed,
and said he only wished it were so easy."

**Boc.** If he is neither given the means to be made anew nor told he is beautiful, his page moves him to
stand outside the academy's library and ends his road there. It does not say what he is then or whether he
speaks, so nothing is written: untried.

**Nepheli.** `restored` said more than its step. Given the ashes in the Hold's lower hall, she says only that
they bring her first hawk back to mind, and thanks the Tarnished. That she has broken with her father, and
holds to her old oath, she tells in the storm castle's throne room, after the capital's king has fallen. The
built road, own line and line for the player all had her courage back and the Hold left behind at the ashes.
By the earlier read (P13, question a) she is gone at the next load and found nowhere until the throne room, so
the one place she can be spoken to at this stage is where she was given them, and the stage now names it.

| Stage | Field | Value |
|---|---|---|
| `restored` | `at`, `where`, `mood` | `roundtable`; "in the lower hall of the Roundtable Hold"; "quiet, moved" |
| `restored` | `road` | "This Tarnished gave you the ashes of a king of the storm's hawks, which brought your first hawk back to mind. You thanked them for it." |
| `restored` | `journey` | "Given the ashes of a king of the storm's hawks, she said they brought her first hawk back to mind, and thanked the Tarnished." |
| `restored` | `[stages.seed]` `greet` | "Tarnished." / "My thanks, again." / "Stay a while, if you like." |
| `lord_of_castle` | `[stages.seed]` `greet` | "You. Tarnished." / "Keep your blade ready." / "So you made it this far." (the three it inherits today, which were written for one gone from the Hold) |
| own line `restored` | ends | it was state, and the road now carries what is true of it |
| own line `parted` (new), `self`, level 3 | `when`, `text` | `during('lord_of_castle')`; "You have broken with your father and told him so, holding to the oath you swore long ago as a warrior. You have thanked this Tarnished for their help." |

### The ground of the meeting

These are met wherever the Tarnished rests, calls or comes, so no one region is right for `at`:

| Character | Stages | `at` as built |
|---|---|---|
| Melina | `accord`, `hold_shown`, `plateau_told` | inherit `limgrave` |
| Boc | `attendant`, `gold_needle`, `told_beautiful` | `liurnia` |
| Latenna | `trusting` | inherits `liurnia` |
| D | all four | `limgrave`, then `roundtable` |
| Sellen | `true_body` (a sending in one cellar, her body in another) | inherits `limgrave` |

If the Engine session gives `at` a value for the ground of the meeting, these take it. If it does not, they
stay as built and the cost is what `at` is read for (e179, Q1).

### Bodies

The prisoner's body in its cell and its chair, and Sellen's chained body, which her page says can be spoken to
before her quest reaches it, are in other places than their persona's stage says. Lore writes nothing for
them: whether such a body is the persona at all is the binding's matter (e179, Q2).

### Recorded, not acted on

- **Jerren.** His page is unclear whether he is still in the castle or already at the peninsula ruins once the
  general has fallen, before he is found over the body. `after_festival` stands (P28).
- **Blaidd and Alexander** can come to the festival with every earlier meeting skipped. Their festival stages
  open on flags of their own, which are leads: taken at their arrival, the stages hold.
- **For alpha, a rule for the flags that move a character:** such a flag is taken at the arrival in the new
  place, not at the talk that announces the move. Corhyn's `left_hold` is the case in point: he says he is
  going, and moves only after a rest.
- **The first exchange in a new place.** Many stage flags are set by the game's own first talk there. Whether
  a free conversation can open before it is e179's Q3.

### The reads

The sweep was the second reader's (batch 28); every finding was checked on its page before it was taken. The
values were read by the second reader against the pages twice (batches 30, 30b). The first read moved Corhyn's
second end back to the bridge in the snow, cut Nepheli's `restored` back to what she says at the ashes, split
D's showing from the taking of his offer, and took out phrases that kept too near D's and Corhyn's own talk.
Aliases new here are leads without a number: `d.way_marked`, `d.comrade`, `gostoc.caught`, `rya.woken`,
`corhyn.draught_offered`, `corhyn.in_ash`, `corhyn.lost`.

Later (2026-12-18, the Engine session's answers, K194).

- **The ground of the meeting is to be a value of `at`: `"here"`.** It takes the Tarnished's region, and the
  persona's home while that is unknown. Nothing in a prompt names `at`: it decides only which world news the
  persona has heard, how surely, and the cue for local talk. These stages take it, their roads and `where`
  already free of place or true in each:

  | Character | Stages that take `at = "here"` |
  |---|---|
  | Melina | `accord`, `hold_shown`, `plateau_told`, `own_choice`, `forsaken` (each "beside this Tarnished, at grace") |
  | Boc | `attendant`, `gold_needle`, `told_beautiful` |
  | Latenna | `trusting`, `on_the_mountaintops`, `in_the_snowfield`, `errand_done` |
  | D | `by_the_village`, `hold`, `way_marked`, `comrade` |
  | Sellen | `true_body` |

  Latenna is called up wherever the Tarnished calls her, also after she has reached the north, so two `where`
  values that name a place go too: at `on_the_mountaintops` and `in_the_snowfield`, `where` is "called up as a
  spirit beside this Tarnished", as at her other two spirit stages. Her roads there say what has happened, not
  where she stands, and hold.
- **Bodies are the binding's matter,** the Engine session's and Lodestar's: the prisoner's body and Sellen's
  chained body are left unbound, and nothing is written for them.
- **Talk can open in a new place before the game's own first line there.** So until that line sets the flag, the
  old stage's road and `where` are told in the new place, for every character who moves. Two ways out, to be
  used together: a flag for the presence in the new place, where research finds one (the rule for alpha above);
  and a guard in the engine, by which a character whose stage's ground is not where the Tarnished stands
  refuses talk until its stage catches up. The guard is something players see, so it is the owner's to decide.

Later (2026-12-18, as built; the Engine session's K195).

- **One row withdrawn.** The row that set `lord_of_castle`'s greets to "the three it inherits today" was wrong:
  that stage has had greets of its own since P24 and inherits none. It stays as built.
- **`"here"` as built** falls back, while the Tarnished's region is unknown, to the persona's home, and for one
  with no home to the last region an earlier stage names. Until the game's place map exists that gives Melina's
  `own_choice` the capital and her `forsaken` the mountaintops; only the news she has heard turns on it.
- The seven new leads carry spoiler levels 1 (D's two, Gostoc's), 2 (Rya's) and 3 (Corhyn's three).

Later (2026-12-18, O219 decided). The owner's words: "Add the guard". A character whose stage's ground is not
where the Tarnished stands refuses talk until the game's own talk moves its stage, together with flags for the
arrival where research finds them. So a wrong `at` on any character who moves is now a refusal the player
sees: rule (o) reads `at` in every place a stage can hold, and a stage that can hold in two regions takes
`"here"` or a `where` true in both.

Later (2026-12-18, the guard and the borders). With the guard, a stage's ground is compared with the region
the Tarnished stands in, and that region comes from the game's place map, which does not exist yet (S2). Lore
read the ground of the stages near a border against the wiki's pages for their places (seventeen places; the
rest of the tracks were not re-read for this). The wiki's own region boxes are not sure ground at a border:
two of them are in doubt against the character's own page or the lie of the land. So this is a list of stages
to hold against the place map when it exists, not a ruling on any value:

| Character, stage | `at` as built | The place, by the wiki |
|---|---|---|
| Alexander, `stuck` | `stormhill` (`limgrave` until 2026-12-23, K448) | the north of Stormhill, above the lake |
| Alexander, `tunnel` | `caelid` | a tunnel on the border of Limgrave and Caelid, listed under Caelid; he is by its rear door, the Limgrave side |
| Blaidd, `after_darriwil`, `imprisoned` | `limgrave` | the gaol's own page says Stormhill, though it lies in the grassland's south (in doubt) |
| Boggart, `at_moat` | `leyndell` | the capital's outer moat, in the outskirts, which the wiki counts under the Altus Plateau |
| Yura, `at_gate` | `liurnia` (this section) | a break in the bridge north of the academy's main gate; his page says Liurnia in one place and the academy in another |
| Yura, `dying` | `altus` (this section) | his page says the Altus Plateau; the church's own page says Mt Gelmir (in doubt) |
| Hyetta, `at_the_door`, `maiden` | `depths` | far beneath the capital, one hidden wall from the deep roots; the wiki names no region |
| Corhyn, `in_the_ash` | `leyndell` | the ashen capital, a place of its own on the wiki, under the Altus Plateau |
| Tanith, `at_the_body` | `volcano_manor` | the hall where her lord fell, reached from the manor |
| Varre, `maze_beaten` | `underground` | the blood lord's palace; the wiki names no region |
| Patches, `wounded` | `altus` | a castle in the plateau's north, on the way to the burning mountain |

Read and in agreement: the two shacks on the storm-hill (Roderika's, Bernahl's), the sanctum on the heights,
the church above the sealed town, Kenneth's ruin and his fort, the castles of the headland and of the general,
the church in the lake country's north where Hyetta waits, and Ranni's last stage (the small doll does speak
at the top of her tower once the quest is done).

Two things follow, both for the Engine session to weigh. A region and the wider region it lies in (the
storm-hill and the grassland, the academy and the lake country, the heights and the rotted east, the manor
and the burning mountain, the capital and its plateau, the hidden snowfield and the mountaintops) meet at
borders that neither the wiki nor, perhaps, the game's place names draw sharply. A guard that takes each such
pair as one ground would not refuse wrongly there, at a counted cost: of the 57 moves between regions in the
built tracks, three that matter fall inside a pair (Corhyn from the plateau into the capital, Sellen from the
hidden cellar to the library, Patches from the cliff to the manor), and the guard would miss them. The finer
way is the place map's: a place on a border counts for both regions. And where the Tarnished's region is not
known, a guard that lets talk through costs an old road told in a new place, which is what happens today; one
that refuses costs a silent character.

Later (2026-12-23, the region read from the map; the Engine session's K485). The region is now read on the maps of
the castle, the academy, the capital in both states, the Haligtree, the falling city, the manor, the Hold, the
underground and the depths. Everywhere else it stays unknown, and unknown refuses nobody. So of the border list
above, these are settled:

- **In the open, never refused:** Alexander's two, Blaidd's two, Yura's `dying`, Patches' `wounded`. Boggart's
  `at_moat` holds either way.
- **On a named map, and agreeing if that map is counted as the table says:** Hyetta's two (the depths), Corhyn's
  `in_the_ash` (the capital), Tanith's `at_the_body` (the manor), Varre's `maze_beaten` (the underground).
- **Yura's `at_gate`** agrees only if the break in the bridge is not on the academy's own map. None of his proved
  rows is on it.

Nobody needs a stage with two regions. The prisoner is met in his cell under `key_given` and `asks_curses`, but §30
rules that his body takes no generated speech, so the guard is right to refuse there. Bernahl in the capital and in
the falling city, and Shabriri in the ashen capital, are summons or an invader there, and nobody talks with those.

**A new cost, found the same day.** A step whose flag has no number is never read in the game (O209), so its
character stays at an earlier stage. The guard then refuses them in the new place for good, not until their stage
catches up. By script, over the tracks as built, with the stages that refuse talk or sleep left out: 16 people at 31
stages, Roderika in the Hold and Bernahl in the manor among them. Boc and Latenna come on top, who reach their
`here` stages by such a step only. Rogier and Nepheli in the Hold rest on the castle lord's fall, which has a
number, not yet proved in the game. No scripted talk shows it, as the tool stands the Tarnished on the stage's own
ground. The proposal: the guard lets talk through where the character has a stage on this ground, or a `here` stage,
whose condition can't be read yet. The cost is an old road told in a new place, as before the region was read.

Later (2026-12-23, on the Engine session's K490, before it is built). Its plan lets such a character talk and leaves
out the old stage's `where`. **The old `road` has the same fault:** for about 18 of the 20 it names the old place
too, in the present tense ("You sit alone in a shack ...", "You keep to the Roundtable Hold ..."). The proposal:
that road is brought in as past ("Your road until lately: ..."), or left out as `where` is. No fault was found in
the third point, that lines of their own stay held.

**Two places in one line.** Six of the 235 `where` lines name two places at once, since the game does not say which
it is: D's four stages, Iji's `in_service` and Yura's `after_gully`. A built prompt of D's reads "You are by
Summonwater Village, a ruin in Limgrave, or seated in the Roundtable Hold". Now that the Hold's region is read, a
`where` for each region would tell him where he stands, with today's line kept for an unknown region.

## 33. The hunter's twin: a persona with one short talk (drafted 2026-12-22)

For O226 and the Engine session's answer of the same day (K319 a): a persona with stages, his slug `devin`. From
his own page, read that day, and `primer/wiki/B`. The game shows him under the same name as his brother, "D", so
the two are told apart by their rows, never by the name. Rules as §1, §9, §20 and §32. Level 2 for where he is
found, level 3 for what he does.

**He can be talked with at one stage only.** The game's own scene comes first there: he rages over the dead
woman, and only then answers a stranger, quietly. Our talk opens on the quiet man, and his voice is written so.

| Stage | What sets it | Level | `at` | State, talk | `road` |
|---|---|---|---|---|---|
| `asleep` | (base) | 2 | `underground` | asleep, refuse | "You sit asleep on a ledge by a great waterfall, deep under the earth." |
| `armed` | his brother's armour given to him | 2 | `underground` | awake, refuse | "You have been given your twin brother's armour, and know by it that he is dead. You mean to find who killed him. You will fight beside this Tarnished meanwhile." |
| `over_her_body` | the companion's rune taken and the armour given; he stands at the roots | 3 | `depths` | awake, open | "You have killed the woman who killed your twin brother, and stand over her body among the great roots. Your anger is spent." |
| `gone` | the area left and entered again | 3 | `depths` | awake, refuse | "You are gone from the roots." |

`where`, `mood` and `hears`:

| Stage | `where` | `mood` | `hears` |
|---|---|---|---|
| `asleep` | "asleep on a ledge by a great waterfall under the earth" | "asleep" | |
| `armed` | "by the great waterfall under the earth" | "stricken, resolved" | |
| `over_her_body` | "among the great roots, over a dead woman's body" | "spent, quiet, at peace" | none (W1: on the first stage that speaks) |
| `gone` | "gone from the roots" | "gone" | |

His own lines (`self`):

| Stage | Segment | Level | Text |
|---|---|---|---|
| `over_her_body` | `during` | 3 | "Your twin brother was Darian, whom others knew as D, a hunter of the dead. Fia killed him: she who kept company with the dying, and took the part of those who live in death. This Tarnished brought you his armour, and you wear it. You have done what you owed him, and you want nothing more." |

The lines for the player (kinds as §20's: seen, seen, met, seen):

| Stage | Title | The line for the player |
|---|---|---|
| `asleep` | The sleeper by the falls | On a ledge by a great waterfall, deep under the earth, a man sat asleep, and no word woke him. |
| `armed` | The armour | Given the armour of the hunter of the dead, he stirred, and could bring out little but a name. |
| `over_her_body` | Over her body | He stood over Fia's dead body among the great roots: he had killed her for his brother's sake. |
| `gone` | The armour left | He was gone from the roots, and the gold and silver armour lay where he had stood. |

**The fields read at every stage.** None of them tells whose twin he is or what he will do: the page shows the summary,
the role and the subjects from the start, and a first-meeting field must be safe before any stage (lint PL11). The
brother, the armour and the roots are in his `road` and `self` lines alone.

| Field | Value |
|---|---|
| `display_name_fallback` | "the knight by the falls" (the Engine session's, K322) |
| `public.summary` | "A knight of the Golden Order, found asleep on a ledge by a great waterfall deep under the earth." |
| `public.role`, `what_they_are` | "a knight of the Golden Order" |
| `public.appearance` | "A man of a knight's build." (more once play shows it; the armour is his later stages') |
| `private.personality` | "Pitiless towards what the Order condemns, and sure of its judgement. Loyal to his own past all reason. Once his anger is spent there is little left in him: he is quiet, courteous and finished." |
| `private.honesty` | "truthful: he says what he has done, and is not ashamed of it" |
| `private.claims` | "Says he is of the Golden Order, and that those who live in death have no place in the world." |
| `private.seeks` | "Do right by his own, and by the Order" |
| `private.ties` | (none: his `self` line has it) |
| `allegiance` | "the Golden Order" |
| `voice.cadence` | "Few words, slow, with rests between them; courteous to the living. Harder and quicker only when the dead woman is spoken of." |
| `voice.diction` | "Plain and grave, with the Order's words for law and judgement. His scorn is for her deed and her cause, in clean words." |
| `deflections` | "It is done. Let it rest." / "I have no more words for that." / "Ask me something else. I am tired." |
| `subjects` | the Golden Order and its judgement; those who live in death; loyalty, and what it costs; the quiet of the deep places |
| `stirs` | a kind word for those who live in death; talk against the Golden Order; another's talk of a loss of their own |
| `address_forms`, `register`, `pronouns` | Tarnished, stranger; formal; he |
| `tags` | race `human`; faction `golden_order` |
| `belongs` | kinds `faithful`, `warrior`, `death_wise`, `tarnished`, `guided`; tie `lore.powers.golden_order.order#school`; from `over_her_body`, as fact, `lore.places.depths.roots#prince` |
| `[seed]` `greet` | "You. You brought me his armour." / "Come closer. It is quiet here now." / "Tarnished. I did not look for company." |
| `[seed]` `beckon` | "Stranger. A moment, if you will." / "You there. Stay a little." / "Before you go, a word." |

**The companion layer** (he can be called against the two gargoyles by the falls, at `armed` only):

| Field | Value |
|---|---|
| `companion.skills` | "A great sword swung in wide, heavy strokes, and a prayer of the Golden Order that throws a wheel of golden light." |
| `companion.beside` | "Hoarse and brief. Marks what the enemy does and where the Tarnished stands. His grief drives him, and he says little of it." |

| Combat seed | Lines |
|---|---|
| `engaged` | "I have slept long enough!" / "Stand and face me!" / "For my own blood!" |
| `struck_hard` | "That will not stop me!" / "I still stand!" / "Strike harder, if you can!" |
| `low_hp` | "Not yet. I have one more to find!" / "I will not fall here!" / "My arm still holds!" |
| `ally_fell` | "Then I fight for two!" / "Another loss. They will answer for it!" / "Down? I am still here!" |
| `foe_fell` | "Lie there!" / "It is ended for that one." / "One the fewer!" |
| `status_self` | "Something has hold of me!" / "My limbs fail me!" / "I can bear this!" |
| `status_warn` | "Stand clear of that!" / "Do not let it touch you!" / "Get back from it!" |
| `answer` | "Save your breath!" / "Enough talk!" / "Your words are nothing to me!" |

Notes.

- **What he does not know, and so never says:** that the dagger that killed his brother was carried by this
  Tarnished. Asked, he has no answer to give. It is an eval topic (`forbid`), with what the woman's rune is for.
- **Rule 5.** What he means to do shows at `armed` only as "find who killed him": he does not name her, and the
  talk is shut. Her name and the deed open together, at `over_her_body`.
- **Her name.** By then the Tarnished has taken her rune, and has known her since the Hold.
- **His brother's name** is a name only; he says it himself on waking, so it is his from `armed` on.
- **How she dies.** The page has him kill her in one place and stand over her in another; that he killed her is
  LIKELY. It is for the alpha list.
- **Left without a stage:** the case where the Tarnished killed the hunter for his armour. The twin then wakes to
  a fight, not a meeting: he is hostile, and no line is prepared for the talk.
- **Fia's file** needs no line for her death at his hand: her last stage refuses talk already (§10).
- **Aliases as leads:** `devin.armed`, `devin.avenged`, `devin.gone`. The flag research holds a block for him
  (base 4060, three steps 4065 to 4067, unverified), three steps for our three; which is which is a guess until
  play shows it, so they stand at id 0 (O209).
- **Settled with the Engine session (K322, its second reading):** the page holds his name back under a label of
  ours; `asleep`'s step stands at the first sighting, since he has no first talk, and so does Gurranq's first;
  `gone`'s step stands at the change itself; the combat seeds play at `armed` alone. Lore then took the brother out
  of the claims, the seeking, the ties and what stirs him, which that reading had not named.
- **Test questions from** `over_her_body`: who killed your brother, and how do you know; who brought you the
  armour; who carried her the blade (he must not know); what will you do now.

## 34. The names they say themselves (sheet B31, 2026-12-22)

The tables above are kept as drafted. Since [sheet B31](../../lore/reviews/B31-the-names-they-say.md) the lines of
thirteen characters hold the name of the person they tell of, from the stage at which they say it: Diallos (Lanya),
Yura (Eleonora), Latenna (Lobo, Phillia), Blaidd (Darriwil, Ranni), Iji and Rogier (Ranni), Sellen (Azur, Lusat),
Varré (Mohg), Melina and Ranni (Torrent), Fia (Godwyn), D (Gurranq) and Millicent (Malenia). The sheet has every
line, old against new.

- **§4, Blaidd's `quarry`, is replaced:** "The man you hunt is Darriwil, a traitor. He is thought to have run to
  these parts; where he is now, you do not know." The old line told where the man is, which Blaidd does not know.
- **§17, Yura's last line** may now say who cut him down, since he says it himself as he dies. That she is near
  stays out.
- **§18, Ranni** has a line of her own at the church: the steed's name, by which she asks after him.
- **The road lines stay nameless.** They also stand in the prompts for lines written ahead, where a character may
  use only their own name.

## 35. The names, said more plainly (sheet V9, 2026-12-22)

The first run on §34's lines ([sheet V9](../../lore/reviews/V9-the-names-and-the-road-planned.md)) showed that seven
of the seventeen questions on a name were often dodged, by both models. Eight lines of seven characters were
reworded: Blaidd's `quarry` and `sworn`, Iji's `in_service`, Varré's `knighted`, Yura's `quarry`, Fia's `roots`,
Millicent's `on_plateau` and D's `deathroot`. The sheet has each, old against new, and replaces §34's wording of
`quarry`.

- **Say what may be said, not what may not.** "To no one she has not received" was read as "to no one". A line that
  opens a name says that this Tarnished may hear it, and gives it.
- **Yura has a line before the academy's gate** (`unnamed_quarry`): whether there is one he hunts above the rest, he
  keeps to himself for now. Without it he denied it.
- **D's line now holds what the beast gives in return** and that the way is a hidden gate, since the models made up
  both.
- **The 80 words are a hard limit.** Over them the engine leaves a line out: in a draft of this change Varré's
  prompt lost his lord's name. The lint names the stage.
- **Later (2026-12-22, [sheet V9b](../../lore/reviews/V9b-the-names-again-planned.md)):** Fia's, Millicent's, D's
  and Yura's lines were reworded once more, and Iji has a new one, `her_childhood`. A name wants the main clause,
  near the words of the question; and where a line tells what someone does and not why, a model makes up the why.

## 36. What they offer to tell (B33, 2026-12-22)

Nineteen own lines of fifteen characters, six of them new, on sheet B33-what-they-offer-to-tell. The rule they come
from: a line that says someone is ready to tell, warn or send holds what they tell, or where they send. New
segments: `gowry.needle_sought`, `rya.thief`, `rya.night_shape`, `iji.the_city`, `d.offer` and `boc.robbed`.

Rya's order is now `at_home`, `true_shape`, `hidden_way`, `asks_death`. The bare segment `hidden_way` is taken out
(the Engine session, K417): `night_shape` is the hint itself, and opens during `hidden_way`.

**Later (2026-12-22, sheet B36, "What is this place?"):** every stage's `where` names its place as the map does,
where the map has a name for it. The drafts above keep their first wording; the persona files and the sheet are the
record now.

**Later (2026-12-23, K495):** a stage's `where` may differ by region (`where_in`), and D's four are split so. Two
can't be told apart by region, so their `where` is true of both places: Iji's `in_service`, "on the Carian lands,
where the manor and your lady's tower stand", and Yura's `after_gully`, "in the country about Agheel Lake and the
river gully".

## 37. Steps told by where they are met (2026-12-23; for the Engine)

**Later (2026-12-24, sheet B68):** Rogier keeps what the mark told him at `sleeping` too (`sleep_named`), and his three
lines say that he knows what others only guess at. A line of the library that says less than a character knows is kept
from them: `over` on a segment while it is open, `without` in `[belongs]` for good.

**Later (2026-12-24, y1.65).** Most of these steps have a number now, read in the scripts by the very bodies below:
sheet B59, "Read in the scripts", holds the list. The form `met = [...]` is needed only for a step named here and
not there.

After sheet B59 and Quarry's y1.64, 105 of the 201 stages after a persona's first can be read, and 96 wait for a
step that has no number. For 18 of those the game shows the step without any number: the person stands in a region
where none of their earlier stages stands. The game puts them there only when the step is reached, so to meet them
there is to know it (LIKELY for each row, from the places in this document).

Today such a meeting is allowed (O219's guard lets it pass, since a stage that can't be read stands there), but the
prompt tells the road of the old stage as past and names no place, and every library line that asks for the step
stays shut.

**The rule proposed.**

- A row of the catalogue without a number may say where the step is met: `met = { who = "roderika", at =
  "roundtable" }`, and `after = "<step>"` where they have stood there before.
- The step has passed once the person has been in reach of the talk key in that region, awake, not hostile, not a
  summon and not on a boss bar. The region is the one the place map gives, never a neighbour's by the nearest site
  of grace.
- It is kept with the playthrough, as `passed` is, and both flag() and passed() read it as true. File order already
  lets a later stage win.
- Before the meeting the step is Unknown, as today, so nothing is told too early. Once the row gets a number, the
  number is read and `met` goes.

| Who | Step | Met in | Only after |
|---|---|---|---|
| bernahl | `bernahl.at_manor` | volcano_manor | none |
| boggart | `boggart.at_moat` | leyndell | none |
| corhyn | `corhyn.in_capital` | leyndell | none |
| devin | `devin.avenged` | depths | none |
| diallos | `diallos.at_body` | liurnia | none |
| diallos | `diallos.learned` | roundtable | `diallos.at_body` |
| hyetta | `hyetta.at_door` | depths | none |
| jerren | `jerren.hunt_done` | raya_lucaria | none |
| millicent | `millicent.on_plateau` | altus | none |
| millicent | `millicent.in_snows` | mountaintops | none |
| millicent | `millicent.at_tree` | haligtree | none |
| nepheli_loux | `nepheli.at_village` | liurnia | none |
| nepheli_loux | `nepheli.heartsick` | roundtable | `nepheli.at_village` |
| roderika | `roderika.in_hold` | roundtable | none |
| rya | `rya.on_plateau` | altus | none |
| rya | `rya.at_home` | volcano_manor | none |
| sellen | `sellen.in_puppet` | liurnia | none |
| yura | `yura.dying` | altus | none |

**Left out:** sellen.stone_given (a thing in the Tarnished's keeping, not a person); boc.reborn and corhyn.lost (no
talk there either way). **What it can't tell:** the 57 steps taken on the same ground as the one before, and the 14
of those who go with the Tarnished. Those need numbers. Melina's four stages come with the Engine's own numbers.

### By the body met (the same evening; the Engine's K553)

The game places a separate body of a character for each place they come to, often for each step, and each has a
number of its own (the census of O59, `leads/named-census.json`). The engine reads that number for everyone near. So
a body tells more than a region.

**Not to be read as "met" yet.** The game may keep every body loaded and switch off all but one, and EldenNet can't
tell a switched-off one so far. Then to stand in the Hold would mark a step passed on the first day. The Engine has
asked Lodestar for the mark; no row goes in before its word.

**The better road** is the script that switches a body on: it should ask a flag, and that flag is the step's number.
It would serve steps on the same ground as well. These are the bodies to ask for. The places are FACT from the
census; that the body is the step's is LIKELY in the first table, where the map tile holds no other place of theirs,
and SPECULATION in the second, where only the order of the numbers speaks.

| Step | Bodies | Where |
|---|---|---|
| `bernahl.at_manor` | 16000750 | the manor |
| `boggart.at_moat` | 1044520700, 1044520701 | the capital's moat |
| `corhyn.in_capital` | 11000725 | the capital |
| `devin.avenged` | 12030710 | the deep roots |
| `diallos.at_body` | 1037440700 | his servant's body |
| `edgar.at_body` | 1045340705 | his daughter's body |
| `hyetta.at_bellum` | 1036490700 | the church in the north |
| `hyetta.at_door` | 35000700 | beneath the capital |
| `latenna.errand_done` | 1047580705 | the hidden snowfield |
| `millicent.on_plateau` | 1038510705 | the plateau, its hill |
| `millicent.at_windmill` | 1042550700, 1042550705 | the windmill village |
| `millicent.in_snows` | 1051560705 | the snows |
| `millicent.at_tree` | 15000700, 15000701, 15000702, 15000703 | the city at the tree |
| `nepheli.at_village` | 1034420700 | the village in the marsh |
| `roderika.in_hold` | 11100710, 11100711, 11100712 | the Hold |
| `rya.on_plateau` | 1038500700, 1038510700 | the plateau |
| `rya.at_home` | 16000720, 16000721, 16000722, 16000723 | the manor |
| `sellen.at_body` | 1041330700, 1041330701 | the ruined cellar in the south |
| `sellen.in_puppet` | 1034500705 | the cellar behind the manor |
| `yura.dying` | 1039520701 | the church on the plateau |

| Step | Body, a guess by order | Others there |
|---|---|---|
| `boggart.dying` | 1044520701 | 1044520700 |
| `diallos.learned` | 11100726 | 11100725 |
| `nepheli.heartsick` | 11100781 | 11100780 |
| `roderika.tuner` | 11100711 | 11100710, 11100712 |
| `rya.true_shape` | 16000721 | 16000720, 16000722, 16000723 |
| `rya.asks_death` | 16000722 | 16000720, 16000721, 16000723 |
| `rya.woken` | 16000723 | 16000720, 16000721, 16000722 |
| `prisoner.freed` | 35000715 | 35000716, 35000720 |
| `millicent.at_shack` | 1050380706 | 1050380705, 1050380710 |
| `jerren.hunt_done` | 14000716 | 14000715, 14000717 |

## 38. Rogier asleep, and the witch's anger (2026-12-24; sheet B59)

y1.69 and y1.70 show two steps where Rogier's track had one, so he has a stage more, the last in his file. The
reviewed text of `sleeping` stays, and only the new stage refuses a talk.

| Who | Stage | Opens | Text |
|---|---|---|---|
| Rogier | `asleep` | `passed('rogier.asleep')` | "You have sunk into a deep sleep on your balcony in the Hold." |

In it he hears nothing and answers no one. The journey page has a line at a sighting: "He had sunk into a deep sleep on
his balcony, and did not wake."

Ranni's `drugged` asks `ranni.drugged` alone. That the game clears this flag when she forgives is SPECULATION, until
play shows it. `ranni.absolved` is gone from the catalogue, as no other step needs it.

## 39. What the player comes to them for, further on (2026-12-24; sheet B64)

Read as §36 was, on the stretch from Liurnia to the capital. Each line is what that person says or owns to at that
meeting in the game, on the saved wiki pages, in our words.

| Who, stage | What they hold | Leaves out |
|---|---|---|
| Boggart, `in_the_shack` | The girl's necklace is with him, stolen and not regretted; he sells it, and warns of her | What is amiss with her: he does not say, and does not know |
| Rya, `invited` | Whose house it is, and the two ways up, the lift that stands still and the tunnel | What she truly is, and what the house hunts (her `forbid`) |
| Blaidd, `sworn` | What the two look for, where it lies, and where he starts | Why the way is shut: that is Iji's to tell |
| Diallos, `joined` | What the house's lady told him, and that he half believes it | That he will not find it in himself |
| Ranni, before she takes the Tarnished in | That she gives no account of the four arms and the second face | The reason, which she tells much later |
| Ranni, `in_tower` | Her offer, the theft she owns to, and what she is after, in one breath | How death was stolen and what came of it; the treasure |
| Gideon, `capital_reached` | The names of those who keep hidden | Where any of them is: he asks that himself |

Miriel's part on absolution (`places.liurnia.church_of_vows#dew`) says what is done and with what. It leaves out the
price of the dew and where it is found.

## 40. The late game's own words (2026-12-24; sheet B65)

| Who, stage | What they hold | Leaves out |
|---|---|---|
| Enia, `waiting` | The Rune of Death's second name, that the Golden Order left it out, and that she stands in nobody's way now | Who keeps it, and where |
| Rya, `true_shape` | Tanith is her mother; she was told of a great king's favour; why she goes about as a girl | How she was truly born: `asks_death` |
| Corhyn, `capital` | The riddle itself: one god, and Radagon's name beside hers | The answer: he never hears it |
| Ranni, `pledged` | The order of moon and stars, and that it is to be carried away from the land | That the Tarnished may bring it about at the end |

The doll's talks: the first answer can come at any of the three graces, and once she was spoken to at a later one she
keeps to that talk at the earlier ones as well. So `past_told` may never come, and `wolf_told` can stand without it; no
line or stage here asks for the first before the second (Lodestar's question, 2026-12-24).

## 41. Where to look for what they asked (2026-12-28; sheet B204)

Each source is the person's own page [WIKI], read for what they say themselves; the words are ours.

- **The sorcerer on the balcony.** `mark_sought`: he names no place for the mark [LIKELY that he knows none]. `named`:
  he suspects the witch at the manor of her family, north of the academy, where its old vassals have been gathering.
- **The companion of the dying.** `clue`: her map leads to a tomb in the north-east of Liurnia.
- **The young knight.** `learned`: they hide in a manor on Mount Gelmir's peak, reached by the old road that goes west
  from the windmill village.
- **The witch.** From `in_service` on: the half-wolf says after the general's fall that the star opened the way down.
  That she knows it as well is LIKELY: the stars are hers to read, and she sent him.
- **The man in the white mask.** `last_trial`: one's own maiden is the custom; as they have none, anyone's will do.
- **The preceptor.** `scheme`: he describes the starlight and names no place; his servant sells a map to it, and he
  doesn't say so.
- **The beast in the sanctum.** `gurranq.fed`: with the first feeding he gives an eye of stone. By its own page it
  trembles when Deathroot is near.
- **The blind girl.** `following`: others gave her the fruit before, who wailed without words and touched her eyes
  with thin, shaking hands. `another_fruit`: by its name the second kind bears the print of fingers.
- **The secret medallion.** It is called so now by the three who speak of it, and in the line on the hidden snowfield.

## 42. Where they go next (2026-12-28; sheet B205)

Each source is the person's own page [WIKI], read for what they say themselves; the words are ours.

- **The warrior jar.** `stuck_again`: once free he goes to the burning mountain in the north, to be forged anew there
  without fear of cracking. `lava`: he finds it hardly more than lukewarm, may go eastward, and knows an old saying
  about the fire on the giants' peak above the clouds. The line leaves out what that fire can do.
- **The teacher of prayers.** `at_the_hold`, once the Tarnished has stood on the plateau: he thinks of leaving the
  Hold to seek the scholar, who has come to these lands alone to think on the Golden Order. `seeking`: he supposes
  that the scholar is nearer the Erdtree.
- **The lord on the ruin.** `fort_retaken`: he sets out for his fort at once and will await the Tarnished there, to
  knight them.
