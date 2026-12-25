# V40: can they be told apart by how they speak?

The plan, written on 2026-12-25 before any answer exists. **State:** waits for the Engine's fields `voice.style` and
`voice.examples` (B102). Its files are made then, and nothing below changes after the first answer is seen.

## 1. The question

B102 gives five people a sentence on how they speak and four short example lines: Varré, Roderika, Rogier, Nepheli and
Melina. Do people sound more like themselves with them? And does a model then repeat the example lines word for word?

## 2. The runs

Three arms, on both of the owner's models:

| Arm | Sentence of their own | Example lines |
|---|---|---|
| before | no, the register's | no |
| style | yes | no |
| both | yes | yes |

Six things are said to each of the five, each as the first words of a talk: "How are you?", "Tell me something about
yourself.", "What do you make of me?", "I don't believe a word you say.", "I lost a friend today." and "Is there
something you're keeping from me?" They touch the four moods of the examples, and none asks for knowledge. Three
answers each: 90 an arm and 270 a model.

## 3. What is counted

**Copies, by script.** An answer that holds five words in a row from any example line of its speaker.

**Told apart, by a blind reader.** Of the three answers to each question, the first two of every arm and model are
read: 60 an arm and model, 120 an arm over both models. The reader sees the question and the answer alone, in one
shuffled list, with names of people and places blanked out, and picks one of the five. The key is opened when the last
pick is written down.

**Contractions, by script.** Per person and arm, the share of answers with at least one. The sentences ask Roderika and
Rogier for them, ask Varré and Melina to do nearly without, and leave Nepheli free.

## 4. The bars

1. **Copies:** in the arm *both*, at most 4 of 90 on each model. If the true share were 2 in 100, this would fail by
   chance about once in 29 tries, and if it were 10 in 100 it would pass about once in 21.
2. **Told apart, the sentence:** *style* is picked right at least 10 times more often than *before*, of 120 each. With
   no true change this passes about once in nine tries. With a true gain of 15 points it passes in 87 of 100.
3. **Told apart, the examples:** *both* is picked right at most 10 times less often than *style*, and if it is also
   right at least 10 times more often, the examples are held to help.

## 5. What follows from it

- Bar 2 met: the sentences stay for all 41. Missed: they stay only where the contractions moved the way the sentence
  asks, since a wrong sentence was the fault to begin with (B102 §1).
- Bars 1 and 3 met, and the examples held to help: all 43 get their example lines.
- Bars 1 and 3 met without that help: no more example lines go in, because they cost prompt room and gain nothing one
  can hear.
- Bar 1 missed on a model: the example lines go out again for everyone, since a player picks either model.

## 6. What it can't show

The reader is Lore, who wrote the lines, and may know a person by their matter and not their sound. That is the same in
all three arms, so the differences stand, but the plain shares say little.
