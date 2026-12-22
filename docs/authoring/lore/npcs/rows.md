# What each body is to its character

Written 2026-12-22 by Lore for the Engine session (its message K343): a named character may stand in the game as
several rows, one for each place, shape or fight. A row that isn't in this file is simply the person, at every stage.
The numbers are the census's (`docs/research/eldenring/leads/named-census.json`); what they mean is read from the
map, the team, the talk id and the model together with the character's stage track, so every line here is **LIKELY**
until it is seen in play, and the ones marked with a question mark are a guess.

Three things in the numbers helped:

- A placed row with team 2 is the person as a helper: nothing to say of it, the engine sees a summon by itself.
- A row with team 27 is the person as a foe. (The talk ids do not tell the states apart: a pattern in Jerren's and
  Millicent's numbers held for three of the seven foes' rows, so nothing here rests on it.)
- A row that is placed but has no talk id belongs to a body the game never lets speak: a sleeper, a corpse, a puppet, or
  a stand-in. The festival's courtyard is the one exception met so far: its fighters stand there without a talk id.

## Rows that differ

| Row | Who | Form | From | Until | Why |
|---|---|---|---|---|---|
| 523160010 | Sellen | default | | `new_body` | her sending, in the cellar |
| 523160012 | Sellen | default | `true_body` | `stone_given` | the chained body in the ruins |
| 523160020 | Sellen | default | `new_body` | `took_academy` | the new body, a silent puppet before that |
| 523160024 | Sellen | default | `took_academy` | `ruined` | in the academy |
| 523160124 | Sellen | invader | `new_body` | `took_academy` | the fight, for one who takes the hunter's side |
| 37301024 | Sellen | default | `ruined` | | her changed shape: another model |
| 523120012 | Jerren | default | `at_the_body` | | by the chained body |
| 523120024 | Jerren | invader | `at_the_body` | `hunt_done` | the fight, for one who takes her side |
| 523120124 | Jerren | default | `hunt_done` | | in the academy, after it |
| 41109024 | Boc | default | | `reborn` | his own shape, in the academy |
| 523420024 | Boc | default | `reborn` | | the shape he asked for: a man's model |
| 39509038, 39509138 | Rya | default | `true_shape` | | her true shape: another model |
| 20109110 | Blaidd | default | `imprisoned` | `mad` | in the gaol |
| 20109120 | Blaidd | default | `mad` | | before the tower, a foe |
| 523010068 | Varré | invader | `maze_fight` | `maze_beaten` | the fight in the palace |
| 543110020 | Edgar | invader | `bereaved` | | at the shack in Liurnia |
| 523110112 | Edgar | default | `bereaved` | | beside the girl's body |
| 543260072 | Bernahl | invader | `lord_fallen` | | in the ruined city |
| 523240070 | Gideon | boss | `bars_the_way` | | the fight in the ash |
| 523090010, 523090210 | Patches | boss | | `lake` | the fight in his cave, before he yields |
| 523480156 | Millicent | invader | `at_the_tree` | `after_sisters` | against her, on her sisters' side |
| 523480256 | Millicent | default | `after_sisters` | | after the fight |
| 523310033 | Boggart | default | `dying` | | by the moat, wounded? The other row there, 523310133, is his until then |
| 523140220 | Diallos | default | `dying` | | in the jars' village, after the raid? 523140120 is his until then |
| 20300024, 20310024 | Rennala | boss | | | the two parts of the fight; 20300124 is the one who can be spoken with |
| 523040020 | Vyke | invader | | | before the church in Liurnia |
| 523040050 | Vyke | boss | | | in the gaol on the mountaintops |
| 543390079 | Ensha | invader | | | the attack in the Hold; 523390079 stands there and never speaks |

Four rows have no talk id and are the person all the same, since the character never speaks (or, at the festival, is
met there): 25009038 (the manor's knight), 31710052 (Phillia), and two at the festival, 523440040 and 523550040. The
twin maidens are 500020079, which has a talk id though they never say a word. `arghanthy` is 523820050, the one
placed row of her name; the other, 523820000, stands on no map.

**Corrected on 2026-12-22:** this list named 20600079 as the twin maidens' and 524700000 as Lionel's. The first
carries the Two Fingers' name, the second LIKELY that of the 2026 pack's knight; both now stand below. Lionel's own
row is not known yet.

## Rows to bind to no one

| Row | Why |
|---|---|
| 20600079 | the Two Fingers in the Hold: no profile, and no one can talk with them |
| 524700000, 534700000, 544700000 | LIKELY the 2026 pack's knight, as a helper at the festival and as an invader: her profile comes with the expansion's |
| 523340120 (Nepheli), 523230020 (the Dung Eater) | no talk id, in the tile of Seluvis's cellar: what is left of them as his puppets |
| 523250066, 523250166 (Rogier) | in the deep roots, one of them in a boss slot: a shade called up in Fia's defence, long after his death |
| 523220066, 523220166, 523220366 (Fia) | in the deep roots without a talk id: asleep, or lifeless. 523220266 is the one who speaks |
| 523240000 (Gideon) | in the boss's place, without a talk id, beside 523240070 |
| 523440026 (Tragoth) | a foe's row beside the helper's in the precipice, no talk id: a stand-in |
| 32000032, 32000134 (Kalé) | no talk id, in places he never goes |
| 523630020 (Therolina) | in the tile of Seluvis's cellar, like the two puppets above |
| 523250214 (Rogier), 523110000 (Edgar) | placed without a talk id beside the row that speaks; nothing says what they are |
| 523090410 (Patches), 523490240, 523490340 (Gowry), 20100000 (Blaidd) | no talk id and no entity: stand-ins |
| 20500000, 20501100 (Ranni) | foes' rows without a talk id below the three towers, beside 20500122, who speaks |
| 121610 (whole number) | the shadow by the Ainsel: not Blaidd |

## Rows to leave unbound until someone looks

In each of these a second body stands where the first stood, and the story leaves a corpse there. The number doesn't say
which is which. A corpse that answers would be the worst mistake of all, so the second row waits.

| Rows | Who | What to look at |
|---|---|---|
| 36709020, **36709920** | Pidia | found dead late, at his own place |
| 523100012, **523100112** | Irina | killed once her letter is taken; Edgar's second row stands beside her |
| 46040220, **46040120** | Iji | dies at his anvil after Blaidd; the second row has a talk id of its own |
| 523070020, 523070120, **523070220** | Seluvis | dies in his tower; the third row has a place without a talk id |
| 523330020, **523330024** | Thops | found dead in the academy |
| 523190079, **523190179** | D | killed in the Hold. Five others have the same pair of rows there (079 and 179) and nobody dies in it, so the pair alone proves nothing |

**Asked of Quarry on 2026-12-22, for its next read of the placement files:** how far apart the two bodies of each pair
stand, which place name holds at the border stages' spots, and the rows with a talk number and no name number, where
Aureliette's and Lionel's should be. Its answers go here.

Six rows, one short look each: they could join a play round of the owner's. Until then these people speak from their
first row, which is where a player meets them.
