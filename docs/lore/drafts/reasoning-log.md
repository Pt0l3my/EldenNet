# Entries for the reasoning log

Drafts by Lore for `docs/REASONING.md`, which the Engine alone writes and numbers. An entry goes from here once it is
numbered there.

### A description set before "you" is read as somebody else

`2026-12-26` · FACT · `#content` `#prompt` · refs: B149, V76

"A wandering girl, you met the full moon" saves two words, and the smaller model read it as two people: in 3 of 8
replies some girl had brought the moon to the speaker, and 2 more were doubtful. The larger model never did. The line
now begins "As a wandering girl you met". No other line of the characters is built that way.

### A sound or a gesture on a card is said aloud

`2026-12-26` · FACT · `#voice` `#prompt` · refs: V15, B128, V76

"Her sentences end in a murmur" made the larger model end 45 of 160 replies with the word "murmur", which a voice would
read out. "She only holds it closer", given as her answer to a question, was told in the third person in 3 of 32
replies. A card says how the sentences run and what is said; what cannot be spoken is not an answer. Of 6,473 replies
of many people nobody else ended so.

### Later line for 2016

Later (2026-12-26, V76): with six standing lines in the place of ten, what is near her was told in 56 of 56 replies on
two models, against 4 before and 10 doubtful.

### Taking the sound off a card takes it out of the replies

`2026-12-26` · FACT · `#voice` `#prompt` · refs: V76, V77

The same questions with the same seeds: with "in a murmur" on the card 25 of the larger model's 80 replies ended in that
word, with "Her sentences trail away" none did. Replies that ended in a hum fell from 17 to none in the same step. The
smaller model had neither fault.

### One place as an entry's own text answers for its whole land

`2026-12-26` · FACT · `#retrieval` `#content` · refs: B145, B154

A part takes over its entry's search words. With Groveside Cave as the text of the entry on Limgrave's caves, asking for
that cave brought every cave of the land at the same score. Where an entry is a list of named things, it has no text of
its own and its search words are the list's ("caves of limgrave").

### New lines weaken old ones that share a rare word

`2026-12-26` · FACT · `#retrieval` `#method` · refs: B143, B154

The search by description counts a word for less, the more lines hold it. Three new lines on caves with "sick" in them
took the line on the sick girl from Gowry's asker, though none of them was picked. So a batch is compared on all test
lines before and after, and the lines that went missing are read, not only those that came.
