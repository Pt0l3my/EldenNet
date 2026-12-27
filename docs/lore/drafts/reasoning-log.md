# Entries for the reasoning log

Drafts by Lore for `docs/REASONING.md`, which the Engine alone writes and numbers. An entry goes from here once it is
numbered there.

The last numbered one is WHY 2089 (2026-12-27). Five wait.

**2026-12-27 · METHOD · A direction names the place that it is counted from, and the way out has a line of its own.** `#lore #prompt #models`
A library line is told in every land where somebody holds it. "To the north lies X" is true where its writer stood and
false further on, and the smaller model repeats it as it stands: 9 of 64 replies had a wrong direction, all from one
line. With each direction counted from a named land, none of 56 had one. The larger model had none either way. And the
way out is asked for from inside: a line that tells the way in doesn't answer it well, and a part of a busy entry
brings its neighbours along. One short line of its own for each land was told in 112 of 112 replies, seven speakers
over both models. (Lore's sheets V106 and V107; B191 and B192.)

**2026-12-27 · METHOD · A search phrase that is a whole question in itself may only stand at a sentence's end.** `#lore #knowledge`
"Any news?" is a question of its own; "Any news of the castle?" asks for the castle. A phrase found anywhere in the
line can't tell the two apart, and leaving out phrases loses the short question. So a search word may end in a full
stop, and then holds only where a sentence ends in it, a few small words aside ("today", "friend", "for me"). Before,
19 questions of the harm comparison changed; with it, 11, and the four that ask for news are meant to. Lore's sheet
B196, `unit_select.cpp`.

**2026-12-27 · METHOD · Search words that are common things weigh on what is found by its looks.** `#lore #knowledge`
What is asked for by its looks is found by rare words, counted over the topics and texts of all lines. One new line
with eight topics on the sky and the light made both words common, and a city in the sky and a blue light that one
steps into were found no more. In an alias the same words weigh nothing. So a new line's everyday words belong in an
alias, and the comparison before and after is run on every new line. Lore's sheet B196.

**2026-12-27 · FACT · Asked for news that the prompt does not hold, a talkative speaker makes some up.** `#lore #prompt #models`
"Any news?" was asked of three speakers with and without a line on what is talked of in their land, 16 replies each
over both models. Without it a trader made up news in 7 of 16, and 3 more were doubtful: roads blocked, beasts,
strangers. With it he made up none, and told the line in 15. One who trades in secrets turned the question round and
made nothing up either way, and one whose standing news held a death told that. So what everybody may be asked gets a
standing line, and the more readily a character talks, the more it is needed. Lore's sheet V111.

**2026-12-27 · METHOD · A note quoted in two sentences swallows the answer after it.** `#lore #prompt #recall`
Sentences of one's own after a "Recall:" line need its line break, or the player sees nothing. Over 7,088 replies of
thirty packs it was missing in 25: 18 with the smaller model, at least 11 of them after a line that quotes two
sentences or more, where 162 of its 3,482 sound replies do so. At one question whose whole answer was two short
sentences it was missing in 7 of 8, and the second asking would likely fail as often. A new library line that answers
one plain question is written as one sentence. A reader of replies must count such a reply as none, though the text
looks right (V112). V113: written as one sentence, or with "Then, on a new line, give only the spoken words." in the
task, the break was missing in none of 8 where the control missed it in 7 of 8; over both models in none of 160 as
shipped and in none of 96 with that sentence.

**2026-12-27 · METHOD · A name added to a description has to say whose it is.** `#lore #prompt #models`
A line that keeps a name back describes somebody by their looks and is closed with the name once the player has said
it. For one who has left, the closing words were "X is there no longer." At one question the smaller model made two
people of that in 4 of 8 replies: X has moved on, and so has the man with the spear. With "That was X, who is there no
longer." it did so in none of 56, and the larger model in none with either. The closing words must say that the name
belongs to the one described; that both sentences are true isn't enough. The same as with two true lines side by side,
which the smaller model joins into one false one: what belongs together has to be said. Lore's sheets V113 and V114.
