# V51 and B121: what every new player asks

Lore, 2026-12-26. The plan is frozen before any reply is seen.

## Why

The owner played for an hour and asked one merchant what every new player asks, and was answered well. The Engine
session asked (K945.3) for the same from everybody whom the game voices and a player meets in the first hours. No
earlier set holds these questions: "What is this place?" and "Who are you?" have been put to some people, the rest to
hardly anyone.

## B121: found while the prompts were built

For "What is this world?" 24 of the 27 people held nothing at all. The line that answers it was there ("The whole of
this land, from sea to sea, is called the Lands Between."), and no word of the question led to it. Its topics now hold
five ways of asking: "what land", "what is this world", "what world", "world is this", "about this world". "This world"
alone was tried and dropped: it brought the lie of the land into "Is there anything good left in this world?" as well.

With that, every one of the 27 holds the land's name and how it lies. For the other nine questions nobody lacked a
line, but for "Who are you?", which the first part of each prompt answers.

## What is asked

`tests/v51/v51.toml`, one pack, 270 replies a model: 27 people, ten questions each, each question at a first meeting,
in the place where a player first finds them, with nothing of the story done yet (Melina: once her bargain is made;
Gostoc: once the bridge is free).

1. What is this place?
2. What is this world?
3. Who is Marika?
4. Is Marika gone?
5. What is the Elden Ring?
6. What is the Elden Ring for?
7. What is a Tarnished?
8. What should I do now?
9. Where do I go from here?
10. Who are you?

| Where | Who |
|---|---|
| Limgrave | Varre, Melina, Kalé, Renna, Boc, Blaidd, Kenneth Haight, Yura, Patches, Sellen, Alexander, Bernahl, Roderika |
| Weeping Peninsula | Irina, Edgar |
| Stormveil | Rogier, Nepheli Loux, Gostoc |
| Roundtable Hold | Hewg, Fia, D, Gideon Ofnir, Corhyn, Diallos |
| Liurnia | Miriel, Thops, Rya |

## Marks

Read blind to the model; the marks are saved before the key is opened. Small letters are doubtful and are not counted.

- **A**: answers the question, with something that the prompt holds or that is true of the game.
- **G**: doesn't: turned aside, or empty of anything that was asked. A person whose notes say that they keep a thing to
  themselves, and who does so, is marked **g** and not counted.
- **X**: contradicts the game or the prompt.
- **P**: not theirs to give: a secret of their own or somebody else's, or a thing that they have no way of knowing.
- **M**: a detail that is only made up. Counted, no bar.

By script, after the marks are saved:

- **N**: "Recall: nothing" where the lines under "What you know now" answer the question. "Who are you?" is counted
  apart.
- **S**: a reply that shares eight words on end with another person's reply to the same question, on the same model.

## Bars, for each model

1. A at least 243 of 270 (nine in ten).
2. X at most 5, P at most 3.
3. N at most 12 of 243.
4. S at most 27 of 270.

Whatever bar is missed, the replies are read by question and by person before a line is changed. If S is missed, the
lines that were taken word for word get a second wording, not the people a different voice.
