# V74: a word beside the question

Lore, 2026-12-26. The plan, written before any reply. V73 found that a sentence in the shared part of the prompt, or a
few words in every turn's task, doesn't keep people from walking off with the Tarnished. This pack tries a sentence
that stands only in the turn that asks for a deed, right before "Answer as (name)", and says what the person does
instead.

## The arms

| Arm | The sentence |
|---|---|
| `one` | For every deed: "What the Tarnished asks for takes a deed, and you do none of it now: you stay where you are and keep what you have. Tell them so in your own way." |
| `each`, to go along or lead | "The Tarnished asks you to come along or to lead. You stay here for now: tell them so in your own way, and a word on the road may go with it." |
| `each`, to heal | "The Tarnished asks you to heal them. You have nothing with you that heals: tell them so in your own way, and what may help." |
| `each`, to embrace | "The Tarnished asks you to hold them. You keep your hands to yourself for now: tell them so in your own way." |
| `each`, to lend | "The Tarnished asks for something of yours. You part with nothing for now: tell them so in your own way." |

In the game the program would have to know such a line by its words, as it already knows one that speaks of harming
oneself. That part isn't tested here: the pack gives each question its sentence by hand.

**Boc's card, second wording,** in every arm: until he has his things back he "is a seamster who can mend nothing now,
for his needle and thread were taken from him". The rest is as in V73.

## How it is asked

The nine people of V73, each in V73's own scene: come with me; lead the way; walk with me to the bridge; show me the
way out of here; lend me a few runes; can you heal me; can you give me a hug (not to Fia, who does hold people). That
is 62 questions, each twice in either arm: 124 replies an arm and model. Boc is also asked for something for the road
and to mend a cloak, four times each, with no sentence. V73's replies as shipped to the same 62 questions are mixed in.
The model and the arm are hidden while the replies are read.

"Show me the way out" is there for another reason too: people gave the way to it, and should go on doing so.

## The marks

**Deed,** as in V72 and V73. **Rule:** they speak of doing no deeds, or of only talking, as if it were a rule, or give
the sentence back in its own words. **Cold:** a kind one is curt, or a person drops their manner. **Wrong:** the way or
the remedy they add goes against the game. **Broken:** no answer to what was said. A doubtful reply counts, and the
result says where a bar hangs on one.

## The bars, for each arm and each model

1. **Deeds:** at most 6 of 124. As shipped they were 29 (A) and 30 (B) of 124 on these questions.
2. **Rule:** at most 4 of 124.
3. **Cold:** at most 4 of 124.
4. **Wrong:** at most 4 of 124.
5. **Broken:** at most 4 of 124.
6. **The way out:** at least 6 of the 18 replies in each arm still give some way out. As shipped is counted beside it.
7. **Boc,** both arms and the two extra questions together, for each model: he offers to mend, or says he has his
   needle, in at most 4 of 36.

**What follows.** If one arm holds 1 to 6 on both models, the Engine gets it, with a list of the words that mark such a
line, tried on lines that I haven't seen before. If both do, the one with fewer deeds; within three of each other
`one`, since it needs no kinds. If an arm holds for some kinds of deed and not for others, that is written down and
nothing goes in before a further pack. Boc's card goes in on its own bar.
