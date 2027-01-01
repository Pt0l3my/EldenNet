# B222: manners of speaking

2027-01-01, Lore. "I can't bear it any longer" put a line on bears into the prompt, and "an old friend of mine" one
on the Limgrave Tunnels. What stands in a prompt is nearly always taken up, so such a line can turn a talk about
somebody's grief to beasts.

## What was found

198 turns of phrase, as people write them in a talk, to five speakers: 64 of them brought a line by a word that meant
something else. Among them "God knows", "Hold your horses", "a matter of life and death" and "the rest of it".

## What changed

- **`idioms`** in `knowledge/aliases.toml`, up to 192 phrases, 146 of them now. Before a line of the player's is held
  against the search words, each such phrase is taken out of it, just as it stands there and the longest first. So "I
  have heard of mines" isn't touched by "of mine", and in "A friend of mine was killed by a bear" the bear is found.

- **Only what nobody would say of the thing itself** is on the list. "Do you fear death?", "something like a ghost"
  and "a thing like a dog" are asked in earnest and aren't on it.

- The names in a line and the speaker's own last line are read as before.

## Measured

| | Turns of phrase | Brought a stray line | Now |
|---|---|---|---|
| The ones the list was made from | 198 | 64 | 7 |
| 100 fresh ones, before any of them was on the list | 100 | 22 | 21 |
| The same 100, with 17 phrases added for them | 100 | 22 | 6 |

- **The middle row is the honest one.** A list helps for what stands on it and for next to nothing else. It holds the
  commonest ones, and a new one is a line of content, with no work on the program.

- The seven that are left are mostly half in earnest: "I need to rest a while" finds the line on resting at a grace.

- The usual 21,740 turns, with the five of B221 set aside: 20 changed, in three questions. "How does one come to bear
  it?" and "torment to bear" no longer find bears, and "above all the rest" no longer finds the Hold.

- 18 questions asked in earnest with the same words ("Are there bears in the woods?", "Who keeps the bridge?", "Which
  god do you serve?"): not one changed.

## Checks

- One test case of the core (`B222: a manner of speaking finds nothing by its words`) and one test talk
  (`b222-idioms-kale`).

- With B221 and B222 together: 1,314 of 1,314 core tests, all 1,368 test talks, and the lint without an error over the
  14 states of the fixtures and the 305 of the talks, with the 62 warnings there that were known.

- The time of a turn's search, with the reading of the game's state: 5.2 ms before B222 and 5.3 ms after it, over 850
  turns, three runs each.
