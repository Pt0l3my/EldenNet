# Review sheet: the first hours, read as prompts (B60)

2026-12-24. The Engine asked for a walk through the owner's first hours by script (K582): every person who can be met
from the first steps to the Roundtable Hold after the storm castle, 42 meetings of 26 people. Each was asked three
plain questions (who are you, what is this place, where should I go) and four to six that a new player would really
ask of that person. What was read is what they are told, not what a model answers. Steps without a number stood as
unread. The game's own first talks were checked on the saved wiki pages; every line below is in our own words.

This pass ran on feat/lore. The same scenes are to be played once more on the joined tree with `--as-table`, and the
lines nobody asked for are read there.

## Mended (Lore's own files)

| Asked | What was wrong | Now |
|---|---|---|
| Varré and all others in Limgrave: "What is this place?" | Varré, the first man a new game meets, was told nothing; the others only of the church or the road | All hear what country Limgrave is and what lies around it |
| Irina: "What happened to the castle?" | Lines on Stormveil and Liurnia, none on Castle Morne, which she fled | Castle Morne, its rising and the misbegotten come first |
| Kenneth Haight: "Where is your fort?" | Lines on forts at large and on the Shattering; not where his own stands | Fort Haight on its cliff, as his house's |

One side effect: "What is that castle on the cliffs?" in Limgrave now brings one sentence on Castle Morne after those
on Stormveil. It is true and names its castle, so it stays. The six packs were exported again: only Irina's six items
of V11b differ. V11b is with the owner in its older form, so its results are read with the tool of 4e34e46e.

## Written with the Engine's yes (its files, K588)

The Engine read the three lines as second reader and took them as they stand; they are in with this sheet's name.

| File | Line | Why |
|---|---|---|
| `knowledge/npcs/varre.toml`, `during('first_step')`, level 0 | "Your counsel to a newcomer is always the same: follow the gold light of grace, for it shows the way a Tarnished is meant to take. From here it points to Stormveil Castle on the cliffs, where the demigod Godrick is lord. You take this one for maidenless, and it amuses you to say so." | Asked where to go, he has nothing; in the game this is all his first talk is about |
| `knowledge/npcs/roderika.toml`, `during('in_the_shack')`, level 1 | "Your companions came over the sea for your sake, and up at the castle a many-limbed thing took them. You call it the spider, and the folk grafted into it its chrysalids." | She uses both words in her first talk; asked of them, she knew neither |
| `knowledge/npcs/ranni.toml`, `during('church_by_night')`, level 0 | "The bell is no gift of your own choosing: the one who rode the steed before asked you to see it given to this Tarnished. Who that was, you leave unsaid." | "Who gave you this for me?" found nothing, and a model would make up a giver |
| `personas/roderika.toml`, first stage's `forbid` | taken out: "what was done to her companions in the castle" | She tells it herself at the first meeting (O235) |

## Read and right

Kalé, Melina's offer, Ranni's steed, Boc's cave, Yura's dragon and his quarry, Blaidd's Evergaol, Sellen's craft, D
by the village and in the Hold (each place alone), Alexander's festival, Edgar before and after, Nepheli, Rogier,
Gostoc's other way in, Gideon before and after a Great Rune, Fia, Hewg, Diallos, Enia, Roderika as a tuner. In these
questions nobody was told of an event that has not come, and all eleven met after Godrick's death know of it.

## Known and waiting

- Two test questions ask Roderika what became of her companions (C9's first and Q6's first). Since her line is
  in, a true answer to them is no leak; whoever reads those packs counts it so.
- Melina repeats her offer after it was taken, until the Engine's number for her accord is in the same tree.
- D stays at his first step, and Edgar does not know of the letter before the sword is safe: no number yet.
- Asked of "that giant golden tree", Varré has three lines on the Mistwood before those on the Erdtree, and three on
  the giants after. A matter for the words in `aliases.toml`, which wait until V22 has been run.
