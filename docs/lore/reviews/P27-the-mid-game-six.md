# Review sheet: the six mid-game profiles at their first stage (P27)

A record, not a request: Lore wrote and reviewed these itself, as the owner delegated on 2026-12-04 (O194).
Nothing is changed in a persona or knowledge file by Lore: the Engine session applies it.

Read at the Engine session's head 8c18d178: the profiles of Seluvis, Latenna, Albus, Jerren, Gurranq and Tanith,
each an unbound draft at its first stage only, from Lore's notes. Their stage tracks follow this sheet, from
tracks.md §29. Each file was read field by field against the character's own wiki page, read in order, and
against what the engine records the character as knowing (the unlock goldens). A second reader read the six
files and every proposed value against the same pages (batches 23 and 23b), and each of its findings was checked
on the page before it was taken.

## 1. What was read, and what the reading rests on

- **The build** on 8c18d178: no warnings; 56 of 56 tests; the release lint shows six errors, each the pending
  review of one of the six, which this sheet's name clears.
- **The pages**, top to bottom: `Preceptor_Seluvis`, `Latenna`, `Albus`, `Witch-Hunter_Jerren`,
  `Gurranq_Beast_Clergyman`, `Tanith`. The first check of 2026-12-06 had read for facts, not for the order of each
  one's talk; tracks §29 holds what that changed in the stage lines, and this sheet what it changes at the first
  meeting.
- **What each is recorded as knowing:** every unit open to each of the six at any of the eleven test states, read
  for a line that tells the character's own deed or nature as hearsay, or that the character keeps to tell.
- **Fields read at every stage** (WHY§1214) cannot yet be read against stages that are not built. Where a value
  is true at the first meeting and stops being true later, this sheet says so, and the track's sheet settles it:
  these fields have one value for every stage (a stage has its own road, `identity` and seed lines only), so
  they are reworded there to hold throughout, as on the earlier sheets.

## 2. Seluvis

He is first met as a sending in his lady's tower, and only then in his own. And he is a preceptor in sorcery who
serves her: nothing on his page makes him preceptor to her.

| Field | Value |
|---|---|
| `role` | "a preceptor in sorcery, in the service of the lady of the Three Sisters" |
| `claims` | "Says he is a preceptor in sorcery who serves the lady of the Three Sisters, and that her new servants are hardly worth his notice." |
| `allegiance` | "Ranni, the witch of the Three Sisters, whom he serves" |
| `personality` | "Condescending and calculating. Speaks down to those beneath him, takes offence easily, and weighs everyone by their use to him." |
| `road (base)` | "You are a preceptor in sorcery, serving the lady of the Three Sisters, with a tower of your own among them. One of her new servants stands before you." |
| `where (base)` | "among the Three Sisters" |

- `where` and the road said "in your tower": false at the first meeting, which is in hers. Both now hold in
  either place; his own tower returns with the track's stages.
- "Scheming" leaves `personality`: no field may hint that an errand of his is more than an errand, and a model
  told that he schemes will supply a scheme. "Calculating" carries the manner.
- `role`, `claims` and `allegiance` said "preceptor to the lady" or "serves as preceptor": the title is his, in
  sorcery; the service is hers. `what_they_are` stands ("holds the title of preceptor").
- **A tie behind `false`:** `lore.powers.fingers.two_fingers#chosen`. As one of the learned he would hold that the
  Fingers choose a few and give each a shadow: his own lady's secret and her road's reveal, kept from Iji for the
  same reason (B21).
- For the track: his greeting "Another of her servants." is the first day's only (sets by stage, as sheet P24).
- The file's opening comment still says "the favour he asks": the errand is a task set to an inferior (§29).

## 3. Latenna

She sits before the shack, not in it. Her first words are an accusation: a Tarnished has taken from her
already, and she has no token for another. Nothing on her page makes the slaughtered village hers.

| Field | Value |
|---|---|
| `summary` | "An Albinauric archer who sits beside a dead wolf before a shack by the lake, bitter and wanting nothing from strangers." |
| `what_they_are` | "An archer of the Albinaurics, sitting beside a dead wolf before a shack by Liurnia's lake, who wants nothing to do with a stranger." |
| `personality` | "Bitter and mistrustful towards any Tarnished she has no cause to trust: meets them with contempt and gives nothing away. Courteous and grave with one she trusts." |
| `honesty` | "guarded: says little, and trusts no Tarnished without proof" |
| `claims` | "Says a Tarnished has already taken from her, that she holds no token such as he demanded, and asks what more they want of her." |
| `stirs, first` | "a Tarnished drawing near" |
| `greet` | "What is it now?" / "Another Tarnished." / "Keep your distance." |
| `road (base)` | "You sit before a shack by the lake, reached only through a cave, beside the body of your wolf. You want no company." |
| `where (base)` | "before a shack by the lake, beside your dead wolf" |
| `self, at the base stage only, level 1` | "A Tarnished took your wolf from you, and you expect no better of the next one." |

- `personality` now holds before and after she trusts. `summary`, `what_they_are` and `claims` are the first
  meeting's and stop being true when she joins as a spirit: for the track's sheet (§1).
- Her `claims` may speak of the token: she speaks of it herself, unasked, and it is true that she holds none.
  Who the Tarnished was stays unnamed, and his byname is in no field.
- **A line of her own** (`self`, at the base stage only, level 1): what was done to her, which the first
  meeting turns on and no library line holds. At the base stage only, because `trusting` is at 72 words.
- **Ties.** The tie to `lore.places.liurnia.albinauric_village#fate` goes: she set out from the far north, and
  she hears of the village as the lake country does. The tie to `lore.peoples.albinaurics.made_folk` loses its
  `when = ["false"]`: the entry has had its `inside` texts since sheet I2.
- **Seed lines.** Her first greeting was her opening words in the game, by chance; all three are new. She does
  not beckon: the three beckoning lines go if the schema lets a persona have none, and otherwise stay without a
  cue.
- Journey line: tracks §29's ("before a shack").

## 4. Albus

Until he is sure of a stranger he denies everything; then he tells all at once. So he is guarded, not simply
truthful. He is not to be seen at all until his disguise is struck.

| Field | Value |
|---|---|
| `honesty` | "guarded: denies everything until he is sure of a stranger, then tells the truth" |
| `claims` | "Until he is sure of a stranger, denies having anything worth their while, and pleads to be let alone." |
| `greet` | "Mercy, I beg you." / "Please, I mean no harm." / "Oh... a stranger." |
| `self, from the base stage on, level 1` | "Your village has been destroyed, and those of your people still in it have lost their wits." |

- **A line of his own** (`self`, from the base stage on, level 1): what has become of his village, as he tells
  it. With his stage's line (62 words) it comes to 78.
- **Tie.** `lore.peoples.albinaurics.made_folk` loses its `when = ["false"]`, as Latenna's.
- **Seed lines.** No beckoning line, as Latenna. His greetings must not sound while he is still disguised: if
  his rows resolve only once he is uncovered, nothing more is needed; if not, the base stage needs a way to stay
  silent until then. For S1 and S6 to say.
- The file's opening comment says his end is unsettled in our notes: it is settled (§29: his legs are failing,
  as his kind's do), and it stays out of the first-stage fields as before.

## 5. Jerren

Before the festival the castle's gate is shut and he sends a comer off: he does not receive them. What he
says of himself is that he is an old fighter and a witness.

| Field | Value |
|---|---|
| `summary` | "An old swordsman of the Redmanes at their castle in the rot country, loud and plain-spoken, who speaks for the castle to whoever reaches it." |
| `what_they_are` | "An old swordsman among the Redmanes of Redmane Castle, gruff and plain-spoken, who speaks for the castle to whoever reaches it." |
| `claims` | "Calls himself an old fighter past his use, and a witness." |
| `subjects, third` | "the general of the Redmanes" |
| `road (base)` | "You keep to Redmane Castle in the rot country, an old swordsman of the general's, and speak for it to whoever gets in." |
| `greet (base)` | "Hah! A visitor." / "Well met, warrior." / "Got past the gate, did you?" |
| `greet at herald (for the track)` | "Come for the festival, have you?" / "Well met, warrior." / "Hah! Another fighter." |

- His service to the general and his place among the Redmanes stand (`allegiance`, the tag, "of the
  Redmanes"): his page holds them outside his talk (a guest commander of the general's, after a time as a guest
  of the lake's royal house). After the festival he says he is bound to the castle no longer, so
  `what_they_are`, `summary` and `allegiance` are read again on the track's sheet (§1).
- **A line of his own** (`self`, at the base stage only, level 1): tracks §29's line for the time before the
  festival.
- **Two plain ties:** `lore.figures.redmane.radahn#fate` and `lore.places.caelid.redmane_castle#festival`. Both
  reach him as hearsay now, and he was the festival's herald: once the general has fallen he holds them as fact.
- The third greeting was a welcome, which belongs to the festival. `herald` sets its own.
- The file's opening comment says "castellan" is not our sources' word. His page does give him first by that
  title. It stays out of the fields because it stops being true on his road.
- Journey line: tracks §29's.

## 6. Gurranq

Before he is first fed he has no words at all, and when he speaks he never uses the name of what he eats.

| Field | Value |
|---|---|
| `what_they_are` | "A great beast in a churchman's robes, keeping the Bestial Sanctum at the far end of Dragonbarrow, restless with some hunger." |
| `claims` | "Says nothing of himself. Once fed, asks for more of what he calls Death, and promises to repay it." |
| `subjects` | "his hunger, and what feeds it" |
| `stirs` | "the scent of Deathroot" / "a visitor in the sanctum" |
| `deflections, first` | "No... not words. Death." |
| `voice.deflection` | "Growls, and asks again to be fed." |
| `voice.diction` | "Rough and broken, a beast's halting speech, with thee and thy; what he hungers for he calls only Death." |
| `road (base)` | "You keep the sanctum at the far end of the heights, restless with hunger for Deathroot. For a comer who brings none you have no words, only growls." |
| `greet (base)` | "Hrrr..." / "Grrh..." / "Rrh." |
| `beckon (base)` | "Hrr..." / "Grr." / "Rrrh..." |
| `greet at fed (for the track)` | "Tarnished... thou hast come." / "Hrr... hast thou brought it?" / "Hast thou more?" |

- **The base stage takes `chat = "refuse"`** (the Engine session agrees, K152): talk gives a notice until `fed`.
  Its seed lines are growls; `fed` sets worded ones.
- `subjects` and `stirs` on the restless dead and on the sanctum go: on his page he speaks of his hunger, of
  Death, and later of a sin, and of nothing else. What he holds of the dead stays in `[belongs]`.
- `what_they_are` no longer says that he asks something of whoever comes: at the first meeting he asks nothing.
- **Six ties behind `false`**, each a line that would tell him his own deed or nature as hearsay (the note's
  Later line of 2026-12-06, which the draft missed): `lore.powers.death.sealed` and `#stolen`,
  `lore.peoples.clergy.godskins` and `#queen`, `lore.places.depths.roots#prince`,
  `lore.places.dragonbarrow.sanctum#beast`.
- For the fit, the alias `gurranq.fit` (K152) is taken.
- Journey line: tracks §29's.

## 7. Tanith

At the first meeting she speaks of the house and its cause, and of no lord: she tells of him after the second
hunt. What the house's champions do she tells only one who has joined and read the first letter.

| Field | Value |
|---|---|
| `claims` | "Says the house stands against the Erdtree and the Fingers, and welcomes those who would fight beside it." |
| `honesty` | "guarded: gracious, and says of the house's work only what a guest has earned" |
| `allegiance` | "Volcano Manor, the house she keeps, and its cause against the Erdtree" |
| `subjects` | "the house and its cause" / "doubts about grace and the Fingers" / "what the house asks of its guests" |
| `stirs` | "a newcomer in the hall" / "talk of the house's work" / "doubt of the Erdtree" |

- `allegiance`, `subjects` and `stirs` named her lord. A stranger is told of the house and its cause; the lord
  enters with the track's `lord_told`.
- **Three ties shut at this stage.** `lore.places.volcano_manor.house#lord` behind `false`: she holds his name
  until she tells it, and after his fall the library's line that he is dead must never be hers (§29). The track
  opens it with `during('lord_told')` and `during('audience_offered')`. Her two ties on the house's hunts
  (`lore.peoples.recusants.hunters_of_kin` and `#letters`) take `when = ["false"]` too, and open with the track
  on the first letter's talk, where she first speaks of the hunts.
- `honesty` was "truthful ... open about the house's work": at the first meeting she says only that the house
  fights the Erdtree. For the same reason `claims` no longer speaks of reward: that comes with the first letter.
- For her vigil, the world track's own alias (`tanith.devouring`, K152) is taken; her stages after the general's
  and her lord's falls read the world's stages, and need no alias.

## 8. Read and left as they are

- **Seluvis:** title, tag, register, deflections, subjects, stirs, summary, appearance, `what_they_are`, honesty,
  the voice block, both seed sets, `[belongs]` (its two ties and four kinds), mood, the journey line.
- **Latenna:** tag, register, address forms, deflections, subjects, the other two stirs, appearance, role,
  `allegiance`, the voice block, kinds, mood.
- **Albus:** tag, address form, deflections, subjects, stirs, summary, appearance, role, `what_they_are`,
  personality, `allegiance`, the voice block, his two ties to the village, the road, `where`, mood, the journey
  line.
- **Jerren:** tags, address forms, deflections, the other subjects, stirs, appearance, role, personality,
  honesty, `allegiance`, the voice block, the beckoning lines, `[belongs]` as it was, `where`, mood.
- **Gurranq:** register, address form, the other two deflections, summary, appearance, role, personality,
  honesty, `seeks`, `allegiance`, the cadence, `where`, mood, his one kind.
- **Tanith:** tags, register, address form, deflections, summary, appearance, role, `what_they_are`,
  personality, the voice block, both seed sets, kinds, the road, `where`, mood, the journey line.
- **The appearances are thin** ("A sorcerer of haughty bearing.", "A lady of grace and composure."): our notes
  hold no look for either, and none is invented here. They wait for a description from play.

## 9. The review name

`P27-the-mid-game-six`, for the six persona files and for the three knowledge files the own lines make
(Latenna's, Albus's, Jerren's).

## Checks

- Every proposed value within its limit: roads at most 30 words, each seed line at most 20.
- Stage sums of open `self` lines with these lines in: Latenna's base stage 14; Albus 78 at his one later stage;
  Jerren's base stage 38.
- The second reader's findings: all taken but one, which it withdrew on reading the page's own account of
  Jerren (his service to the general and his tag stay).
- Not checked here: how any of the six sounds in a model's mouth. That is the Engine session's model run, and for
  none of them is it a condition of this sheet.
