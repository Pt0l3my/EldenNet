# W1: who knows what of the world's news, the 41

2026-12-19. Asked by the Engine session (K238): for each of the 41 shipped characters, as MEM §12.5 reads them,
the stages that should not hear as the default `all`, what each knows by its own deed or by a tie, and any `home`
that is wrong or missing. Read for it: MEM §12.2 and §12.5, `world/stages.toml`, `world/tracks.toml`, every
persona's stages and every `news` segment in `knowledge/npcs/`, at content a02f8f5a. Where a character's own talk
in the game had to settle a point, the wiki's page for that character was read (O206); nothing is quoted from it.

Values only: the Engine session builds them. Nothing here changes a reviewed text.

## How the default reads, and what is left to say

With `hears = "all"`, which every stage has unless it says otherwise, the nine world stages reach a character so:

| World stage | Reach | Whoever hears `all` holds it as |
|---|---|---|
| `castle_fallen`, `queen_fallen`, `general_fallen` | region, spoiler 1 | rumour, anywhere (Near and Word give the same) |
| `star_fallen` | everywhere, spoiler 1 | fact under a sky; rumour under a roof or below ground |
| `erdtree_burned` | everywhere, spoiler 2 | fact under a sky; nothing without one |
| `manor_lord_fallen` | region, spoiler 2 | fact in the manor or on its mountain, by place or home; nothing elsewhere |
| `capital_king_fallen` | region, spoiler 2 | rumour in the capital or on the plateau; nothing elsewhere |
| `capital_ashen` | region, spoiler 3 | fact in the capital or on the plateau; nothing elsewhere |
| `blood_lord_fallen` | linked, spoiler 2 | nothing, without a tie or a stake of its own |

Two things follow, and they shape the sheet.

- **`home` and `at` decide three stages only**: the manor's lord, the capital's king and the ashen capital. For
  the other six, where a character lives or stands changes nothing but the sky over it.
- **A stake of its own or a tie matters in two ways**: it lifts a rumour to a fact, and it is the only way to a
  stage of spoiler 2 or more for someone who is not on its ground.

So the sheet lists, in order: the stages that are cut off (§1), what a character knows for certain by its own
stage (§2), what it knows by a tie (§3), the homes (§4), and what was weighed and left as the default gives it
(§5). A character not named in §1 to §3 is right as the default reads it.

**A stage that refuses talk needs no `hears`.** Nothing is rendered there, so the value would be a record only,
and where the stage is not the last it would be inherited by one that speaks. None is set at such a stage here:
where a character's first stage refuses (the beast of the sanctum), the value goes on the first stage that speaks.
The ones that follow a cut-off stage and inherit it are named.

## 1. Stages that should not hear as `all`

In place already, and right: Blaidd `imprisoned` = `none` (`mad` inherits); Tanith `lord_fallen` = `sky` and
`at_the_body` = `none`.

To add. Every row stops what would have come by word alone, where it is new to the character: the three early
rumours, and the star's rumour where there is no sky. The last column names what it stops beyond that.

| Character | Stage | `hears` | Why | What it stops beyond that |
|---|---|---|---|---|
| `yura` | `dying` | `none` | He lies dying in a church; nothing more reaches him | The plateau's two (the king as rumour, the ash as fact); the star and the burning tree by the sky |
| `diallos` | `dying` | `none` | He is dying of his wounds in the jars' village | The star and the burning tree by the sky |
| `hewg` | `forgetting` | `none` | His mind is going; nothing new stays with him | Nothing more: the Hold has no sky and lies on no fall's ground |
| `fia` | `at_the_roots` | `none` | Far under the earth beside the dead prince; no word comes to the roots | Nothing more: there is no sky at the roots. `asleep` inherits |
| `hyetta` | `at_the_door` | `none` | Alone before a door far beneath the capital | Nothing more: there is no sky so far down. `maiden` inherits |
| `rya` | `forgotten` | `none` | She has woken in an emptied house, with no one left to tell her anything | The manor lord's fall as fact by place: her own line there has her mind at rest, and she does not know why the house is empty |
| `rogier` | `sleeping` | `none` | A sleep is coming over him that he does not expect to wake from | Nothing more: the Hold has no sky and lies on no fall's ground |
| `varre` | `maze_beaten` | `none` | He lies dying in his lord's halls | Nothing more: he is below ground. See §3 for the tie he does not get |
| `alexander` | `duel` | `sky` | The falling city hangs apart from the land: no word of the road, but open sky | Nothing more; the burning tree stays, by the sky |
| `millicent` | `at_the_tree` | `sky` | The hidden city in the far north: no word of the road, but open sky | Nothing more; the star and the burning tree stay, by the sky. `after_sisters` inherits |
| `gurranq` | `fed` | `sky` | He keeps a sanctum at the end of the heights; only hunters of the dead come, on one business | The general's fall as rumour by place; the star and the burning tree stay, by the sky. Set at `fed`, his first stage that speaks; `fit`, `calmed` and `leaving` inherit |

Each of these is the last of its file, or is followed only by stages that should inherit it: no stage has to turn
back to `all`. What a character held at an earlier meeting it keeps (the Kept path), whatever its `hears`.

Rya is the one that mends a wrong: at `forgotten` she stands in the manor, so the default gives her the lord's
fall as a fact, against her own line. If the Tarnished met her after the fall and before the draught, she keeps
it; that is the game's order too, and the draught was for another memory.

## 2. What a stage itself makes certain (`by = "own"`)

In place already, and right: Alexander `w:general_fallen` since `after_fall`; Blaidd `w:general_fallen` since
`general_fallen` and `w:star_fallen` since `after_star`; Jerren `w:general_fallen` since `after_festival`.

To add, each a `news` segment with `by = "own"`, opened by `since('<stage>')`, with no text of its own:

| Character | Item | `when` | The ground |
|---|---|---|---|
| `gostoc` | `w:castle_fallen` | `since('lord_dead')` | The stage reads the world stage; its road has him standing where his lord fell |
| `rogier` | `w:castle_fallen` | `since('hold')` | The stage reads the world stage; in the game his talk at the Hold speaks of the fall as done |
| `nepheli_loux` | `w:castle_fallen` | `since('hold_after_castle')` | The stage reads the world stage; its road says the castle's lord is dead |
| `kenneth_haight` | `w:castle_fallen` | `since('new_court')` | He stands behind the new lord's seat in the castle |
| `ranni` | `w:general_fallen` | `since('star_fallen')` | The stage reads the star's stage; its road says the general has fallen |
| `ranni` | `w:star_fallen` | `since('star_fallen')` | The same road. Holds through her stages below ground, where there is no sky |
| `sellen` | `w:queen_fallen` | `since('took_academy')` | She stands in the queen's own hall; the game opens this stage only after the queen's fall |
| `bernahl` | `w:manor_lord_fallen` | `since('lord_fallen')` | The stage reads the world stage; its road says the manor's lord is dead |
| `tanith` | `w:manor_lord_fallen` | `since('lord_fallen')` | The stage reads the world stage, and its `hears = "sky"` shuts the path by place: without this she knows nothing of it in the world block |
| `patches` | `w:manor_lord_fallen` | `since('wounded')` | In the game he speaks of the fall at the manor and only then moves to the plateau; his tie stops when he leaves |
| `melina` | `w:capital_king_fallen` | `since('door_refused')` | The game sets this stage at the Erdtree's door, reached only past the king |
| `nepheli_loux` | `w:capital_king_fallen` | `since('lord_of_castle')` | Her own line at this stage says she took the seat after the capital's king fell; the castle is off that fall's ground, so nothing else brings it |
| `roderika` | `w:erdtree_burned` | `since('tree_burning')` | The stage reads the world stage; its road has the Hold burning with the tree |
| `hewg` | `w:erdtree_burned` | `during('unbound')` | The stage reads the world stage; its road says the tree burns. `during`, not `since`: at `forgetting` he no longer understands how the hall changed, so there it is his only if he was met at `unbound` (Kept) |
| `enia` | `w:erdtree_burned` | `since('waiting')` | The stage reads the world stage; its road says the tree burns |
| `gideon_ofnir` | `w:erdtree_burned` | `since('hall_lost')` | The stage reads the world stage; its road has the Hold burning with the tree |

Spoiler: 2 on each, as the three in place carry; no item here is above 2. `basis` is the default, `flag`.

Two notes. Eight of these fill a hole, where the default gives nothing at all: Tanith (her `sky` shuts the
path by place), Patches at `wounded` (off the manor's ground), Nepheli (off the capital's), Melina wherever the
Tarnished rests away from the capital and the plateau, and the Hold's four (no sky). The rest lift a rumour to
a fact, or keep a fact the sky or the place would have given, and all make it the character's own affair for
the reaction cue. And the world line for the manor's lord says he was slain, while Tanith holds that he will
return: her road and her own lines carry that, and nothing in the item's line bars it.

Not given, though a stage reads the world stage: Enia `death_loosed` and Gideon `bars_the_way` refuse talk;
Hewg `forgetting` and Roderika `failing_hold` read the ashen capital only as a change in the Hold, and neither's
road says the capital lies in ash; Sellen `true_body` and Diallos `dying` read the general's fall only as the
game's condition, and neither's road states it.

## 3. What a tie makes known

In place already, and right: Patches `q:manor` from `hosting`, fact, and `w:manor_lord_fallen`, fact, both
while he is at the manor; Varré `w:castle_fallen` with no certainty (prominence only).

To add:

| Character | Item | Certainty | `when` | Spoiler | The ground |
|---|---|---|---|---|---|
| `gideon_ofnir` | `w:capital_king_fallen` | fact | `true` | 2 | In the game a talk of his opens on that fall |
| `gideon_ofnir` | `w:blood_lord_fallen` | fact | `true` | 2 | In the game he rewards the Tarnished for that deed |
| `gideon_ofnir` | `w:manor_lord_fallen` | fact | `true` | 2 | In the game his last stand turns on whether that foe fell before the tree burned |

`basis = "flag"` on each: the ground is his own content in the game. None carries a text of its own. Gideon's
road already has him gathering news from every Tarnished who passes; these three are the falls no rumour would
bring to the Hold. He is the one character who holds the blood lord's fall.

**Varré gets no tie to his lord's fall yet.** The design keeps one for him, to rest on what is seen in play
(MEM §12.4, NPC §3.6), and nothing read here gives a firmer ground: the stage is `linked`, so standing in the
palace gives nothing by itself; his own line at `maze_beaten` says nothing of his lord's fall; `maze_fight`
refuses talk; and before the palace he recruits by the lake for a lord he has no word of, as the game has him.
A tie on a played ground with no record is inert, and the release lint refuses it. So: no tie now, `none` at
`maze_beaten` as for the other dying (§1), and one thing for the owner's game to show: what he says, beaten in
the palace, when his lord has already fallen. If he speaks of it, it becomes a stake of his own at that stage.

**The manor's track gets no new tie.** Rya, Bernahl and Diallos are of the house, and each holds in its own
lines that the lady takes in guests; a tie would add only the track's later step, the vigil, and none of the
three should know that: by then Bernahl has turned from the house, Diallos has left it, and Rya sleeps, has gone,
or wakes knowing nothing. A tie cannot stop at a step, so the right value is no tie.

## 4. Homes

No `home` needs changing for the news, and none is missing.

- **The three with an empty `home` are right as empty.** Melina comes to the Tarnished wherever they rest; the
  one in the dead man's body is a spirit with no dwelling; the capital's prisoner is a shade in the Hold whose
  body lies elsewhere, and a home in the capital would give him its king's fall and its ash, which he should
  not hear.
- **`home` reaches three stages only** (the table at the head), and the one character whose home lies on such
  ground, Tanith, is right.
- **Several homes are where a character is first met, not where it has long lived**: Ranni, Blaidd, Alexander,
  Sellen, D, Yura and Varré in `limgrave`; Rya in `liurnia`; Bernahl in `stormhill`; Rogier and Nepheli in
  `stormveil`. For the news this changes nothing: each such home, and each truer one but Rya's and Bernahl's,
  lies on the ground of an early fall, which reaches everyone as rumour anyway, or on no fall's ground at all
  (the Hold, for Rogier, Nepheli and D). Rya's and Bernahl's truer home
  is the manor; with it each would hold the lord's fall as fact while away from the house, which Rya on the lake
  should not, and Bernahl's stake in §2 covers his. So they stay. If `home` is also read as ground for the
  library, a change would move what each holds at a first meeting, where several of these hide where they come
  from: one more reason to leave them.

## 5. Weighed, and left as the default gives it

- **The Hold when the tree burns.** The Hold has no sky, so its people get nothing of the burning tree from the
  world block unless a stage of theirs reads it (§2: Roderika, Hewg, Enia, Gideon). The others who can be there
  then (Fia, Diallos, Corhyn, Nepheli, Rogier, D) are covered by the library: the Hold's own line says it has
  burned from within since the Erdtree began to burn, and it opens on the same flag. No tie. The prisoner is
  the one it does not reach: he has no home and no kind, so in the burning Hold he holds nothing of the fire.
  A tie to `w:erdtree_burned` as fact would mend it, but it adds a line to a prompt that shipped as tested
  (O208): left for the Engine session to weigh, and an alpha watch item if it stays.
- **The Hold and the capital's king.** Only Gideon holds it, by his tie. Enia's `refused` carries what she needs
  in its road (the Erdtree has refused this Tarnished); the rest have no ground for it.
- **Gideon and the three early falls.** Rumour, as for everyone: his `first_rune` stage reads how many runes
  the Tarnished holds, not whose, and nothing in his own talk turns on one of the three alone.
- **Melina and the Tarnished's deeds.** She travels with them, but the game gives her no word on any great fall
  but the one her own stage follows (§2). Her `at = "here"` gives her what the ground gives where they rest.
- **Alexander in the molten rock, Patches on the mountain's paths.** Both stand on the manor's mountain, so each
  holds its lord's fall as fact. It is true at that state, and both are on the ground itself.
- **Iji, Seluvis and the general's fall.** Rumour by word and the star by the sky, as the default gives; no
  ground was found in their own talk for more.
- **Kenneth and Gostoc at the new court.** The game opens these stages only after the capital's king falls.
  For these two that is the game's condition, not their knowledge: neither's lines state it. Nepheli's own
  line does, so she has her stake (§2).
- **Corhyn and Boggart in the capital.** The ground gives them the king's fall as rumour and the ash as fact,
  which is right for people in the city.
- **Jerren in the library, at his hunt's end.** The queen's fall as rumour by the ground; his business there
  is the witch.
- **The capital's prisoner.** A shade in a shut room could be `none`, but he shipped under O208 with his prompts
  as tested, and all that `all` gives him is the three early rumours and the star's. Left as tested.
- **Hurt but not dying** (Boc `collapsed`, Patches `wounded`, Millicent `in_the_church`), **in hiding**
  (Jar-Bairn, Albus, Latenna, Sellen in her cellars) and **below ground on an errand** (Blaidd `searching`,
  Ranni as the doll): `all` stands. Only the dying, the mind that is going and the place no word reaches are
  cut off.

## Checks

- Every stage id named exists in its persona at a02f8f5a, and each `since()` names a stage with every later
  stage of the file meant to hold the same (by script for the ids; by reading for the order).
- No character passes six ties: Gideon has three, Patches two, Varré one.
- A stake of its own gives nothing until its world stage holds (MEM §12.5), so a `since()` that also holds at a
  later stage reached another way (Patches `last_shop`, Ranni `drugged`, Melina `forsaken`) tells nothing early.
  Melina at `forsaken` would hold the king's fall as her own if it came after she left; she is not met again
  after that stage, so nothing shows it.
- Read by the second reader (batch 34): thirteen findings, six of them wrong values or false claims, all taken.
  Its largest: Nepheli's own line states the capital king's fall and she had no way to it; the Hold's line does
  not reach the prisoner; Varré dying was left hearing, on a tie with no ground. The mends were not read again.

## Later (2026-12-19): as built

The Engine session built the sheet at 7153eebd (K244, K247): `hears` on the eleven stages, fifteen of the
sixteen stakes, Gideon's three ties. Hewg's `during()` passed the lint. Two things went otherwise than written.

- **The prisoner has his tie** (`w:erdtree_burned`, fact, always): no state his prompts were tested at under
  O208 sets the burned tree, so nothing tested changes, and in the burning Hold he now holds the fire.
- **Patches' stake became one segment with his tie** (K244, e217): the lint allows one news segment for an item
  in a file, and he already had the tie at the manor. It is now his own from `manor_reunion` on, the reviewed
  line kept; it comes with the Engine session's next content commit. The line speaks of the talk in the manor
  and reads a little late once he is back in his cave: an alpha watch item.

The reasoning-log entries are WHY 1360 to 1365.

*Later still (2026-12-19):* the merchant's line was reworded as a plain fact for his stake (sheet W3's Later
section), so the watch item above is closed.
