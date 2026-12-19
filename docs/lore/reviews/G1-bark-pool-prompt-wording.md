# G1: the bark pool prompt's wording

2026-12-19. The Engine session built the bark pool job's prompt at 1c861b28 (`prompts/pool/01_frame.j2` and
`02_task.j2`, from NPC §9.5 and §7.5) and asked for a look at its wording (K257). The prompt is the Engine
session's; these are notes for it to take or leave, and none is needed before the job itself is built.

**What holds.** The prompt gives nothing of the player's state, which is right: the pools are shared by every
journey, so a line may rest only on the card. The card's `never` list is not rendered (O36). The frame's rules are
rules of style, and each matches a step of the validation.

## Findings, in order of weight

**1. The status is given by its key, not in our words.** The task renders `detail`, the part of the key after the
colon, as it stands: "struck by deathblight". NPC §7.5 has our own nouns for this (frostbite, poison, rot, a bad
bleed, madness, sleep, a deathly blight) and a sentence of its own for a foe who drops dead of the last. A raw key
reads badly where it is not a noun, and where it is the game's own compound it invites that term into the lines.
*Proposed:* a map from key to §7.5's noun, in the template or beside the key, and §7.5's own sentence for the
foe's death. One thing for the validator: the frost words sit in the weather list of `context_words.toml`, so a
frostbite line in a key without weather would be refused unless that status is exempt.

**2. "That foe" is called Tarnished where the moment names no foe, or another.** The sentence that allows the
word in one line of four is added whenever the opponent is the Tarnished. Three moments name no foe at all
(`status_self`, `status_warn`, `status_plea`), so "that foe" points at nothing. At `foe_fell` it points at the
wrong one: the one who fell is never the Tarnished (that moment is `player_fell`), yet "that foe" reads as the
fallen. *Proposed,* for every moment: "The foe in this fight is the Tarnished. At most one line in four uses that
word for them; the rest name no one." And at `foe_fell` with that opponent: "a foe of the speaker's side, one who
fought beside the Tarnished, has just fallen; the Tarnished still stands."

**3. An answer does not know what it answers.** §7.5 gives an `answer:{t}` key the answered key's last six lines
as its moment. The task says only that a comrade has shouted something, so every answer key would draw the same
kind of line. If the lines wait for the store, the answered moment in words would serve until then: "a comrade
nearby has just shouted as [the moment of t], and the speaker answers it."

**4. "Has never seen anyone before this moment" fights the moments with comrades.** Six moments have a comrade in
them (`idle`, `greet_npc`, `answer`, `ally_fell`, `status_warn`, `status_plea`); a speaker who has never seen
anyone cannot know one. The rule behind it is §4.4's second: nothing implies an earlier meeting with a foe.
*Proposed:* "The speaker meets every foe for the first time: no line speaks of an earlier meeting, an earlier
fight or a return."

**5. The pronoun rule leaves out half of its lint.** §4.4's first rule also refuses gendered nouns (man, woman,
lad, lass, sir, madam), and a shouted line reaches for those sooner than for a pronoun. A positive wording covers
both: "Every line fits a speaker of any sex, and speaks of anyone else as they or them, or by a word such as
comrade, foe or stranger."

**6. With an hour and a sky given, every line will use them.** Nothing says how many lines should, and a model
told the rain is falling writes sixteen lines of rain. The validation asks only that such a word match the key.
*Proposed,* after the sky's line: "About half the lines may touch on the hour or the sky; the rest speak of the
moment alone." How many is the Engine session's to set.

## Not read

The registers' presets and the cards' own fields were not read for this sheet. The findings were checked against
the two templates, NPC §4.4, §7.5 and §9.5 and the key's code; they were not read by the second reader, since
the sheet drafts no line that ships.

## Later (2026-12-19): as built

The Engine session built all six notes into the pool job at 840e5396 (K262, K263) and sent four rendered prompts
of one shipped card: a combat key, a status key, an answer key and an idle key with an hour and a sky. Read
against the notes, they hold: the status in §7.5's words, the foe's sentence in each moment with that opponent,
the two sentences of the frame as proposed, and the share of lines for the hour and the sky.

**An answer key's moment.** Until the answered key's lines serve, the moment gives the answered trigger in a
phrase: "a comrade nearby has just shouted, as [phrase], and the speaker answers it." The Engine session's
phrases stand, with its own mend of one (a comrade cut down becomes "one of their own was cut down", so that
"comrade" is not said twice) and one change from this reading: an answer to a mutter at a post is not an answer
to a shout. For that key the whole moment reads: "a comrade nearby has just muttered something at their post,
and the speaker answers it."
