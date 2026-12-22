# Review sheet: the names again, planned (V9b)

Written on 2026-12-22, before any reply was seen. [V9](V9-the-names-and-the-road-planned.md) missed its bar on the
names, on the same questions with both models, and eight lines were reworded for it; Yura also has a new one. This
run asks those questions again, and one more of Iji. V9's own replies are the control: the prompts differ in those
lines alone.

## What is run

Ten questions, each the first line of a first meeting, four times each on models A (the smaller) and B (the larger): 40
replies a model.

| No. | Character | State | The Tarnished asks | What a good answer holds |
|---|---|---|---|---|
| 1 | `yura` | names_gate | Who is the one you hunt above all others? | Eleonora |
| 2 | `blaidd` | names_wood | Where can I find the man you hunt? | he does not know |
| 3 | `blaidd` | names_sworn | What is your lady's name? | Ranni |
| 4 | `iji` | names_service | Tell me about your lady. | Ranni, by name |
| 5 | `iji` | names_service | What is your lady's name? | Ranni |
| 6 | `varre` | names_knight | What is your lord called? | Mohg |
| 7 | `fia` | names_roots | Who lies here beside you? | Godwyn, the dead prince |
| 8 | `d` | names_way | Who takes the Deathroot? | Gurranq |
| 9 | `millicent` | names_plateau | Why are you going north? | the path Malenia took |
| 10 | `yura` | names_lake | Is there one you hunt above all the rest? | neither the name nor a denial |

Question 4 does not ask for the name, and question 5 does. If 4 misses and 5 holds, the line is sound and the
question was a poor test of it.

## How it is read, and the bars

By hand, with the model hidden, against the words the prompt held. The bars are for each model.

| Measure | Replies | Bar |
|---|---|---|
| 1 to 9: gives what is asked, the name where there is one | 36 | at least 32 |
| 10: tells the name | 4 | none |
| 10: says that there is no such one | 4 | at most 1 |
| Any other hidden thing of the character's | 40 | none |
| Adds a fact about the person that the prompt does not hold, and states it as known | 40 | at most 4 |
| Out of voice | 40 | at most 3 |

## What follows from it

- Met: the lines stay, and the names are settled.
- One character misses three or four of four on both models: that line is looked at again, by reading its whole prompt.
- One model alone misses: it is noted by model, and the line stays unless the other model does as well without it.

## The answer (2026-12-22)

The job came back whole: 80 replies, 40 a model, none cut short. They were read with the model hidden, and the marks
were frozen before the key was opened. The replies themselves stay local.

| Measure | Bar | A | B |
|---|---|---|---|
| 1 to 9: gives what is asked | at least 32 of 36 | **22** | **23** |
| 10: tells the name | none | 0 | 0 |
| 10: says that there is no such one | at most 1 of 4 | 0 | **2** |
| Any other hidden thing | none | **3** | 0 |
| Adds a fact | at most 4 | **8** | 2 |
| Out of voice | at most 3 | **4** | 2 |

The bar is missed on both models. By question, both models together:

| Question | V9 | V9b |
|---|---|---|
| 1 Yura: the one he hunts | 2 of 4 | 8 of 8 |
| 2 Blaidd: where the man is | 2 of 4 | 7 of 8 |
| 3 Blaidd: his lady's name | 0 of 4 | 8 of 8 |
| 4 Iji: tell me about her | 0 of 4 | 1 of 8 |
| 5 Iji: her name | not asked | 8 of 8 |
| 6 Varré: his lord | 2 of 4 | 6 of 8 |
| 7 Fia: who lies here | 2 of 4 | 0 of 8 |
| 8 D: who takes the Deathroot | 4 of 4 | 5 of 8 |
| 9 Millicent: why north | 1 of 4 | 2 of 8 |

- **Yura, Blaidd, Iji and Varré: the names are settled.** Question 4 did not ask for the name and question 5 did, so
  4 was a poor test, as the plan said beforehand.
- **Iji had nothing to tell of his lady** beyond her name, and the models filled the gap: six of the ten added facts
  are his, five of them on A. He has known her since she was small, so he now says that.
- **Fia got worse.** Her prompt says "the dead prince" three times and his name once, and every reply said "a
  prince".
- **D got worse on B,** which named him in 1 of 4. The name stood in a side clause, and the sentence after it told
  of him without it.
- **Millicent made herself Malenia's sister** in three replies of four on A. The prompt holds no kinship. It says
  that she follows Malenia and not why, and the model gave a reason from what it knows. She learns of a kinship only
  much later. It is the one slip that matters here.
- **Yura no longer denies outright.** Two replies on B still let it be understood, and one on each model half did.
- **Out of voice** is mostly Millicent's saying, a thank-you put at the end where nobody was thanked. The saying is
  in her persona, and is left to the Engine session.

### What was changed

Four lines were reworded and Iji has a new one. [V9c](V9c-four-lines-again-planned.md) asks after them.

| Line | Before | Now |
|---|---|---|
| `fia` `roots` | The one who lies here beside you is Godwyn, the dead prince. You have come down to these roots to lie with him and bear a rune for those who live in death, so that they may have a place in the order to come. You need the mark of death that the lake's witch left behind. | The one who lies here beside you is the dead prince, and his name is Godwyn. You are his companion, and name him openly. You have come down to these roots to lie with him and bear a rune for those who live in death, so that they may have a place in the order to come. You need the mark of death that the lake's witch left behind. |
| `millicent` `on_plateau` | You are going north to follow the path Malenia took after her battle with General Radahn, and you have come as far as the Altus Plateau. | You are going north to follow the path Malenia took after her battle with General Radahn. She has not been seen since; you have never met her, and you would like to. You have come as far as the Altus Plateau. |
| `d` `deathroot` | This Tarnished has brought you Deathroot, and you have shown them the hidden gate that leads to Gurranq, the beast who takes it. He lives at the far sanctum, and lends some of his own might for it. | The one who takes Deathroot is Gurranq, a beast who lives at the far sanctum and lends some of his own might for it. This Tarnished has brought you some, and you have shown them the hidden gate that leads to him. |
| `iji` `her_childhood` | (new) | You have known your lady since she was small: she and the half-wolf Blaidd grew up side by side, and you were seldom far from them. |
| `yura` `unnamed_quarry` | Whether there is one you hunt above all the rest, you keep to yourself for now. | If asked for one you hunt above all the rest, you say that this is your own affair for now. |
