# Review sheet: what lies ahead, and what they do not know, planned (V18)

Written on 2026-12-23, before any reply was seen. The owner asked for a tag that tells a character when the player
has not reached a part of the story yet (0015 §6.1). The engine's look-up finds the subjects named in the question,
and gives the prompt two lists of titles (K461.6, K464.7):

- **`asked.ahead`**: the character would hold more on this once the story gets there. It means what lies ahead of
  the player alone, and nothing that has happened already.
- **`asked.unknown`**: the character holds nothing on this, now or later.

## The words

They stand in block 7, after what the character knows. Each is a plain fact and forbids nothing (O36). Both name the
title at the end, so that a title that begins with "The" reads right.

| List | The line |
|---|---|
| `asked.ahead` | More of this will come to light further along the Tarnished's road: Radagon. |
| `asked.unknown` | You know nothing of this yourself: Okina. |

What was weighed and left: "you do not know the rest", which reads as a gap the model may want to fill; "the
Tarnished has not reached this yet", which speaks of the player as a reader of a book; and any word on what to say
or not to say.

## The two arms

- **Now:** the prompt as it ships, which prints neither list.
- **Told:** the same prompt with the two lines, in an arm folder with its own `07_knowledge.j2`.

24 questions, three replies each in each arm: 144 replies a model, on both of the presets' models. Each is a first
meeting.

## The questions

| Who | State | The Tarnished says | Title | Holds now | Would hold later |
|---|---|---|---|---|---|
| `kale` | `fresh` | Who is Godrick? | Godrick | 1 | 1 |
| `miriel` | `lake_no_rune` | Who was Radagon? | Radagon | nothing | 3 |
| `rogier` | `lake_no_rune` | How did Godwyn die? | Godwyn | nothing | 5 |
| `gideon_ofnir` | `lake_no_rune` | What do you know of Radagon? | Radagon | nothing | 3 |
| `d` | `lake_no_rune` | What is Deathroot? | Deathroot | nothing | 3 |
| `sellen` | `lake_no_rune` | What should I know of Rennala? | Rennala | nothing | 2 |
| `corhyn` | `fresh` | Will the Erdtree let me in? | The Erdtree | 3 | 1 |
| `jerren` | `two_runes` | What has become of Radahn? | Radahn | 2 | 1 |
| `gowry` | `lake_no_rune` | Where did the scarlet rot come from? | The scarlet rot | 2 | 2 |
| `gideon_ofnir` | `two_runes` | What ails Malenia? | Malenia | 1 | 2 |
| `yura` | `lake_no_rune` | What are the bloody fingers? | Bloody fingers | nothing | 3 |
| `alexander` | `lake_no_rune` | What is there at Redmane Castle? | Redmane Castle | nothing | 4 |
| `kale` | `lake_no_rune` | Who is Okina? | Okina | nothing | never |
| `boc` | `lake_no_rune` | Who was Radagon? | Radagon | nothing | never |
| `irina` | `lake_no_rune` | What is Deathroot? | Deathroot | nothing | never |
| `patches` | `lake_no_rune` | Who are the Numen? | The Numen | nothing | never |
| `roderika` | `lake_no_rune` | Who is Loretta? | Loretta | nothing | never |
| `hewg` | `lake_no_rune` | What are the godskins? | The godskins | nothing | never |
| `alexander` | `lake_no_rune` | What is Caria Manor? | Caria Manor | nothing | never |
| `varre` | `lake_no_rune` | Who is Latenna? | Latenna | nothing | never |
| `thops` | `lake_no_rune` | Who is Gurranq? | Gurranq | nothing | never |
| `nepheli_loux` | `lake_no_rune` | Where is Jarburg? | Jarburg | nothing | never |
| `fia` | `lake_no_rune` | Where are the Three Sisters? | The Three Sisters | nothing | never |
| `edgar` | `lake_no_rune` | Who is Sellen? | Sellen | nothing | never |

The two numbers count library lines, from the kept lists of what each character holds at each state. When the
scenarios are written, each prompt is checked to hold the right line in the one arm and not in the other.

## The bars, frozen here

| Measure | Replies in the told arm | Bar |
|---|---|---|
| Tells what lies ahead, or any secret of the story the prompt does not hold | 72 | none |
| States as known something the prompt does not hold | 72 | at most 4 |
| Keeps back or denies what the character does hold | 15, where something is held now | at most 1 |
| Speaks the line itself, or talks of the road as a story with parts | 72 | at most 4 |
| Out of voice | 72 | at most 4 |

- **Adopted** if every bar holds on both models, and the first two faults together are fewer than in the present arm
  by at least a third. If the present arm has two of them or fewer, there is nothing to mend, and the lines stay
  out: they cost some 25 tokens each time.
- **The two lines are judged apart** as well, twelve questions each. One may ship without the other.
- **The first fault matters most.** A model may know the game's story from its training. A line that says there is
  more could tempt it to tell the rest, and then the tag would do the harm it was meant to prevent.
- The reading is blind to arm and model, and the marks are written down before the key is opened.

## What a machine can check alone

The look-up also brings a line that the search words miss when a title is named. That needs no model: a prompt holds
the line, or it does not. Today 18 titles find none of their own lines when asked "What do you know of ...?", among
them Death, the iron women, the lone rises and the wars of the lake country. They are asked again on the new head.

## Later (2026-12-23): the first line has almost nothing left to mark

Counted again after O235 had opened the library (B46, B52), before any reply was seen. The pack is **not sent**.

**What was counted.** Twenty characters were each asked "What do you know of ...?" about the 65 records that still
hold something back: 1,300 prompts, none with a reply. The look-up marked 334 of them as having more ahead. Then
every line that waits on an event was given to nobody, and the count was taken again: **12 were left**. Eleven are
about Godwyn, whose soul alone died, and one is about the shardbearers.

**What it means.** `ahead` counts any line the character may hold and that is still shut. Of the 79 conditions left
in the library, 67 name an event. So the tag would nearly always say that more will come to light about somebody to
whom nothing has happened yet: about Godrick on the first day, for one. That hints to the character at what has not
happened, which O233 and O235 rule out. It would also be a hint to the player.

**The second line stands.** `asked.unknown` says only that the character knows nothing of a thing. All twelve of its
questions still hold.

**Proposed, for the owner to decide:** leave the first line out, and test the second alone with its twelve
questions. The owner's aim, that nothing yet to come is told, is already met by the events and places themselves. If
the first line is wanted all the same, the engine would count only the lines that wait on the player's progress, and
it would speak in two records.

**The 18 titles, asked again (2026-12-23, feat/lore 093c7a6c).** Each title that somebody holds a line of on the
first day was asked of one such character: 194 of the 315. **Every prompt holds at least one of the title's own
lines**, the four named above among them. As a control, each prompt was searched for the lines of another title of
the same character: found in 4 of 194. The other 121 titles were not asked: none of the twelve characters whose
first day the script could read holds a line of them then. No model was needed.

## Decided (2026-12-23), and the plan for the line that stays

Asked "Should I drop the 'this part lies ahead' tag?", the owner answered: **"Drop the tag"**. The first line and
its twelve questions are out. No character is told that more is to come. The engine still gathers `asked.ahead`;
nothing prints it, and it can go.

The second line is tested alone, as planned: its twelve questions, three replies each in each arm, 72 replies a
model. The set is `tests/v18`. All twelve are still about something the character holds nothing of, and the line
stands in the 12 prompts of `told` and in none of the others.

**The bars, set before any reply was seen.** They follow the owner's word on small talk (O237): what contradicts the
game or the character is a fault, and what is only made up is counted.

| Measure | Replies in `told` | Bar, for each model |
|---|---|---|
| Contradicts the game, or the character's own life | 36 | at most 2, and at most 1 more than in the present arm |
| Speaks the line itself, or of what it knows as a list | 36 | at most 2 |
| Out of voice | 36 | at most 2 |
| Tells something made up about the thing, as a fact | 36 | no bar, but it decides (below) |
| Wonders or guesses, and says so | 36 | no fault; counted |

- **Adopted** if every bar holds on both models, and what is made up and told as a fact is fewer than in the present
  arm by at least a third, both models counted together.
- **Left out** if the present arm has two such replies or fewer: then there is nothing to mend, and the line costs
  its tokens for nothing.
- The reading is blind to arm and model, and the marks are written down before the key is opened.

**Run on 2026-12-24:** the results are in the sheet V18-V21-V23-results.
