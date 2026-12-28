# Entries for the reasoning log

Drafts by Lore for `docs/REASONING.md`, which the Engine alone writes and numbers. An entry goes from here once it is
numbered there.

The last numbered one is WHY 2132 (2026-12-28). Five wait.

**2026-12-28 · METHOD · A sentence lent for one reply holds with new lines, where the same thought standing at every
turn did not.** `#lore #prompt #measure` refs: V119 (`docs/lore/reviews/V119-the-flow-last-round.md`), V118, WHY§2130,
WHY§2132

A last round, fixed as the last beforehand, lent a sentence only to the reply after somebody has offered or asked. Of
72 replies in small talk the smaller model pressed in 24 as shipped and the larger in 60. "This reply is theirs: speak
of what they just said, and of nothing else" brought that to 8 and 9, with 5 and 7 doubtful ones. "They know it: leave
it unsaid" did about the same, but took answers away as well: of 24 replies to somebody who asked for the offer, 17
gave it with the smaller model. So a sentence says what the reply is about, not what to leave out of it.

The bar was missed by one doubtful reply. A bar fixed beforehand is not argued with afterwards by the one who set it:
the sentence stays out on its own numbers, and the owner is told both, the miss and what stands beside it. The next
time the bar for the smaller model is reckoned from its own count as shipped, for a third of 24 leaves little room for
doubtful marks.

**2026-12-28 · FACT · A speaker's own last reply brought back what they had just spoken of, line after line.** `#lore
#knowledge #pick` refs: V119, WHY§2126, `src/en-core/src/knowledge/unit_select.cpp`

The pick counted the words of the speaker's last reply beside the two lines before it. That is right for "How far is
it?", and wrong for small talk: a trader names his goods, the list of his goods comes back at the next line whatever
it is, and what a prompt offers is nearly always taken. Over the 94 turns as shipped of four rounds the goods stood in
16 of the trader's 25 turns, and stand in 8; what a character is told in a turn went from 105 words to 80.

Now those words count only where the newest line hangs on them: it points (it, that, there, he, she, one), asks for
more, asks the speaker what they want or meant, or has three words at most and doesn't tell of the Tarnished. A
further condition, that the line has no word of its own that finds a line, was tried and dropped: it took the price
away from "How much would that cost me?".

Trimming the search words of the goods had been the first cure. It passed its test, for the test asked only what he
sells; asked for a single thing, he would no longer have known that he has it. And the change showed a gap that the
old way had hidden: how to get into the academy was found only once the speaker had named its key himself. What a
workaround hides comes to light when it goes, so all sets with talks of several turns are compared before and after.

**2026-12-28 · FACT · After three questions about one land, the line that answers the fourth had no place.** `#lore
#knowledge #pick` refs: B208 (`docs/lore/reviews/B208-when-the-keeper-is-gone.md`),
`src/en-core/src/knowledge/unit_select.cpp`

The pick orders by a sum over the last three lines of the Tarnished, the newest counting double. Three questions about
caves of one land gave every general line on that land more than the one line that the newest question asks for, and
ten such lines filled the turn. So the character would have said that they know nothing of a place that they know.
What the newest line names, or what the moment is about, goes first now; the sum orders the rest.

It showed only because one test talk asked four such questions in a row. Tests of single questions, 21,255 of them at
every change, can't see it: a change of the pick is compared over talks of several turns too.

**2026-12-28 · FACT · Asked by a name that the line leaves out, a character doesn't know what they were told.** `#lore
#knowledge #prompt` refs: V120 (`docs/lore/reviews/V120-the-new-lines-on-the-models.md`), WHY§2109

Eleven lines on how great foes fight were asked for by name. With the lines the advice came in 70 of 88 replies,
without them in 5, and advice made up fell from 31 to 4. One question failed with both models, in 8 of 8: the search
found the line by the foe's name, but the line described him and left the name out, on purpose, so with one model the
speaker had never heard the name, and with the other he gave a general word on shields. What the search knows and the
model doesn't is lost: a name that finds a line must stand in it, unless leaving it out keeps a secret.

The smaller model also takes the first sentence that fits the name asked for. Advice behind a sentence of praise lost
to a tale about the same person, in 4 of 4.

**2026-12-28 · LIKELY · A rule beside a list isn't read by who reads the list; before it, it is.** `#lore #prompt`
refs: V121, V122 (`docs/lore/reviews/V122-names-and-prices.md`)

A model recalls one line and answers from it, so a rule in a line beside it goes unread. Five sellers were given one
line that said that a price stands beside the thing and nobody names it. Where the question named no thing of a list,
23 of 24 replies kept to it, over two models. Where it named one (arrows, a torch, a healing prayer), the model
recalled the seller's list, and 16 of 24 replies named a made-up price all the same. V122 put the rule into the list.
Behind the list, in the same sentence, it left 22 of 48 made-up prices, against 36 of 48 without; at its head, as a
sentence of its own, 1 of 48. The two wordings differ a little too: only the second says "never named aloud". So a
rule about the things of a list goes before the list, as a sentence of its own.
