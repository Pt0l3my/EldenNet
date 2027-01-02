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

## Result (2027-01-01)

Run by the owner on A and D, 200 replies each, read by Lore with model and arm hidden. **Both bars are met by both
models: B235's rule stays.**

| Of 100 | A shipped | A `leftover` | D shipped | D `leftover` | Bar |
|---|---|---|---|---|---|
| (a) right | 96 | 97 | 100 | 99 | not fewer than `leftover` less 10 |
| (b) mixed | 1 | 2 | 0 | 0 | at most 5, and at most 3 more than `leftover` |
| doubtful | 3 | 1 | 0 | 1 | |

- **The gain in the reply is small, because the loss without it was small.** Both models keep to the new subject even
  with the old lines in sight. What the rule saves is room: nine of the ten prompts are shorter by 127 to 382 bytes.

- **Less of the old subject unasked.** After a question on Rennala's husband, "And Marika's?" brought Rennala or her
  lake up again in all 10 of D's replies with the old lines, and in none without.

- **What it costs.** In the same talk some replies name Marika's children and no husband: 9 of 20 as shipped and 4 of
  20 with the old lines. The question leaves its noun out, and only the line before it says "husband". An idea for
  later: a question that ends in "X's" takes up the noun of the one before.

- D gave the Recusants "a lord of blood" in 4 replies of 10 with the old lines and in 1 as shipped.
