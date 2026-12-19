# Review sheet: sheets P19 to P22 as applied, and the tracks of Boggart, Gowry and Millicent (P23)

A record, not a request: Lore reviewed this itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step 7).
Nothing is changed in a persona or knowledge file by Lore: the Engine session applies it.

Read at the Engine session's 7fe51f8 (its commit 40dafdf: sheets P21 and P22, and the fifteenth batch of stage
tracks). Three tracks are new: Boggart (four stages), Gowry (six) and Millicent (nine). Twenty-six characters now
have a track.

## 1. The sheets as applied

Checked by script against each sheet's tables, the old value gone and the new one in the file:

- **P19:** the eighteen lines in twelve personas, and Rya's `honesty`. All as written.
- **P20:** `foes.toml` carries the review name and the five regions (drowned_mariner, catacomb_assassin,
  gate_sentinel, windmill_one, cellar_keeper), by the Engine session's region keys.
- **P21, the voice:** Blaidd's `deflection`, Corhyn's `openers`, Edgar's `deflection` and tic. All as written.
- **P21, the tables:** every value for Boggart, Gowry and Millicent, with the first stage's road for Boggart.
- **P22:** Gideon's three values and his first road; Boggart's and Gowry's subjects. Boc is unchanged, as e142
  asked.

No miss.

## 2. The lines, word for word

Every `self` line, line for the player and title of the four characters (Boggart, Gowry, Millicent, Gideon) is
compared with `docs/authoring/lore/tracks.md`: seventy-five lines, seventy-four the same. The one difference is
the Engine session's, and disclosed (K132): Gowry's second segment at `back_trading`, where the lint's list of
words that go stale refused "not yet".

| Was | Is |
|---|---|
| "... as a grower of his best plant, which has not yet come to what it can be, and you say so." | "... as a grower of his best plant, before it has come to what it can be, and you say so." |

**Taken.** The sense is the same, and the line no longer leans on a word that a later stage could make false.
`tracks.md` §15 now holds the new wording, so the comparison is clean.

## 3. The roads

The Engine session writes the roads; they are read here for sense against the stage's own lines.

- **Cut to the thirty-word cap (six):** Boggart `at_moat`, Gowry `needle_mended`, `girl_healed` and `weeping`,
  Millicent `after_sisters`, Gideon `first_rune`. Each says what its segment says, in fewer words; none says
  more. All are within the cap (the longest are thirty).
- **Gideon's first road and `capital_reached`:** the first is P22's, word for word; the second agrees with its
  segment.
- **One doubt, Gowry `weeping`.** The road names Malenia, and the segment beside it carries the name behind its
  lexicon guard. If a road is not held to that guard, the road can say a name the segment may not. A road
  without the name does the same work: **"You weep in your shack. You raised the girl and her sisters to bloom
  in the rot, and want this Tarnished to join her sisters and kill her."** Whether the guard already
  covers a road is the Engine session's to say; if it does, the road stands.
- **One question, the closed stages.** Boggart's `dying` has no road of its own, so it takes `at_moat`'s: that he
  trades and will warn of the man he dreads. Talk is refused there, so the road may never reach a prompt; if any
  prompt is built at a stage whose talk is refused, `dying` wants its own: **"You lie dying in the capital's
  outer moat."** The same holds for Blaidd `mad` and Boc `reborn`, the two other closed stages that take an
  earlier road.

## 4. The fields read at every stage, against the new stages

P21 read these ahead of the batch; here they are read in the files as built, each against every stage of its
track.

- **Boggart.** `what_they_are`, `role`, `personality`, `claims`, `seeks`, `allegiance`, `honesty`, the voice
  block, the deflections and the beckonings hold from the shack to the moat. The subjects of the lake and the
  highway are a man's talk of where he came from, and hold in the capital. Pass.
- **Gowry.** Every field shows only the kindly sage, at every stage, and the lines of each stage carry what he
  owns by degrees. The greetings do not serve `weeping` and `bereft` (P21, part 3, as before). Pass otherwise.
- **Millicent.** Every field holds from the church to the tree: none names a place, the needle, the limb or the
  one she goes north for. `appearance` says nothing of the arm, so it is true before and after `armed`. Pass.

## 5. A miss of Lore's own: the twin of a changed value

P21 changed Corhyn's opener "Welcome" because he is no host on the road, at five of his six stages. P19 had
passed his greetings, and two of the three fail in the same way:

| Now | Becomes |
|---|---|
| "Welcome, friend. Have you come to learn?" | "Ah, friend. Have you come to learn?" |
| "Ah, a Tarnished. Be welcome." | "Ah, a Tarnished. Well met." |

He teaches at every stage, so the question stands. The third greeting passes.

The same search, made for the two other personas P21 changed, finds one more twin. Edgar's tic "I have my duty"
went because his post is behind him at `released` and `bereaved`; his deflection **"My duty is my own affair."**
claims the same duty at the same stages, and becomes **"My affairs are my own."** His subjects of duty and the
castle are matter for talk, not claims of the present, and pass, as P18 held. Blaidd's subjects and diction of the
hunt pass in the same way: he is a hunter at every stage, and only the voice's "turns back to the hunt" said he
was on one.

The twelve personas P19 changed were searched in the same way, each for the reason its line was changed (a
gate, a ruin's top, a cave, a road, a chapel, a newcomer, a servant, a letter). No other twin: what the search
finds is a title held as a name (Gostoc's), summaries shown only on the Characters page, matter for talk, or a
habit told in general ("a newcomer", for Varré), none of it a claim about this Tarnished or the present place.

The rule this gives: when a value is changed for a reason, the same reason is searched for in every other field
of that persona before the sheet closes.

## 6. Review names

The three knowledge files and the three personas are read on this sheet: **P23-the-fifteenth-batch**. For the
personas the sheets before stand beside it (P9, P21, P22).

## 7. Noted, not changed

- Sixteen aliases stand at id 0 and are never read in game until research gives them numbers (O209).
- `boggart.dying` is to close `at_moat` when the man he fears is let out, as `tracks.md` §15 has it; the line for
  the player waits until he is seen.
- Owed to play, as before: whether Gowry lives after the hostile road; Millicent first met elsewhere than the
  church.

## Checks

- The build at 7fe51f8: no warnings; 56 of 56 tests pass; the release lint shows three errors, the three knowledge
  files' review still to come, which the name in part 6 clears.
- The privacy sweep on this sheet: clean.
