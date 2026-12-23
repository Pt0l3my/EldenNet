# Review sheet: the later regions (B49)

Written on 2026-12-23. 144 questions of the kind a player asks from Liurnia onwards were run against the library's
search words, as B48 did for the first hour. 26 found no line. 11 still find none, and each is named below with its
reason.

## New lines

| Entry | Who knows it | What it says |
|---|---|---|
| `beasts.horrors.creeping_hands` | Liurnia; travellers, sorcerers and hunters by hearsay | The severed hands about Caria Manor |
| `beasts.horrors.revenants` | hunters; the faithful, the death-wise and travellers by hearsay | Many arms, sudden, and hurt by healing prayers |
| `peoples.sorcerers.crystal_folk` | sorcerers; the learned, crafters and travellers by hearsay | People of living crystal, and what breaks them |
| `peoples.sorcerers.academy_folk#cuckoos` | whoever knows of the academy | Its soldiers' name, and that nobody checked them in the war |
| `peoples.jars.living_jars#potentate` | living jars; Liurnia and the learned by hearsay | The jars want a potentate, with smooth hands |
| `customs.war.hosts_at_war#surgeons` | fighters, soldiers, nobles; folk by hearsay | The white masks of the old war surgeons |

All are level 0 and open from the start. The three entries have a record each in the Encyclopedia.

## Search words

Added to lines that were there: riders in the night, sacred tear, kept under the city, shut away under the city, so
cold, first king, dead be brought back, come back to life, thorns, puppet. "This village", "this castle" and "this
town" now ask about the place the two stand in. "Mends the ring" stands for the line on mending it.

## Still without a line

- **Gurranq, Elemer, Commander Niall:** a name the player learns from the game. Whoever has a tie to one holds a
  line of their own; for the others the name means nothing, and that is right.
- **A needle, an amber egg, rebirth:** each belongs to one character's own matter.
- **A sealing ritual, the graven masses:** the reference does not say enough to tell without guessing.
- **"Why do they weep?", "Where are your people?":** they need the talk before them, or the speaker's own bio.
- **"What happened to this village?":** the script does not know where the two stand. The engine does, and answers
  it by the place.

## For the second reader (the Engine)

Please look at two things: whether "this castle" and "this town" can pull a line about the wrong place, when the
talk is of another castle; and whether "puppet" brings the academy's guards into a talk about a certain sorcerer's
puppets, which would be a hint to neither.

## Read by the Engine (2026-12-23, K475), from the code and the lines, before the merge

- **"This castle", "this town", "this village":** kept. They can match when the talk is of another castle, and do
  little harm: they open nothing, give at most 3 points to lines on the speaker's own region, and only for words the
  talk has not named.
- **"Puppet":** harmless to the secret, since the line is open to its audience anyway. Whether a model runs the two
  kinds of puppet together is not known. One question on puppets to each of the two characters goes into V14's or
  V18's scenarios.

Later (2026-12-23, B50): **"puppet" is taken out again.** It stands in real questions to the two characters who have
to do with puppets, and would have brought the academy's guards into both talks. "Academy's puppet" stays. So 13 of
the 144 questions find no line, not 11, and the question for V14 or V18 is not needed.
