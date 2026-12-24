# Proposal 0007: A call's payload visible to the player

**Status: decided 2026-12-04: O184 (a), O185 (b), O186 (a) and O187 (a); folded into PAGES the same day (§8).** Where
this text and the designs differ, the designs hold. A bare §n is a section of this proposal; PAGES, NPC, ARCH and DESIGN
are EldenNet's design documents. Evidence: AI › Requests (PAGES §4.6.2), Workshop (PAGES §4.7), the pages' invariant 1
(PAGES §3), the spoiler rules SP1 and SP8 (PAGES §4.8), the privacy rules PV4 and PV5 (PAGES §4.9), the calls record
(`calls.hpp`), and O181's Recall line (NPC §8.2 step 1; WHY§843).

## 1. What the owner asked

O183 asked where the Recall line may be seen: it is the first line of the model's answer to a dialogue call, which the
speech pipeline drops before anything is spoken (O181). The owner asked back: "Is this part of the dialogue prompt or
another payload? If either of those, then it should be visible to the user." Told that it is the reply's own payload,
and that the prompt itself is visible today only on Workshop with Developer mode on, the owner chose "Prompts visible
too": the prompt and the Recall line visible to every player in a call's details, not only in Developer mode
(2026-12-04). This proposal works that out.

## 2. What a call's payload is

- **What was sent:** the messages in order, each block under its own label (NPC §7.3's block names for a dialogue
  call; the job's own parts for the others), and the sampling: the model's id as the configuration names it, the
  temperature, `max_tokens`, the stop sequences, and whether reasoning was asked for.
- **What came back:** the model's whole answer as it arrived, the Recall line and anything the speech pipeline
  removed included, beside the text that was shown, and the finish reason. A regeneration is a second request with its
  own answer.
- **Never part of it:** a key, a base URL, a server's own message, a path (invariant 5, PV5). These stay out as today.

## 3. What the pages do today

- AI › Requests shows a call's slot, purpose, speaker, model, timings, tokens and outcome, and in the row drawer the
  displayed text only if it was shown. Its rule is "no prompt or unshown text, ever" (invariant 1; PV4).
- Workshop (the browser alone, Developer views on) shows the last prompt and reply, behind the owner's gate sentence
  once a page load and with the red Spoilers ribbon (SP8).
- v0.3 slice 13 shows the Recall line in AI › Requests' drawer with Developer views alone (WHY§843); O183 settles it
  here instead.

## 4. The proposal

- **Where.** AI › Requests' row drawer gains a "What was sent and what came back" section for each call, in both views
  (the same pages in game and in the browser, PAGES §3 item 5): the blocks folded by default, each opened on its own,
  and the whole answer with the Recall line and every removal marked. Home › Model calls links to it.
- **Spoilers.** A prompt is grounded on the player's state (O86), but it also carries what the NPC keeps from the
  Tarnished: its private self (block 3), its standing and what it knows (blocks 5b and 7), and the "unlock" text of a
  stage the player has reached without hearing it. So the section is behind a "may contain spoilers" confirmation once
  a session, and the Spoilers ribbon shows while it is open, as Workshop's is (SP8).
- **Privacy.** On screen only. Never in a log, a report, the bug report, a search, a recording or a file; PV4 keeps
  holding for all of those. The section holds the player character's name as the prompt does; nothing else personal
  enters a prompt. *Since 2026-12-24 (O240):* two files of the player's own hold every call as well, `requests.log` and
  `replies.log`; the rest stands.
- **Keeping.** The payloads of the last 20 calls (200 with Developer views on) in memory beside the calls record,
  cleared when the game closes, and a persona's cleared by "Forget this NPC". About 16 KB a dialogue call.
- **Workshop.** Its "last prompt and reply" section stays for Developer views, and points to AI › Requests for older
  calls.

## 5. What it changes in the designs

- PAGES §3 invariant 1 gains one exception: AI › Requests' payload section, behind its confirmation. Invariant 2 is
  untouched: the section shows only calls that were made.
- PAGES §4.6.2's rule becomes "the displayed text in the table; a call's payload only in its section, behind the
  confirmation"; PV4 narrows to "never in a file, a log, a report or a search". SP8's ribbon covers the section.
- The calls record keeps each request's messages and sampling and each answer's text (today it keeps the displayed
  text and, since slice 13, the Recall line); `calls.hpp`'s PV4 comment changes with it.
- O183's Developer-only Recall line is replaced by the section.

## 6. Cost and risk

- Memory: about 320 KB for 20 dialogue calls, 3.2 MB for 200; nothing on the present thread.
- A player who opens the section may read a spoiler the game has not shown them; the confirmation and the ribbon say
  so before it opens.
- Screenshots of the section shared in public would carry the prompt's text, which is our own content and the player's
  own character name; no key or address is ever in it.

## 7. Questions for the owner

- **O184. Which calls show their payload?** (a) every call: replies, own lines, barks and their pools, memory jobs,
  decisions and the self-test (recommended: the owner's "or another payload"); (b) conversation replies alone.
- **O185. The spoiler guard.** (a) a "may contain spoilers" confirmation once a session and the ribbon while open
  (recommended); (b) no guard; (c) with Developer views alone, as today.
- **O186. Which views.** (a) both, in game and in the browser, as every page (recommended); (b) the browser alone, where
  long text reads more easily.
- **O187. The answer as it came.** (a) the whole answer as it arrived, the Recall line and every removal marked, beside
  what was shown (recommended); (b) only the Recall line beside what was shown.

## 8. Decided (2026-12-04)

The owner answered the same day: every call (O184 a); no guard, in the owner's words "the payloads are supposed to he
seen 100%, the user can show now the check" (O185 b); both views (O186 a); the whole answer as it came (O187 a). So §4's
confirmation and ribbon are dropped: the section opens like any other part of the drawer, and §6's second risk is the
owner's to take. PAGES §3 invariant 1, §4.6.2, SP1 and PV4 carry it, by dated notes; roadmap S13.2.k builds it.

## 9. The form, as the owner put it (2026-12-04)

"Just make EldenNet show the payloads. Prompts as sent and full response as a payload. Just like SkyrimNet does." And:
"payloads are supposed to be seen 100%, fully. The user can decide not to check." So §4's drawer section, its folded
blocks and its marks give way to the plainest form: a page of its own, AI › Payloads, listing the calls kept (§4's 20,
200 with Developer views) and showing the chosen one's prompt exactly as sent (each message with its role, in order, and
the request's parameters) and its full response exactly as received (the model's whole text, its reasoning included when
the provider sent it, the finish reason and the tokens), a regeneration as a request of its own. It is built on
GraceUI's master and detail (D215), as History › Conversations is, so nothing new is asked of GraceUI. What is never
shown stays as §2 has it: no key (a configured key's value is masked wherever it appears), no base URL or server's
message, and no model id shaped like a path (PV5, since a local server's ids can be file paths holding the Windows user
name).
