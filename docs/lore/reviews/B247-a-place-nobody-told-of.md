# B247: a place that the speaker has no word on

2027-01-02, Lore. In V133 Hewg was asked who lives in the castle in the marsh. He holds no line on it, and in all 60
replies he gave the dead lord of Stormveil, the one castle lord he had heard of. Whether the news named that lord made
no difference.

A name that nobody knows already gets a plain fact in the prompt: "You know nothing of this yourself: the Gallows Mill."
(B182). Players who don't know a place's name tell it by where it stands, and such a place now gets the same fact.

## The rule

`place_asked` in `name_asked.cpp` finds a place (one of 26 words: a castle, a village, a mill and so on) told by what it
stands in, on or by, in a question or after "tell me of". It is called unknown only when nothing the speaker holds may
be the one that is meant:

- The line has brought no line on any place, and none that names such a place or what it stands by.
- The speaker isn't in such a building, and their own road names none. Where the library has the phrase for another
  place ("castle in the marsh" is the Shaded Castle), this doesn't count: Gostoc's castle is not in a marsh.
- Nobody has told of it before in the talk or in a memory that is shown. A question asked twice tells nothing, nor does
  the answer to it.
- It isn't in sight: "that castle on the hill", "the tower over there", "the city in the distance".
- It isn't the player's own ("our house by the sea").

When unsure, the rule stays silent, and the prompt is as it was.

## Measured

| Questions, to 22 speakers each | Prompts with the fact |
|---|---|
| 20 on a place told by where it stands | 126 of 440 |
| 20 more, written after the first rule | 117 of 440 |
| 10 that must stay without it | 0 of 220 |
| 13,450 single questions | 0 |

The last row says little: only 42 of those lines tell a place by where it stands.

The second batch found five slips in the first rule: "the castle in the snow far", "is there a village ...", a question
that goes on after a comma, "the mine in the cliffs" read as somebody's own, and "the city in the distance".

Whether the fact does its work in the replies is V134's to say.

## If V134 keeps the fact

B248's and B249's questions showed three forms that find nothing and get no fact yet:

- a land told with a colour or its state: "the castle in the red wastes", "in the rotten land";
- a place with a word before it: "the ruined city in the clouds";
- a place told of without a question: "I hear there is a village in the snow."
