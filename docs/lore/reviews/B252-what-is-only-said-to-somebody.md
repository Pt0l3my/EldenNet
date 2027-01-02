# B252: what is only said to somebody, and a question without its mark

2027-01-02. Quarry's work (QY412), taken into `feat/lore` as it came: `address.hpp`, `address.cpp`, `test_address.cpp`,
and its calls in `unit_select.cpp` and `knowledge.cpp`. Quarry holds the measure; this sheet says what Lore checked and
changed.

## What it does

- **An address, a courtesy or the speaker's own name** is left out of a line before the library is searched: "Friend,
  who rules here?", "Thank you. And the king?", "Kalé, what do you sell?". Before, an address changed what was found for
  up to 14 lines of 100, and the speaker's own name for 77.
- **A name that is the matter stays:** "Who is Kalé?", "Kalé is dead", "Is there anyone like Kalé?".
- **A question is known without its mark**, by the word a sentence opens with, or what stands after a comma.
- Six idioms more in `aliases.toml`: "these days", "as well", "right now", "all right", "one more thing", "though".

## Checked by Lore, beside B251's rule

- The 13,450 test questions: one changed, "Hewg doesn't know me any more", said to Hewg. The name was taken for an
  address. Five words more in the list of what goes on about somebody (doesn't, didn't, hasn't, isn't, wasn't) put it
  back, and the 13,450 are as they were.
- Lore's five batches on people (875 questions): none changed by it.
- Support's 53 talks on one's own life, 107 questions: none changed.
- The time of a pick is the same.

Changed besides: six lines longer than 120 characters were wrapped.

## Left to their owners

Quarry's two other commits go to Support (`goods_asked.cpp`) and to the Engine (`said_again.cpp`, `renderer.cpp`).
