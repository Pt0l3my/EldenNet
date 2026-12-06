# Primer: the playthrough

The order a journey can take, and the world stage each step falls under. Ids are
`lore-note:primer.playthrough.<section>`. The stages are `world/stages.toml`'s; the fixture states are
`tests/fixtures/flagstates/`. Criteria are written against stages and verified flags, never against this note:
it is here so that authors know which orders are possible and which states can never happen.

## The main road

| Step | What happens | World stage it sets | Fixture state |
|---|---|---|---|
| 1 Arrival | The Tarnished wakes in a graveyard cave, climbs out to the First Step, meets Kalé at the church, and is given the accord and the steed at the gate's grace | none | `fresh` |
| 2 The grassland | Limgrave, the southern headland, the Mistwood; the Fell Omen on the castle bridge; the Roundtable opens | none | `fresh` |
| 3 The castle | Stormveil; Godrick falls; the first Great Rune | `castle_fallen` | `after_godrick` |
| 4 The lake | Liurnia; the academy; Rennala falls; the second Great Rune | `queen_fallen` | `two_runes` |
| 5 The east | Caelid; the festival; Radahn falls, and a star with him | `general_fallen`, `star_fallen` | `after_radahn` |
| 6 The plateau | Altus by lift or by the precipice; the burnt mountain; the Manor; Rykard falls | `manor_lord_fallen` | `after_rykard` |
| 7 The capital | Leyndell; its king falls; the thorns bar the Erdtree | `capital_king_fallen` | `after_morgott` |
| 8 The palace | The palace of blood; Mohg falls | `blood_lord_fallen` | `after_mohg` |
| 9 The forge | The mountaintops; the giant; the Erdtree burns | `erdtree_burned` | `erdtree_burned` |
| 10 The ash | The falling city; Maliketh; Death loosed; the capital under ash | `capital_ashen` | `ashen` |
| 11 The end | Gideon; Godfrey; the Erdtree's heart; a mending is chosen | (an ending; ER07 §2.1) | none yet |

[F ER07§2] holds the stages' flags; the order of steps is [GK]. The fixture states follow one common order and are
not the only one.

## What must come before what

- [GK s1] Nothing in step 2 needs anything but arrival.
- [GK s1] **The castle can be passed by.** A path under the cliff leads to Liurnia with Godrick alive. A journey can
  hold `queen_fallen` without `castle_fallen`.
- [GK s1] **The capital asks for two Great Runes, any two.** Godrick's and Rennala's are the usual pair; Radahn's or
  Rykard's serve as well. So `capital_king_fallen` implies two of the four earlier stages, and no particular one.
- [GK s1] **Altus needs no shardbearer.** The lift needs a medallion whose halves lie in two forts (Limgrave and
  Caelid); the precipice needs only its own guardian beaten.
- [GK s2] **The festival** opens when the journey has gone far enough (reaching the plateau is the usual trigger;
  which flags open it is S6's to verify). Radahn can fall before or after Rennala, and before or after Godrick.
- [F ER07§2.4 s2] **The star falls only after Radahn**: `star_fallen` holds only with `general_fallen`.
- [GK s2] **Rykard, Mohg and Malenia are off the road.** None is needed for the ending. `manor_lord_fallen` and
  `blood_lord_fallen` can be absent at every later state, or arrive late.
- [GK s2] **The mountaintops need the capital's king dead** (the lift's token is given after him):
  `erdtree_burned` implies `capital_king_fallen`.
- [F ER07§2.5 s3] **The ash follows the burning and Maliketh**: `capital_ashen` implies `erdtree_burned`.
- [GK s3] After the burning the capital as it was is gone: what could be done there only before is closed.

States that cannot happen, for the lints' fixtures and the review: a fallen star with Radahn alive; ash without
the burning; the burning with the capital's king alive.

## Side roads and their gates

| Road | Opens when | Leads to |
|---|---|---|
| The first underground river | [GK s1] A well in the Mistwood; nothing else | The lower banks beneath an eternal city |
| The second underground river | [GK s1] A well in eastern Liurnia | Its lower banks; the other eternal city is reached by Ranni's road only (questlines: ranni) |
| The eternal city above the first river | [GK s2] `star_fallen`: the star breaks a way down in Limgrave | Ranni's treasure; the aqueduct to the Erdtree's roots |
| The Erdtree's roots | [GK s2] Through the aqueduct, or up from the capital's depths | The dead prince; Fia's road |
| The capital's depths | [GK s2] The capital reached | The omens' prison; (s3) the Three Fingers' door |
| The palace of blood | [GK s3] Varre's medal, or a gate in the hidden snowfield | Mohg; `blood_lord_fallen` |
| The hidden snowfield and the Haligtree | [GK s3] The second lift with the secret medallion (questlines: latenna, albus) | Malenia |
| The Divine Towers | [GK s2] Each by its own bridge or riddle | A Great Rune restored, once it is won |
| The Bestial Sanctum | [GK s2] A gate in eastern Limgrave that D speaks of, or the long way through Dragonbarrow | Gurranq |

## Roads of the named, against the main road

When each NPC's road can move, for stage tracks and ties (questlines.md has the steps).

| After | Roads that can move |
|---|---|
| Arrival | Kalé, Varre (first words), Yura, Boc, Roderika, Irina and Edgar, Kenneth Haight, Sellen, D, Patches, Alexander, Blaidd (the howl), Ranni as Renna |
| The Roundtable opens | Hewg, Enia, Gideon Ofnir, Fia, Corhyn, Diallos, D |
| `castle_fallen` | Rogier and Nepheli Loux return to the hall; Gostoc; Varre's second meeting (a Great Rune won and the Fingers met, ER07 §4.3) |
| Liurnia reached | Hyetta, Thops, Rya, Boggart, Iji, Latenna, Albus, Miriel, Jar Bairn; Ranni under her own name |
| `queen_fallen` | Boc's wish; Rennala's rebirth |
| The festival | Blaidd, Alexander, Jerren |
| `star_fallen` | Ranni's road onward; Blaidd; Fia's road (through the mark on Ranni's body) |
| Altus reached | Corhyn and Goldmask; Millicent's second meeting; the Dung Eater's room; the Manor's people |
| `manor_lord_fallen` | Tanith's last stage; Patches's gift; Bernahl leaves; Rya's choice |
| `capital_king_fallen` | Melina names the forge; Nepheli Loux's lordship (with `castle_fallen`) |
| The mountaintops | Yura's body as Shabriri; Alexander's and Bernahl's last meetings come after, in the falling city |
| `erdtree_burned` | The hall fails: Hewg, Roderika, Enia; Gideon Ofnir's last stand; Goldmask's end |

Every row is [GK] but where questlines.md cites a label; it says when a road *can* move, never that it has.

## A new journey

[L ER04§4.3] A finished journey can be begun again with its number raised. World stages and roads start over;
only the journey number tells an NPC's file that this is not the first time (`journey >= 2`), and by O86 an NPC
holds nothing of an earlier journey unless a text opened on that number says so.

## Wiki check, 2026-12-06

What the wiki check of this day corrected or added to the claims above (`wiki/D-lore-and-world.md`, read by search;
`../README.md` §2 for the `W` label). The earlier claim stands above; where the two differ, this section is the one to
write from.

- [W s2] Corrects "The capital asks for two Great Runes": any two of five. `capital_king_fallen` implies two of
  `castle_fallen`, `queen_fallen`, `general_fallen`, `manor_lord_fallen`, `blood_lord_fallen`; the general's and the
  lord of blood's alone is the wiki's shortest road, so a fixture state with only those two is possible. One page adds
  that the gate does not open to one who has never been to the Roundtable.
- [W s3] Corrects "After the burning the capital as it was is gone": it is gone after the black blade falls, not at
  the burning. Between the forge and that fall the capital stands as it was. Re-key the line to `capital_ashen`. (One
  page explicit, another implying it.)
- [W s3] Corrects "Roads of the named", row `erdtree_burned`: split it. At `erdtree_burned` the Roundtable burns
  within, its smith and its tuner still serving, and the deathbed companion is at the roots whether or not she was
  ever spoken to; at `capital_ashen` the hall's leader has left it and stands in the city.
- [W s2] Corrects "Side roads", the second river: its eternal city and the lake of rot are not on the princess's road
  only. A way leads from the north-west of the roots to the river's main reach (two readings agree). And the roots lie
  down from the capital's depths, not up: by that road the roots, the second city and the lake of rot need neither the
  general nor the princess, only the capital.
- [W s2] Corrects "Roads of the named", the festival: the red castle has three states. Before the festival and after
  it the castle is its soldiers'; during it they are away. [W? s2] What begins the festival: three pages give three
  wordings (the plateau reached is the usual one); the flag needs the game.
- [W s2] Deepens the ways to the plateau: four. The great lift with both halves of its medallion; the mine and the
  precipice west of it; being carried off from the academy to the Manor's cellars; or up through the first eternal
  city and the roots.
- [W s2] The star: a crater south of the Mistwood, marked on the map, with rubble hanging over it; the red castle back
  to its soldiers. It is not on the required road.
- [W s3] The endings are six: the Ring mended as it is; three by a rune of someone's making (the silent scholar's, the
  deathbed companion's, the capital's prisoner's); the princess's; the flame's.
- [W?] Not checked: a Great Rune dull until restored at its tower; "A new journey".
