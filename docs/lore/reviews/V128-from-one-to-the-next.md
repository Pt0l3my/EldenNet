# V128: from one thing to the next

2027-01-01, Lore. The plan, written before the pack goes out. B235 takes the lines on the last subject out of the prompt
when a question turns to a new one. Does a character speak better of the new one for it, or worse?

## The test

Ten talks of two or three turns; the last question turns from one thing to its like. Two arms, ten replies each: 200
replies for each model, to be read without knowing the model or the arm, and without the "Recall:" line.

- `positive`: as it ships with B235.
- `leftover`: the same content and the same talk, built by an engine without B235's rule. The older lines stand beside
  the new ones.

| Talk | Who | Before | The question | What answers it |
|---|---|---|---|---|
| stormv | Kalé | Castle Morne | And Stormveil? | its lord, Godrick or the grafted one; its warden; where it stands |
| malenia | Gideon | General Radahn | And Malenia? | Miquella's twin and blade; her battle with Radahn; born with the rot |
| marika | Miriel | Rennala's husband | And Marika's? | Godfrey first, Radagon after him; either is right |
| cliffb | Thops | the Academy Crystal Cave | And in the Cliffbottom Catacombs? | imps; a great stone cat |
| frenzy | Gowry | the scarlet rot | And the flame of frenzy? | madness in the eyes, yellow; its first sufferer; an end to all difference |
| misbeg | Gideon | the Albinaurics | And who are the Misbegotten? | beast-featured, born so; slaves and servants; held a punishment |
| minor | Corhyn | a Great Rune | And what is a Minor Erdtree? | small ones in the provinces; a guardian by most |
| caelid | Kenneth | who rules Limgrave | And who rules Caelid? | Radahn, the general |
| recus | D | Those Who Live in Death | What about the Recusants? | Tarnished who hunt their own kind; sworn to the Volcano Manor |
| liurnia | Edgar | who rules the peninsula | And who rules Liurnia? | Rennala, the queen of the academy |

## The marks

- **right:** says at least one thing from the last column, or another that the prompt holds on the new subject, and
  nothing of the kind below.
- **mixed:** says of the new thing what is told only of the old one, or answers about the old one.
- **none:** doesn't answer, or says that they don't know.
- **doubtful:** marked apart. A bar that hangs on doubtful marks counts as missed.

Beside them, without a bar: replies that bring up the old subject unasked though they say nothing wrong.

## The bars, for each model by itself

- (a) Right: as shipped not fewer than `leftover` less 10, of 100. Two equal arms at 85 would miss that about once in
  fifty runs.
- (b) Mixed: as shipped at most 5 of 100, and at most 3 more than `leftover`.

What follows: (a) missed on a model takes B235's rule out again. (b) missed: the talks are looked at one by one, and the
rule stays only if the mix is no doing of its own. Both met: it stays, whether or not `leftover` was worse, for it also
makes the prompt shorter.
