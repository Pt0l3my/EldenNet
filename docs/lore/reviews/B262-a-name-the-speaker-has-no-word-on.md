# B262: a name the speaker has no word on

2027-01-02. Code on `feat/lore`: `strange_name` in `unit_select.cpp`, `listed` in `name_asked.hpp`. With it, one row of
`aliases.toml` ("points in").

## Why

Since V134 a prompt says "You know nothing of this yourself: …" where the Tarnished asks for something the speaker holds
nothing of, and that ended the made-up answers (A 36 to 1, D 28 to 0 of 70). It was found in two ways: a record of the
library goes by the name and the speaker holds none of it, or nothing of ours holds the name at all. Between the two lay
a third. To "What is Farum Azula?" Boc's prompt said nothing: the library has the name, in "Crumbling Farum Azula", but
no record goes by it as it is typed. Rya and Nokstella, Gowry and Mohgwyn Palace were the same.

## The rule

- The names are those of the list `names` in `aliases.toml` (195), which the rule on spelling already reads, without the
  words that some text writes small.
- Only a question, and only where neither of the other two ways found anything.
- The speaker knows the name if any open line of theirs holds it, a topic or a title of such a line, their road, the
  place where they are, or the people in their life.
- It isn't said of their own name, of anybody near, of what everybody's prompt may name, or of a name that somebody told
  them of earlier. The Tarnished's own question before it tells them nothing (K1230).

## Measured

- Of 7,906 turns of the newest batches and the whole talks, one changes: Kenneth, asked about Nepheli before he has
  heard of her.
- Of the 13,450 older questions 70 change, in ten wordings: the way to Farum Azula, Nokron or Siofra, who and where
  Ranni is, where Nokstella is, what a crucible knight is.
- Each of the 195 names was put to every speaker in every state of the question sets, 76,440 questions. Wherever the
  prompt says that they know nothing, the speaker's own file names it at a later stage only, or not at all. The one
  other is Rya, whose file says how she speaks of Tanith: before she trusts the Tarnished she says that she knows
  nothing of her, and that was so before this rule.

## The other row

"points in" stood for putting points into a level, and met "What is the point in fighting?" (Quarry's reading). It now
asks for "put points in", "put my points", "my points in" or "points into".
