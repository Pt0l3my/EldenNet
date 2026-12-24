# Proposal 0009: Knowledge built from what a character is

**Status: proposed 2026-12-05 by the knowledge session; revised the same day after the owner's answers (§7): O199
decided; O200 and O201 answered with a wider direction, which §2.3 and proposal 0010 now hold. Built, and the
shipped content switched to it the same day: every shipped character's lore is derived (review sheet P6).
Since 2026-12-06 `[belongs]` has a third list, `heard`, for a country known only as told (O203, decided (a)).**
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

Everything a character knows is built at load from what its profile says it is and from whom each entry says it
is known to. Each turn then picks from that set (proposal 0010).

### 2.1 What a character is: `[belongs]`

Part of the character's profile. The persona's own `tags` (race and faction, as a stranger sees them, O193) and
`awareness.home` are read as they stand and are not repeated.

```toml
[belongs]
ground = ["limgrave"]                  # the regions it knows as its own; where absent, the persona's home
been   = ["liurnia"]                   # regions known at first hand, beyond its ground
heard  = ["caelid"]                    # regions known only as told (O203)
kinds  = ["folk", "warrior", "hunter"] # callings and standing, from a closed list (knowledge/audience.toml)

[[belongs.also]]                       # a membership that opens with the playthrough
faction = "carian"
when    = ["stage('sworn')"]

[[belongs.tie]]                        # an involvement: a bond to a figure or a house, a part in a quest's affair
to     = "lore.figures.carian.ranni"   # an entry, or one part of it (`lore.<...>#<part>`)
as     = "sworn"
when   = ["stage('sworn')"]
inside = true                          # it is in the thing itself: the account others give of it is never its own
```

- **`ground`** is apart from the persona's home because the home says whose news a character hears, and that is not
  always ground it knows: one met at a place by night knows no more of that country than the place.
- **`heard`** (O203, 2026-12-06) is a country the character knows only as it was told: one who is blind, one who
  lies sick and cannot walk, a prisoner, a child. It gives what `been` would give, never surer than rumour. It is
  none of the character's ground or `been`, so where the persona's home is that country the table gives `ground`
  too (`ground = []`), and the checks say so. It is not the audience word `heard` of §2.2, which is everyone.
- **`apart = true`** (2026-12-22; WHY§1474) is for one who stands outside the land's common talk, such as a spirit who
  knows one place and one promise: the audience `all` gives it nothing, and it holds what its ground, kinds and ties
  give.
- **`without = ["<ref>"]`** (2026-12-24, WHY§1716; ≤ 8): library lines the character is never given, whatever its
  paths, by entry or by part. For one who would know better than the line, or serves the one it hides, where the game
  doesn't say what they know: neither the line nor an answer is then in the prompt. `explain` names what it keeps away,
  and the checks warn of one that keeps nothing.
- **`kinds`** include `folk`: one who shares the land's common life and talk. The everyday world (its beasts, its
  roads' folk, its soldiery) and what folk say reach a character by that kind; one who lives apart from it (in the
  hold, or a stranger to the land) lacks the word and so lacks them, with no list of exceptions.
- **A tie gives the thing it is a tie to**, as fact, behind the tie's criteria.
- **`spoiler`** (2026-12-11, WHY§1166): a tie or an `also` may carry a level, 0 to 3, beside its `when` and never
  without it. The segment it derives takes it, so KN5 holds a tie to what its criteria read as it holds a segment of
  the knowledge file. A tie opened by since() or during() of the persona's own stage needs none (O207).
- **`inside`** is how a hidden loyalty stays hidden (tracks rule 6), and how a character is kept from repeating
  what others say of its own kind. Without it a character tied to a thing would still hold the road's rumour of
  that thing before the tie opens, which is false of one who is in it. With it, the thing reaches the character by
  the tie alone. A hidden loyalty stays out of the persona's tags for good, as O193 has it; its tie or its `also`
  carries the criterion of the stage at which it opens, so what it brings arrives with that stage and not before.
  Until a character's stage track exists the criterion is `false`.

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
| `kind:<word>`, `race:<word>`, `faction:<word>` | a character of that kind, people or faction | the entry's own |
| `home:<region>` | one whose ground it is, or who has been there | the entry's own |
| `tie:<entry>` (and `tie:<entry>/<as>`) | a character with that involvement (in that role) | the entry's own |

Any selector may end `~rumour` or `~belief`. Three rules need no word:

- **The place rule.** A `places.<key>` entry that names no audience is known as fact to those whose ground `<key>`
  is and to those who have been there, and as rumour to those who know that country only as told (`heard`, O203)
  and to those whose ground lies beside it. An audience of its own,
  the entry's or a part's, stands in the rule's stead, so it names its ground as well where it means it.
- **The tie rule.** A character with a tie to an entry holds that entry (§2.1).
- **`far`** (a kind): one who trades or wanders widely takes as rumour every level-0 line no other path gives.
  *Later (2026-12-23, WHY§1658):* save a line whose audience is only a faction's or a tie's (`faction:`, `tie:`), which
  its people keep among themselves. One that travels has an audience beside them, such as `kind:trader~rumour`.

Races and factions are the words of `identity/types.toml`'s `[tags]`, as a persona's tags are; kinds and the
regions' neighbours are in `knowledge/audience.toml`.

### 2.3 The deriver: one mechanism, no remainder

At load, for each character and each library unit, the deriver takes every path by which the character meets the
unit's audience, keeps the best that is always open (fact over rumour over belief; then tie, faction, people,
ground, been, kind, heard, near, all, far), and gives the character the unit with that certainty. A line for a
country's residents (`home:<key>`) reaches one who has only heard of that country as rumour at best. A path behind a
membership's or a tie's criteria gives the unit once more where it is surer, so a rumour of the road becomes a
fact when the bond that tells it opens; of two copies open at once the surer is the one a prompt can show. Each
unit still sits behind its own criteria, under the same lints and the same golden per character. A file's own
segments are bounded as before (48); the deriver adds at most three for each way in (75).

The owner's answer to O200 is that the logic builds **the whole** of a character's knowledge: "what rules don't
give" shouldn't be a thing. So there is no hand link, no exception list and no refusal list beside the rules:

- **What is shared from inside is an entry too.** An oath, an errand, a people seen from within: each is an entry
  of the library about that bond, affair or people, and it reaches every character it is about through the
  involvement its profile declares. A text of the library may carry, beside it as others know it, an `inside` for
  those who are in it, in the second person: one who holds the line by a tie from inside is given the `inside`
  where there is one, and the text as it stands where there is none. In the shipped content a tie to a hidden
  loyalty waits behind `false` until its stage track exists, so no shipped `inside` shows yet.
  *Since 2026-12-11* the first batch of tracks opens two hidden loyalties by their stages (WHY§1167).
- **A people's account as strangers tell it is not its own people's.** One of a people holds that people's entry
  by a tie from inside alone, kept back until the entry has `inside` texts. The first four peoples have theirs
  (review sheet I1), and the own lines that said the same are retired. The same holds for a line that tells of
  the character's own doing as others tell it.
- **A tie may name one part,** and then gives that part whatever audience the part has; a part's own audience
  says only which involvement in the whole entry it takes. So one line can be a character's to tell behind a
  criterion of its own (the trader's way round the castle, for a customer who has come back).
- **A derived line never stands.** Only a character's own text can be before it at every turn; what the library
  gives is picked turn by turn (proposal 0010).
- **What is one character's alone stays in its own file,** which now holds only that: its `self` lines, its news
  ties and the lines behind what it remembers of the Tarnished (0008, whose "own file only" rule stands). These
  are the entries about that character, reached by the plainest rule there is: they are its own. The file links
  nothing.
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

### 2.5 The pick

Choosing the lines a turn shows from this set, by the talk and by the situation, with references on every entry,
is proposal 0010.

## 3. The rules that keep it safe

1. **The deriver opens nothing.** It decides only *which* units a character has. Whether a unit is open is still
   decided by its own criteria at the player's state, level by level (0006 §4). A unit of spoiler 2 or more still
   needs verified flags (O173), so the deeper lines (who did what) can be written now and stay shut until S6 verifies
   their flags.
2. **An involvement with a criterion is read as a criterion.** A unit taken through an `also` or a `tie` with a
   `when` opens only while that `when` holds, in Unlock mode, as a personal segment's does.
3. **No model.** The deriver is rules over content. Nothing is inferred from a profile's prose.
4. **Closed words.** Kinds, races and factions are checked lists; a word outside them is a load error, as is a
   tie to no entry or part. A hidden involvement is a tie from `inside` with the criterion of the stage from which
   it holds, and the loader refuses one without a criterion; an involvement read at every stage must hold at every
   stage (WHY§978, WHY§982).
5. **Seen in review.** Each character's golden lists every unit it holds at each fixture state, so a changed rule,
   audience or profile shows as a diff of exactly the characters it moves.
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

- **The knowledge model (the knowledge session, on `feat/lore`):** `[belongs]`, `audience` and `inside`, the
  kinds and the regions' neighbours (`knowledge/audience.toml`), the deriver in `Knowledge::build`, lints, the
  golden, `explain`, and tests. All of it is built, the texts' `inside` last. On a trial copy of
  the shipped content, with every entry's audience written from "who in the land knows this without being told",
  the twenty-four characters keep every line they hold today; review sheet P6 holds the trial, and the switch
  that followed it in three groups, with what the trial's check missed.
- **The engine (the Engine session):** `[belongs]` in the persona file's schema (the owner: "part of their
  profile"), and the Profile page showing no involvement before its stage.
- **Content:** an audience on each of the hundred entries; a `[belongs]` on each of the twenty-five
  profiles; the few lines characters hold of their own (Boc's craft and kin, a people from inside) moved into
  entries; the hand links removed, checked by the golden: no character may lose a line it holds today unless the
  review says why.
- **Left alone:** the library's texts, criteria, spoiler levels and reviews; `news` and memory criteria (0008);
  MEM §12.5's world affairs, which already derive; cards, which hold no lore in v1.

## 6. Questions for the owner

None open here. The pick's question (keys and rules, or embeddings) is proposal 0010's.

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
  EldenNet can pick them on the fly reliably. Let Engine know about this." §4 and proposal 0010 hold it.
