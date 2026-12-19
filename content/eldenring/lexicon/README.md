# The lexicon: the lint's lists

The reply lint (NPC §8.3, §8.4; `src/en-core/include/en/core/speech_lint.hpp`) reads two files from here, and the cards'
seed lints (NPC §4.4; `src/en-core/include/en/core/cards.hpp`) two more since v0.4. The content loader reads them and
hands their texts to en-core; en-core does no I/O. `eldennet-engine lexicon check` reads banned.toml, safety.toml and
signature.toml as the lints do and prints how many entries each list holds.

## banned.toml

EldenNet's own lists, in our own words, format 1:

- `[hard]`: lists of words and phrases that block a sentence (game mechanics, meta and the interface, modern idiom,
  modern objects and the real world, assistant-speak). Any key under `[hard]` is a list of the banned kind.
- `[promise]`: `hard`, the high-confidence promise patterns, which block a sentence; `wider`, the wider promise and
  claim list, logged and counted by the eval; `refusals`, single words that, right after a phrase of either list, make
  it a refusal and not a promise ("I will give you nothing").
- `[soft]`: `interjections`, the global opener set; `archaic`, the archaic forms logged in a register that has none.

An entry matches whole words in order, in any case, with accents ignored and the text cut at anything but letters,
digits and an apostrophe inside a word; an entry's last word ending in `*` matches any word it begins. Words with a
sense of their own in the land (save, load, button, game, player, loot, cool) are left out, as the file's comments say.

## public.toml

The public lexicon (NPC §3.5; PL6), format 1: `words`, the land's own names that any NPC may say at every state of a
playthrough, whatever the spoiler rules say of the rest. The lints of authored text allow them beside a text's own
`lexicon` (the knowledge files' KN8 today; en-core's `Knowledge::public_lexicon()`). A word goes in only when nothing
about it can spoil: what the opening minutes name. The list is reviewed by the owner like any shipped text.

## safety.toml

The safety list (O107): slurs and explicit sexual terms, refused at both safety levels (`always`), and graphic gore,
refused at `gentle` only (`gentle`). The repository holds **fingerprints only, never the words**, and so do its tests
and reports.

- A fingerprint is SHA-256, in 64 lower-case hex digits, of `eldennet.safety.v1:` followed by the normalised word or
  phrase of at most three words, joined by one space.
- The normalisation, fixed in the lint, is the same for the list's words and for a reply's: the text is cut into
  chunks at white space and at anything that is not a letter, a digit, a look-alike (`@ $ ! |`) or a separator
  (`. , ; : - – — … _ * ~` and the apostrophes); a chunk's separators and `!` at either end are dropped; letters lose
  their accents and their case; in a chunk with a letter, the separators inside are dropped and the look-alikes become
  letters (0 o, 1 i, 3 e, 4 a, 5 s, 7 t, 8 b, @ a, $ s, ! i, | i), while a chunk with no letter keeps its digits alone;
  three or more one-letter words in a row become one word; and a letter repeated becomes one ("fooo" is "fo").
- The lint looks up each of a sentence's words and each run of two and three of them. It is a little narrower than a
  plain list (O107's trade): a word split across a phrase's spaces, or misspelt, is not caught.

**This file ships with no entries.** Filling it is a separate step for the owner: on the owner's own PC, write the
words one a line into `eldennet-engine lexicon fingerprint`, which prints a fingerprint for each, sorted and without
repeats, and writes the words nowhere (not to a file, a log or a report); paste the fingerprints into `always` or
`gentle`. A word whose normalised form is also an ordinary word (the repeats squeezed) catches that word too, so check
the list against ordinary speech before shipping it. `eldennet-engine lexicon check` refuses a fingerprint that is not
64 lower-case hex digits and one listed twice.

## signature.toml

The game's own coined words (NPC §4.4 rule 5, §9.5 validation step 8; O161): no seed line, card field or generated
line may hold one. The repository holds **fingerprints only, never the words**, as the safety list does: SHA-256, in 64
lower-case hex digits, of `eldennet.signature.v1:` followed by one word, normalised as the safety list's words are
(above). Format 1, one key, `words`, a list of fingerprints; none may be listed twice.

**This file ships with no entries.** Filling it is a step for the owner, on their own PC: write the words one a line
into `eldennet-engine lexicon fingerprint --signature`, which prints a fingerprint for each, sorted and without repeats,
writes the words nowhere, and refuses a line of more than one word by its number; paste the fingerprints into `words`.
A coined word whose normalised form is also an ordinary word (the repeats squeezed) catches that word too, so check the
list against the shipped cards (`ctest -R en_core_tests` loads them) before shipping it.

## context_words.toml

Our own list of words that tie a line to a time of day, the daylight, the weather or a place (NPC §4.4 rule 7; §9.5
validation step 7), format 1: `time`, `daylight`, `weather` and `place`, each a list of words or short phrases matched
as banned.toml's entries are; `[exempt]`, by card id, the constants of a card's `home` its seeds may hold (wind on a
cliff path); and `[bucket]`, by a context bucket of NPC §9.5 (dawn, day, dusk, night; fair, rain, snow, fog), the
time, daylight or weather words a generated line of a key in that bucket may hold, each an entry of the lists above.
Extend it when a validated batch shows a miss.
