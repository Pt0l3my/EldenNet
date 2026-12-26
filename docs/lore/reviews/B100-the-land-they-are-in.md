# The two who go along, and the land they are in (B100)

Written on 2026-12-25. **For:** the Engine session, as second reader. **On:** `feat/lore`.

**Why.** Melina at the graces and Ranni in the doll go through every land with the Tarnished. Their prompts were built
in eighteen lands each and read. The land's name stood in them ("Caelid, by day.") and hardly anything about it:

- "What is this place?" brought neither of them a line in any of the eighteen.
- On coming into a new land each is asked to remark on it, by its name alone. What is said then comes from the model's own
  knowledge of the game. For Caelid that was right six times of six (V24); for lesser lands nobody has looked.
- Asked of a land by name, Ranni knew nothing of four, and of eight more had only lines on something else.

## 1. What was wrong

A question about "here" is answered from the words of the stage's `where`, which names the place ("in the Stormhill
Shack"). Someone who goes along has none: theirs says "in the small doll that this Tarnished carries". And lines said
unasked hold the standing lore alone.

## 2. What changed

| Where | What |
|---|---|
| `unit_select.cpp` | At a stage whose `at` is "here", the land's own name counts beside the `where`, unless its `hears` is "none". |
| `knowledge.hpp`, `core_own.cpp` | A remark on a new land is a turn about the ground, though nobody asked (`TurnTalk::of_ground`). |
| `knowledge/aliases.toml`, `knowledge.cpp` | Bare words that ask it of one who goes along ("here", "land", "place"), and the phrases that say they don't ("doing here", "your land"): `here_words`, `here_not`. |
| `personas/ranni.toml` | Each land's own line, from the doll on; the battle in Caelid and the sieges of the capital, from her service on. She is a queen's child, and it was her kin's war. |
| `personas/melina.toml` | Each land's own line, once she has come there with the Tarnished; from afar it stays hearsay. The tale of the hidden haven ends when they stand in it. |
| `personas/latenna.toml` | The same as Melina's, from the day she joins. The lake country and the far north she knows from her own road. Her stages have the ground "here" on `wip/b27` only, so it shows once that is merged. |
| `belongs.hpp` | Forty ties at most, not twenty. |
| two places' lines | The snowfield's is of its own land now; the rivers' line is found by the name the map gives them. |

No new line was written: the library had one for each land.

## 3. Measured

Each question in eighteen lands, for both. "Found" is the land's own line in the prompt.

| Questions | Before | After |
|---|---|---|
| "What is this place?" | 0 of 18 lands, for both | 18 of 18, for both |
| "What do you know of" a land, by its name | Ranni 5 of 18, Melina most | 18 and 17 of 18 |
| the remark on a new land, unasked | 0 of 18 | 18 of 18 |
| 48 natural questions about the land, on which the words were chosen | 5 | 48 |
| fourteen fresh ones, written after | not run | 9 |

The five fresh ones that miss hold no word that points to the place ("What a sight. What are we looking at?", "What am
I walking into?").

**What it brings where nobody asked.** Of ten fresh lines with such a word but another sense, three bring the land's
line ("Here, take this."); two of these are closed since. It costs one line of some twenty words.

**Ordinary people** first got the bare words too. "Do you get many visitors here?" then brought a merchant ten lines on
his neighbourhood, and "Who is the king of this land?" lost true ones. So the bare words count only for one who goes
along. On twenty questions with "here", "land" and "place" to eight people, the prompts are now the same as before, all
160.

## 4. Left open

- Whether the answers are better for it is measured in V39, with the lines and without.
- In the academy both say that its gates are sealed, while they stand inside. It is true of the gates and odd from
  there.
- Sellen in the stone sees nothing. With `hears = "none"` at `stone_given`, as Quarry proposes (75), she gets no land
  by this rule. Whether "Here and now" still names it for her is to be checked there too.
