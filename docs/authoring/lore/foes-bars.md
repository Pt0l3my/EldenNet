# The great foes' bars: what research gives and what the game must

For roadmap S14.3.f (O216, O212). `content/eldenring/knowledge/foes.toml` holds forty-three entries, every one
inert: `bars` wants the name ids the health bars show, and an id goes in only once it is verified in game. This
sheet is for whoever verifies them. It says, for each entry, what the bars are expected to show, where a second
name appears in the same fight, where the same name stands on another fight, and which kill-flag lead our research
already holds. Written 2026-12-19 by Lore.

## What research cannot give

No name id. The wiki holds none, and ER05 §7 and ER07 §3 hold kill flags (for the flag catalogue), not the ids a
bar shows. The ids are the owner's game's to give: a count-and-id job on the owner's PC, or play. Nothing below is
a fact about ids; it is what to look for.

## How to read the table

- **Bars**: what the fight shows, by the wiki's page for the foe. "Held" is what a page says; "GK" is general
  knowledge of the fight that no page read here states, owed to play.
- **A second name**: where the fight puts a new name on a bar. This is where a second-part line can apply (a
  stage's condition on the bar now shown), and where the step's name changes.
- **Elsewhere**: other fights under the same name, which need a `region` on the entry (sheet P20's rule).
- **Lead**: the catalogue's alias where the entry names one, or a kill flag in ER05 §7 or ER07 §3. All
  unverified.

## The nineteen of the first table

| Entry | Bars | A second name | Elsewhere | Lead |
|---|---|---|---|---|
| `bridge_omen` | one name | none | the same name is fought again before the capital (one entry; the step stands at the first) | `margit` |
| `storm_lord` | one name | none (GK: the turn changes his arm, not his name) | none | `godrick` |
| `academy_queen` | one name over two parts (GK) | none expected; if the second part shows another id, her second-part line applies | none | `rennala` |
| `general` | one name | none | none | `radahn` |
| `manor_lord` | two bars in turn (Held): the serpent has a bar of its own, emptied before the man is fought | yes: the man's name, on the second bar | none | `rykard` |
| `gold_warrior` | one name; the wiki lists it under the first lord's name with a label in brackets | none | maybe `first_lord`: see below | 9105 (ER07 §3) |
| `capital_king` | one name | none | none | `morgott` |
| `forge_giant` | one name | none (GK) | none | `fire_giant` |
| `hooded_pair` | three bars at once (Held): one for the pair, and one for each of the two | none | the two own bars are likely to carry names that stand on other fights: see below | `godskin_duo` |
| `falling_city_beast` | one bar; at half health the second part begins and shows him under another name (Held); that the bar's name changes is GK | yes, if the id changes | none under this name; the person met in a far sanctum is listed under a longer one (Held) | `maliketh` |
| `gideon` | one name | none | none | 9106 (ER07 §3) |
| `first_lord` | one bar, not refilled; at half health he shows his other self (Held); that the bar's name changes is GK | yes, if the id changes | maybe `gold_warrior`: see below | 9107 (ER07 §3) |
| `within_erdtree` | two fights in turn under two names (Held): one step for both | yes: the second fight's name | none | 9123 (ER07 §3), the second's fall |
| `antlered_spirit` | one name | none | a lesser one of its kind under another name (GK) | none |
| `rot_lake_creature` | one name | none | another of its kind under a different name, in a tunnel (ER07 §3: 9268) | 9108 (ER07 §3) |
| `dream_dragon` | one name | none | none | none |
| `blood_lord` | one name | none | the same person under another name in the sewers (`sewer_omen`) | `mohg_lord` |
| `haligtree_swordswoman` | two parts under two names (Held): the first bar is emptied, then the second part begins | yes: the second part's name | none | `malenia` |
| `storm_dragon` | one name | none | none | `placidusax` |

## The twenty-four of the second table

| Entry | Bars | A second name | Elsewhere | Lead |
|---|---|---|---|---|
| `academy_wolf` | one name | none | none | none |
| `manor_knight` | one name | none | the other knight's name differs (Held); `region` given | none |
| `cliff_wyrm` | one name | none | others of its kind carry a shorter name (GK) | none |
| `gate_sentinel` | one name | none | the same name in the falling city (Held); `region` given | none |
| `temple_one` | one name | none | **likely the same name on one of the pair's own bars in the falling city; no `region` yet: see below** | none |
| `sewer_omen` | one name | none | none under this name | 9125 (ER05 §7) |
| `snow_commander` | one name; he calls two knights, who are not expected to show bars (GK) | none | none | none |
| `haligtree_knight` | one name | none | `region` given | none |
| `falls_gargoyles` | two foes (Held), the second joining at about half the first's health; whether their two bars carry one name or two was not returned | none | others of the kind under other names (GK) | none |
| `silver_double` | one name | none | a second fight under a different name (Held) | none |
| `headland_beast` | one name | none | one of its kind in a pair's fight under the pair's name (GK) | none |
| `gaol_prisoner` | one name | none | none | none |
| `drowned_mariner` | one name | none | four more (Held); `region` given | none |
| `root_champions` | a fight in waves (Held); what its bar or bars show was not returned | not returned | none | none |
| `shaded_lord` | one name | none | none under this name | none |
| `witch_dragon` | one name | none | fought twice under the one name (one entry); **the first fight ends when she flies off, not at a fall** | none |
| `swamp_commander` | one name | none | none | none |
| `catacomb_assassin` | one name | none | three more (Held); `region` given | none |
| `earth_shadow` | one name | none | none | none |
| `cellar_keeper` | one name | none | a second fight (Held); `region` given | none |
| `sea_cave_chiefs` | two foes, both of which must fall (Held); two bars under one name (GK) | none | none | none |
| `crystal_knight` | one name | none | one fight only (Held) | none |
| `cleaver_one` | one name | none | one fight only under this name (Held) | none |
| `windmill_one` | one name | none | under a tower in the east (Held), and likely on one of the pair's own bars in the falling city; `region` given | none |

## Four things for the Engine session

1. **`temple_one` needs a `region`** (`volcano_manor`). The pair's fight in the falling city shows a bar for
   each of the two beside the pair's own (Held, read 2026-12-19). The page calls the two by the names of this
   entry's foe and of `windmill_one`'s, so their bars likely carry those names (LIKELY: the page does not quote
   the bars). If so, without a region that fight would stand this entry's step, with a title and line that
   describe the Manor's temple. `windmill_one` is already safe by its region. This is sheet P20's rule; P20
   missed it because it read each name's own list of places, and the pair's page is another name's.
2. **`hooded_pair` wants the pair's bar only.** Its `bars` should take the id of the bar that names the pair,
   never the two own bars: those are the two entries above.
3. **The gold shade and the first lord.** If their bars prove one id, a region will not part them (both stand
   in the capital). The tell is the world's stage: the shade stands only until the capital is ash, the lord
   only in the capital of ash. So `gold_warrior` holds until the ash and `first_lord` since it.
4. **A fight that ends without a fall.** The witch's dragon leaves her first fight alive (Held: below half
   health she flies off and the fight ends), and the omen on the bridge is beaten at his first but not slain.
   The dragon's step must not be marked felled when her bar goes at the first fight: only her fall at the second
   place marks it. The omen's is marked at his first defeat, as his line as felled says. If the mark reads the
   bar's going, it needs the bar's health at that moment; if it reads a kill flag, the dragon has no lead yet.

## Kill-flag leads

Eighteen of the forty-three have one: the twelve the catalogue's aliases carry, and six more in our research (the
table's last column). The other twenty-five have none. They would come from the two datasets ER07 §1 read, which
are not on Lore's machine; asked of the Engine session (e205).

## Sources

The wiki's pages for the pair in the falling city, the gargoyles, the two within the Erdtree, the serpent and the
man, the beast and his other name, the first lord under both names and as the shade, the swordswoman, and the
chiefs, read 2026-12-19 for sentences on bars and phases only; with `primer/wiki/J-more-foes.md`, its Later part
on names that stand on more than one fight, and sheet P20. Nothing of the pages' text is kept.
