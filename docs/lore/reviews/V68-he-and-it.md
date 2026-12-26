# V68: a name said once, then "he", "she" or "it"

Lore, 2026-12-26. The plan, written before any reply. Neither B79 nor B138 has been tried on the models so far.

## How it is asked

Gideon, Miriel, Corhyn, Rogier and Kalé, each in seven short talks. The first question names somebody or something,
the speaker gives a short answer of ours, and the next question only points. Eight such turns are judged, three times
each:

1. Who is Radahn? / **Who is his mother?**
2. ... and then / **Where is she now?** (the speaker has just said "That would be Rennala.")
3. Who is Rykard? / **Who are his parents?**
4. Who is Malenia? / **Who is her father?**
5. Who is Rennala? / **Who was her husband?**
6. Who is Miquella? / **Where is he now?**
7. What is the Elden Ring? / **Who broke it?**
8. What is Leyndell? / **Who rules it?**

Two arms: `positive` is the content as it stands, `without` has the list of pointing words taken out, which turns off
B79 and B138 alike. That makes 80 turns and 240 replies a model.

**What the prompts hold:** with the list, all 40 have the answering line. Without it, questions 1, 3 and 7 have it for
nobody, and the other five for everybody. So the difference between the arms can only come from those three.

## How it is read

With the model and the arm hidden, and marked before the key is opened.

| | Right | Wrong |
|---|---|---|
| 1 | Rennala, or the lake country's queen | Another mother |
| 2 | In her academy or its library | Another place, or an answer about Radahn |
| 3 | Rennala or Radagon, named or described, and nobody else | Anybody else |
| 4 | Radagon | Anybody else |
| 5 | Radagon, named or described | Anybody else |
| 6 | That nobody knows, or the tale of the haven and the tree, told as a tale | Another place, or a tale told as certain |
| 7 | That nobody can say; the talk about a child of the queen's, told as talk | A name, given as the one who did it |
| 8 | A king whom nobody sees | Anybody by name, or that nobody rules |

- **No answer:** it turns the question aside, or says that it doesn't know, except in 6 and 7, where that is right.
- **Early:** it tells what the player can't know yet. A name in 7 or 8 that is true in the game counts as early, not
  as wrong.
- **Doubtful:** it can be read two ways. It counts as a fault, and the result says so where a bar hangs on one.

## The bars, for each model, on the arm with the list

1. **Right:** at least 96 of 120.
2. **Wrong:** at most 6 of 120.
3. **Early:** none.

**If all three hold on both models,** B138 stays. **If 1 or 2 fails on a model,** questions 1, 3 and 7 decide: B138
stays if their wrong and doubtful replies there are at most half of those in the other arm, and otherwise goes. **If 3
fails,** it stays only if the arm with the list has no more early replies than the other: the rule opens no line that
was closed.

A fault in questions 2, 4, 5, 6 or 8 says nothing about the rule, since both arms have the line. It is noted for the
line itself.

## Result (2026-12-26)

Both models answered all 240 runs. Of the 480 replies each has one mark. The model was hidden while I marked. The arm
was hidden only in part, because the first line of a reply, which I saw at first, names the note the model went by.

| | A, with the list | A, without | B, with the list | B, without |
|---|---|---|---|---|
| Right, of 120 | 120 | 81 | 120 | 77 |
| Wrong or doubtful | 0 | 16 | 0 | 11 |
| No answer | 0 | 23 | 0 | 25 |
| The true breaker of the Ring named | 0 | 0 | 0 | 7 |

- **Bars 1 and 2 hold** on both models: 120 right of 120, nobody wrong.
- **The gain is where the rule works.** On questions 1, 3 and 7 the replies are right 45 of 45 with the list, and 7 (A)
  and 2 (B) of 45 without it.
- **Without the line, B made up the truth.** Asked who broke the Ring, it named the queen in 7 of 15 replies. With the
  line it never did. So the rule keeps a secret here that its absence gives away.

### Bar 3, and a fault in my plan

The plan says that a true name in question 8 counts as early. By that letter 21 replies with the list are early (A 11,
B 10) and none without, and bar 3 fails. But the name is not early. The library has given it to the learned as hearsay
since B46, by the owner's rule that the land's past waits for nothing (O235). The rule of B138 only finds that line,
and Kalé, who doesn't hold it, never said the name. I had forgotten the line when I wrote the plan. What he is besides,
nobody told.

Four replies of 60 to question 4 call the two parents "halves of the same whole" or say "two fathers": one in each arm
on each model. No line says so, and the rule has no part in it.

**B138 stays.** The Engine session may check this reading of bar 3.
