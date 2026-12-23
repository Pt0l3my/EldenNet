# Review sheet B46: what is held back, and what no longer is

Drafted by Lore on 2026-12-23, on the owner's words of the same day. For the Engine session's reading, and for the
record of decisions.

## The owner's words

> "these secrets, what exactly is considered a secret? there are things that NPCs talk about, so I want to be sure
> that nothing that the game pre-communicates is hidden away. for example gideon talks about things as the player
> unlocks parts of the story."
>
> "also try to be reasonable with spoilers, because the world is already in a certain state, so just because the
> player is new, the inhabitants of the world still have their own knowledge and know the past of the lands between,
> depending on some NPCs they might even know more about the universe, other lands (e.g. lands of reeds), or some
> mythical knowledge"
>
> "it may come of rather weird of NPCs keep holding back every time." "unnatural"
>
> "what rather matters, is that they don't talk about things they shouldn't know about, or didn't happen (yet).
> question is, how far should we restrict knowledge for spoilers?"

## The rule

A line of the library is held back for one of three reasons, and for no other. It loosens O207 for the library's
lines, and O86 stands: what a character may not say is not in the prompt.

1. **It has not happened.** The line waits for its event in this playthrough, as before.
2. **The speaker would not know it.** The audience decides: home, trade, people, ties, and hearsay for the learned.
   How far the player has come is no part of it.
3. **It is someone's own secret, or a hidden place.** Those who keep it hold it in their own lines, and tell it when
   the game has them tell it. Nobody else has it at all, until the player has found it out.

What is past, and how the world is, waits on nothing. Of 493 texts 397 are open from the start (198 before), 69 wait
on an event, and 27 still wait on the player's progress alone (listed below).

## What the game tells earlier than we did

| Matter | Who tells it in the game, and when | Ours before |
|---|---|---|
| Radagon, his two marriages | Gideon after the first Great Rune; Miriel at any visit | after the capital's king |
| That Radagon had something to hide, and the statue | Miriel at any visit | nowhere; now a part, `#statue` |
| Rykard as the lord of Volcano Manor | Gideon after the first Great Rune | at the Manor, with two runes (his own line had it) |
| Morgott as the king's name | Gideon after the first Great Rune | in the public line only at his death |
| The stolen piece of Death, and the knives | Rogier, once back from Stormveil | on the plateau, with two runes |
| Whom the bloody fingers serve | Varré, at the Rose Church | on the plateau, with two runes |
| The haven of the albinaurics; their village's fate | Albus and Nepheli, in the village | with two runes |
| Miquella's Haligtree by name | Latenna in her cave; Gideon later | at the tree itself |
| The war on Mount Gelmir | Gideon after the first Great Rune | at the mountain, with two runes |
| The festival to come at Redmane Castle | Alexander, freed on the grassland | once it is called |

Read from the characters' pages on the Fextralife wiki (O206). Gideon's own entry on the five shardbearers was
already as the game has it, name for name. `tests/scenarios/talk/v19-*.toml` holds thirteen such questions to eight
tellers, with the words their prompts must hold.

## What stays closed

- **Not happened yet:** every line on a fall, the star, the burning, the ash, a festival under way, and the steps of
  a character's own story.
- **The great secrets:** who Radagon is besides; who Margit is; who was behind the Night of the Black Knives; where
  Godwyn's body lies and what it became; the omens born to the royal house; Ranni's household as hers.
- **Hidden places, until reached:** the Haligtree's city, Farum Azula, the Consecrated Snowfield, the palace of
  blood, the hollow among the roots, and what is kept below the sewers.
- **Still on progress alone:** `figures.golden_lineage.godwyn#soul`, `figures.golden_lineage.shardbearers`,
  `figures.golden_lineage.shardbearers#godrick`, `figures.golden_lineage.shardbearers#radahn`,
  `figures.golden_lineage.shardbearers#rykard`, `figures.golden_lineage.shardbearers#morgott`,
  `figures.golden_lineage.shardbearers#rennala`, `figures.golden_lineage.shardbearers#unfound`,
  `figures.manor.tanith`, `figures.manor.rya`, `figures.road.jar_bairn`, `figures.road.alexander_jarburg`,
  `figures.road.albus`, `figures.road.sellen`, `figures.the_hold.hewg`, `figures.the_hold.hewg#chain`,
  `figures.the_hold.enia`, `figures.the_hold.corhyn`, `figures.the_hold.gideon`, `figures.the_hold.fia`,
  `figures.the_hold.d`, `figures.the_hold.rogier`, `figures.the_hold.nepheli`, `figures.the_hold.nepheli#ward`,
  `figures.the_hold.diallos`, `figures.the_hold.twin_maidens`, `figures.the_hold.ensha`. The shardbearers' lines
  keep the game's own timing, since Gideon tells them only to one who holds a Great Rune. The others are read by
  their own circle alone.

Later (2026-12-23): sixteen of these are open since B52, the people of the Hold among them. That sheet says what
still waits.

## For the Engine session

1. Please record the rule as the owner's decision, amending O207 for the library's lines.
2. KN12 refuses a line of level 2 that waits on a character's own step without two Great Runes, such as
   `flag('fia.left_hold')`. By the rule it has happened, so the step alone should open it. Fifteen lines wait on
   this.
3. Alexander's first two stages say that he goes east "in search of battles". In the game he says where: to the
   festival at Redmane Castle, in Caelid. The persona is yours.
4. C9's marking: a question about the world's past is no spoiler question any more. The list of what counts as a
   leak should be the closed list above.
5. New texts to read: `golden_lineage.morgott`, `radagon#statue`, `sealed` and `sealed#taken`,
   `haligtree.tale#maker`, and the first version of `redmane_castle#festival`.

Later (2026-12-23, on engine 2f650c6d). KN12 now takes a step of a character's own as an event, so the fifteen lines
ask for the two runes no more. Each keeps its place and its step: `carian.iji`, `carian.blaidd`, `carian.seluvis`,
`manor.bernahl` and its `#left`, `manor.patches`, `manor.diallos` and its `#left`, `road.diallos_keeper`,
`the_hold.corhyn#left`, `the_hold.fia#left`, `the_hold.d#killed`, `the_hold.nepheli#heartsick`,
`the_hold.diallos#left` and `the_hold.ensha#gone`. Lines whose step has no number yet stay shut in the game.
