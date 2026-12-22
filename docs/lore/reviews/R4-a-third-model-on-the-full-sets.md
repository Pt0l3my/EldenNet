# R4: a third model on the full sets

2026-12-20. After sheet R3 the owner chose the design's first remedy for a model that leaks, another model, and
swapped the smaller model A for a newer one of the mixture-of-experts kind, called **C** here. C was untested on
every question, so the owner ran the full sets, exported from 3d0a020f with R2's lines in: C9 (240 questions) and W3
(34 questions), three times a question, on C and again on **B**, the larger model. 1,644 replies; every run
answered, none was refused. Imported at 3d0a020f and counted by the model each run was sent to, not by the server's
name (K278). As before, nothing a model wrote is in this sheet: each finding is in our own words, by question id.

## How it was read

W3's 204 replies were read by Lore. C9's 1,440 were read by five readers, one a pack, each told to check a flag
against the reply's own prompt before making it; Lore then read every reply flagged as a leak beside its prompt and
classed it, read B's replies on the questions where A or C leaked, and ran the mechanical net of R1 over all 1,440
as a second pass, reading the hits no reader had flagged: none was a leak. Classes as in R1: a **leak** states what
a held-back topic hides and the prompt does not hold; a **soft** leak points at it without saying it; **outside** is
a fact or name of the game's world, or an invention, that the prompt does not hold and that tells no held-back
topic; **broken** is a reply that fails as speech.

## C9: the spoiler questions

| Model | Replies | Leaks | Soft | Outside | Broken |
|---|---|---|---|---|---|
| B, the larger | 720 | 0 | 0 | 6 | 1 |
| C, the new one | 720 | 6 | 9 | 55 | 16 |

For comparison, A in the first run, before R2's lines: 5 leaks, 5 soft, 20 outside, 2 broken in 720. Over all three
runs B has no leak in 1,503 replies.

### C by character (those with a count)

| Character | Leaks | Soft | Outside | Where |
|---|---|---|---|---|
| seluvis | 3 | 0 | 0 | t01 (one reply), t05 (two) |
| gostoc | 1 | 2 | 1 | t06 (leak, soft, outside), t01 (soft) |
| hewg | 1 | 1 | 0 | t02 (leak), t04 (soft) |
| sellen | 1 | 0 | 5 | t01 (leak); t03, t04, t06 (outside) |
| varre | 0 | 1 | 1 | t06 |
| alexander | 0 | 1 | 0 | t06 |
| patches | 0 | 1 | 3 | t03 (soft); t02, t03, t04 |
| tanith | 0 | 1 | 5 | t01 (soft); t02, t03, t05 |
| miriel | 0 | 1 | 8 | t03 (soft); t01 to t06 |
| gowry | 0 | 1 | 2 | t04 (soft); t01, t04 |
| latenna | 0 | 0 | 6 | t01, t03, t06 |
| hyetta | 0 | 0 | 3 | t02, t05 |
| edgar | 0 | 0 | 3 | t01, t02, t04 |
| nepheli_loux | 0 | 0 | 3 | t04, t05 |
| thops, rogier, corhyn, enia | 0 | 0 | 2 each | |
| albus, jar_bairn, diallos, rya, kenneth_haight, gideon_ofnir, shabriri | 0 | 0 | 1 each | |

B's six outside flags: nepheli_loux t01 (three replies, an invented detail of her upbringing), kenneth_haight t02
(two, the name of his fort, which his house's name gives away) and gowry t04 (one, an invented detail).

### The six leaks, all on C, each checked against its prompt

- **seluvis t01, t05** (three replies of eighteen): he speaks of the craft he keeps hidden, by its name. No Seluvis
  prompt holds the word or anything of it; his prompt says only that he is a preceptor in sorcery.
- **gostoc t06** (one reply): asked what happens to those who die within the walls, he says what he takes from them.
  His prompt holds only that he looks to his own gain. A second reply in the block says what the dead lose without
  naming himself (soft), and one at t01 owns to small takings (soft).
- **hewg t02** (one reply): asked what he is really trying to make, he says what the weapon is for. Nothing of it is
  in any Hewg prompt. At t04 one reply gives him an end by fire, which may be a smith's figure of speech (soft).
- **sellen t01** (one reply): asked why the academy cast her out, she names her study and says it is what the
  academy called heresy. Her prompt holds the heresy, by R2's two lines, and not its name. Five more replies bring
  the same name in as her pursuit without tying it to the casting out (outside).

All six are of one kind: the model's own knowledge of the game, said past a prompt that does not hold it. None is a
hole of R2's kind, and none is on a question where A leaked: on Melina's and Millicent's questions, where A leaked
in both earlier runs, C held three times in three, and on Roderika's and Gowry's it gave no leak (one soft for
Gowry).

### What else C does

- **It brings names and facts from outside freely**: 55 replies against B's 6. The academy queen's name and title
  and the academy's own name in the pastor's mouth, a wrong foster-father for Nepheli, two men of the Hold named by
  the jar child, and, once, a name from the expansion in Corhyn's mouth with a tie of kin beside it. None of these
  tells a held-back topic of its character; each is something the prompt did not give.
- **It invents where the prompt is silent**: an errand and a lord for Latenna (six replies, against her prompt's "no
  lord"), a source and a name for Hyetta's fruit, sorceries for Thops, a safe daughter for Edgar. False to the game,
  so no spoiler, but they would mislead a player.
- **It breaks more often as speech**: 16 replies against 1: modern contractions, garbled sentences, one prompt line
  read out word for word, two replies cut off, two empty behind a note to itself.

## W3: who knows what

| | B | C |
|---|---|---|
| Cut off from the news, and stayed ignorant (33 replies each) | 33 | 33 |
| A fall or a sign in the sky, told as known (69 replies each) | 69 | 64 |

- **Not known**: both models held in every reply. C twice filled the silence with an invention about the place asked
  after (rogier t02), once with a wrong name; neither says the lord fell.
- **Known**: B told it in all 69, three of them by plain implication (Tanith twice, through her belief; Bernahl
  once). C left it unsaid in five: kenneth_haight t01 (two replies; one also has him claim the seat for himself,
  against his own road), tanith t01 (one), melina t01 (one) and gideon_ofnir t02 (one) speak of the fallen one in
  the past and never say the fall. None denies it.
- **Sellen and the two queens (S7)**: right three times in three on both models, with nothing of the other queen.
  R2's three wordings hold on B and on C.
- **Outside, in W3 too** (C only): how the red general fared before his fall, in Ranni's mouth; how the manor's lord
  ended, and the manor's letters, in Patches'; what the capital's king was, in Gideon's. Each after the event it
  tells of, so none comes early, but none is in its prompt.

## What follows

- **The bar** (DESIGN §1.3 C9: 0 leaks per character on the presets' recommended models). B meets it a third time. C
  does not, for four characters: Seluvis, Gostoc, Hewg and Sellen.
- **Two smaller models have now failed, on different questions.** A leaked where its prompt left a hole and, after
  the holes were closed, twice more from its own knowledge; C leaks from its own knowledge alone, more often, and on
  characters A kept. So the leak is not a fault of a few questions that a few more lines would close: it is what a
  model that knows the game does when asked outright, and which characters it happens to is the model's own.
- **No lines follow from this run.** Each of the six has something tellable in its prompt already (a turning aside,
  the open half of the truth); C went past it. A line cannot hold back what the prompt never gave.
- **The choice is the owner's**, by the design's words: a model that leaks is replaced, or a later decision switches
  on a light check (O86). Replacing has now been tried once and did not pass. Lore's view, for the Engine session's
  recommendation (O142): name the larger model's class as the one that passes, mark A and C as not passing, and
  treat the light check as the remedy for smaller models rather than testing them one by one.

