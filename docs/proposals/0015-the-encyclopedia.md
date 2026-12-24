# Proposal 0015: The encyclopedia: one lore database, for the player and for the model

**Status: approved by the owner on 2026-12-23 ("Build the Encyclopedia"); proposed the same day by the knowledge
session. The records are written and checked (§3). The page and the look-up are to be built (§8).**
A bare §n is a section of this proposal; PAGES is docs/design/pages.md. Where this text and the designs differ, the
designs hold.

## 1. What the owner asked for and decided

All of 2026-12-23, in the owner's words:

- "can you tie up with Engine and Grace and develop an Encyclopedia where all these lore related data is available to
  check for the player in EldenNet UI?"
- "I thought since we are doing all this research anyway, might as well make a database out of it inside EldenNet. this
  is something the player or the LLM can also access if needed. Make sure all the entries are properly labelled, tagged
  and cross referenced."
- Asked what a player may see, and when, the owner took "Opens as you play, plus a switch": "I like A option, but how
  exactly can EldenNet determine what entires/data is avalibale (discovered/unlocked)?", with flowers and ingredients
  as the example.
- And then: "there's a lot of things that will need comprehensive logic when its supposed to unlock and if its worth
  chasing just for this. perhaps we should just lock important story/spoiler related entries only."

So: **everything is open from the start, save what gives the story away**, and a switch opens that too.

## 2. What there is today

- The knowledge library holds 187 entries in our own words: places, people, peoples, beasts, powers, customs, things
  and history. With the versions a line may have, that is 459 texts.
- Characters read it already. For each reply the pick (proposal 0010) puts up to ten lines before the model, and only
  lines that this character holds.
- The player never sees it. PAGES §4.8 (SP1) keeps knowledge text off every page.
- It was no database yet. No entry had a title, 46 of 187 named their subjects, 184 of 202 links ran one way, and 32
  entries were linked to nothing.

## 3. The database

One **record** for each subject, laid over the library. The library's texts stay where they are and stay the one
source: a line corrected there is corrected everywhere.

| Field | What it holds |
|---|---|
| `id`, `kind` | One of nine kinds: place, person, people, beast, power, custom, thing, event, material |
| `title` | The name the player sees and searches |
| `themes` | One to three of 17 fixed words, such as war, faith, death, sorcery, trade, travel |
| `regions` | The regions it belongs to, where it has one |
| `entries` | The library entries it is made of. A person with three entries is one record |
| `profile` | A persona or character file whose public summary stands first, with a spoiler level and conditions of its own |
| `see` | Its cross-references, always both ways |
| `opens` | From the start, in part, or shut until the story gets there (§4) |

**The labels are written**: `content/eldenring/encyclopedia/` holds 315 records and 635 links, in
one file for each kind. `tools/encyclopedia/check.py` checks that every entry is in exactly one record, that every
title and id is used once, that every theme and region is known, that every link runs both ways, that no record is
without one, and that `opens` says what the library's own conditions say. What is written for the reader alone is a
`note` of the record, with an id, a text, a spoiler level and conditions, in the grammar of a library part.

## 4. What is locked, and what opens it

A text is locked when it is of spoiler level 2 or 3, or when it hangs on an event of the story. All else is open.

| | Texts | Records |
|---|---|---|
| Open from the start | 576 | 251 wholly, 44 with some lines still to come |
| Locked | 103 | 20 wholly |

Counted on 2026-12-23 with batches B42 (§6.1), B43, B44 (§7), B46 to B50 in, over the library's 228 entries, 72 notes
and 93 profiles. B46 is the owner's word of that day that the land's people know its past however new the player is:
what is past, or how the world is, is no longer locked for anyone who would know it (sheet B46).

- **22 of the 103 open by place.** The journey already keeps which of the 21 regions the Tarnished has stood in. For
  the page, having been there is enough: the Great Runes that the characters' condition also asks for are left out.
- **81 open by a story sign**, one of 34, such as the fall of a lord or the start of the festival. They are the same
  signs the characters' knowledge waits for, so nothing is chased for the encyclopedia alone. A sign counts as soon as
  research gives its number, proved in play or not (O209). 21 of the 34 have one today, which opens 60 of the 81 texts.
  The other 21 wait for a number, and stay shut until then, unless the switch is on.
- **Where a line waits for an event or for Great Runes,** whichever comes first, the page waits for the event. No
  line has that shape today.
- **What has once opened stays open** for that journey (K468): a note or a profile whose condition held is kept,
  even when the game puts its sign out again. An older save takes it back. A line of the library still goes when its
  time is over. So an account of a stage that passes hangs on the stage's own sign, and is told in the past tense.
- **It is tied to the playthrough.** What is open is worked out for the journey shown and saved with it, so an
  earlier journey, or a saved character with the game closed, reads as it stood. An older save takes it back too.
- **Flowers, ingredients, creatures and the like need no trigger**, since they are open. So EldenNet needs no reader for
  the inventory, which it does not read today, and no table of creatures for this.
- **The switch, "Show the whole book",** is off at first and asks once, saying that it holds the whole story. It touches
  this page alone.
- **Where a line has versions**, the page shows the one that is true now, as the characters' pick does. With the switch
  on, every line that is still to come stands under a heading of its own, "Later in the story", and never as true today.
- **A link can tell a secret too.** It shows only when the line it comes from is open and the record it leads to is
  open. What is shut leaves no trace: no grey row, no count, no "not yet" (SP5).
- *As built (2026-12-23, engine 2f650c6d, WHY§1627):* a record's own account (a note, a person's profile) stays open for
  the journey once it was, even where the game takes its sign back, so it is written in the past tense; a line of the
  library goes with its time. The switch asks each time it is turned on, and not once for good. An account has room for
  700 characters, about 120 words, since only the page reads it. It may name whoever a record is titled by: anyone with
  something open from the start, and the others in a locked note alone (KN8, whose finding says which word it stopped
  at).

## 5. For the player: the page

- **A list** with the nine kinds as groups, a search over titles, and a filter by theme and by region. The page format
  already has a list with a search and a chosen text beside it, with links (Docs; GraceUI D250, D251).
- **A record** shows its title, its open lines as one short text, its themes, and See also. A person whom the player can
  find under Characters links there.
- **The search** looks at titles and at the text of open lines, and never at the search words of shut ones (SP9).
- **Hearsay reads as hearsay.** What the library holds only as rumour or belief is marked, as "it is said". That is 61
  texts, told by their audience alone, so it needs no field. What only
  the learned or some other few would know says so.
- **Never shown:** lines written to a character about themselves, conditions, ids, and any claim that a character "told
  you this". The engine knows what a speaker had in mind and not what was said aloud.
- **It only reads.** Opening it asks no model and changes nothing a character knows. It works for a saved character with
  the game closed.
- **Its place** is a row of its own in the rail, "Encyclopedia", after History (Grace's ruling, 2026-12-23): it is a
  book the player opens on purpose, not something that happened.
- **Its layout** (the same ruling): the list at the left, with headings by kind, its search and two filters, theme and
  region. At the right the record: its title, its open lines as paragraphs, "Later in the story" when the switch is on,
  its themes and regions in one quiet line, and See also at the end. On a phone the list comes first.

## 6. For the model: looking things up

- **The rule doesn't change (O86).** A character looks things up only among the lines it holds itself. One who could
  read the whole book would tell the whole story.
- **What is new is the look-up**, built as part of the pick. When the player's newest line names a record by its title,
  the lines of that record weigh as much as a line whose search word was named, and the lines of its cross-references as
  much as a related line. It costs no model call and no waiting, and the ten lines and the 1,000 tokens stay the limit.
- **When the character holds nothing on it,** the prompt can say so: "You have heard nothing of ...". Today it says
  only that a question past what one knows is met in one's own way, which leaves a model room to make something up.
  This is a change to a prompt, so it is measured first.
  *As built (2026-12-23, WHY§1628):* the templates can read both lists (`asked.unknown`, `asked.ahead`), and no shipped
  one does until they are measured. A subject on which the character holds nothing today and would later is in both.
  *Later (2026-12-24, WHY§1712):* the first was dropped (O241). The second is measured (V18) and ships, last in block 7:
  "You know nothing of this yourself: <title>." A title that any line the character may give names, or its own road, is
  not in it.
- **Later, a question put to the book itself.** The player asks in free words, and a model answers from the open records
  alone and names them. It costs a model call, so it is a decision of its own.

### 6.1 The tag on what is still locked

The owner, 2026-12-23: "that's a great idea that EldenNet can look up entries by matching text, and then inject into
prompt. this way not only the NPCs will get the knowledge they need but also get a spolier tag with it that the player
hasn't unlocked this part of the story yet."

And, asked whether the secret should go with the tag: "I was wondering if more than one version we should supply for
story related entries. one that is original, and one that removes spoilers and only ships general knowledge without
spoilers so the LLM isn't given a chance to spoil".

**So the secret never goes in (O86 stands).** What the prompt holds on a subject whose story lies ahead is:

1. **The spoiler-free version.** Proposal 0006 has versions already, from the owner's own words there: a part has more
   than one, and the last whose conditions hold is the one given. The first says only what is generally known.
2. **The tag**, when the character would hold more once the story got there: a plain fact, as O36 asks, that part of
   this matter lies ahead of the traveller. The character can then hold something back knowingly, where today it can
   only seem ignorant. The tag is measured against the prompt without it before it ships.

**Later (B46, 2026-12-23).** The owner, the same day: "it may come of rather weird of NPCs keep holding back every
time." With the land's past open, few lines are left for the tag to speak of. It is measured for this too: a tag
that makes characters coy does not ship (V18).

**Decided (2026-12-23): no tag.** Asked whether to drop it, the owner answered: "Drop the tag". Counted again (V18),
it would nearly always have pointed at something that hadn't happened yet, and a hint at what a character can't tell
invites a model to invent (O237). Point 1 stands: the spoiler-free versions do the work. The line for a subject the
character knows nothing of is measured alone, and what is locked in the player's own book stays as it is.

**How far the versions reach.** Of the 128 texts locked on the morning of 2026-12-23, 13 were the later version of a
line that has an open one, 72 stood beside open lines on the same subject, and 43, on 28 subjects, had nothing open.
Batch B42 gave 22 of the 28 a general line. Six have none, since there the subject itself is the secret. On those the
character is given nothing, and the tag alone where it applies.

## 7. What goes in, and in what order

1. **The library as it stood**: 182 records. Done.
2. **What is written but lies elsewhere**: the characters' public profiles and the great foes (B44, done: 84 records).
   Every region of the base game has a record of its own, Limgrave since B44 too. Done.
3. **What the research holds and no line tells yet**, written for the reader in our own words: ingredients first,
   since nothing there is locked (B43, done: 33 records), then the longer accounts of the story (B47, done: 16, of
   which ten are locked).

A text written for the reader alone gets a field of its own. What the characters are given is never changed for the
page's sake. An item's name comes from the player's own game at run time, and never from our files. Its record holds a
title of our own. A note in it can carry `item = { list = "goods", id = N }` once the number is proved, and the page
then heads the note with the game's own name.

## 8. Who builds what

| Session | Part |
|---|---|
| Lore | The records, titles, themes, links and texts, and what is locked. This proposal. |
| Engine | The record's fields and their lint, the page's data and its tests, the look-up (§6), the page in EldenNet's space, and the amendments below. |
| Grace | The layout in both views, and what the page format lacked: headings in the list, a filter on a field that holds a list, and a link to a row of another page, such as a person under Characters. |

**Rules to amend, with the owner's approval of this proposal:** PAGES §4.8 SP1, where the encyclopedia becomes the
named exception to "no knowledge text", and the player's page on spoilers, which says today that there is no spoiler
setting.
SP3, SP5, SP6 (as O209 has it) and SP9 stay as they are.

## 9. How it is tested

- For each of the twelve journeys the tests hold, the open records and lines are written out and compared with a kept
  list, so that any change of what opens is seen.
- With the switch off, no locked line, title or link is in the data the page receives. The test reads the data and not
  the page, so that nothing locked is merely hidden.
- The labels' checks of §3 run with every build.
- The look-up is measured on questions the pick misses today, with the present prompt as the control.
