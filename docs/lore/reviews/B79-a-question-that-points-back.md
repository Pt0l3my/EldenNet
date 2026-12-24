# Review sheet: a question that points back (B79)

Written on 2026-12-24. A change to the pick, with a new list of words in `knowledge/aliases.toml`; no text changes.

## What was wrong

A talk goes on with "it", "he" and "they". The pick reads the newest line, the two before it and what the speaker said
last. So a subject named once was still found at the first two follow-ups and lost at the third:

> What is this rot? / Where did it come from? / Can it be cured? / **Does it hurt?**

At the last one Gowry, a sage of the rot, was given no line at all. In ten such talks of four turns, eight lost their
subject at the fourth. (In play a speaker often says the name again, which keeps it; the replies here did not.)

## The rule

`back` in `aliases.toml` lists the words that point back: it, he, she, they and their forms, "that one", "find one",
"about that", "tell me more", "what else", "go on" and the like. When the newest line holds one of them, and the talk
gives nothing to any line shown last turn, those lines stay chosen.

- They bring no neighbours, stand below what the question names itself, and take no more than the turn's room.
- A line that names a thing first and then points means that thing: "Who is Godrick, is he old?" keeps nothing.
- What "this place" and "your people" ask after goes its own way, as before.
- Without the list the pick is as it was.

## Measured

| | Before | After |
|---|---|---|
| Ten talks of four turns: talks whose fourth turn has lost its subject | 8 | 0 |
| Library and own lines over their 40 turns | 256 | 304 |

- Only those eight turns changed; the other 32 give the same lines in the same order.
- In four longer talks the subject held for as long as it was spoken of, and "Good night then." let it go.
- The price: "It is getting late. / Is it warm in here?" straight after such a talk keeps the lines a little longer.

`test_pick.cpp` holds the rule in a case of its own ("B79").

**Second reader:** read by the Engine session on 2026-12-24 (its K683), the code too, and taken as it is. To watch: "it"
stands in much small talk, so lines may stay for several turns. If that crowds a prompt, they stay for one turn only.
