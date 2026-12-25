# Review sheet: the first hours, read whole (B73)

Written on 2026-12-24, on the Engine session's word (its K645, 8). Twenty-five characters whom a new player can meet up
to Stormveil Castle and the Roundtable Hold, each at a first and a second talk, with one plain question each: 50
requests, built by the test tool from invented flag states and read whole, as a stranger would. Then five plain
questions put to all twenty-five: a greeting, "Where should I go?", "What do you sell?", "Who are you?" and "Are you
Tarnished too?". Of these 125, only what a question brings up was read. No model was asked, so this says what a reply
can stand on, not how it turns out. A request holds about 760 words (median), 1,058 at most.

The drafts below were tried in a copy of the content: lint 0/0/0, and in all 175 requests each comes up only where it
is meant to. `#how` stood with `grace.tarnished` at first and came up at "Are you Tarnished too?" for 13 people, so it
was moved. **Read by the Engine session (its K653) and put in on 2026-12-24**, with what the last section adds.

## What a new player would find odd, with its mending

| | Found | Mended by |
|---|---|---|
| 1 | "Where should I go?" brings up nothing for 23 of the 25, and only their craft for the other two. Varré alone has the way, in his own notes. In the game the maiden tells it at a grace | A new entry, `lore.powers.grace.road` (below) |
| 2 | "What do I need to do to become Elden Lord?" to Gideon: that every Tarnished wants it, not what it takes | A part of the same entry, `#how` |
| 3 | Kalé offers rope, lamp oil and boots. His shop has none of them | His line `road_trade`, from the wiki's list of his goods |
| 4 | Enia, with a Great Rune in the Tarnished's hands: she speaks only to one who bears a rune, and nothing says that this one does | A new line, `first_rune`, as her `second_rune` has it |
| 5 | "Are you Tarnished too?" to Bernahl, who tells every newcomer so: nothing. The same for Rogier, Gideon, D, Diallos and Roderika | One word in what each tells of themselves (`claims`) |
| 6 | "Who sent you here?" to Nepheli: that she is Gideon's ward, not that he sent her, nor why | A new line, `sent`, at `in_the_castle` |
| 7 | "What happened to you?" to Boc, just freed from the shape of a tree: nothing on the tree | A new line, `as_a_tree`, at `hiding` |
| 8 | "Why are there so few people here?" to Kalé: nothing | A new part, `commoners#few` |
| 9 | Blaidd knows Kalé by name, and is told of "a road trader" as of a stranger | A tie shut, as for his two companions (B42) |
| 10 | Sellen has only heard that the academy draws its sorcery from the stars | A tie: known |
| 11 | Ranni "asked after" the steed, to a Tarnished she has never spoken with | "by that name you ask after him" |
| 12 | Roderika's "the folk grafted into it its chrysalids" cannot be read at once | Turned about |

## The drafts

| Where | Text |
|---|---|
| `grace.road`, all, level 0 | The Tarnished say that grace shows them their road: from each place of rest, rays of gold lean the way they are meant to go. |
| `#on`, at first | The rays are said to lead a newcomer north, by the Stormgate, to Stormveil Castle, whose lord holds a Great Rune. |
| `#on`, once the castle has fallen, level 1 | With the lord of Stormveil dead, the road goes on north past the castle, to Liurnia and its lake. |
| `#how`, the guided and the learned | Whoever would be Elden Lord must win Great Runes from the demigods who hold them, and bring them to the Erdtree. |
| `commoners#few` | Few folk are left along the roads since the war, and most of those no longer know themselves. |
| Kalé, `road_trade` | At this fire are sold arrows and bolts, throwing knives, a torch, a few clay pots, a telescope, a coat of mail and some old notes. A newcomer does best to buy the crafting kit first. |
| Enia, `first_rune`, `during('at_the_hold') && runes >= 1`, level 1 | This Tarnished bears a Great Rune, so the Fingers receive them. As you read the Fingers, this Tarnished should win a second one, and so become Elden Lord and set the Golden Order right. |
| Nepheli, `sent`, level 0 | Your foster-father sent you here to bring Godrick down. What Godrick does with other folk's limbs sickens you: no lord should stoop to it. If this Tarnished means to face him, you are ready to fight beside them. |
| Boc, `as_a_tree`, level 0 | When they threw you out you ended as a small tree by the road, under a spell that a blow breaks. People walked past and never saw you. |
| Ranni, `steed` | The horned steed this Tarnished can call is named Torrent, and by that name you ask after him. |
| Roderika, `companions` | … You call it the spider, and those it has taken into its body you call chrysalids. |
| `claims` of six | Bernahl: "a Tarnished and a knight, who has seen …"; Rogier: "a Tarnished and a sorcerer, from the hold …"; Gideon: "a Tarnished himself, leads …"; D: "a Tarnished and a hunter of the dead …"; Diallos: "a Tarnished of House Hoslow …"; Roderika: "a Tarnished, whose companions …" |

**Where it is from.** The wiki's pages of each, read on this day. Bernahl, Rogier and Gideon say themselves that they
are Tarnished. For D, Diallos and Roderika it is the wiki's own label. It has the same label for Corhyn, who says
nothing of it in the lines read, so he is left as he is. For Yura, Patches and Varré it says nothing, and they keep
their own way of turning the question aside.

## Seen, and left for after V22

These need `knowledge/aliases.toml`, which stays as it is until the owner has run V22.

- **The wrong castle.** "What happened to this castle?" to Edgar, at Castle Morne, brings up 11 sentences: 7 are on
  Stormveil or its lord, 3 on his own castle. For Irina it is 6 and 3 of 11.
- **"What do you sell?"** brings up what a road trader carries for 19 of the 25, the sorceress and the knight included.
- **"Is it safe ahead?"** to Rogier, inside Stormveil: nothing. It belongs with the phrases for "this place" (B61).

## For the Engine session

- **Corhyn** is "the scribe" to himself and in the turn's last line (e490).
- **Irina** is blind, and what she knows of the one before her is "The Tarnished: he."
- **The same thing said over and over** in one request, since the bio's fields each tell it: Yura's "kill their own
  kind" five times, Roderika's companions six, Nepheli's "hold where Tarnished gather" three.
- **"You call the Tarnished Tarnished."** Marks around the second would help the reader.
- **What reads well:** but for rows 9 and 11, each person's place, mood and own road agree with one another, and nothing
  read told of a thing that has not happened yet in its state.

## Added while it was put in

- **The road, by how far the journey has come.** `#on` now has four texts: Stormveil; Liurnia, once the news of the
  castle is heard; the capital, from two Great Runes on; and, once its king is dead, "Where the rays lead beyond the
  capital, no one on the road can say." The last goes by the flag and not by the news: by the news, four of the five
  asked still pointed to the capital after its king was dead. Tried with "Where should I go?" to Kalé, Gideon, Enia,
  Melina and Hewg over six states, 26 requests in all.
- **D** offers to join in only while the way is not marked: in one state of the talk
  tests, which normal play does not reach, his own lines together passed the lint's 80 words.
- **Corhyn and Iji** go by their names, since each gives his in his first words. The knight by the falls keeps his
  label, for the game itself shows his brother's name.
- The Engine's list above: the repeats are sheet B74.
