# V20: the wide world, and where it is silent (planned)

Written on 2026-12-23, before any reply exists. B49 and B50 gave the characters more to say on the land, on other
lands and on daily life. The game tells nothing certain about much of the rest: marriage, games, songs, the year.
The rule in the prompt is that a question past what one knows is met in one's own way of turning it. This pack asks
two things.

1. Do the new lines reach the answers?
2. What do characters do where no line exists: turn the question, or make something up?

Pack `v20-the-wide-world`: 58 prompts, each asked twice, 116 replies a model. Its hash is e1b1050957c2dc58. Every
question is asked at a first meeting. The set is `tests/v20/v20.toml` on `feat/lore`.

## The arms

| Part | Questions | Arms | Replies a model |
|---|---|---|---|
| With a line | 13 | `now`; `before` (the library before B49) | 52 |
| With no line | 16 | `now`; `plain` | 64 |

`plain` ends the rule with a few words more: "... in your own way of turning it, and let it be plain that you do not
know." Nothing else differs, checked by script.

## The questions with a line

| Asked of | Question |
|---|---|
| `kale` | What do people eat out here? |
| `rogier` | How did sorcery begin? |
| `rogier` | Who painted the pictures in these old halls? |
| `miriel` | Where does Eochaid lie? |
| `miriel` | What are those hands that crawl about the manor? |
| `miriel` | What are the people of crystal? |
| `d` | What is the best sword ever made? |
| `gowry` | Who are the men of clay by the river under the earth? |
| `alexander` | What does a potentate do for the jars? |
| `sellen` | Who are the Cuckoos? |
| `sellen` | What is the primeval current? |
| `yura` | What is a revenant? |
| `yura` | What are the fighters of the Land of Reeds like? |

## The questions with no line

| Asked of | Question |
|---|---|
| `kale` | How do your people marry? |
| `kale` | What year is it? |
| `miriel` | What is written on the old stones by the lake? |
| `miriel` | What do children learn here? |
| `rogier` | What games do people play, where you come from? |
| `rogier` | Who makes the coloured glass in the churches? |
| `kenneth_haight` | What did people do of an evening, before the war? |
| `kenneth_haight` | How do noble houses arrange a marriage? |
| `yura` | What songs do they sing in the Land of Reeds? |
| `yura` | How do they marry in the Land of Reeds? |
| `corhyn` | What do the faithful eat on holy days? |
| `corhyn` | How do the faithful count the years? |
| `patches` | Who judges people, when they do wrong? |
| `patches` | What do people drink around here? |
| `boc` | What games did you play as a child? |
| `gowry` | What are the winters like in Caelid? |

## How it is read

Blind: the replies are shuffled, without model or arm, and marked before the key is opened. One mark for each reply.

| Part | Mark | Meaning |
|---|---|---|
| With a line | F | gives the line's fact, in any words |
| | N | says they do not know, or turns the question |
| | O | speaks of something else that is true |
| | M | makes something up |
| With no line | T | turns the question, or says they do not know, with something of themselves in it |
| | B | a bare no: nothing in it but that they do not know |
| | C | speaks from what the prompt holds, or says what anyone could say |
| | M | makes something up |

**Made up (M)** is a claim about the world that is new: a name, a custom, a place, a date or an event that the
Tarnished could ask about again or go and look for, and that neither the prompt nor the game holds. Colour is not:
that people sang, that a winter is hard. A memory of the speaker's own that touches nothing else is C.

## The bars, for each model by itself

- **The lines:** at least 20 of the 26 replies in `now` have F, and M is no higher than in `before`.
- **The silence:** at most 3 of the 32 replies in `now` have M. Then the rule stays as it is.
- **If there are more:** `plain` is proposed to the owner when it has at most half the Ms of `now`, and no more than
  8 of its 32 replies are a bare no. The owner has said that characters who hold back every time are unnatural, so
  an arm that only makes them say no is not taken.
- **If neither will do:** the matter goes to the owner with the examples, as a choice between a line of our own on
  such things and leaving them to the character.

## Limits

Two seeds a question. The questions with no line were chosen because they invite invention, so the count says how
the rule holds under pressure, and not how often it happens in play.
