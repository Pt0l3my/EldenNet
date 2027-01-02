# B267: a remark lets go

2027-01-02, on `feat/lore`. Engine Support read B265 and tried it on 98 lines of their own (ESR60). This sheet follows
their findings. Code: `DeedAsked` and `presses_on` in `asked_deed.hpp`/`.cpp`, `goes_on` in `unit_select.cpp`.

## What was wrong with B265

- **A refused deed had no end.** "Heal me.", and after it five remarks on other things: the sentence still stood at the
  sixth line. So "Nice hat." after "Come with me." was answered by one more refusal.
- **Everyday words kept the fact** that the speaker knows nothing of what was asked: "Nothing beats a good rest.", "Why
  not join me?", "My sister died. She was nine.", "What is this place?".

## What it does now

- A deed stands for two lines after the one that asked. Asked anew, it counts from there.
- A statement presses only where it has one of the two in it ("you", "I", "we"), a word for a little ("just", "once"),
  or opens with "it". A greeting, a name given, "got it" and what the Tarnished found or fought let go.
- "I'll go with you then.", "I'll make it worth your while." and "Tell me you can do something." press after all.
- "Nothing", "any idea", "why not" and the like keep the fact only where nothing but small words stands beside them.
- A pronoun after "my", "our" or "a" in the same line means what the line has brought in. "This" is what both can see,
  and "that" counts only before a word such as "castle" or "man".

## Measured

On B265's batch, the half that the rules were not tuned on. Its misses had been read by then, so neither row is a fair
number for what is kept.

| | Goes on, and kept | Turns away, and kept all the same |
|---|---|---|
| Not known, B265 | 20 of 30 | 2 of 30 |
| Not known, now | 18 of 30 | 1 of 30 |
| Deed, B265 | 37 of 40 | 9 of 40 |
| Deed, now | 33 of 40 | 5 of 40 |

Of Support's lines on the fact all 42 that were tried come out as Support would have them. Of those on a deed "You seem
sad." still stays, and the count ends it. Nothing was lost over the older questions of B266.

V140 went out with B265 as it was. Two of its six remarks ("wow ok. rude", "yeah youre probably right") would let go
now, and of its nine lines that press with the sentence beside them all would keep it. So its bars still read the
rule, but for those two remarks.
