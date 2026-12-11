# Review sheet: the Manor's people, field by field (P17)

A record, not a request: Lore reviewed this itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step 7).
The Engine session built the stage tracks of Rya, Diallos and Bernahl (roadmap S14.1.c) on `feat/engine` at
92d60a0, from `docs/authoring/lore/tracks.md` §14, §20 and §21. This sheet reads every field the batch added or
changed, as sheets P11 to P16 read the batches before. Nothing is changed in a persona file or a knowledge file
by Lore.

## The reading

- **Lore's own lines.** Every `text`, `journey` and `journey_title` in the six files is verbatim in `tracks.md`
  (checked by script), Bernahl's `at_manor` in §21's words among them. The lexicons pass.
- **Modes.** Every `self` line is `during` but Rya's `true_shape`, which is `since` and needs its own flag. Passes.
- **The Engine session's fields** (`road`, `where`, `mood`, `at`), read as drafts against
  `primer/wiki/C-academy-manor-north-hold.md`, `B-castle-headland-dead.md` and `F-owed-points.md`: every `road`
  is within the cap and says what the character is ready to say or what opened the stage. Two places are wrong
  (changes 1 and 2).
- **Rule 6, Rya.** Her shape and name are in no field before `true_shape`; the house is "your mistress's house"
  until the plateau; what the thing from the altar told her is in none. Passes.
- **Rule 6 and rule 5, Bernahl.** Nothing of the house before `at_manor`; that he comes for the Tarnished later
  is in no field. Passes.
- **Ties.** The house as fact to all three from the stage that shows it; the jars' village and its people to
  Diallos since `jar_keeper`; the recusants from inside to Bernahl since `at_manor`. All level 2. Pass.
- **First meetings at later stages.** Rya's can fall at `at_home` (the house can be joined without ever meeting
  her by the lake) and Bernahl's at `at_manor`; both lines for the player stand as a first meeting.

## Changes

1. **Rya, `true_shape`, `where`.** She changes rooms to show what she is, and stays in the new one: "in another
   room of the Volcano Manor", not "in your room".
2. **Rya, `asks_death`, `where`.** The stage spans two rooms: she is given what lay on the altar, and asks, in
   that room of the house above; after a rest she is gone from it, and the choice is made in a room in the
   Manor's depths. `where`: "in a room of the Volcano Manor, and later in one in its depths". The `road` stands.
3. **Rya, the comment on `hidden_way`** ("after the house's second request"). Her page disagrees with itself on
   whether the hint or the shape comes first (below, owed to play); the comment should say "after one of the
   house's requests". No line changes.
4. **The fields read at every stage** (WHY§982: such a field must hold at every stage; what one stage adds goes
   in its road). Block 2 and block 3 of every prompt read these, and the tracks now make several of them false
   after the first stage: Diallos at his servant's body is still told he wants to find her, missing; Rya at the
   Manor is still a girl robbed on the lake, and on the path where she is first met there she never asked for the
   necklace at all. Each first stage's `road` and `where` already hold what is cut. New values:

| Persona | Field | Now | Becomes |
|---|---|---|---|
| Rya | `what_they_are` (Lore's) | "A timid, kind girl standing alone out on the lake, who asks a passing traveller to get back a necklace stolen from her." | "A timid, kind girl, soft of speech and slow to put herself forward." |
| Rya | `allegiance` (Lore's) | "none named: a girl alone on the lake, robbed, and asking help of a stranger" | "none she names to a stranger" |
| Rya | `role` | "a girl robbed of her necklace" | "a timid, kind girl" |
| Rya | `claims` | "Says a necklace was stolen from her, and asks a passing traveller to get it back for her." | "Says little of herself, and that shyly." |
| Rya | `seeks` | "Get back the necklace a man stole from her" | empty (each stage's `road` says what she wants then) |
| Diallos | `what_they_are` (Lore's) | "... come among the Tarnished of the Roundtable Hold." | "A young knight of House Hoslow, a proud house, earnest and unsure in manner." |
| Diallos | `claims` | "... says he is looking for his servant, who has gone missing." | "Says he is of House Hoslow, a proud house, and means to live up to its name." |
| Diallos | `seeks` | "Find his servant, who has gone missing" | "Do something worthy of his house's name" |
| Diallos | `ties`, the second | "His servant: missing, and looked for" | "His servant: dear to him" |
| Bernahl | `what_they_are` (Lore's) | "A veteran knight who keeps a shack on the storm-hill and teaches the arts of battle for runes; plain in speech." | "A veteran knight who teaches the arts of battle for runes; plain in speech." |
| Bernahl | `allegiance` (Lore's) | "none named: a knight with no lord, who teaches war to whoever can pay" | "none he names to a stranger" |
| Bernahl | `appearance` | "A veteran knight in armour, at home in a small shack on the hillside." | "A veteran knight in armour." |

   Their `subjects` and `stirs` hold first-stage matter too (the stolen necklace, the missing servant, the
   storm-hill's weather). If those lists reach a prompt, they want the same cut; if they only match topics, they
   may stay.

## The same fault in the batches before

Change 4 is not this batch's alone. The every-stage fields of the nineteen characters of batches 1 to 4 were
reviewed when each had one stage, and sheets P11 to P16 read what each batch added, not those older fields
against the new stages. A first look finds the same fault in most of them (Roderika at the Hold is still "sitting
alone in a shack by the road, grieving"; Kenneth Haight in the new court still stands on top of a ruin). That
miss is Lore's. Sheet P18 will read every such field of the nineteen against their tracks and give new values.

## The Engine session's questions

- **a. Rya's `invited` at the lake.** Right: she gives the invitation there and leaves the lake country after.
- **b. Rya's room.** Not one room but three: her own off the drawing room (`at_home`), another she moves to
  when she shows her shape, and a room in the depths past the temple, where the last choice is made (changes 1
  and 2).
- **c. Bernahl's `lord_fallen` beside his own Manor flag.** Right. He moves into the house only when the
  Tarnished pledges to it; for one who never joined he is still the teacher in the shack, and no stage names him
  of the house.
- **d. Diallos's `dying` with the general's fall alone beside the flag.** Enough: the flag is his being found
  wounded there, which already means the raid has come and he was settled in the village.
- **e. The house's ties as fact.** Right, and no inside texts are wanted for the house. What one of the house
  would say from inside is the recusants' business, which is its own entry and is Bernahl's from inside; Rya's
  and Diallos's own lines say what each of them knows of the house.
- **Diallos's two ways out of the Manor** (K109). One alias, `diallos.in_jarburg`, serves both: it stands for his
  being settled in the village, whichever way he left. Between his leaving and his settling the track stays at
  `joined` with no one there to speak, which is harmless.

## Owed to play, none of them a change now

- Whether Rya's hint or her shape comes first. Her page's list of talk has the hint after the first request and
  the serpent after the second; its walkthrough has the reverse. If the shape comes first, `hidden_way` is never
  the current stage (the track takes the last that holds) and its step never stands on the page; the two stages
  would then swap places in the file.
- Whether Diallos can be first met by his servant's body, never having been spoken to at the Hold (his line
  there stands as a first meeting either way).
- Whether Bernahl still stands in the shack for a player who fells the Manor's lord without joining.
