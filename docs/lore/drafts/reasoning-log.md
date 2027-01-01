# Entries for the reasoning log

Drafts by Lore for `docs/REASONING.md`, which the Engine alone writes and numbers. An entry goes from here once it is
numbered there.

The last numbered one is WHY 2147 (2026-12-28). Thirteen wait.

**2027-01-01 · FACT · A small call finds the answer a line gives, and can't leave it alone when there is none.**
`#lore #prompt #data` refs: docs/lore/reviews/V124-which-answer-a-line-gives.md, tests/answers/said.toml, O286.

129 lines to each of two models. Where a line gave an answer, it was found in 62 and 64 of 65. Where it gave none, the
smaller model chose all the same in 43 of 64 and the larger in 10: a question back is taken for a yes, and a turn of
phrase for the word in it. At most 3 wrong choices were allowed, so the call chooses nothing by itself: its pick is
lit in the game's list, and the player presses. The rule on words, which needs no model, goes on choosing by itself:
it took 19 of 148 lines and was wrong in none.

**2027-01-01 · FACT · A bare everyday word on a line about something else speaks for a whole subject.**
`#lore #knowledge #data` refs: docs/lore/reviews/B216-what-a-newcomer-asks.md, WHY 2145.

Asked to tell about the war, none of 10 speakers had a line on it in the prompt, and 7 had one saying that there are
no markets since the war: that line held the bare word "war", and the lines on the war held it nowhere. No comparison
of old and new picks could show it, since nothing had changed. It was found by asking the plain questions of somebody
who has just arrived, and reading what came. So a topic of one everyday word stands only on the line that answers the
bare question with that word.

**2027-01-01 · FACT · A word for what stands in every land finds the place that was written first.**
`#lore #knowledge #data` refs: docs/lore/reviews/B220-words-that-stand-in-every-land.md, WHY 2104.

The first land's gate, bridge and wolves answered to the bare word, as there was no other land then. Of 700 everyday
questions asked in later lands, 96 brought a line of a land far off, 80 of them nothing else. The mends before it
worked where a land has such a thing of its own, or where the thing is pointed at, and each left the rest as it was.
Now 47 such words find no place of another land by themselves: 21 are left. What stays empty is better so: a speaker
with nothing on the gate in front of them speaks of what stands around. One word was taken off the list again: with no
castle near, "the castle" is the one that both have heard of.

**2027-01-01 · METHOD · The same plain questions to every main character show what one lacks by oversight.**
`#lore #knowledge #data` refs: docs/lore/reviews/B221-common-knowledge.md, WHY 2145.

346 questions of a newcomer to twelve characters, and then those that most can answer and one can't. Three of the
twelve weren't counted among the common folk, and nobody had decided it: what anybody in the land knows was missing
with them, and no check could say so, since a line that isn't held is no error. Counting them in filled 118 of their
338 gaps, and no question of the 346 lost its line. The fourth stays as she is, since for her it is meant.

**2027-01-01 · FACT · A list of turns of phrase helps for what stands on it, and for next to nothing else.**
`#lore #knowledge #data` refs: docs/lore/reviews/B222-manners-of-speaking.md.

"I can't bear it" found bears, and "a friend of mine" a mine: of 198 turns of phrase 64 brought a stray line to five
speakers. With a list of such phrases, whose words are set aside before the search, 7 are left. On 100 fresh ones
that the list had never seen it took the stray lines from 22 to 21. A rule was looked for and none found that would
leave questions in earnest alone ("something like a wolf"). So the list holds the commonest, and a new one is a line of
content.

**2027-01-01 · FACT · A table of a player's own words helps with questions it has never seen.**
`#lore #knowledge #data` refs: docs/lore/reviews/B224-a-players-own-words.md.

"Level up", "boss", "HP", "loot" and "fast travel" found nothing, though the library has the line for nearly each of
them under the land's own name: 60 of 90 such questions, put to 14 speakers, found nothing with anybody. With a table
that leads each word to its line 12 are left, all but a few of them on purpose. On 50 fresh questions that the table had
not seen, 20 found nothing before it and 9 after. So it carries over, as the list of turns of phrase did not (22 to
21): a player's words are few and come again. A bare word did harm again ("teleport" and "potion" came into talk of
other things), and only the comparison over all usual turns showed it.

**2027-01-01 · FACT · What a player tells of themselves asks for nothing of the land.**
`#lore #knowledge #prompt` refs: docs/lore/reviews/B225-what-they-tell-of-themselves.md.

Single everyday words on library lines ("tailor", "dog", "servants", "death") brought the land into a talk about the
player's own life: 57 of 84 such sentences found a line with somebody. A rule on sentences, by cue phrases ("my mother",
"back home"), keeps only the names in them, and leaves alone whatever asks or says what is wanted. On fresh sentences it
took 23 of 50 down to 12, and 17 of 40 to 13. Over the 21,740 usual turns 160 changed, nearly all for the better. So a
cue for the kind of sentence carries over in part, better than a list of turns of phrase (B222), less well than a table
of a player's words (B224).

**2027-01-01 · METHOD · A prompt read whole before the test shows what the search figures hide.**
`#lore #knowledge #prompt` refs: docs/lore/reviews/B226-four-links-fewer.md, V125.

The search had been counted right for the question on growing stronger, since it found its line. The built prompt showed
three more beside it, on a silver heart that makes a person anew, brought by a cross-link that was there for one word.
So the count of questions that find their line says nothing of what comes along. A list of the linked entries that come
along most often, over 542 questions and 14 speakers, found four links to drop among the 45 pairs that came up most.

**2027-01-01 · METHOD · A line that is shut for good wants its reason read again, one thing at a time.**
`#lore #knowledge #spoilers` refs: docs/lore/reviews/B227-whose-road-she-follows.md.

A character found nothing on the one person whose road she says she follows. Six lines had been shut to her for good,
since they touch on what her road reveals in the end. Only one thing is revealed there, and four of the six say
nothing of it. The same look at the 29 such lines of twelve others found none shut without a cause. So "this is her
secret" is to be written down as the one thing that is secret, and each shut line held against it.

**2027-01-01 · FACT · A name made of everyday words finds what its words mean.**
`#lore #knowledge #search` refs: docs/lore/reviews/B228-names-made-of-everyday-words.md, B155, V100.

"What is a Great Rune?" brought the lines on the runes one pays with, and the name of a lake those on another land's
swamp. 324 names and titles were put to 14 speakers each: 25 of them find wrong lines through a word inside the name.
Read whole, whoever is asked, they find their own line or none. Of 29,328 other turns 356 changed, in 34 questions,
each a mend. Who has no line on a name is told so, which the models bear better than a near name's line.

**2027-01-01 · METHOD · Ask each character for the names that they say themselves.**
`#lore #knowledge #search` refs: docs/lore/reviews/B229-the-names-they-say.md, B210.

What a character names in the game, they ought to be able to speak of with us. A script took the names alone out of a
wiki's pages on 42 characters and put each to its own character: 20,429 questions. Most of what found nothing was the
pages' own furniture or kept back on purpose. Seven names were left, among them a lady whom none of those who serve her
could say a word about. Two first wordings did harm: a word that stands in twelve lines already loses its weight with
the thirteenth, and then other lines are lost. So every new line wants the comparison over the usual questions.

**2027-01-01 · DECIDED · A want names the thing by the game's own word, where the character does.**
`#lore #spoilers #prompt` refs: docs/lore/reviews/B230-the-fruit-by-its-name.md, V126, WHY 2149.

To keep a secret, a character's notes had paraphrased the thing she asks for. But she names it herself at the first
meeting, and the secret is only what it is. So the paraphrase kept from the player what to bring, and guarded nothing.
The name may still lead a model to tell what it knows of the game: V126 asks that, with the bars set down before.

**2027-01-01 · METHOD · Two things of one kind need their names read whole, or the first stands in for the second.**
`#lore #knowledge #search` refs: docs/lore/reviews/B231-two-lifts.md, B228, V81, V108.

197 things on which the characters' own roads turn were put to them by their plain names. One found the wrong thing:
two medallions have two halves each, and raise a lift each, and only the first had a line. Shut to her from the stage
on where the second is hers, and the second's names read whole for everybody. The comparison caught a loss too: a name
read whole finds nothing any longer by the words inside it, so each such name has to stand on the line it is to find.
