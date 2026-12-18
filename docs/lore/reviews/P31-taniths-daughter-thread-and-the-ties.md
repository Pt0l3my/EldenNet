# Review sheet: Tanith's daughter thread, the letters as a stage, and two ties (P31)

A record, not a request: Lore wrote and reviewed these itself, as the owner delegated on 2026-12-04 (O194).
Nothing is changed in a persona or knowledge file by Lore: the Engine session applies it.

Read at the Engine session's head fcbdfe07, which built `tracks.md` §31 and mended the two ties §31 found
(Lore's e175; its K191 and K194). This sheet changes no value.

## 1. What was read, and what holds

- **The build** on fcbdfe07: no warnings; 56 of 56 tests pass; the release lint shows one error, the review
  still to come on Tanith's knowledge file, which this sheet's name clears, no warnings and 18 reports.
- **§31's values, by script:** 9 of 9 are in word for word: the road, title and line for the player of the new
  stage `first_letter`; the private tie on Rya; the five lines about her daughter.
- **The letters.** Her own line `letters` is gone and the stage's road carries it. `first_letter` keeps the
  `where` and mood of `joined`.
- **The five daughter lines.** Each opens on its own flag and is closed by every later one and by the vigil,
  so at most one is open. Each also asks `since('joined')`, the Engine session's addition: the lint wants an
  own line to open on a stage reached, and her daughter is not spoken of before the house is joined.
- **The count, by script:** open own lines come to 26 words at `joined` and `first_letter`, 80 at `lord_told`
  and `audience_offered` (the cap exactly), 58 at `lord_fallen` and 62 at the vigil. None over.
- **Caps of NPC §3.1, by script:** none over in her persona file.

## 2. The two ties

A tie from inside both holds a part back and gives the text written for one who is of the thing. Used only to
hold a part back, it told Tanith she was a recusant, and would have told Gideon he was an albinauric.

| Character | Tie | As built now |
|---|---|---|
| Tanith | `lore.peoples.recusants.hunters_of_kin` and its part `letters` | from outside, on `flag('tanith.first_letter')` |
| Gideon | `lore.peoples.albinaurics.made_folk` | from outside, at its stage; before it he hears the same as rumour among the learned |

Gideon's tie to the village's entry stays from inside: that entry has no inside text. The engine tool now lists
every tie from inside beside the text it gives (`explain --inside`): 63 ties, 38 texts given from inside. Run
for these two: Tanith's one tie from inside and Gideon's two give no inside text at all.

## 3. Still open in her track

- The five lines for the player about her daughter wait in §31: the journey takes no step on a flag without a
  stage in v1.
- Untried: whether the first hunt can be done without her talk about the letter.
- The five flags are leads without a number, like the rest of her track.

## 4. The review

This sheet's name, `P31-taniths-daughter-thread-and-the-ties`, goes on Tanith's persona and knowledge file. Gideon's
keep their review: his tie is mended to what his sheet meant.
