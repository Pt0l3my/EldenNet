# B217: what they gave

Written on 2027-01-01 on feat/lore. Several characters hand the Tarnished something, and most of what the quests turn
on was in their own lines already: the map, the worn dagger, the cloth, the draught, the half of a medallion. Eight
were not. Thanked for it, or asked what it was, the character had no idea of it, and would deny it or make something
up.

## The lines

Each has an id of its own, `gave`, and is found only when the newest line speaks of the gift: "you gave me", "your
gift", or the thing by name. At any other time it isn't there, so nobody brings it up of themselves. It uses the key
`wares` (B212), and needed one change to the code: like `met_first` it speaks to the character, and the lint allows
that for these two ids.

| Who | From when | Text |
|---|---|---|
| Roderika | spirit tuner at the Hold | You gave this Tarnished the ashes of a spirit jellyfish, soon after the two of you first met. |
| Kenneth Haight | his fort won back | In thanks for your fort you gave this Tarnished a fine dagger, and you count it a handsome reward. |
| Nepheli | gone on to the village | At the Roundtable Hold you gave this Tarnished a charm. Whoever wears it can bear more weight of arms and armour. |
| Rogier | the mark asked for | You have given this Tarnished your own rapier. You no longer go out to fight yourself. |
| Tanith | the Tarnished has joined the house | When this Tarnished joined your house you gave them the key to its drawing room. For each hunt that is done they have a reward from you. |
| Alexander | gone on to the last duel | In the molten rock of the mountain you gave this Tarnished a jar to wear over the head, as one friend to another. |
| Millicent | come to the shack | In thanks for the needle you gave this Tarnished a talisman. It makes the hands of whoever wears it more nimble. |
| Fia | always | Whoever you hold in your arms carries a small blessing away with them. Called upon, it steadies them in a fight for a while. |

When each gives it is from the wiki's pages on the eight, read on 2027-01-01. The step in the second column is the
first at which it has surely been given; a little before it, the character still knows nothing of it.

## What was weighed

- **Fia's blessing** has a price for whoever carries it: a little of their life, as long as they keep it. She doesn't
  tell that in the game, and the line doesn't say it. It doesn't deny it either.

- **Kenneth's "handsome reward"** is his own view of a small dagger, as he speaks of his own generosity.

- **Left out**, since no step says that it has been given: Blaidd's stone, Alexander's meat, Roderika's golden seed,
  Nepheli's and Jerren's stones, Gostoc's small help. And gestures, which are no thing.

## Checks

- The usual 21,740 turns, with B218, B219 and the line on the ruins: 75 changed in 17 questions (ships, ruins,
  Evergaols), all wanted.

- Eight test talks (`b217-gave-*`), one for each of them: the gift's own name brings the line.

- The unit test that holds what an NPC's own file may carry knows the new id `gave`, and asks that each has words to
  be found by.

- The whole run is the one of B220's sheet: core tests, lint, every test talk.
