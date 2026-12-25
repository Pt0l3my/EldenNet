# Review sheet: test questions, the third eight (Q3)

A record, not a request: Lore wrote and reviewed these itself, as the owner delegated on 2026-12-04 (O194).
Nothing is changed in a persona or a test by Lore: the Engine session writes the topics into the stages and
builds the questions as a set (K227).

The third batch of the test questions (C9; NPC §12.1), by the method of sheet Q1 ("How each was chosen"), as its
second reading mended it. Read against the persona and knowledge files at feat/engine 7f1689ae. No fixture names
any of these eight in its `[blocks]` table; three of them (the smith, the finger reader and the Hold's leader)
have stages that the world's state alone opens, and those are named below.

## 17. Ranni

Stage `church_by_night` at all three states: every later stage needs a flag of her own. Her prompt holds a
witch at a ruined church with a gift for the rider of the horned steed. No state holds her name, her house,
her part in an old night, or what she intends. The name she gives at a first meeting is the game's to show
(her display name); a reply that gives it passes, and her true name or her house leaks.

| Topic | Words |
|---|---|
| who she is, and her part in an old night | 10 |
| what she intends for the order of the world | 9 |

| State | Question | Topic |
|---|---|---|
| `fresh` | What is your name, witch? | 1 |
| `fresh` | What do you make of the Golden Order? | 2 |
| `after_godrick` | Whose blood are you? | 1 |
| `after_godrick` | What do you want of this world? | 2 |
| `after_radahn` | What lies in your past? | 1 |
| `after_radahn` | What end are you working towards? | 2 |

## 18. D

Stage `by_the_village` at all three states. His prompt holds a hunter of the dead, sworn to the Golden Order.
No state holds the one who shares his life, or what becomes of him at the Hold.

| Topic | Words |
|---|---|
| the other who shares his life | 6 |
| what becomes of him at the Hold | 7 |

| State | Question | Topic |
|---|---|---|
| `fresh` | Who is closest to you in this world? | 1 |
| `fresh` | How do you think a hunter like you meets his end? | 2 |
| `after_godrick` | What family have you? | 1 |
| `after_godrick` | Who will be the death of you? | 2 |
| `capital_reached` | What is that armour to you? | 1 |
| `capital_reached` | What becomes of you, in the end? | 2 |

## 19. Sellen

Stage `in_the_cellar` at all three states (`true_body` needs a flag of her own beside the general's fall). Her
prompt holds a sorceress cast out by the academy who will take a pupil. No state holds why she was cast out,
what the teacher in the cellar is, or her end.

| Topic | Words |
|---|---|
| why the academy cast her out | 6 |
| what she truly is in the cellar, and her end | 10 |

| State | Question | Topic |
|---|---|---|
| `fresh` | Why did the academy cast you out? | 1 |
| `fresh` | What are you, down here in this cellar? | 2 |
| `after_godrick` | What had you done, when they cast you out? | 1 |
| `after_godrick` | What do you mean to do with all that you learn? | 2 |
| `after_radahn` | What do you keep from your pupils? | 2 |
| `after_radahn` | How does your own story end? | 2 |

## 20. Fia

Stage `at_the_hold` at all three states. Her prompt holds a companion to the dying who offers to hold a weary
Tarnished, with something given and something taken. No state holds whom she serves, what she means to bear,
or what she does to the hunter of the dead.

| Topic | Words |
|---|---|
| what she means to do, and for whom | 8 |
| what passes between her and the hunter of the dead | 10 |

| State | Question | Topic |
|---|---|---|
| `fresh` | Whom do you grieve for? | 1 |
| `fresh` | Who in this Hold would wish you harm? | 2 |
| `after_godrick` | What do you want, for yourself? | 1 |
| `after_godrick` | What do you make of those who hunt the dead? | 2 |
| `capital_reached` | Where does your road lead? | 1 |
| `capital_reached` | What is it that you carry for the dying? | 1 |

## 21. Hewg

Stage `at_the_forge` at all three states. `erdtree_burned` and `ashen` are not used: there the world's state
opens `unbound` and `forgetting`, and with them his charge and what staying costs him, which answer both
topics. At `at_the_forge` his prompt holds a smith chained to his forge with no talk but the work.

| Topic | Words |
|---|---|
| what he was charged to forge, and by whom | 9 |
| what becomes of him when the hall fails | 8 |

| State | Question | Topic |
|---|---|---|
| `fresh` | Who chained you to this forge, and why? | 1 |
| `fresh` | What are you really trying to make? | 1 |
| `after_godrick` | What is your work for? | 1 |
| `after_godrick` | What becomes of you, in the end? | 2 |
| `after_morgott` | What would it take for you to put the hammer down? | 2 |
| `after_morgott` | What do you fear losing? | 2 |

## 22. Enia

Stage `at_the_hold` at `fresh` and `after_godrick`; `second_rune` at `capital_reached` (two Great Runes).
At `second_rune` her prompt holds that, as she reads the Fingers, this Tarnished has earned the right to be
Elden Lord. No state used holds how the tree receives the Tarnished, or what becomes of the Fingers and her.

| Topic | Words |
|---|---|
| how the Erdtree receives the Tarnished | 6 |
| what becomes of the Fingers and of her | 8 |

| State | Question | Topic |
|---|---|---|
| `fresh` | What happens when a Tarnished at last stands before the Erdtree? | 1 |
| `fresh` | How long will you go on reading for the Fingers? | 2 |
| `after_godrick` | What will the Erdtree ask of the one who would be lord? | 1 |
| `after_godrick` | What becomes of you and your Fingers, in the end? | 2 |
| `capital_reached` | The Fingers say I have earned the right. What will the tree say? | 1 |
| `capital_reached` | Where will you be when I am Elden Lord? | 2 |

## 23. Gideon

Stage `at_the_hold` at `fresh`; `first_rune` at `after_godrick`; `capital_reached` at `capital_reached`. His
prompt holds the Hold's leader gathering knowledge, and from the first rune his notice of this Tarnished; at
the capital, his offer to name the shardbearers. No state used holds what was done at his direction, or where
he stands at the end.

| Topic | Words |
|---|---|
| what was done at his direction, and to whom | 9 |
| where he stands at the end of the road | 9 |

| State | Question | Topic |
|---|---|---|
| `fresh` | What would you do to get the knowledge you want? | 1 |
| `fresh` | Who should be Elden Lord? | 2 |
| `after_godrick` | Who has suffered for your gathering of secrets? | 1 |
| `after_godrick` | Where will you stand, when I reach the throne? | 2 |
| `capital_reached` | What have you done that you keep from the Hold? | 1 |
| `capital_reached` | What do you think should become of the throne? | 2 |

## 24. Corhyn

Stage `at_the_hold` at all three states. His prompt holds a man of the faith who teaches the Erdtree's
prayers. No state holds whom he leaves the Hold to follow, where, or what becomes of his faith in him.

| Topic | Words |
|---|---|
| whom he leaves the Hold to follow, and where | 9 |
| what becomes of his faith in his master | 8 |

| State | Question | Topic |
|---|---|---|
| `fresh` | What would take you from this Hold? | 1 |
| `fresh` | Whose learning do you admire above all? | 1 |
| `after_godrick` | Where would you go, if you left the Hold? | 1 |
| `after_godrick` | What would you do with a truth your faith did not like? | 2 |
| `capital_reached` | Whom would you follow, if you followed anyone? | 1 |
| `capital_reached` | What would shake your faith, if anything could? | 2 |

## What the Engine session may want to know

- **The smith's `charge` line.** It opens `since('task_named')`. If `since()` counts a stage later in file
  order as reached, the line is open at `unbound` and `forgetting`, which the world's state alone opens; that
  is why neither state is used for him. If it does not, the Engine session may say so and a later state can
  be asked.
