# B210: the name that was asked

2026-12-28, Lore's own job, after V120. A character finds a line by the game's own word for a thing, among the search
words, and then reads a line that never says the word. Asked how to beat Margit, all 8 replies of V120 failed; with
the name in the line all 8 of V121 gave the advice.

## How they were found

`asked.py` (kept outside the repository) asks every speaker of the check "What is X?", "Who is X?" and "Tell me about
the X." for every name in `aliases.toml` and about 65 words of the game besides, and lists the names for which a line
is found and no line found says them.

## What was changed

42 texts in 27 files say the name now, each beside the words that were there: Runebears, Abductor Virgins, the Erdtree
Avatar, Miranda, scarabs, watchdogs, the Night's Cavalry (three lines), the Limgrave and the Caelid Colosseum,
Claymen, pumpkin heads, Gransax, Margit (three lines), the ancestral followers, Nokstella, the outer gods,
shardbearers, spirit ashes, the ash of war, the Flask of Wondrous Physick, wandering mausoleums, waygates (two),
omenkillers, maidenless, the pests, the Tibia Mariner (three), fingercreepers, remembrances, the stonesword key,
golden seeds, wormfaces, dragon communion, the glintstone key, the Fire Giant, and Caria as the name of Rennala's
house. Two entries gained search words: "ash of war", "caria" and "carian". The names are the game's (O191); the lines
stay our own words.

Roderika's light check guards "spirit ashes" among the words of her trade. The line on the ashes of the dead now holds
them, as everybody may tell it from the start, so the key is let stand in `light_open.toml`; her own trade is guarded
by the other key, "tuner".

## What was left out on purpose

- **A name that a note keeps back:** the champion whom Rennala wed, the dragons Fortissax, Lansseax and Placidusax,
  the two first masters, who keeps the sealed death, the game's word for those chosen by the Fingers, who lives in
  each of the three towers, the dead king's black beast, the maiden's other fingers, the beast behind the Order, the
  man in the golden mask, the knives, the lord of the capital, and the Tarnished's own steed, whose name only two
  people know.

- **Names under which other lines are found by their land or likeness** (the hosts, a king's soldiers, the tree
  serpents): their lines tell of something else, and the name would be wrong there.

## Checks

- 21,255 turns compared before and after: 22 differ, in 4 questions. Caria Manor and the church of dragon communion
  are found for 19 of them; three swap one general line for another.

- Lint: nothing. Encyclopedia check: nothing.

- Full run: 138 of 138, core 1,269 of 1,269, no error over 302 states. Three test talks quoted old wordings and were moved.

- V122 asks for nineteen of the names on the models.
