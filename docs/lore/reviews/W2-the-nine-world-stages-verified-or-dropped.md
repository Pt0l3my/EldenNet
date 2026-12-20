# W2: the nine world stages, verified or dropped

2026-12-19. Asked by the Engine session (K247): for each of the nine world stages, what in the game should
turn its flag and when, what counts as verified and what shows the lead wrong, where a condition is doubtful as
written, and whether a stage that cannot be shown in the owner's game soon stays Unknown or is dropped. Read for
it: `world/stages.toml`, the flag catalogue's nine entries, MEM §12.4 and §12.12, ER05 §7, ER07 §2.3 to §2.5, the
capture plan's §5.1 and §5.2, and what reads each stage in the shipped content, at 7153eebd. The order of events
in play was checked against the wiki's pages (O206); nothing is quoted from them.

Values and grounds only. The capture plan already holds each expectation's form (the Mark, the edge, the window,
`then_stays`); this sheet is what a person watching the owner's evening needs to know of the game to read the rows.

## 1. What holds for all nine

**Verified**, for a foe's flag: unset through everything before the fight, the tries the Tarnished loses
among it; one rise in the moments after the foe falls for good; still set after the next rest, the next load and
the next evening. For the two story flags, the same about their event.

**The lead is wrong** if any of these shows: no rise in the episode where the foe falls; a rise before it (at
the fog, at a first sight, at a change of phase, at a lost try); a rise at another foe's fall; for a foe, a rise
only at the next rest or load; a fall back to unset later. For the two story flags the moment of the rise is
itself the finding (the plan sets them no window): a rise that comes only with the next load is true but late,
and §3 says what follows. The ids that moved in the same moments go in the record either way, which is how a
wrong lead shows its right neighbour.

**Four of the seven foes have a second form in the one fight**, and the flag must not rise at the turn. Two
have a second bar: the academy's queen (a first fight in her hall, then a second in another place, with a scene
between) and the manor's lord (the great serpent, then the lord himself). Two turn within the one bar: the black
blade (he begins as the sanctum's beast and becomes the blade part-way down) and the castle's lord (a scene in
mid-fight). The red general leaves the field in mid-fight and comes back down out of the sky: that is no fall of
his, and it is not the star.

**Two foes have a namesake**, fought elsewhere, whose fall must leave the flag unset: the capital's king meets
the Tarnished first as the castle's gatekeeper, under another name, and again on the road up to the capital; the
blood lord's name is also borne by a foe in the vaults beneath the capital. Rows for those fights are worth as
much as the rise itself. If the owner plays the expansion, its last foe bears the red general's name: a third
such row, outside this sheet's nine.

**What no evening can show: the next cycle.** A world stage may use only a flag that resets when a new cycle
starts (W3), and `ng` is `unknown` on all nine. That needs one recording across the start of a new cycle, which
the owner's game will not reach soon. It is a gate of its own beside this sheet: yours to say how it is held.

## 2. The nine

Each entry: the deed and where; what must come first; when in a playthrough; what the rows should show; what
reads the stage in the shipped content, which is what dropping the stage would cost; and what reads the flag
itself, past the stage, which a failed lead would also take (§4).

### `castle_fallen` (`boss('godrick')`)

- **The deed:** the lord of the castle on the cliffs falls in his hall at the castle's top.
- **First:** the castle's gatekeeper on the bridge below. No rune, no key.
- **When:** the first great foe of most playthroughs, a few hours in. He can be passed by altogether (a path
  round the cliffs leads north), so a player may hold later stages with this one unset.
- **Rows:** unset at the gatekeeper's fall (his is the neighbour id); unset at the scene in mid-fight; the rise at
  the end.
- **Read by:** stages of Gostoc, Nepheli and Rogier; news of those three, Kenneth, Kalé and Varré; two knowledge
  files.

### `queen_fallen` (`boss('rennala')`)

- **The deed:** the academy's queen is beaten in the great library, at the end of her second fight.
- **First:** the academy's key, and the foe that guards the way up to the library.
- **When:** early to middle; often the second great foe. Can be left undone for the whole game.
- **Rows:** unset at the end of the first fight and through the scene; the rise at the end of the second. One
  thing only this stage has: **she is not dead**. She stays in the library afterwards and can be spoken to, so
  "stays set" must be shown with her standing there. Our line says brought low, not slain, and that is right.
- **Read by:** Sellen's stake; one knowledge file.

### `general_fallen` (`boss('radahn')`)

- **The deed:** the red general falls on the dunes beyond his castle, in the festival's battle.
- **First:** the festival must be under way. It starts once the Tarnished has reached the plateau or come far
  enough along the witch's errand, and then the castle's host opens the battle.
- **When:** middle. A player bound for the plateau by the lift may fight him late or never.
- **Rows:** unset while the festival is prepared and when the battle opens; unset when he leaves the field in
  mid-fight; the rise at his fall. The festival's own flags (ER07 §2.4) are worth watching in the same rows.
- **Read by:** stages of Alexander, Blaidd, Diallos, Jerren and Sellen; news of Alexander, Blaidd, Jerren and
  Ranni; three knowledge files. The most widely read stage of the nine. **The flag itself:** with the blood
  lord's, the gate of the expansion's two regions in the floors file.

### `star_fallen` (`flag('story.star_fell') && world('general_fallen')`)

- **The event:** in the scene straight after the general's fall a star comes down, and a crater opens in the
  woods of the grassland's east.
- **First:** the general's fall; nothing else.
- **Rows:** the flag unset through the whole fight, his return out of the sky among it; then its rise, and
  **when**: with his flag, after the scene, or only at the next load. Still set after travel to the crater and
  after the next rest. The two neighbour ids for other falling stars watched for any rise.
- **The doubt in the condition** is in §3.
- **Read by:** Ranni's stage; news of Blaidd, Kalé and Ranni; one knowledge file. **The flag itself:** one of
  the two ways the floors file opens the depths, and two conditions of the library's entry on the depths.

### `manor_lord_fallen` (`boss('rykard')`)

- **The deed:** the lord the manor serves falls deep inside the mountain, at the end of his second form.
- **First:** a way to him: the lady's audience after the house's hunts, or the road through the manor's hidden
  town and temple. No rune.
- **When:** middle, and optional: many players never fight him.
- **Rows:** unset at the serpent's fall; the rise at the lord's. After it the house empties at the next rest or
  load: that is other flags moving, and this one must stay as it is.
- **Read by:** stages of Bernahl and Tanith; news of Bernahl, Gideon, Patches and Tanith; one knowledge file.

### `capital_king_fallen` (`boss('morgott')`)

- **The deed:** the capital's king falls at the foot of the great tree.
- **First:** two great runes to enter the capital, then the city itself and the golden shade that bars its upper
  ways.
- **When:** late middle. Every playthrough that goes on must do it.
- **Rows:** unset at both fights with his other guise (the castle's bridge, and the road up to the capital, if
  the owner meets him there); the rise at his fall in the city.
- **Read by:** news of Gideon, Melina and Nepheli; one knowledge file. No stage reads it. **The flag itself**
  is the widest bar in the content: the floor of spoiler level 3, the gates of three late regions, and fourteen
  conditions in twelve library files. Of the nine flags it is the one most worth an evening.

### `blood_lord_fallen` (`boss('mohg_lord')`)

- **The deed:** the lord of blood falls in his palace under the earth.
- **First:** a way in: the token his knight gives at the end of his errands, or a gate in the far northern
  snowfield, which is reached only with both halves of a second, hidden token for the great lift.
- **When:** late, and optional: reachable in the middle only by the knight's token.
- **Rows:** unset at the fall of his namesake in the vaults beneath the capital; the rise at the palace.
  If the owner fights only one of the two, the row shows which of them the id belongs to.
- **Read by:** Gideon's tie alone. **The flag itself:** with the general's, the gate of the expansion's two
  regions, and one condition of the library's entry on the lands under the earth.

### `erdtree_burned` (`flag('story.erdtree_burned')`)

- **The event:** at the giants' forge in the far mountains the great tree is set alight: by the Tarnished's
  companion, or by the Tarnished alone where they carry the frenzied flame. Scenes follow, and the Tarnished wakes
  in the falling city.
- **First:** the fall of the fire giant who guards the forge; before that, the capital's king and the second
  great lift.
- **When:** late. Every playthrough that goes on must do it, and there is no way back to before it.
- **Rows:** unset at the giant's fall; the rise at the lighting, before any play in the falling city. Still set
  there, and at the next visit to the Hold, **which must be seen burning with the flag already set**: four stages
  and the Hold's library line rest on that order.
- **The doubt in its meaning** is in §3.
- **Read by:** stages of Enia, Gideon, Hewg and Roderika; news of those four and the prisoner; one knowledge
  file, and the Hold's library line, which reads the flag itself.

### `capital_ashen` (`boss('maliketh') && world('erdtree_burned')`)

- **The event:** the black blade falls at the end of the falling city; a scene follows, and the Tarnished is
  set down in the capital, now buried in ash.
- **First:** the lighting of the tree, which is the only way into the falling city.
- **When:** the last stretch before the end.
- **Rows:** unset when the sanctum's beast turns into the blade; the rise at the blade's fall; the ash seen on
  arrival with the flag already set. Whether another id marks the ash itself is the finding the plan asks for.
- **The doubt in the condition** is in §3.
- **Read by:** stages of Enia, Gideon, Hewg and Roderika; one knowledge file. No news segment: two of the four
  stages refuse talk (Enia's, Gideon's) and the other two read it only as a change in the Hold.

## 3. Where a condition is doubtful as written

**The star: `flag('story.star_fell') && world('general_fallen')`.** The lead has the star's flag set in one
group with the general's own (ER07 §2.4), so three outcomes are possible.

| The rows show | Then |
|---|---|
| The star's flag rises after the general's, at the scene or just after, and stays | Right as written. The `&&` costs nothing and guards the meaning |
| It rises in the same moment as the general's and stays | Still right as written, but the stage tells nothing the general's does not: the two are one event in the save. Keep it: it is the one that reaches everyone under a sky as fact |
| It rises only with the next load, and stays | True but late: the star is told one load after the sky showed it. Right as written; record the delay |
| It rises in mid-fight, when the general comes down out of the sky | A rise before the event: the alias fails as the star's and stays Unknown. Until then the `&&` is what keeps a lost fight from showing a fallen star |
| It never rises, or falls back (a map swap may be turned off again) | The lead is wrong or unfit. MEM §12.4 already says what follows: the stage becomes the general's fall alone, and only with the crater seen in the same run. The depths' gate and the two library conditions that read the flag itself must then be re-keyed with it: they have no `&&` beside them |

So the row to look at first is the star's flag when the general comes down out of the sky in mid-fight. If it
rose there, a Tarnished who then lost the fight would hold a fallen star with the general alive; the `&&` guards
against exactly that, and is the reason to keep it for as long as the flag stays in the condition.

**The burning tree: what the flag means.** Our line says the tree has gone up in flames, and four stages have
the Hold burning from the lighting on. The lead's sources give the flag the same sense, but beside it stand three
map swaps for the tree on fire in greater and lesser blazes (ER07 §2.3), and in play the tree burns in two
steps: it catches at the forge, and it burns down after the black blade falls. If the flag rose only at the
second step, `erdtree_burned` and `capital_ashen` would arrive together and the Hold's people would speak as
before the fire through the whole falling city. So the row that matters is the rise **at the lighting**. If it
comes late, the right id is among the neighbours that moved at the lighting (the map swaps, the forge's own
flags), and the stage takes that one.

**The ash: `boss('maliketh') && world('erdtree_burned')`.** If both leads are right the `&&` is redundant:
there is no way to the black blade but through the lighting. It is there because his flag is "a lead, likely
only", and it guards the meaning should that id be another's. Keep it. The rows need his rise at the blade's
fall and the ash on arrival; if the plan's wide watch finds an id that marks the ash itself, that id is the
better condition, with the foe's flag as its witness.

**The two namesakes** (§1) are the other place a condition could be right in form and wrong in meaning: the
king's flag rising at the bridge fight, or the blood lord's in the vaults. Each would show a stage of spoiler 2
many hours early. They are the rows to look at first.

## 4. If it cannot be shown in the owner's game soon

Unknown is safe by itself: an unverified alias hides content and never shows it (MEM §6.4). What Unknown costs is
staleness, where a character goes on speaking as before an event the player has seen. Dropping costs everything
that reads the stage. So the recommendation turns on who would be left speaking stale, and on what a drop takes.

**A stage and its flag are two things.** Five of the nine flags are read past their stage (§2): by the floors
file, as the bar of a spoiler level or the gate of a region, and by the library's own conditions. Dropping a
stage leaves those readers standing on the same unverified flag, where they stay shut, which is safe. A flag
whose lead **fails** is another matter: every reader of it must be re-keyed, not only the stage. By that count
the capital king's flag is the heaviest of the nine, then the star's, then the general's and the blood lord's
together.

| Stage | Soon in the owner's game? | If not | Why |
|---|---|---|---|
| `castle_fallen` | Yes: the first great foe | Keep Unknown; never drop | Three characters' stages and six news lines; the pilot's own example |
| `queen_fallen` | Likely | Keep Unknown | Cheap either way: one stake reads it, and silence leaves a rumour unsaid |
| `general_fallen` | Likely, once the festival starts | Keep Unknown; never drop | Five characters' stages hang on it; no stage can be re-keyed without it |
| `star_fallen` | With the general | Keep Unknown; if the lead fails, the fallback of §3 | Ranni's road turns on it |
| `manor_lord_fallen` | Only if the owner takes the manor's road | Keep Unknown | Staleness is small: the house empties at the next load after his fall, so those who would speak stale are mostly gone |
| `capital_king_fallen` | Later in the same run | Keep Unknown; never drop the flag | No stage reads the stage, and silence leaves three news lines unsaid; but while the flag is Unknown the whole of spoiler level 3 and three late regions stay shut, which is safe and thin for a player that far in |
| `blood_lord_fallen` | Perhaps never: optional and late | Keep Unknown; **the one stage to drop** if a release needs every alias verified and no run has shown it | Only Gideon's tie reads the stage; a drop takes one line. The flag has two more readers (the expansion's gate, one library condition), which fall with it |
| `erdtree_burned` | Late in the same run | Keep Unknown; never drop | Four stages and the Hold's line; staleness here is the worst of the nine (the Hold burns and its people speak as before), but only for a player that far in |
| `capital_ashen` | At the run's end | Keep Unknown | While it is Unknown, Hewg and Roderika speak as at the burning, not as at the Hold's failing: stale, but true to the stage before. Enia and Gideon would stay at their burning stages too, and by then the game has taken both from the Hold |

In one line: **keep all nine as Unknown until shown; drop none now.** At a release that holds to "verified, or
dropped", the blood lord's is the only stage cheap to drop; the capital king's flag, the tree's and the ash are
the three that need a late run, the owner's or a tester's, before that release, because what reads them cannot
be re-keyed.

**An order for the owner's evenings**, as the game allows it: the gatekeeper and the castle's lord (the first
namesake row and the first stage); the academy's queen; the general and the star in one evening; then, as the
run goes, the manor's lord if taken, the capital's king, the vaults' namesake and the palace if taken, the forge,
the black blade.

## Checks

- Each condition as quoted is the one in `world/stages.toml` at 7153eebd; each count of readers is from a
  search of the personas and the knowledge files at that commit.
- No game text and no item name; foes and places are told by place and deed.
- Read by the second reader (batch 35): eight findings, two of them false claims, all taken. Its largest: five
  of the nine flags are read past their stage, by the floors file and the library, so a failed lead costs more
  than its stage; and two, not three, of the ashen capital's four stages refuse talk. The mends were not read
  again.

## Later (2026-12-20): the watch's first run in the owner's game

The Engine session sent what the Lodestar watch read in one run of the owner's (K278): the 104 watched world flags
(110 to 112, 118 and 300 to 399) all answered, none set at the start or the end, none changed. The save had five
foes' "defeated" flags set from the start and gained a sixth in the run. Three of the five came with their whole
row: the castle's gatekeeper (9100), the castle's lord (9101) and a foe of the academy under 9117. Asked: are the
world flags not what the notes take them for, or has this journey passed none of them?

**Reading: it has passed none of them, and that is what this sheet expects.** Every watched world flag with a lead
belongs to an event later than anything this save has done.

- **310 to 312, the star:** it falls after the red general, and his flag (9130) is not among those set.
- **110 to 112, 118, 300 to 302, the forge and the burning tree:** past the capital's king and the giant on the
  mountaintops, far ahead of this save.
- **320 and 370, the tower turned over:** far along Ranni's road, past the general too.
- **330:** the expansion. The rest of 300 to 399 has no lead and no reader in our content.

So the run speaks neither for the leads nor against them: no rise was there to see. It is the first half of §1's
"verified" for the star's and the tree's flags, in a weak form: they are unset in a save where the gatekeeper, the
castle's lord and an academy foe have fallen, and they did not rise at the sixth foe's fall. Label: LIKELY, on our
own leads for what each id is.

What the run changes for the nine:

- **`castle_fallen` can no longer be shown in this save.** Its flag was set from the start: the lord fell before the
  watch began, and so did the gatekeeper. A flag set from the start agrees with the lead and verifies nothing, since
  both are set and nothing tells which is whose. §4's "Yes: the first great foe" holds only for a new journey: the
  rise needs a fresh character, the owner's or a tester's, played to the gatekeeper and then the lord. Until then it
  stays Unknown, by §4's own rule.
- **The academy's row is LIKELY not the queen's.** Our lead for the queen is 9118; the row seen is 9117, with a
  local flag in the academy's map at the same slot the gatekeeper's has in the castle's (the lesser foe's, by our
  leads there). The academy has a great foe that guards the way to its queen, and this is LIKELY that one. If 9118
  was read and unset, the queen is still ahead in this save and hers is the next rise to watch, with 9117's row as
  the neighbour that must not be taken for it: a namesake of place, to add to §1's two. SPECULATION, until a row
  shows it: the queen's local pair sits where the castle lord's does.
- **The order of evenings**, for this save: the academy's queen, if her flag is unset; then the general and the star
  in one evening; the castle's lord only in a new journey.

**Later the same day (K283):** the watch had the queen's flag (9118) on its list; the game answered for it, and it
was unset from the first reading to the last, with no change. So in this save the academy's queen has not fallen:
the row seen under 9117 is another foe's, as read above, and hers is the next rise to watch. FACT, for what the
watch read; what 9118 is stays our lead until that rise.

**Later the same day (K299):** the watch's next round read all 104 world flags again: every one answered, none
set and none changed. Nothing new: no great foe fell while it watched, so no rise is shown yet. FACT.
