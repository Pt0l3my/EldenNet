# B225: what the Tarnished tell of themselves

2027-01-01, Lore. "My mother was a tailor" brought up the demi-humans who learn a trade, and "I had a dog" the strays
of Limgrave. What stands in a prompt is nearly always taken up, so a player who speaks of home is answered with the
land.

## What was found

- **732 single words each find a line by themselves.** Many are everyday words: "death", "servants", "song", "page",
  "picture", "riddle", "storm".

- 84 sentences with such words in another sense, to 14 characters: 57 brought a line with somebody.

- Questions of the later game, 116 to 14 characters: "Should I burn the Erdtree?" found Caelid's fires against the
  rot, since that line had "burn the". "How do I get past the thorns?" found a line on sneaking past sentries.

## What changed

- **`own_life`** in `knowledge/aliases.toml`, 88 phrases ("my mother", "back home", "when I was young"). In a sentence
  that holds one, only the names still find anything. "My mother died at Stormveil" finds the castle.

- **`own_thing`**, 26 phrases ("I had a", "I was a", "I miss"). After one, the next two words find nothing: in "I was
  a fool to fight that troll" the troll is found.

- **What is asked stays as it was**, with its question mark or without, and clause by clause: "My wife is sick, where
  can I find medicine?" So does what is wanted: "I'm looking for a whetstone that was my father's."

- **Bare words made narrower:** "death" is "after death" now, "servants" "the servants", "storm" "storm veil", and so
  for "page", "picture", "riddle", "hollow", "autumn", "dancing", "boat", "crime", "punish" and "distrust". "Burn the"
  counts in Caelid alone.

- **Found now:** "How do I get up to the mountains?" finds the road by the Grand Lift of Rold, for those who know of
  it.

## Measured

| | Sentences | Brought a stray line with somebody | Now |
|---|---|---|---|
| Everyday words in another sense, the list the work began from | 84 | 57 | 28 |
| 50 fresh ones of a life, before any phrase was added for them | 50 | 23 | 12 |
| The same 50, with phrases added | 50 | 23 | 1 |
| 40 more, as fresh | 40 | 17 | 13 |
| The same 40, with phrases added | 40 | 17 | 7 |

- **The fresh rows are the honest ones:** about half of one list and a quarter of the other. What is left is mostly
  half in earnest: "I slept in a cave", "I pray every night".

- 20 sentences that speak of the land beside one's own life ("My brother went to Stormveil Castle and never came
  back."): 18 still find their line. Lost are "I used to think dragons were only a tale" and "I grew up on tales of
  the Elden Ring".

- The usual 21,740 turns: 160 changed, in 26 questions, and nearly every one is a mend. "Who was your most loyal
  servant?" no longer finds the misbegotten of Castle Morne, nor "Wait for me here until I come back" the Tarnished
  who rise again.

- An older test caught a fault of the rule while it was built: with its words taken out, "I had a dream about my
  mother" looked too short to stand by itself, and the character's own last line was searched in its place. The length
  is judged by the line as it was said now.

- Bare follow-ups ("Is it far?") and small talk were looked at in B224 and find nothing.

## Checks

- One test case of the core (`B225: what the Tarnished tells of their own life finds nothing but the names in it`) and
  two test talks (`b225-own-life`, `b225-the-tree`). 1,315 of 1,315 core tests, all 1,375 test talks, and the lint as
  above in B224.

- The time of the search, measured anew on 2027-01-01 on a quiet machine with the content of B231 (the first figures came
  from a busy one, before the rule was finished): 3,500 turns, of which 1,265 are picked otherwise because of the rule,
  six runs each, with the loading of the content. Without the rule's two lists 5.0 to 6.4 s, with them 4.7 to 6.1 s. So
  the rule costs no time that could be told, and a turn takes under 2 ms.
