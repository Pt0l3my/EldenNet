# en-core's dialogue prompt (part A)

`DialoguePrompt` (`include/en/core/dialogue_prompt.hpp`) renders NPC §7.3's dialogue prompt from a `DialogueContext`
on en-prompt, over the content pack's `prompts/` held in memory. The content loader (part B) reads the files and hands
them over by name from the pack's root:

```cpp
std::map<std::string, std::string> templates = /* "prompts/dialogue/01_world_frame.md" -> its text, ... */;
auto prompt = en::core::DialoguePrompt::load(templates);  // every block's part, the five registers, a clean lint
auto rendered = (*prompt)->render(context);                // or a PromptError: then nothing is sent (NPC §7.1)
```

## The record

`DialogueContext::record` is the persona's record as JSON, in NPC §3.1's field names, with its active stage resolved
(inherited fields filled in) as one object under `"stage"`; `"stages"`, if present, is not read. Absent fields are
unset. The fields read, each type-checked (a wrong type refuses the render, naming the field, never its value):

| Field | Into |
|---|---|
| `register` (default `formal`), `pronouns` (default `they`), `reply_words_max` (default 40, clamped to 10–60) | `register`, `pronoun`, `possessive`, `words_max` |
| `title` (optional: a title kept apart from the name, O196; block 2 says so only when it is set) | `persona.title` |
| `public.role`, `public.summary`, `public.appearance`, `public.what_they_are` (O193: block 2's "What you are") | `persona.role`, `.summary`, `.appearance`, `.what_they_are` |
| `private.personality`, `.honesty`, `.claims`, `.seeks` (list), `.ties` (list), `.allegiance` (O193: block 3's "Whom you serve"), `.ground` (a character's `home`, NPC §4.5: "Your ground") | `persona.…` |
| `young` (true for a child, or one who speaks as one: block 3 keeps courting out of its talk) | `persona.young` |
| `voice.style` (in place of the register's text), `.examples` (list: lines of ours that show how they sound), `.cadence`, `.diction`, `.deflection` | `persona.…` |
| `voice.openers` (list), `voice.tics` (`[{text, max_per_conversation}]`, or texts) | `persona.openers`, `persona.tics` (the texts), which no shipped template shows; `lent_opener`, `lent_saying`: the one that block 11 lends on this turn, else null |
| `instructions`, `address_forms` (list: the first, then the others) | `persona.instructions`, `persona.address`, `persona.address_also` |
| `stage.identity` | `persona.identity` |
| `stage.road`, `stage.where`, `stage.mood`, `stage.gist` | `stage.road`, `.where`, `.mood`, `.gist`, `.left`, `.visiting` |

Phrases (`title`, `public.role`, `public.what_they_are`, `private.honesty`, `private.allegiance`, `stage.where`,
`stage.mood`) lose a final full stop, since the templates end their clauses.

`stage.left` is no field of the record: it is true, and `stage.where` null, where the persona is met away from its
stage's place while a later stage that has it here can't be read yet (O219, O236). Block 5b then tells the road as what
it was until lately, and block 7 names no place. `stage.visiting` is none either: the whole sentence of one who visits
the Tarnished with no body (`[presence.visits]`'s `where`; O245), with `stage.where` null beside it; null otherwise.

## The template data

Every name is always present (null, `""` or `[]` when unset), so the templates' names are fixed and the load's lint
checks them: `name` (as the game shows it), `name_alone` (block 2's: `name` less a trailing `persona.title` after a
space or comma, compared without regard to case; whole when it is only the title or has no title; O196),
`persona.identity_names` (the record's `identity` starts with "You are ", so block 2 puts no name before it; O254), `pronoun`, `possessive`, `register`, `words_max`, `persona.*` and
`stage.*` (above); `persona.self` (block 3's later truths: the open `self` units of the NPC's knowledge file, in the
file's order; proposal 0006 §5); `standing.tied` and `standing.land`, each `{known, heard, believed}` (block 5b's
lines); `kb.know`, `kb.heard` and `kb.believe` (block 7's knowledge lines by certainty: what is always shown first, then the
talk's, the best last; MEM §5.4, §5.5; the selection is knowledge.hpp's `knowledge_lines`, which gives the best first)
and `kb.groups` (the same three as `[{held, lines}]`, `held` one of "know", "heard" and "believe", those that hold
something, the group with the talk's best line last; the template prints this);
`asked.unknown` (at most two titles: what the newest line names that no line of the character's names; proposal 0015 §6;
block 7's last line); `earlier`
and `history`, each `[{tarnished, text}]`; `scene` (`place`, `time_word`, `weather_word`, `nearby` (at most four),
`tarnished`, `before` (how they looked at the last meeting, where that was otherwise), `just_now` (at most three), `you_now`: the words after "You, now:"); `recap` (the newest three); `pleasantry` (the newest line only greets, thanks or takes leave: no Recall ask); `asked_deed` (`go`, `heal`, `hold` or `lend`: the newest line that asks the persona for a deed no talk can do, asked_deed.hpp; empty: none, or a deed in the record's `does`); `answered` (`once` or `often`: the persona has answered the newest line before, in these words, said_again.hpp; empty: not) and `repeated` (the reply before this one said again what they had said); `their_turn` (true: the reply before this one offered or asked something, and the newest line is about something else, so this reply is the Tarnished's; their_turn.hpp, block 11's sentence); `passage` (the game's own next lines, to be told on this turn; empty: none);
`spent_tics` (one tic at most, the newest whose count in the context's tally has reached its `max_per_conversation`:
the tally's `spent`, else the last such in the file's order; WHY§388); `reminder` (`""`,
`"banned"`, `"promise"` or `"safety"`); the empty seams `actions_block` and `actions_tail` (DESIGN §13); and
`unasked` (`motive`, `about`, `motive_line`, `to_whom`, `words`: an own line's task, unasked.hpp; empty strings and
0 for a reply); and `taken` (`words`, `again`, `after`, `answered`, `most`: a line of the game's own talk in the
person's own words, taken_task.hpp; likewise), and `question` (`list`, `asks`, `answers`, `said`, `most`: a question or
list of the game's that waits for the Tarnished, question_task.hpp; likewise).

No name carries the player's name: it appears in no prompt until told (DESIGN §8.8), and the told-name line of block 8
comes with memory (v0.3). The Tarnished's words go in through `quote()`.

## Blocks, caps and the trim

The templates are `prompts/dialogue/NN_*.j2|md`, one per block: `01` to `05`, `05b`, `06` to `11`; any other numbered
part refuses the load. Each block is rendered alone (a block that renders nothing is left out), and the blocks'
messages are put together in `kPromptOrder` and merged by role. The prompt opens with who the persona is, by name
(blocks 2, 3 and 4), then how people speak here (block 1), then 5 onwards (the owner, 2026-12-25). Two breakpoints are
kept: one after block 5, cache B after 5b (left out with 5b when it is empty). `report()` gives each block's estimate
against its cap and what the trim took; the trim and the budgets are dialogue_prompt.hpp's, whose cap table sums to
4,220 (`kBlockCapsSum`, the hard cap; 4,210 until O254, 3,490 under a hard cap of 3,500 until O204). Engine's ruling on
the two blocks whose fields could pass their caps (WHY§388):

- **Block 7** is trimmed to its 1,000 tokens (280 until O204) by the knowledge lines the talk chose, the last first (NPC §7.3, priority
  3); past the 3,520 target the same lines go after block 6's history and block 8's keepsakes and before the nearby
  others. Its since-line, cue and `always` lines are never trimmed. `RenderedPrompt::topics_trimmed` says how many
  went, so the conversation records as shown only what the prompt held.
- **Block 2** has 130 tokens (120 until the name opened every one, O254) and is never trimmed, though identity, role, summary and appearance at their schema
  caps come to about 300. The content's load checks it whole for each persona's every stage (`block_tokens`,
  speech_content.hpp): past its cap it is an error for shipped and test content, and a warning for the player's own
  files, which still render under the hard cap. The prompt goldens' fixtures are held to it too (`golden check`).
  Where `public.what_they_are` is set (O193), block 2 renders it in the summary's place: the two say much the same,
  and the stage's road and place say where and doing what; the summary stays for the pages (WHY§963).
- **Block 11** rose from 40 to 70 tokens and carries one tic note at most, the newest, beside the reminder: the ask
  (about 26), a note (about 20) and a reminder (about 12) fit. Since O181 it opens with the Recall ask (one line
  beginning "Recall:" before the reply), and its cap is 130; block 6's fell from 900 to 840, so the caps still summed to
  3,490. The ask is in few words since WHY§1870: the words above that answer this, or "nothing" (about 35 tokens, where
  the first wording took 56, and 13 tokens of reply before the first word, where it took 30).
  The sanitizer drops the Recall line before anything shows (NPC §8.2 step 1).
  A line that speaks of the player's own harm (`speaks_of_own_harm`, own_harm.hpp; WHY§1872) has a task of its own there,
  in place of all of these, and so has each line after it in that talk until one plainly turns to something else
  (`in_earnest`; Lore's V138); block 1 has a sentence on it for every other wording and language.

**An own line** (v0.4; NPC §7.8): a context with `unasked` set renders blocks 1 to 9 as a reply does, nothing for block
10, and `prompts/dialogue/11_unasked.j2` for block 11, against its own cap of 120 tokens. That part is optional at load
(a pack without it renders replies alone, and an own line's render refuses, naming the part); a second one refuses the
load. The content's load checks each persona's largest task block against the cap (lint W5, speech_content.hpp).

**A line of the game's own talk** (O267; proposal 0018 §4): a context with `taken` set does the same with
`prompts/dialogue/11_taken.j2`, optional too, against a cap of 520 tokens, for the game's words are in it. It goes
before `unasked`.

**A question of the game's that waits** (O286; proposal 0024 §9): a context with `question` set does the same with
`prompts/dialogue/11_question.j2`, optional too, against a cap of 780 tokens, for the question and its answers are in it.
It goes before both.

## Tests

`tests/prompt/test_renderer.cpp` (every build) on invented templates: the order, the merge and the marks, history,
block 11's notes, the data and its refusals, the knowledge lines by certainty and block 3's later truths, the trim
order (block 7's own cap and its place past the target) and OverCap, the load's checks, a render's failure and
byte stability. en-tools' `test_dialogue_prompt.cpp` and the prompt goldens (`tests/fixtures/prompt/`) on the shipped
templates.
