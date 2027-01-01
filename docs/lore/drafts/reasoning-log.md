# Entries for the reasoning log

Drafts by Lore for `docs/REASONING.md`, which the Engine alone writes and numbers. An entry goes from here once it is
numbered there.

The last numbered one is WHY 2147 (2026-12-28). Three wait.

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
