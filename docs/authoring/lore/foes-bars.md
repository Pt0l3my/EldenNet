# The great foes' bars: what research gives and what the game must

For roadmap S14.3.f (O216, O212). `content/eldenring/knowledge/foes.toml` holds forty-three entries, every one
inert: `bars` wants the name ids the health bars show, and an id goes in only once it is verified in game. This
sheet is for whoever verifies them. It says, for each entry, what the bars are expected to show, where a second
name appears in the same fight, where the same name stands on another fight, and which kill-flag lead our research
already holds; the last section adds the leads of the two datasets ER07 read. Written 2026-12-19 by Lore.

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

## Kill-flag leads from the two datasets (added 2026-12-19)

The Engine session asked for an alias lead for each entry where the datasets give one (K221). Both were cloned
again, read-only, outside the repository, at the commits ER07 §1 names: the event-flag index at `4d20990` and
the table at `393c439`. Read as ER07 read them, and under its rules: every row is a lead, unverified; no label
text is kept; the table's group for a foe is FACT about the table, and the identity is LIKELY until S6 sees the
flag change. "Local" is the map's own defeated flag, with the encountered flag in brackets where the table has
one; "global" is the 91xx or 92xx kill flag in the table's group for that foe. "Table line" is the group's line
in the table's flag manager. The last column says whether the index's own label for the global flag fits the
foe the table gives it to.

| Entry | Local defeated (encountered) | Global | Table line | The two datasets |
|---|---|---|---|---|
| `bridge_omen` | 10000850 (10000851) | 9100 | 1849 | agree |
| `storm_lord` | 10000800 (10000801) | 9101 | 1859 | agree |
| `academy_queen` | 14000800 (14000801) | 9118 | 2121 | agree |
| `general` | 1252380800 (1252380801) | 9130 | 2296 | agree |
| `manor_lord` | 16000800 (16000801) | 9122 | 2592 | the index's label is a development name |
| `gold_warrior` | 11000850 (11000851) | 9105 | 2492 | agree |
| `capital_king` | 11000800 (11000801) | 9104 | 2513 | agree |
| `forge_giant` | 1252520800 (1252520801) | 9131 | 2674 | agree |
| `hooded_pair` | 13000850 (13000851) | 9114 | 2692 | agree |
| `falling_city_beast` | 13000800 (13000801) | 9116 | 2702 | agree |
| `gideon` | 11050850 (11050851) | 9106 | 2743 | agree |
| `first_lord` | 11050800 (11050801) | 9107 | 2734 | agree |
| `within_erdtree` | 19000800 | 9123 | 2713 | one group for both fights; the label says only that it is the last |
| `antlered_spirit` | 12090800 | 9133 | 2918 | agree (the lesser one of its kind: 12080800, 9132) |
| `rot_lake_creature` | 12040800 | 9108 | 2838 | agree |
| `dream_dragon` | 12030850 | 9111 | 2883 | **the index's label does not name it: by the table alone** |
| `blood_lord` | 12050800 (12050801) | 9112 | 2908 | the index's label is a development name |
| `haligtree_swordswoman` | 15000800 (15000801) | 9120 | 2813 | agree |
| `storm_dragon` | 13000830 | 9115 | 2684 | agree |
| `academy_wolf` | 14000850 (14000851) | 9117 | 2112 | **the two differ: the index's label names another foe** |
| `manor_knight` | 1035500800 (1035500801) | 9181 | 2054 | agree (a fort's flag) |
| `cliff_wyrm` | 39200800 (39200801) | 9126 | 2032 | agree (named by its place) |
| `gate_sentinel` | 1045520800 | none | 2452 | local only |
| `temple_one` | 16000850 (16000851) | 9121 | 2581 | agree (named by its place) |
| `sewer_omen` | 35000800 (35000801) | 9125 | 2503 | agree (named by its place) |
| `snow_commander` | 1051570800 (1051570801) | 9184 | 2625 | agree (a fort's flag) |
| `haligtree_knight` | 15000850 (15000851) | 9119 | 2804 | agree (a description, not a name) |
| `falls_gargoyles` | 12020800 (12020801) | 9110 | 2932 | agree but for the place the label gives |
| `silver_double` | 12020850 (12020851) | 9134 | 2899 | agree (a description, not a name) |
| `headland_beast` | 1043300800 | 9180 | 1911 | agree (a fort's flag) |
| `gaol_prisoner` | 1044350800 | none | 1753 | local only |
| `drowned_mariner` | 1045390800 | none | 1814 | local only |
| `root_champions` | 12030800 (12030801) | 9135 | 2867 | agree (a description, not a name) |
| `shaded_lord` | 1039540800 | 9182 | 2355 | a fort's flag; the label's region word is unclear |
| `witch_dragon` | 1034420800 | none | 2106 | local only; the table gives one id for both meetings |
| `swamp_commander` | 1049380800 | none | 2147 | local only |
| `catacomb_assassin` | 30050850 | 9221 | 2080 | agree on the map and that it is the hidden one; the table files it under a road's name |
| `earth_shadow` | none | none | none | **no group in the table** |
| `cellar_keeper` | 1044360800 | none | 1792 | local only |
| `sea_cave_chiefs` | 31150800 (31150815) | 9234 | 1757 | agree (a cave's flag) |
| `crystal_knight` | 31050800 (31050801) | 9237 | 1958 | agree (a cave's flag) |
| `cleaver_one` | 1035420800 | none | 2046 | local only |
| `windmill_one` | 1042550800 | none | 2378 | local only |

What the table shows:

- **42 of the 43 have a local defeated flag, and 34 a global one.** `earth_shadow` has no group at all.
- **Three globals rest on the table alone**, because the index's label does not name the foe or names another:
  `academy_wolf` (9117), `dream_dragon` (9111) and, less so, `shaded_lord` (9182). These want S6 first.
- **The catalogue's twelve agree** with the table on every id the catalogue holds.
- **`within_erdtree`** has one group and one global, the second fight's: the first fight has no flag of its own
  in the table.
- **`witch_dragon`**: the table gives the same local id for both meetings, so it cannot tell the first from
  the second; point 4 above stands.
- **Two flags not in our research** (the index's rows 1700 and 1701): 9290 and 9291, which by their labels say
  that the first and the second boss bar are in use. LIKELY, by the label alone. If they hold in game, they tell
  that a bar is shown without reading the screen's own state; for the Engine session to weigh.
- **Others of the same kind, for `region`'s sake.** The table has separate groups, with other ids, for other
  mariners, the other assassins, the second pumpkin-helmed fight, the hooded one under the eastern tower, the
  lesser antlered spirit and the double in the snowfield's catacomb: each of these falls sets a different flag
  from its entry's. The second sentinel, in the falling city, has no group in the table.

## Sources

`soulsmods/elden-ring-eventparam` `index.md` at `4d20990` (rows 1599 to 1701) and
`The-Grand-Archives/Elden-Ring-CT-TGA` at `393c439`, the flag manager's boss groups, as ER07 §1 cites them.

The wiki's pages for the pair in the falling city, the gargoyles, the two within the Erdtree, the serpent and the
man, the beast and his other name, the first lord under both names and as the shade, the swordswoman, and the
chiefs, read 2026-12-19 for sentences on bars and phases only; with `primer/wiki/J-more-foes.md`, its Later part
on names that stand on more than one fight, and sheet P20. Nothing of the pages' text is kept.

**Later (2026-12-23, K498; the answers are in docs/research/eldenring/leads/bar-name-check.json on docs/quarry):**
the check of the names on the owner's PC answered 173 questions, 83 of them with yes. 38 of the 43 great foes have
their numbers, and the second names this sheet expects in one fight are all there. A name that stands on several
fights has another number for each kind of place, so most need no region any more. The mariner, the assassin and the
cellar's keeper still do. Five have no number: `gold_warrior`, `gideon`, `silver_double`, `root_champions` and
`earth_shadow`. Words for 26 of the 27 numbers left empty went to the Quarry session the same day, and two of them
may be the root champions'. That a bar can be read at all while a fight runs is still to be settled in game.

**Later (2026-12-23), from Quarry's en-0065 and en-0067** (its log y1.55 and y1.56; numbers in its
`leads/great-fights.json`): `root_champions` has five bars, 136100 alone, 132500 alone, then 132900, 137100 and
137000 together, in the order its line tells. `tricia` is LIKELY 903700300 and `hugues` LIKELY 903704520; the next
names job asks. 130401 is `vyke`'s bar in his gaol; 900000521 and 900000601 are on no bar in any script.

**Later (2026-12-23), from Quarry's en-0069** (its log y1.57): the names are confirmed. `tricia` is 903700300,
`hugues` 903704520, `vyke` 130401 and `gideon` 132400. Of the champions' five bars, 136100, 137100 and 137000 name
the champions, and 132500 names Rogier. 903664300 and 903664301 are the catacombs' shades, who have no profile.
