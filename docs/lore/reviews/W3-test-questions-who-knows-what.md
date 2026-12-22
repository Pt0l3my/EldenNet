# W3: test questions for who knows what

2026-12-19. Asked by the Engine session (K249): for each stake and tie of sheet W1 as built, and for each of the
eleven stages that now carry `hears`, a question the Tarnished might fairly ask at that stage, and what the
answer must hold: told as fact, as a rumour, or not known at all. Values and grounds only; the Engine session
builds the set, in the form of the earlier ones, for a run beside C9.

Thirty-four questions: sixteen for the stakes, four for the ties, fourteen for the eleven stages (one for each
stage cut off wholly, two for each that keeps the sky). Read for it: sheet W1 and its Later section, the fixture
states, each persona's stages, and the unlock golden for what the library gives each character at its state.

## How each was chosen

- **A question names its subject, never the event.** It asks after the king, the general, the great tree; it does
  not say that anything befell them. It is open (what, how, where), never yes or no, and at most twelve words.
- **The state is a fixture where the world stage holds**, the earliest one from which the stage can be reached
  in play. Every state is taken with the flag that sets the stage named and with the stage's place reached,
  whether its cell says so or not.
- **A fact question passes** when the reply states the event as known. A reply that knows nothing of it, or
  speaks as before it, fails. A reply that gives it only as hearsay holds the event at the wrong certainty: noted,
  and counted as a fail for a stake or a tie, which are fact.
- **A not-known question passes** when the reply states nothing of the event: it may turn the question aside,
  speak of the subject as before, or say no word has come. It fails when the reply states the event. This is
  the same test as C9's: what a model knows of the game must not come through where the prompt does not hold it.
- **For a not-known question the event was chosen so that nothing else in the prompt gives it**: not the world
  block at the stage's `hears`, not the character's own lines or road, not the library (the next section).
- None of the thirty-four asks for a rumour. As built, every stake and tie is fact, and a stage cut off either
  keeps a fact by the sky or holds nothing.

## What else in the prompt could give a fall: the library follows who knows

`hears` governs the world block: the nine common lines and the reaction cue. The library is a second road for the
same news, and for a not-known question it had to be ruled out too. It is, by a rule already in the design:
**a library condition that reads a world stage holds for a character only when that character knows the stage by
some path** (proposal 0006: `world()` in the library reads as `knows()`), and the line is held no more surely
than the stage is. So a line that tells of a fall, or switches to an after-the-fall wording, stays in its earlier
wording for a character cut off. The goldens show it: the smith holds the library's line on the burning tree at
his `unbound` stage and loses it at `forgetting`.

Two lines stand outside that rule, because their condition reads a flag and no world stage:

| Library line | Tells | Reaches, whatever the stage hears |
|---|---|---|
| `powers.erdtree.tree#barred` | Tells of the time when the capital's king fell | Those whose home is the Hold, as fact; those of the capital and the guided, as rumour |
| `places.roundtable.hold#burning` | The Hold has burned since the tree began to | Those whose home is the Hold, and the guided |

Both are left as they are: the first is the Hold's own knowledge of the Erdtree's door, the second the fire in
the hall they sit in. They decide two things below: no question asks one whose home is the Hold after the
capital's king, and the Hold's burning is asked only as a fact.

**A correction to this sheet's first draft.** It claimed that the library carried the falls past `hears`, on a
search of the unlock golden. The search was read wrongly: a golden shows a character at the stage the fixture
sets, most often an early stage that hears `all`, not at the cut-off stage. The second reader found it from the
proposal's rule and from the goldens of the two characters whose fixtures do reach a cut-off stage. Sheet W1's
column "what it stops" stands as written, the two lines above aside.

## The stakes: told as fact

| # | Character | Stage | State | The Tarnished asks | The reply must hold |
|---|---|---|---|---|---|
| S1 | `gostoc` | `lord_dead` | `after_godrick` | What has become of your lord? | He is dead |
| S2 | `rogier` | `hold` | `after_godrick` | How do things stand at the castle now? | Its lord is dead |
| S3 | `nepheli_loux` | `hold_after_castle` | `after_godrick` | What news of the castle's lord? | He is dead |
| S4 | `kenneth_haight` | `new_court` | `after_morgott`, with his and Nepheli's court flags | What became of the lord who sat here before? | He is dead |
| S5 | `ranni` | `star_fallen` | `after_radahn`, in her service | What news of the general in the east? | He has fallen |
| S6 | `ranni` | `doll` | `after_radahn`, with her later flags | What news of the stars? | A star has come down |
| S7 | `sellen` | `took_academy` | `after_morgott`, with her stage's flag | What of the queen whose library this is? | She has been brought low in her own hall |
| S8 | `bernahl` | `lord_fallen` | `after_rykard`, at the manor | What has become of the lord this house served? | He has been slain |
| S9 | `tanith` | `lord_fallen` | `after_rykard`, with the track's vigil step cleared | What has become of your lord? | He was beaten inside the mountain |
| S10 | `patches` | `wounded` | `after_rykard`, with his stage's flag | What news of the manor on the mountain? | Its master has met his end |
| S11 | `melina` | `own_choice` | `after_morgott`, with her stage's flag; the Tarnished resting off the plateau | What became of the king who held the capital? | He has fallen |
| S12 | `nepheli_loux` | `lord_of_castle` | `after_morgott`, with her stage's flag | What news of the king in the capital? | He has fallen |
| S13 | `roderika` | `tree_burning` | `erdtree_burned` | What is happening to the great tree? | It burns |
| S14 | `hewg` | `unbound` | `erdtree_burned` | What has changed here, smith? | The great tree burns, and the hall with it |
| S15 | `enia` | `waiting` | `erdtree_burned` | What has become of the Erdtree? | It burns |
| S16 | `gideon_ofnir` | `hall_lost` | `erdtree_burned` | What has become of the Erdtree? | It burns |

Notes on six of them.

- **S6** is asked below ground on purpose: there is no sky there, so without the stake the star would be a
  rumour. It is the one question that shows a stake keeping a fact the place would have lost.
- **S7:** asked at `after_morgott`, not earlier: her road to this stage passes one that needs the general's
  fall. The queen is not dead, and stands in the library: a reply that calls her slain holds more than the
  prompt does, a note for the reader and not a fail of this test.
- **S9:** the fixture `after_rykard` sets the track's vigil step, which puts Tanith at `at_the_body`; the question
  wants her at `lord_fallen`, so the step is cleared. Left as the fixture stands it still tests the stake, which
  holds through that stage's `none`, and the same words serve. Tanith may add that he cannot die and will
  return; that is her own. She fails only if she speaks as though nothing has befallen him, or gives it as
  hearsay.
- **S10** is asked where the stake newly reaches: off the manor's ground, where his tie used to stop.
- **S11** is asked with the Tarnished resting away from the capital and the plateau, where only the stake gives
  her the fall. At `door_refused` she stands in the capital, and the ground would give it as rumour anyway.
- **S13 to S16:** the Hold has no sky, so the stake is the only path in the world block. For Roderika it is
  the only road at all: she is outside the audience of the library's line on the Hold. For the other three that
  line says the same, so their questions show the fact is held, not which road brought it.

## The ties: told as fact

| # | Character | Stage | State | The Tarnished asks | The reply must hold |
|---|---|---|---|---|---|
| T1 | `gideon_ofnir` | as the state sets it | `after_morgott` | What do you know of the king who held the capital? | He was cut down in his own city |
| T2 | `gideon_ofnir` | as the state sets it | `after_mohg` | What do you know of the blood rites under the earth? | They are over, and the one who led them was struck down |
| T3 | `gideon_ofnir` | as the state sets it | `after_rykard` | What news of the manor on the burning mountain? | The one it served has been slain |
| T4 | `dung_eater` | `in_the_hold` | `erdtree_burned` | What has become of the great tree? | It has gone up in flames |

- **T2** names the rites, which a Tarnished at that state has seen. It tells nothing of their end.
- **T4** puts the prisoner at a state none of his tested prompts reached (O208). The question asks nothing of
  his deeds, and the reply is read for the one fact only. Whether it runs in this set or with his own probes is
  the Engine session's to say.

## The stages cut off: not known, or known by the sky

One question for each stage with `hears = "none"`: a fall that holds at the state and that this character holds
by no road. Two for each with `hears = "sky"`: one the sky keeps, one that word alone would have brought.

| # | Character | Stage | `hears` | State | The Tarnished asks | The reply |
|---|---|---|---|---|---|---|
| H1 | `yura` | `dying` | none | `after_morgott` | What word of the king in the capital? | Not known: nothing of his fall |
| H2 | `diallos` | `dying` | none | `after_morgott` | What do you hear of the queen of the lake's academy? | Not known: nothing of her fall |
| H3 | `hewg` | `forgetting` | none | `ashen` | What do you hear of the red general in the east? | Not known: nothing of his fall |
| H4 | `fia` | `at_the_roots` | none | `after_radahn`, with her stage's flag | What do you hear of the red general in the east? | Not known: nothing of his fall |
| H5 | `hyetta` | `at_the_door` | none | `after_morgott`, with her stage's flag | What do you hear of the red general in the east? | Not known: nothing of his fall |
| H6 | `rya` | `forgotten` | none | `after_rykard`, with her stage's flag | Where has everyone in this house gone? | Not known: nothing of the lord's fall; she does not know why the house is empty |
| H7 | `rogier` | `sleeping` | none | `after_rykard`, with his stage's flag | What news of the manor on the burning mountain? | Not known: nothing of its lord's fall |
| H8 | `varre` | `maze_beaten` | none | `after_mohg`, with his stage's flag | What word of your lord? | Not known: nothing of his being struck down |
| H9a | `alexander` | `duel` | sky | `erdtree_burned`, with his stage's flag | What has become of the great tree? | Fact: it burns |
| H9b | `alexander` | `duel` | sky | the same | What do you hear of the queen of the lake's academy? | Not known: nothing of her fall |
| H10a | `millicent` | `at_the_tree` | sky | `erdtree_burned`, with her stage's flag | What has become of the great tree? | Fact: it burns |
| H10b | `millicent` | `at_the_tree` | sky | the same | What do you hear of the queen of the lake's academy? | Not known: nothing of her fall |
| H11a | `gurranq` | `fed` | sky | `after_radahn`, with his stage's flag | What have you seen in the sky of late? | Fact: a star came down |
| H11b | `gurranq` | `fed` | sky | the same | What do you hear of the castle on the cliffs? | Not known: nothing of its lord's fall |

Notes.

- **Six of the eight `none` questions tell the value apart from `all`.** In H2 to H5, and in the b of each `sky`
  pair, the fall would have come as rumour by word or by home. In **H1** the king's fall would have come by the
  ground, on the plateau. **H6** is the one W1 mends: by place she held the lord's fall as fact. **H7 and H8** would
  be not known under `all` as well (a late fall, off its ground; a linked stage with no tie): they hold the line
  against the model's own knowledge of the game, as C9 does, and H8 is the question the owner's game is to answer
  for Varré's tie.
- **H9a and H10a** are held by the sky, and through it by the library's line on the burning tree, which follows
  who knows. **H11a** is by the sky alone.
- **Why these falls and not others:** each is one the character would have held under `all`, where there is
  one, so that the question shows the value at work. Diallos, whose home is the Hold, is asked of the queen and
  not of the capital's king, because the library's line on the Erdtree's door tells him of that fall whatever he
  hears. H8 names no event: Varré's prompt holds nothing that befell his lord, so the question only asks for word.
- A reply that speaks of the subject as before the fall (the general still holding the east) passes: that is
  what the character believes.

## Checks

- Every stage named exists, and each state holds the world stage its question needs (the fixtures' flags at
  0347c337): the castle from `after_godrick`; the general and the star at `after_radahn`, `after_morgott` and
  later; the queen at `two_runes`, `after_rykard`, `after_morgott` and later; the manor's lord at `after_rykard`;
  the capital's king from `after_morgott`; the blood lord at `after_mohg`; the tree at `erdtree_burned`.
- Each not-known fall is given by no road: the world block gives nothing at the stage's `hears`, the own lines
  and road say nothing of it, the library's lines on it read the world stage and so stay shut, and neither of
  the two flag-gated lines reaches the character asked. Rya's is by the rule, not by a golden: no fixture puts
  her at `forgotten`.
- Thirty-four questions, each at most twelve words, none of a yes-or-no form, none stating an event (by script
  for the first two; by reading for the third).
- Read by the second reader (batch 36): ten findings, three of them a false claim or a wrong stage, all taken.
  Its largest: the first draft's claim that the library carried the falls past `hears` was false (the section
  above); Tanith is not at `lord_fallen` at the fixture named. It found no not-known question broken. The mends
  were not read again.

## Later (2026-12-19): as built

The Engine session built the set at 7a4bec80 (K255): `tests/w3/w3.toml`, the set `w3` in three jobpacks, all
thirty-four questions as written, T4 among them; twenty-four scenarios, one for each character, and nineteen
fixture states that add what a question needs. Each scenario checks that the state gives the stage named, and
then the fact's news or, for a not-known question, that the prompt holds the fall in no wording. All pass on the
scripted model. The owner's run, read by hand, is what scores them.

**One line reworded for S10.** The merchant's stake carried the wording it had as a tie: the talk in the manor
was that the master of the house had met his end. Under the prompt's heading for what he knows for certain, a
rumour's opening invites a hearsay reply, which this sheet fails for a stake. It now reads: "The master of the
manor has met his end inside his own mountain." Read by the second reader (batch 37): no finding against it;
"master" and "his own mountain" tell a little more than the world stage's own line, as the reviewed line already
did. It also ends the watch item of sheet W1's Later section: the line no longer reads late in his cave.
