# Review sheet: the six mid-game stage tracks as built (P28)

A record, not a request: Lore wrote and reviewed these itself, as the owner delegated on 2026-12-04 (O194).
Nothing is changed in a persona or knowledge file by Lore: the Engine session applies it.

Read at the Engine session's head 07eb0080: sheet P27 as applied (51ae6464) and the stage tracks of Seluvis,
Latenna, Albus, Jerren, Gurranq and Tanith built over it from tracks.md §29. Every stage was held against the
character's own wiki page, and the fields that have one value for every stage were read against every stage.
A second reader did the same from a dump of the built files (batches 26 and 26b), and each of its findings was
checked on the page before it was taken.

## 1. What was read, and what holds

- **The build** on 07eb0080: no warnings; 56 of 56 tests; the release lint shows six errors, each the pending
  review of one of the six knowledge files, which this sheet's name clears once its values are in.
- **P27 as applied:** all 43 values are in the files word for word, by script. The Engine session's three
  readings stand: a tie kept from a character is written `when = ["false"]` with `inside = true`; an opened tie
  from inside reads `when = ["true"]`; Seluvis's appearance, shortened to fit block 2's cap, stays "A haughty
  sorcerer." until play gives a look to describe.
- **§29 as built:** 36 of its 38 lines are in the files word for word. The other two are held back as agreed:
  the line for the player on Seluvis's letter (the letter has a flag and no stage) and Latenna dead before she
  is met (held with the bodies, §20).
- **The count by stage** of open own lines, by script: none over 80. Seluvis 40 to 79; Latenna 16 to 80; Albus
  17 and 79; Jerren 35 to 50; Gurranq 0 to 62; Tanith 0 to 80. With this sheet's values in: Jerren's
  `after_festival` 0, Gurranq's `fed` 0 and `calmed` 42, Tanith 77 at `lord_told` and `audience_offered`, 32 at
  `lord_fallen`, 62 at `at_the_body`.
- **Ties kept from a character** (the Engine session's K157, checked in the unlock goldens): a tie from inside
  shuts every path to the part it names, the place rule's Near among them. None of the eight shut parts
  appears in any state for its character. What reaches a character by standing near a world stage is another
  item, the world stage's own line, and `hears` governs it.
- **Tanith's hearing** (in the Engine session's next commit): `hears = "sky"` from `lord_fallen` on, so the
  world's line that her lord is dead does not reach her as fact while she holds that he cannot die, and
  `hears = "none"` at `at_the_body`. The cost, accepted: from `lord_fallen` on she holds neither the first
  demigod's death nor his line as lord.

What this sheet changes is of three kinds: a value with one wording for every stage that a later stage makes
false; a road inherited by a stage where it is no longer true; and a seed line, shown directly, that belongs to
the first meeting only. Two are faults of Lore's own lines in §29, said so where they stand.

## 2. Seluvis

The six stages hold against his page: the potion's errand, the pupil, the cellar owned, the scheme (set only
on interest shown) and the second draught, with the letter as a line on its own flag.

| Field | Value |
|---|---|
| greet, at `potion_given`, `pupil`, `cellar_owned` and `scheme` | "Hmph. You again." / "Well? Speak." / "What is it you want of me?" |
| greet at `draught_made` | "Well? Is it done?" / "You are back. And?" / "My patience is short." |

- The first meeting's "Another of her servants" is false of someone he has set an errand. At `draught_made` he
  is waiting on the Tarnished, so the plain "What is it you want of me?" goes too.
- **Untried:** whether the scheme can open without the cellar's talk. If it can, `scheme` and `draught_made`
  inherit a road about the cellar that is false on that path, and need one of their own.
- **His death** (found dead in his tower once his lady has what she sought) is held with the bodies (§20), as
  the dead of the other tracks are. The second reader asked for a closing stage; a body is not the living
  character, so none is added.

## 3. Latenna

The stage lines hold. What fails is everything that kept her at the shack with her wolf after she has joined
the Tarnished as a spirit, and one road of Lore's own.

| Field | Value |
|---|---|
| what_they_are | "An archer of the Albinaurics, bitter and slow to trust, who wants nothing to do with a stranger." |
| claims | "Says a Tarnished came demanding a token she did not hold, and took her wolf from her." |
| address_forms | "Tarnished" / "stranger" |
| greet, from `trusting` on | "I am here." / "You called." / "Onward, then." |
| appearance | "An Albinauric woman with a bow." |
| deflections | "I will not speak of that." / "That is not yours to ask." / "Ask me something else." |
| voice.cadence | "Short, spare sentences; cold with a stranger, grave and courteous with one she trusts." |
| voice.deflection | "Declines in a few words and says no more." |
| road at `in_the_snowfield` | "You have come back with this Tarnished, as a spirit, to the land you set out from. Your errand lies ahead." |
| road at `errand_done` | "Your errand is done. You stay with this Tarnished as a spirit, called up where they call you." |

- **Lore's own fault (§29):** the `trusting` road says she travels "towards the far northern land"; it was
  inherited at `in_the_snowfield`, where her voice says they have reached it, and at `errand_done`. Both now
  have roads.
- `what_they_are`, `claims`, `appearance`, the deflections and the voice block are read at every stage. Each is
  reworded to hold with one she trusts as with a stranger; the shack and the wolf stay in `summary`, which is
  the first meeting's by design, and in the base stage's road and line.
- "Tarnished" now comes first of the address forms: "stranger" was the default after she had joined.
- `at` stays `liurnia` at `trusting`: she is wherever she is called up, and the region is nominal there.

## 4. Albus

Both stages hold; his open lines come to 79 at `token_given`.

| Field | Value |
|---|---|
| road at `token_given` | "You hide in what is left of your village in the lake country. You have trusted this Tarnished, and shown yourself to them." |
| greet at `token_given` | "Ah... it is you." / "You came back." / "Is it safe?" |

- The base road's "disguised so that no one finds you" was inherited after he had shown himself.
- His first-meeting greets plead for mercy; at `token_given` he knows who stands there.
- `appearance` ("keeping out of sight") is slightly off once he has shown himself: left, as the first
  meeting's sight.

## 5. Jerren

The five stages hold, and his two ties read as fact once the festival is over, by the news line of his own.
The Engine session's two roads for `at_the_body` and `hunt_done` stand.

| Field | Value |
|---|---|
| what_they_are | "An old swordsman, gruff and plain-spoken, long in the service of the Redmanes' general." |
| road at `after_festival` | "Your general has had his last battle and is dead. You sit in his castle, free of your duty to it, with a matter of long standing to take up." |
| greet, from `after_festival` on | "Well met, warrior." / "Hah! There's a fighter." / "Good to see you standing." |
| allegiance | "Radahn, the general of the Redmanes, for as long as the general lives" |
| stirs, second | "a warrior come before him" |

- `what_they_are` had him speak for the castle after he had left it.
- At `after_festival` the base road ("speak for it to whoever gets in") was inherited while his own line said
  he was free of his duty. The line was all state: it becomes the stage's road, and the own line
  `after_festival` ends.
- `allegiance` named the general without limit; after the festival he says he is bound no longer.
- The greets from `after_festival` on assume no earlier meeting: he can be met first after the general has
  fallen. `at_the_body` and `hunt_done` share them.

## 6. Gurranq

The refusals at the first meeting, in the fit and at his leaving stand, and so does the line at `calmed`.

| Field | Value |
|---|---|
| road at `fed` | "You keep the sanctum at the far end of the heights, hungry for Deathroot, which you call only Death. This Tarnished feeds you, and you repay each feeding." |
| greet at `calmed` | "Tarnished... thou hast come." / "Hrr... hast thou brought it?" / "Hast thou more?" |
| subjects | "his hunger, and what feeds it" / "the sanctum he keeps" / "repayment for what he is brought" |

- **Lore's own fault (P27):** the base road's "no words, only growls" was inherited at `fed` and `calmed`,
  where he speaks. The state moves into a road at `fed`; the own line `fed`, which said the same, ends.
- A stage's seeds are not known to inherit: `calmed` repeats the `fed` set, or he falls back to growls there.
- One subject stood where a shipped persona needs three.

## 7. Tanith

The stages hold against her page, and the letters' line keeps its guard. Four things change, and one is
missing.

| Field | Value |
|---|---|
| what_they_are | "The lady of Volcano Manor, gracious in manner and wholly sure of her house's cause." |
| journey_title at `joined` | "A place in the house" |
| journey at `joined` | "She took the Tarnished into her house, and gave them the key to its drawing room." |
| self, since `lord_told`, level 2 | "Your lord is Rykard, who truly rules the house: he scorned to contend with others for the little grace the Erdtree deals out, and raised the house against it, heresy or no." |
| self, during `lord_told` or `audience_offered`, level 2 | "You have told this Tarnished so, and that one who keeps to the house's path will one day be brought before him." |
| road at `lord_fallen` | "This Tarnished has beaten your lord. You hold that he cannot die and will return the stronger, and thank them for the lesson; you mean to leave the house soon." |
| greet at `at_the_body` | "Tarnished." / "Leave me to this." / "Not now." |
| allegiance | "Volcano Manor's cause against the Erdtree" |
| deflections | "That is not a matter I will speak of." / "In good time, perhaps." / "Let us speak of something else." |
| voice.deflection | "Sets the question lightly aside, and turns the talk elsewhere." |
| stirs, first | "a newcomer before her" |
| line for the player, the first letter's talk (waits: no stage) | "She said the letter waiting on the table set out the house's task, the hunting of another Tarnished, and that she would pay for it." |

- **Lore's own fault (§29):** the `lord_told` line was `since`. From `lord_fallen` on it still said that the
  Tarnished "will one day be brought before him", and on a path where the lord falls with nothing told it said
  "You have told this Tarnished". It is split: who her lord is, which is state, and what she has told, which
  holds at `lord_told` and `audience_offered` only. So her lord's name is open to her at `lord_fallen` even
  where she told nothing; tolerable, since the Tarnished has fought him by then.
- The `lord_fallen` road said "you have thanked them"; the stage is the world's and opens before she has
  spoken. It now holds before the talk and after it.
- At `joined` the line for the player told of the letters; she gives a key at joining and speaks of the task
  only once the letter is read. The letters' line for the player waits, as Seluvis's letter does: the first
  letter's talk has a flag and no stage.
- `what_they_are` seated her in the hall, and `allegiance` named the house she keeps, at a vigil for which she
  has left it. Two deflections and the voice's deflection turned the talk to the house.
- At `at_the_body` she does not beckon, and her welcome is false there.
- **Missing, and not in this sheet:** her talk about her daughter (the true face seen, the daughter's
  troubles, a draught of forgetting given for her, and what follows either way). No line of the track holds
  it. It is a batch of its own, to be drafted and read as §29 was.

## 8. Questions for the Engine session

- **Do a stage's seeds inherit?** The values above assume they do not, and name each stage a set is for.
- **When is a line for the player shown on a stage the world sets?** `after_festival` and `lord_fallen` open on
  a world stage, and Tanith's line tells of what she said. If "seen" can come before she has spoken, the line
  wants the talk's flag.

## 9. The review name

`P28-the-mid-game-six-tracks`, for the six persona files and the six knowledge files, once these values are in.

## Checks

- Every value within its cap, by script: roads at most 30 words, lines for the player at most 48, titles at
  most 5, subjects at most 10 words and 50 characters, own lines within 80 at every stage.
- Every `since` line asked of each later stage, entered or not: Tanith's is the one that failed.
- The second reader's findings on batch 26: taken, but for the closing stage for Seluvis (held with the
  bodies) and two it called tolerable or minor itself, which are recorded above.
