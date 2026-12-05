# Proposal 0009: Knowledge built from what a character is, and picked by the moment

**Status: proposed 2026-12-05 by the knowledge session; revised the same day after the owner's answers (§7): O199
decided; O200 and O201 answered with a wider direction, which §2.3, §2.5 and §2.6 now hold. One question is open
(§6).**
It answers the owner's direction of 2026-12-05: "We already have a profile for every named NPCs that make them
unique, what knowledge they have is something that should be constructed by script via their faction, history,
quests (their involvements) by a smart system. So Blaidd would be added knowledge to know what the shattering is and
who was involved, who Ranni is and what she done and her story to that point, his oath, etc." A bare §n is a section
of this proposal; 0006 and 0008 are the earlier proposals, MEM and NPC the design documents, SN04 the research note
on SkyrimNet's memory and knowledge. Where this text and the designs differ, the designs hold.

## 1. The need

Since proposal 0006 the lore is one library in our own words, and a character knows a line of it only where its own
knowledge file **links** that line (O179). Twenty-five characters have such files, and each link was chosen by hand.

That does not reach the roster. v1.0 ships a profile for every named NPC and every named boss (O43), and the library
grows with every region. Chosen by hand, each new library line would have to be offered to every character who
might know it, and each new character would have to be walked through the whole library. The hand-made files also
drift: two soldiers of the same castle hold different halves of what any soldier there would know, only because they
were written on different days.

The design already works out **who knows of a world affair** by rule, not by list: MEM §12.5's `known()` gives each
persona the affairs it knows by a path (its own, a tie, the sky, nearness, word of the road). This proposal does the
same for the library, and then chooses from the result what the moment calls for.

## 2. What is proposed

Two halves. **The set:** everything a character knows is built at load from what its profile says it is and from
whom each entry says it is known to. **The pick:** each turn, up to ten lines of that set (a setting) go into the
prompt, chosen by what is being talked of and by the situation.

### 2.1 What a character is: `[belongs]`

Part of the character's profile. The persona's own `tags` (race and faction, as a stranger sees them, O193) and
`awareness.home` are read as they stand and are not repeated.

```toml
[belongs]
been  = ["liurnia"]                    # regions known at first hand, beyond the home region
kinds = ["warrior", "hunter", "wild"]  # callings and standing, from a closed list in types.toml

[[belongs.also]]                       # a membership that opens with the playthrough
faction = "carian"
when    = ["stage('sworn')"]

[[belongs.tie]]                        # an involvement: a bond to a figure or a house, a part in a quest's affair
to   = "figures.carian.ranni"
as   = "sworn"
when = ["stage('sworn')"]
```

A hidden loyalty stays out of the persona's tags for good, as O193 has it; it is an `also` or a `tie` with the
criterion of the stage at which it opens (tracks rule 6), so what it brings arrives with that stage and not before.

### 2.2 Whom a line is known to: `audience`

Each library entry names its audience; a part may name a narrower one.

```toml
[[entry]]
id       = "lore.customs.war.hosts_at_war"
audience = ["kind:warrior", "faction:castle_garrison"]
```

| Selector | Who takes the entry | As |
| --- | --- | --- |
| `all` | everyone | the entry's own certainty |
| `heard` | everyone | rumour |
| (a `places.<key>` entry, with no word needed) | home or `been` is `<key>`; a neighbouring home | the entry's own; rumour |
| `kind:<word>`, `race:<word>`, `faction:<word>` | a character of that kind, people or faction | the entry's own |
| `tie:<subject>` (and `tie:<subject>/<as>`) | a character with that involvement (in that part) | the entry's own |
| `far` (a kind) | one who trades or wanders widely takes every level-0 line it has by no other path | rumour |

Neighbouring regions join `regions.toml` as one more column.

### 2.3 The deriver: one mechanism, no remainder

At load, for each character and each library unit, the deriver takes every path by which the character meets the
unit's audience, keeps the best (fact over rumour over belief; then tie, faction, people, home, been, kind, near,
all, heard, far), and gives the character the unit with that certainty. Each unit still sits behind its own
criteria, under the same lints and the same golden per character.

The owner's answer to O200 is that the logic builds **the whole** of a character's knowledge: "what rules don't
give" shouldn't be a thing. So there is no hand link, no exception list and no refusal list beside the rules:

- **What only one character knows is an entry too.** His oath, her errand, a people seen from inside: each is an
  entry of the library about that bond, affair or people, and it reaches the character through the involvement its
  profile declares. An entry may carry, beside its text as others know it, an `inside` text for those it is about,
  in the second person; where an entry has none, those it is about do not take it (it is written from outside).
- **A wrong result is corrected in the rule.** If a character holds a line it should not, or lacks one it should
  have, the entry's audience, the profile's `[belongs]` or a closed word is changed, and the golden shows every
  character the change moves.
- **The texts are still written.** The logic assembles; it does not compose. Every line stays in our own words,
  reviewed once, in the library.

`eldennet-engine explain --npc <id> [--unit <ref>]` prints why a character holds a line (its path), or why not.

### 2.4 The owner's example

| The owner's words | Where it comes from |
| --- | --- |
| "what the shattering is and who was involved" | `history.shattering.*`, audience `all`: every character has it |
| "who Ranni is and what she done" | `figures.carian.*`, audience `faction:carian` and `tie:` to her: his at `sworn` |
| "her story to that point" | the entry's versions, each behind the stage of her road it tells (0006 §4) |
| "his oath" | an entry about that bond, audience `tie:` to her as `sworn`, with its `inside` text for him |

### 2.5 References: what each entry is about

So that a line can be chosen reliably, every entry names what it is **about**: a closed list of subject keys,
each checked at load.

```toml
about = ["figures.carian.ranni", "npc:blaidd", "region:liurnia", "q:ranni"]
```

A subject key is a library entry (a figure, a people, a power, a place, a thing), a character (`npc:`), a region
(`region:`), a boss (`boss:`), a quest's road or step (`q:`) or a world stage (`w:`). An unknown key is a load
error. The words by which a subject is spoken of stay where they are (the lexicon and `aliases.toml`); they now
lead to a subject key and not only to a loose topic word. References also tie entries to one another: an entry
about a figure and an entry about her house share a key.

### 2.6 The pick: up to ten lines, by the talk and by the situation

Today MEM §5.4 shows at most four standing lines and three chosen by topic words in the last lines of the talk.
The owner asks for a picker in the manner of SkyrimNet's: the full set kept for each character, and the most
relevant lines taken on the fly. Most of its parts exist here under other names (SN04 §9):

| SkyrimNet | Here |
| --- | --- |
| a condition evaluated for each NPC | `audience` (§2.2) and the entry's criteria |
| always-inject | mode `always` |
| importance | `priority` |
| a knowledge key, the most specific entry winning | versions, and `inside` over the text from outside |
| relevance to the talk, by embeddings | topic words in the last lines (MEM §5.4) |
| the result count (five) | block 7's caps |

What is added:

1. **The situation as keys.** Each turn's context becomes a set of subject keys: the talk (through the lexicon and
   aliases, as today), the region and site the two stand in, the event that prompted the line (who fell, what was
   fought, what was given), who is near, and the speaker's active stage.
2. **Scoring by overlap.** A unit scores by the keys it shares with the context: most for the newest line of the
   talk and for the prompting event, less for earlier lines, the place, those near and the speaker's own road; a
   little for a unit whose entry shares a reference with a unit that scored well (so that her house comes with her
   name), and for a line shown last turn (a follow-up). `priority` breaks ties; a character's `inside` line goes
   before a line from outside.
3. **Up to ten lines** (`knowledge lines a turn`, default 10, a setting), standing lines within the ten.

It stays deterministic: the same content, state and context give the same lines on every PC, with no model to ship,
and a golden pins it.

## 3. The rules that keep it safe

1. **Neither half opens anything.** The deriver decides *which* units a character has; the pick chooses among
   those that are open. Whether a unit is open is still decided by its own criteria at the player's state, level
   by level (0006 §4). A unit of spoiler 2 or more still needs verified flags (O173), so the deeper lines (who did
   what) can be written now and stay shut until S6 verifies their flags. A word of the Tarnished's or an event
   never opens a unit.
2. **An involvement with a criterion is read as a criterion.** A unit taken through an `also` or a `tie` with a
   `when` opens only while that `when` holds, in Unlock mode, as a personal segment's does.
3. **No model.** Deriver and picker are rules over content. Nothing is inferred from a profile's prose.
4. **Closed words.** Kinds, races, factions and subject keys are checked lists; a word outside them is a load
   error.
5. **Seen in review.** Each character's golden lists every unit it holds at each fixture state, so a changed rule,
   audience or profile shows as a diff of exactly the characters it moves. A second golden pins the pick for a set
   of fixture talks and situations.
6. **Plugins.** A content plugin's character (O65) gets the shipped library by its `[belongs]`, and a plugin's
   entries reach shipped characters only by the same audiences; game facts and the spoiler machinery stay
   EldenNet's.

## 4. What the measurement says

A prototype outside the repository, on today's library (100 entries, 219 units) and the fifteen characters whose
files then linked lore, with one audience line per entry and about eight membership words per character:

| | Hand-made | Derived |
| --- | --- | --- |
| Links, all characters | 519 | 1,270 |
| Hand links the rules reproduce | | 97% (502) |
| Same certainty, of those | | 81% |
| Units a character, typical | 18 to 47 | 54 to 106 |
| The travelling merchant | 127 | 215 |

**In tokens.** A library line is 94 characters on average, about 23 tokens.

| | Lines | Tokens, about |
| --- | --- | --- |
| A turn's pick today (four standing, three by topic) | 7 | 165 |
| A turn's pick as proposed | 10 | 235 |
| A typical character's whole set, held by the engine, never in a prompt | 54 to 106 | 1,300 to 2,500 |
| The merchant's whole set, likewise | 215 | 5,000 |

The set's size costs no prompt: only the pick is sent. So the cap of 128 linked units (O192), which guards
nothing in the engine's structure, gives way to the count that matters, the lines a turn shows; a lint reports how
many units are open at once at each fixture state.

## 5. What it costs, and what it leaves alone

- **The knowledge model (the knowledge session, on `feat/lore`):** `[belongs]`, `audience`, `about` and `inside`,
  the neighbour column, the deriver in `Knowledge::build`, the scoring, lints, both goldens, `explain`, and tests.
- **The engine (the Engine session):** the turn's situation handed to the selection (region and site, the
  prompting event's subjects, those near); MEM §5.4 and §5.5 amended; the setting; block 7's budget checked
  against ten lines.
- **Content:** an audience and references on each of the hundred entries; a `[belongs]` on each of the twenty-five
  profiles; the few lines characters hold of their own (Boc's craft and kin, a people from inside) moved into
  entries; the hand links removed, checked by the golden: no character may lose a line it holds today unless the
  review says why.
- **Left alone:** the library's texts, criteria, spoiler levels and reviews; `news` and memory criteria (0008);
  MEM §12.5's world affairs, which already derive; cards, which hold no lore in v1.

## 6. Questions for the owner

### (to be numbered) The pick: by keys and rules, or by embeddings as SkyrimNet does

- *Keys and rules (recommended):* every entry's references and the situation's keys are matched by rule. The same
  lines on every PC, nothing to download, checkable by a golden, and a match can be explained. It needs the
  references to be kept well, which the load checks enforce.
- *Embeddings:* a small model scores each line against the talk. It finds a line whose words differ from the
  question's, but it must ship or be downloaded, differs between machines and versions, cannot be pinned by a
  golden, and knows nothing of the situation unless that is turned into text. It can be added later as an option
  beside the rules.

## 7. Decided, and answered (2026-12-05)

- **O199, where the derivation runs:** decided, "In the engine, at load (Recommended)".
- **O200, what becomes of the hand-made links.** Asked as: keep only what the rules do not give (recommended), or
  keep them all beside the derived ones. The owner chose neither: "the logic should be able to build the whole
  knowledge of each important NPC by itself, "what rules don't give" shouldn't be a thing, that's an issue." §2.3
  holds it.
- **O201, the cap of 128 linked units.** Asked as: 128 by hand and 512 derived (recommended), or 128 for
  everything. The owner chose neither: "that sounds like a lot, how many token would that be? should we also
  introduce an automatic context driven knowledge prompt injector with schema and decorator logic (what SN does)?
  We could have a full knowledge set built for every important NPCs, which will be part of their profile and then
  EldenNet would pick up to 10 (default) that are most relevant to the ongoing subject and the situation/event.
  For that, we need very sophisticated knowledge system with references for each entry in the system so that
  EldenNet can pick them on the fly reliably. Let Engine know about this." §2.5, §2.6 and §4 hold it.
