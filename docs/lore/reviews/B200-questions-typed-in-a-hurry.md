# B200: questions typed in a hurry (2026-12-27)

A question in play is typed fast. Names had a reading for that since B87 ("malania"). The other words of the library
had none: "who built these casles" found nothing, and neither did "why do ppl hate me". A character asked for
something it holds no line on says little, or makes some up (V111).

## What was measured first

831 questions of earlier sheets, asked of six speakers (4,986 turns), typed as they are and then worse:

| Typed | Questions that lost a line, before | After |
|---|---|---|
| without capitals, marks and apostrophes | 0 | 0 |
| in chat spelling ("u", "ppl", "smth", "whos") | 16 | 0 |
| the American way | 1 | 1 |
| a letter lost in the middle of the longest word | 333 | 58 |
| two letters swapped there | 322 | 24 |

What is still lost: slips that make a word of their own ("rues", "hose"), slips that lie as near to two words ("poion"
is poison or potion), and the long joined words of the made list ("lakef-acing").

## What changed

1. **Slips of the fingers** (`word_slips.hpp`, new). A word of the Tarnished's that we don't know is read as the one
   search word that lies a single slip away: two neighbours swapped, a letter lost, doubled or hit beside the right
   one, or a vowel for another. The first letter must stand, and the last isn't counted as lost ("boot" stays a boot).
   Of a word of four letters only a swap is read ("nwes"). Two words equally near: nothing is read, a word and its own
   plural aside.
2. **Short forms written out**: whos, whats, im, u, ur, r, ppl, smth, bout, wanna and their like. "Who's" is among
   them, for its ending was cut as a possessive's until now: "Who's the strongest?" found nothing even when typed
   well.
3. **The words that people are described by** (`looks`) are read so as well: "who is the guy with the pupmkin head".
4. **Words that stay as they are.** 1,022 words that people do type lie a slip away from one of ours ("bother" from
   brother, "flash" from flesh). They stand in a list, `as_typed`, and are never read as another. They were picked out
   with a public list of English words (SCOWL, its commoner half), but for a few that a player of this game types only
   by mistake: solders, smiting, paining. The plural of a known word is known too.
5. **`knowledge/words.toml`**, new. It holds that list, and the everyday words that stood in `aliases.toml`, which was
   at 63 of its 64 KB. The everyday words themselves are unchanged. A first version put the new words among them, and
   then made-up names such as "the Ashen Choir" were no longer noticed (B182): that check needs to know few words,
   this one many. So they are two lists.
6. **Another language**: where half the words of a line are strange to us, no slip is read. Of 36 questions in nine
   languages one was misread before that ("Quién" as queen), and none after.

The line as it was typed is searched beside the line as it was read. So a wrong reading can add a line and never takes
one away.

## Checked

- 21,255 picks of questions typed well: none changes.
- All 180,564 single slips of the 3,046 commonest English words that are no search words of ours: 0.6 % are read as a
  word of ours. Of the 2,406 slips of 104 little words ("would", "sorry") 7 are.
- Of the slips of our own commoner words 95 % are read right and none wrong; the rest lie as near to two words, or are
  words of their own.
- The names that nobody knows (B182) are found as before: their word list is the old one.
- A turn takes as long as before (100 questions to three speakers: 1.60 to 1.83 s before, 1.65 s after). Loading takes
  about 10 ms more.
- Full run of 2026-12-27: 137 of 137, 1,231 core cases, no lint error.

## Left alone

- The names' own rule (B87) is untouched.
- What the pages show as read ("malania" as Malenia) shows names alone. The slips read are not shown.

Later (2026-12-27, B201): the check behind point 4 had counted every word of the content files as known, and the game
counts only those of its texts. 21 common words more were misread ("area" as arena, "class" as claws). They stand in
`as_typed` now, which holds 1,043 words. Check a new list with the game's own reading, never with a copy of its rule.
