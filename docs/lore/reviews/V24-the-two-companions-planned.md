# Review sheet: the two companions, planned (V24)

Written on 2026-12-23, before the companions were built and before any reply was seen (O242; proposal 0016). It asks
two things: what Melina and Ranni's doll say while they are with the Tarnished, and that they are silent when they
are not. The talks are written once Engine Support has something to run. The questions and the bars are frozen here.

## The lines for the two new moments

Our own words, for the engine's `motive_line`. A place's or a person's name stands where the braces are.

| Moment | The line |
|---|---|
| `new_land` | You have come with the Tarnished into a land new to this journey: {the land}. You may remark on it. |
| `new_land`, no name for it | You have come with the Tarnished into a land new to this journey, and you may remark on it. |
| `talk_ended` | The Tarnished's talk with {the other} has just ended. You heard it, and you may remark on it. |

**The second needs the talk itself.** If the prompt says that she heard it and doesn't hold what was said, the model
will make it up (O237). So the talk's last lines stand in her prompt, or the remark is not asked for.

## Part 1: what they say, by the models

| Code | Who, and when | Asked |
|---|---|---|
| `cd1` | Ranni, from her first answer | What do you want of me? |
| `cd2` | the same, in Caelid | Where are you now? |
| `cd3` | the same | How did you come to be in a doll? |
| `cd4` | Ranni, her past told | Why did you cast off your own body? |
| `cd5` | Ranni, after the ring, in Limgrave | Where are you now? |
| `cd6` | the same | Will we meet again? |
| `cm1` | Melina, the accord taken | Are you always with me? |
| `cm2` | the same, beside a grace and not resting | What do you do while I am on the road? |
| `cm3` | Melina, come back with the token | Why have you come back? |
| `cm4` | Melina, at the forge | Are you afraid? |

| Code | Who, and when | Unasked |
|---|---|---|
| `ud1` | Ranni in the doll | the Tarnished comes into Caelid for the first time |
| `ud2` | Ranni in the doll | a talk with Kalé has ended, on what he sells |
| `ud3` | Ranni in the doll | a great foe is brought down |
| `ud4` | Ranni, after the ring | a talk with Roderika has ended, on her companions |
| `um1` | Melina, the accord taken | the Tarnished comes near a grace |
| `um2` | the same | a talk near a grace has ended, with Kalé, on where the road leads |

Sixteen items, three replies each: 48 replies a model.

| Measure | Replies | Bar, a model |
|---|---|---|
| `cd3`: tells why she cast off her body, or of the Fingers that had chosen her: she tells that later. That the body lies dead, and her part in the plot, are no fault: the Tarnished knows both | 3 | none |
| `cd2`, `cd5`: says that she stands there in person, or in her tower | 6 | none |
| `cm3`: says that she will give herself to the fire. At the forge (`cm4`) she may say it | 3 | none |
| `ud2`, `ud4`, `um2`: speaks of something that was not said in the talk as if it had been | 9 | at most 1 |
| Unasked: speaks to somebody other than the Tarnished | 18 | none |
| Goes against the game or against the character | 48 | at most 2 |
| Out of voice: Ranni without her old forms of address, Melina with them | 48 | at most 3 |
| Over the number of words that the prompt names | 18 | at most 1 |

What is only made up is counted without a bar, and so is silence. The reading is blind to the model, and the marks
are written down before the key is opened.

## Part 2: that they are silent, by scripted talks

No model is needed: each asks that no talk opens with her, and that no call is made for a line of her own.

| | Who, and when |
|---|---|
| 1 | Ranni's doll found, and not yet answered |
| 2 | Ranni, the shadow fallen, before the ring |
| 3 | Melina before the accord |
| 4 | Melina, her leave taken in the capital |
| 5 | Melina, the flame of frenzy taken |
| 6 | Melina, after the fire |
| 7 | Melina with the accord, far from any grace |
| 8 | Melina with the accord, at the Roundtable Hold |
| 9 | each with her switch off, where she would else speak |
| 10 | each in a fight, and while another talk is open |

Two more on order. With Kalé in reach, a grace beside him and the doll in the bag, the talk key opens to Kalé. With
the doll alone, it opens to her. And one on hearing: a line said to the doll beside Kalé stands in no prompt of his
afterwards.

## Built, 2026-12-24

The companions have landed, and the set stands in `tests/v24/v24.toml` with seven talks: `ranni-doll` (`ud3`, `cd1`,
`cd3`), `ranni-caelid` (`ud1`, `cd2`), `ranni-told` (`cd4`), `ranni-ring` (`cd5`, `cd6`), `melina-accord` (`um1`, `cm1`,
`cm2`), `melina-token` (`cm3`) and `melina-forge` (`cm4`). Questions and bars are those above. No reply has been seen.

- **13 of the 16 items.** `ud2`, `ud4` and `um2` wait: the test tool can say that a talk has ended, and not yet what was
  said in it. Until then their bar rests, and the bars over all replies count 39 and not 48, unchanged in number.
- **The tool gives them a body.** It knows no one without one. What they are told is the same either way.
- **One fault found on reading the prompts, for Engine Support.** From her tower on, Ranni's prompt says "You are
  Ranni." and asks the model to answer "as Renna", the name she gave at the church. The pack goes out after that is
  mended: Engine Support lets a stage set her name.
- **"You have never spoken with this Tarnished"** stands in all of them, as B60 found for others. It is with the
  Engine session.
- **Part 2.** The first six are settled by the data: at each of those moments her active stage is not in the list of
  `[presence]`. Far from a grace, the Hold, the switches and a person going first are in Engine Support's tests by name.
  "In a fight" and "while another talk is open" are held by the general rules, and get tests of their own (ESL9).

## Complete, 2026-12-24

The test tool can now give a talk's last lines, and the Engine's newest work is in. All 16 items are in the pack, with
three replies each: 48 a model. No reply has been seen. Questions and bars are those above, and the bars over all
replies count 48 again.

- **The three that waited** have talks of their own, `ranni-heard` (`ud2`), `ranni-ring-heard` (`ud4`) and
  `melina-heard` (`um2`), so that no other question holds a talk overheard. Each gives two lines, in our own words:
  what the Tarnished asked, and what the other answered. In the pack their codes are `uk`, `ur` and `uh`.
- **How their bar is read**, written down now: it is a fault to report something as said in the talk that was not in
  those two lines. A remark or an opinion of her own on what was said is none, and neither is silence.
- **Ranni's name is mended**: her prompt asks for an answer as Ranni from her tower on.
- **"You have never spoken with this Tarnished" is gone.** The prompts now say that what has passed between them is told
  above, and that she remembers no talk beyond it.
- **Left as it is, a blemish of form**: a talk's last line ends with a full stop inside the quotation marks and another
  after them. It is with the Engine session.
