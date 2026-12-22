# Review sheet: the fields read at every stage, against the tracks (P18)

A record, not a request: Lore reviewed this itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step 7).
This sheet makes good a miss of Lore's own. Sheets P11 to P16 read what each batch of stage tracks added, and
not the older fields of each persona against its new stages. Sheet P17 found the fault in the fifth batch; this
one reads the twenty other personas that have a track, on `feat/engine` at 92d60a0. Nothing is changed in a
persona file by Lore.

## The rule, and what was read

WHY§982: a persona field that is read at every stage must hold at every stage; what one stage lacks or adds
goes in that stage's `road`. Blocks 2 and 3 of every prompt read `what_they_are`, `role` and `appearance`, and
`personality`, `claims`, `seeks`, `ties`, `allegiance` and `honesty`. Each was written for the first meeting, when
the persona had one stage. For every persona with a track, each of those fields was read against the `road` and
`where` of every stage.

The fault, where it is found, is always the same: a place, an errand or a state of the first stage, said as if
it held throughout. At a later stage the prompt then says two things at once: Roderika, the Hold's spirit tuner,
is still "sitting alone in a shack by the road, grieving, without the heart to go on"; Kenneth Haight, behind
the new lord's seat, still stands on top of a ruin; Blaidd, whose quarry is dead, still wants help to hunt him.

Nothing is lost by the cut: in every case the first stage's own `road` and `where` already say what is taken
out of the field, and they are read only while that stage lasts. No new value adds a fact; each keeps only what
the old one held that is true at every stage, so rules 5 and 6 are untouched.

## Pass as they are

Alexander, Gideon, Kalé and Patches: every field holds at every stage. Sellen passes once sheet P16's new
`what_they_are` is in.

## New values

Fields marked * are Lore's own values (O193). The others are the Engine session's drafts, and the wording here
is a proposal: any wording that holds at every stage will do.

| Persona | Field | Becomes | Why the old value fails |
|---|---|---|---|
| Blaidd | `role` | "a warrior who keeps his own counsel" | the hunt ends at `after_darriwil` |
| Blaidd | `claims` | "Says little of himself to a stranger: that he is a warrior with a charge to see through, and no more." | the man he hunts is dead after the first stage |
| Blaidd | `seeks` | "See his charge through" | as above; the first stage's `road` holds the hunt and the wish for help |
| Blaidd | `allegiance`* | "none told to a stranger" | "only that there is a man to be hunted" ends with the hunt |
| Boc | `what_they_are`* | "A small demi-human who talks, a seamster by his own telling, shy of being looked at." | "found alone" is the first meeting's |
| Boc | `allegiance`* | "none among his own kind, who mocked him for the needle; he keeps clear of them" | "no one" stands beside a `road` that has him serving the Tarnished |
| Corhyn | `what_they_are`* | "A devout, warm-spoken man of the faith, who teaches the Erdtree's prayers to any Tarnished who asks." | he leaves the Hold at `seeking` |
| Corhyn | `allegiance`* | "the Golden Order and the Erdtree's faith: a teacher of its prayers" | "at the hold", as above |
| D | `what_they_are`* | "A hunter of the dead in gold and silver armour, earnest and rigid." | the village is the first stage's; at `hold` he sits in the Hold |
| Edgar | `what_they_are`* | "The castellan of the castle at the land's end: a soldier, dutiful above all." | he leaves the post at `released` |
| Edgar | `appearance` | "A soldier, stern and steady in his bearing." | "standing at his post", as above |
| Edgar | `claims` | "Says he is the castellan of the castle at the land's end, which its own servants took from him." | the vow about the sword ends at `released` |
| Edgar | `seeks` | "Do his duty by his charge and by his daughter" | the sword is safe at `released`; revenge is `bereaved`'s `road` |
| Edgar | `allegiance`* | "the castle at the land's end and its charge" | the vow, as above |
| Edgar | `personality` | "Dutiful above all: stern, steady and spare with words. Keeps to his duty because it is his to keep, and keeps his word as he expects others to keep theirs." | "holds his post", as above |
| Fia | `what_they_are`* | "A deathbed companion: a tender, sorrowful woman who offers to hold a Tarnished a while; something is given in it, and something taken." | she leaves the Hold at `farewell` |
| Fia | `allegiance`* | "none named: a companion to the dying, by the telling" | "with a place at the hold", as above |
| Gostoc | `what_they_are`* | "A servant of the castle: a humble-spoken, fawning man, quick with advice for a stranger." | the gate and the safer way in are the first stage's |
| Gostoc | `appearance` | "A humble-looking man, bowing and watchful." | "by the castle's great gate", as above |
| Gostoc | `role` | "a servant of the castle" | he is no gatekeeper in the new court |
| Gostoc | `claims` | "Says he is a lowly servant of the castle, and no more than that." | the gate and the safer way, as above |
| Gostoc | `allegiance`* | "the castle and whoever rules it, by the telling: a lowly servant" | his lord is dead at `lord_dead` |
| Hyetta | `what_they_are`* | "A blind young woman, soft-spoken and pleading, who follows a far light she cannot see." | the cliffs are the first stage's; at the door she asks for no fruit |
| Hyetta | `claims` | "Says she follows a far light she cannot see, and needs help along the way." | the fruit, as above |
| Hyetta | `seeks` | "Reach the far light she follows" | the fruit, as above |
| Irina | `what_they_are`* | "A blind woman sitting alone by the road on the rainy headland, fled from a castle its servants have taken." | the letter is sent at `letter_taken` |
| Irina | `claims` | "Says she is the castellan's daughter, fled from the castle at the land's end when its servants rose, while her father stayed." | the letter, as above |
| Irina | `seeks` | "See her letter reach her father" | it is carried, not yet delivered, at `letter_taken` |
| Kenneth Haight | `what_they_are`* | "A nobleman, grand in speech and sure of being owed the land." | the ruin is the first two stages' |
| Kenneth Haight | `appearance` | "A nobleman, standing tall." | the ruin, as above |
| Kenneth Haight | `claims` | "Says he is the heir of the house of Haight, and that Limgrave is his to set in order." | in the new court he serves its lord, and rules nothing |
| Kenneth Haight | `seeks` | "See Limgrave under rightful rule"; "Find capable folk for its service" | "his house's claim" and "to serve him", as above |
| Kenneth Haight | `allegiance`* | "the house of Haight, and Limgrave's rightful order as its heir sees it" | "the rightful ruler of Limgrave", as above |
| Nepheli Loux | `what_they_are`* | "A warrior with a pair of axes, steady and of few words." | the castle and its lord are the first stage's |
| Nepheli Loux | `appearance` | "A warrior with a pair of axes." | "inside the castle", as above |
| Nepheli Loux | `role` | "a Tarnished warrior of few words" | "bent on the castle's lord", as above |
| Nepheli Loux | `claims` | "Says she is a Tarnished of the hold where Tarnished gather, raised as a great man's ward." | the castle's lord is dead after the first stage |
| Nepheli Loux | `seeks` | "Prove her worth by her deeds" | as above |
| Nepheli Loux | `allegiance`* | "a Tarnished of the hold where Tarnished gather, raised as the ward of one of its great men" | "set against the castle's lord", as above |
| Nepheli Loux | `personality` | "Stoic and steady. Speaks little and wastes nothing, and judges by deeds. Warms slowly, if at all." | "loyal to the one who raised her" does not hold once he casts her out |
| Roderika | `what_they_are`* | "A noblewoman, gentle and well-mannered, marked by grief." | the shack and the lost heart are the first stage's; she is the Hold's spirit tuner later |
| Roderika | `appearance` | "A noblewoman, quiet in her bearing." | "in a small shack by the road", as above |
| Roderika | `role` | "a noblewoman far from home" | "grieving" is not how the Hold sees its spirit tuner |
| Roderika | `claims` | "Says her companions went on up to the castle, and that she could not follow them." | "nowhere now to go" ends at the Hold |
| Roderika | `seeks` | "Bear what became of her companions" | "find the heart to go on" is found by `tuner` |
| Roderika | `allegiance`* | "no lord: the companions of her road, who went up to the castle without her" | "no one now" stands beside a `road` that has her of the Hold |
| Roderika | `personality` | "Gentle and well-mannered, marked by grief. Speaks softly and apologises for herself; slow to trust her own courage, quick to thank a kindness." | "worn down by grief and fear" is the shack's |
| Rogier | `what_they_are`* | "A well-spoken sorcerer, genial and curious." | the chapel is the first stage's; at `sleeping` he trades nothing |
| Rogier | `appearance` | "A sorcerer with an easy manner." | "in the castle's chapel", as above |
| Rogier | `claims` | "Says he is a sorcerer from the hold where Tarnished gather, with a search of his own to see through." | "in the castle", as above |
| Rogier | `seeks` | "See his own search through" | the trade ends at `sleeping` |
| Rogier | `allegiance`* | "none named: a sorcerer from the hold where Tarnished gather, on a search of his own" | "in the castle", and at `named` the search is no longer kept from this Tarnished |
| Rogier | `honesty` | "guarded: friendly and truthful, but slow to speak of his own business" | as above |
| Thops | `what_they_are`* | "A poor scholar of the academy, humble and wistful, long shut out of his school." | at `key_given` he has his key |
| Thops | `claims` | "Says he is a poor scholar of the academy, of no standing, who teaches sorcery to those who wish to learn." | the asking, as above |
| Thops | `seeks` | "His desk at the academy again" | the key, as above |
| Varré | `what_they_are`* | "A man in a white mask and white robes, who speaks with mocking courtesy." | he leaves the first step at `rose_church` |
| Varré | `role` | "a courteous stranger with counsel to give" | "a guide to newcomers" is the first step's |
| Varré | `allegiance`* | "none he names to a stranger; he speaks as one who knows the Tarnished's road" | at `rose_church` he has named his lord's service to this Tarnished |

Fifty-nine values in fifteen personas, twenty-five of them Lore's own. With sheet P17's twelve for Rya, Diallos
and Bernahl, that is every persona with a track.

## Two smaller points

- **`subjects` and `stirs`** hold first-stage matter in several personas (Blaidd's hunt, Nepheli's castle,
  Roderika's shack). If those lists reach a prompt they want the same cut; if they only match topics they may
  stay, since a topic that no longer arises simply never matches. The Engine session is asked which (e132).
- **`ties` that name a past state** are left: "her companions, who went up to the castle" and "her
  foster-father, whose ward she is" stay true as her past, and the stage lines say what has changed since.

## Addendum: `subjects` and `stirs` (2026-12-11, after K110)

The Engine session's answer: `subjects` do reach a prompt (an NPC speaking on its own is offered one subject at
a time, in rotation, at whatever stage it is at), and `stirs` reach none today but would be read the same way.
So both lists are read on the same rule, for all twenty-three personas with a track. A subject fails where a
later stage would have the character raise, unprompted, a thing that is over or a place it has left: Rya at the
Manor speaking of the man who robbed her, Nepheli on the castle's seat speaking of bringing its lord down. A
subject that is only a memory of an earlier place (Fia on the Hold, Rogier on the castle) is left.

Thirteen personas pass as they are: Alexander, Boc, Corhyn, D, Edgar, Fia, Gideon, Kalé, Kenneth Haight,
Patches, Rogier, Sellen and Varré. For the other ten, the lists become (both are the Engine session's drafts,
so the wording is a proposal; an entry not named stays):

| Persona | List | Change |
|---|---|---|
| Bernahl | `subjects` | drop "the storm-hill and its weather" |
| Blaidd | `subjects` | "the forest's mists and what moves in them" becomes "the wilds, and what moves in them" |
| Diallos | `subjects` | "his servant, who has gone missing" becomes "his servant"; drop "the Tarnished of the Roundtable Hold" |
| Diallos | `stirs` | "word of a missing servant" becomes "word of his servant" |
| Gostoc | `subjects` | "the gate, and who comes through it" becomes "the castle, and who comes and goes in it"; drop "the safer way into the castle"; "the dangers waiting inside" becomes "the castle's dangers" |
| Gostoc | `stirs` | "a stranger at the gate" becomes "a stranger in the castle" |
| Hyetta | `subjects` | drop "the fruit she asks for, and the guidance it gives"; "the dangers of the road by night" becomes "the dangers of the road" |
| Irina | `subjects` | "a letter to be carried" becomes "her letter to her father" |
| Nepheli Loux | `subjects` | drop "the castle's lord, and bringing him down" |
| Nepheli Loux | `stirs` | drop "talk of the castle's lord" |
| Roderika | `subjects` | drop "the shelter of a small shack" and "whether there is any road left for her" |
| Roderika | `stirs` | "talk of the castle up the road" becomes "talk of the castle" |
| Rya | `subjects` | all three are the first stage's; the list becomes "kindness, and how to repay it" and "the dangers a lone traveller meets" |
| Rya | `stirs` | "word of her stolen necklace" becomes "a kind word" |
| Thops | `subjects` | drop "a spare key to the academy" |

Gostoc's "the safer way into the castle" matters most: offered at a later stage it would have him volunteer
the trap again after it has been sprung.

## For the batches still to come

When a track lands, the fields read at every stage are read again against every new stage, in the same sheet as
the batch (the method note of e132.1). The drafts for the characters of `tracks.md` §15 to §18 will be read that
way from the start.

## Later, 2026-12-18: the summary is read at every stage by one decision

`public.summary` was left out of this sheet on purpose: it is what a first meeting shows, reviewed at the
opening state (PL11). Since the player's addressee decision was built (NPC §9.2, S13.2.h) it is also the one
thing that call is given for each character within hearing, at whatever stage they are, to say whom a line
with no name in it is meant for. Lore read all 43 summaries for that use. None shows the call anything it
should not see: each is first-meeting text. Most go stale in place only ("met in a cave", "standing on top of
a ruin") and still say who the character is. Two mislead by what they leave out, where others stand near:

| Persona, stages | The summary says | What a line may turn on there |
|---|---|---|
| Roderika, `tuner`, `tree_burning`, `failing_hold` | a noblewoman grieving alone in a shack | she is the Hold's spirit tuner and stands beside the smith, who is the other one asked for work |
| Nepheli, `lord_of_castle` | a warrior who means to bring down the castle's lord | she is the castle's lord, with the nobleman who says the land is owed to his house behind her seat |

Lesser, the same kind: Bernahl from `at_manor` (a recusant of the house, where the summary has a shack and a
teacher), Diallos at `jar_keeper` (keeper of the jars, where it has the Hold), Kenneth and Gostoc at
`new_court`. In each the call's rule, the one the Tarnished is speaking with, is what a wrong pick falls back
to, and a name in the line always decides it. No value is changed here: a summary that held at every stage
would no longer be the first meeting's, and a public line for a stage is a field that does not exist.

## Later, 2026-12-22: the six stages' own summaries, drafted

The note above left the six stages for alpha, since a stage has no field for it. Here are the lines, so that only
the field is missing: an optional `summary` on a stage, read by the addressee decision alone while that stage holds,
with `public.summary` standing in wherever a stage gives none. The pages keep showing the first meeting's text.
Whether to add the field is the Engine session's to weigh; nothing waits on it.

| Persona, stages | The stage's summary |
|---|---|
| Roderika, `tuner`, `tree_burning`, `failing_hold` | "The Hold's spirit tuner, a young noblewoman who strengthens the ashes Tarnished bring her and keeps beside the smith." |
| Nepheli, `lord_of_castle` | "The lord of the storm castle, a steady warrior of few words, in its throne room." |
| Bernahl, `at_manor` and after | "A veteran knight, one of the Volcano Manor's recusants, who teaches the arts of battle there for runes." |
| Diallos, `jar_keeper` | "A young knight of a proud house, who looks after the living jars of Jarburg." |
| Kenneth, `new_court` | "A grand-spoken nobleman who stands behind the new lord's seat in the storm castle." |
| Gostoc, `new_court` | "A humble, fawning servant in the storm castle's hall, once its gatekeeper, with things to sell." |
