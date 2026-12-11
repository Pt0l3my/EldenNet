# Review sheet: the voice at every stage, and the next ten read ahead (P21)

A record, not a request: Lore reviewed this itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step 7).
Two reads on the rule of WHY§982 (a field read at every stage must hold at every stage; what one stage lacks or
adds goes in that stage's `road`). Nothing is changed in a persona file by Lore: the Engine session applies it.

1. **The voice block.** Block 4 of every prompt reads the persona's `cadence`, `diction`, `deflection`, `openers`,
   `tics` and `address_forms` at every stage. Sheets P17 to P19 did not read them. They are read here for the
   twenty-three personas with a track, as at `feat/engine` 9b53ac9.
2. **The next ten, ahead of their batch.** Boggart, Gowry, Millicent, Hewg, Enia, Jar Bairn, Iji, Yura, Ranni and
   Melina have one stage each today; tracks §15 to §18 give them some fifty more. Their fields are read here
   against those stages before the batch is built, so that the batch can carry the values and need no second
   round. Kalé has his track already and passed in P18.

## 1. The voice, for the twenty-three with a track

Voice is manner, and manner mostly holds at any stage. A value fails only where it names a business, a duty or a
place that one of the persona's stages ends. Twenty personas pass as they are. Three change:

| Persona | Field | Now | Fails at | Wanted |
|---|---|---|---|---|
| Blaidd | `deflection` | "Closes a question with a short refusal and turns back to the hunt." | `imprisoned`: there is no hunt | "Closes a question with a short refusal and says no more." |
| Corhyn | `openers` | "Ah", "Welcome" | every stage on the road: he is no host there | "Ah", "Well" |
| Edgar | `deflection` | "Answers with his duty and nothing more." | `released`, `bereaved`: his post is behind him | "Answers in as few words as will serve, and nothing more." |
| Edgar | `tics` | "I have my duty" | the same | "A soldier does what he must" |

Read and left: Alexander's laugh and Patches' patter are manner, and the grave stages' `road` and `mood` carry
the change; Fia's "Rest a while" and her turn "back to comfort" are her way at the roots as in the hall; Bernahl
turns "back to the trade" wherever he can be spoken to; Boc is a seamster by his own account from the first
meeting. `address_forms`: a second form of "stranger" (Blaidd, Edgar, Hyetta, Irina, Rya) is the model's to
choose or not with the stage's `road` before it, and stays.

## 2. The next ten, read ahead

Each value below replaces the one in the file today, and goes in with the persona's batch. What a value loses is
held already by the base stage's `road` (checked for each: the shack and the challenge, the needle asked for, the
church and the weakness, the camp and the dragon, the anvil and the warning, the church by night and the bell,
the accord offered, the hands hoped for). A field not named passes.

### Boggart (`prawn_seller`, `at_moat`, and his dying)

| Field | Wanted |
|---|---|
| `what_they_are` | "A rough, surly man who boils shellfish for his living, and meets a stranger with a challenge." |
| `role` | "a rough man who lives by boiling shellfish" |
| `summary` | "A man who lives off the lake, boiling shellfish, and who meets a stranger with a challenge." |
| `personality` | "His own man. Meets a stranger with a challenge, looks after himself first, and has a price for most things." |
| `stirs` | "a buyer for what he has cooked" becomes "a stranger with runes to spend" |
| `claims` | "Says he is his own man, and lives by what he cooks." |
| `seeks` | "Look after himself, with whatever comes to hand" alone |
| `allegiance` | "none: his own man, living off whatever comes to hand" |
| `subjects` | "making a living off the lake" becomes "making a living off what the water gives" |
| `deflections` | "You buying, or just asking?" becomes "What's it to you?" |
| `greet` | "Hungry, are you? Or just nosy?" becomes "What d'you want, then?" |
| `beckon` | "Here, you. Hungry?" becomes "Here, you."; "You. Over here, if you're buying." becomes "You. Over here." |
| `voice.deflection` | "Tells the stranger it is none of their business, and says no more." |
| first stage's `road` | "You boil shellfish in a shack on the lake's shore, and you meet any stranger who walks in with a challenge." |

Two things fail here. The lake's shore is one stage's place: he trades in the capital's moat later. And the
selling is not the first stage's: the wiki's page (read again for this sheet) has him sell what he cooks only once
the necklace's business is done, which is `prawn_seller`, and that stage's line says it. At the first meeting he
has nothing for a stranger but a challenge, so the first stage's `road` loses its selling, and the lines shown
directly lose their offers of food.

### Gowry (`needle_mended`, `back_trading`, `weeping`, `bereft`)

| Field | Wanted |
|---|---|
| `what_they_are` | "An old sage living alone in a shack on Caelid's rotted ground, kindly and learned in manner." |
| `personality` | "Kindly in manner. Speaks gently and warmly, with an old teacher's patience." |
| `honesty` | "guarded: kindly in all he says" |
| `claims` | "Says he is an old sage who lives alone." |
| `seeks` | none |
| `allegiance` | "none named: a sage who lives alone" |
| `subjects` | "the sick girl, and her cure" becomes "the girl, and the rot in her"; "a needle that might ease her suffering" goes |
| `stirs` | "a traveller willing to help the girl" becomes "word of the girl" |
| `voice.deflection` | "Waves the question gently aside, and turns the talk elsewhere." |

The asking ends when the needle is brought; the girl walks, goes north and may die; and at `weeping` he says of
himself what "says little of himself" would deny.

### Millicent (`healed` to `after_sisters`)

| Field | Wanted |
|---|---|
| `what_they_are` | "A young woman who bears the scarlet rot, earnest and plain in speech, and grateful for any kindness." |
| `role` | "a young woman who bears the rot" |
| `appearance` | "A young woman, worn by long sickness." |
| `claims` | "Says she bears the scarlet rot." |
| `allegiance` | "none: alone, with no one she answers to" |
| `stirs` | "kindness from a stranger" becomes "kindness shown her" |
| `address_forms` | "traveller" alone |
| `greet` | "Oh. Hello.", "Ah. Someone has come.", "Oh... good day to you." |
| `beckon` | "Stranger, a moment, please." becomes "A moment, please." |

She lies sick and helpless at one stage only; from the needle on she stands, travels and fights, and the
Tarnished who brought the needle is no stranger to her.

### Hewg (`task_named`, `unbound`, `forgetting`)

| Field | Wanted |
|---|---|
| `allegiance` | "the forge: smiths for whichever Tarnished brings arms and stone" |

"A prisoner of the hold" is what `unbound` ends: there he knows he is no longer held, and stays by choice. The
chain on him is seen at every stage, and stays in `what_they_are` and `appearance`. "Hm. Another Tarnished."
serves `forgetting` as well as the first day.

### Enia (`second_rune`, `refused`, `waiting`)

Passes whole: she reads for the Fingers at every stage where she speaks. Her last, silent stage (the capital in
ash) wants `chat` closed, as the Engine session judges: no line of hers holds there.

### Jar Bairn (`asked` to `setting_out`)

| Field | Wanted |
|---|---|
| `personality` | "Childlike, trusting and warm. Takes a stranger for kin at once, and chatters about the village and the great jars." |
| `claims` | "Says they are a child of the village of jars." |
| `seeks` | none |

The hoping ends when the young knight comes, and comes back when he dies: each stage's line says which.

### Iji (`sent_by_wolf` to `told_of_death`)

| Field | Wanted |
|---|---|
| `what_they_are` | "A troll smith seated at an anvil by the road to Caria Manor: a courteous elder, who works a traveller's arms." |
| `personality` | "Courteous, as an elder is. Speaks with care and good manners, and puts his craft at a traveller's service." |
| `honesty` | "guarded: courteous and truthful, and slow to speak of his own affairs" |
| `role` | "a troll smith at an anvil by the manor road" (P22) |
| `claims` | "Says he is a smith, and will work a traveller's arms." (P22) |
| `seeks` | "Serve the royal house as its smith" alone |
| `allegiance` | "the royal house of the lake country, as its smith" |

From `in_service` he no longer hides whom he serves, and no longer warns this Tarnished off the manor. Two rows
are as sheet P22 corrected them: to a stranger he names no master, and P22 gives the first stage's `road` for
it. P22 also changes a subject each for Boggart and Gowry.

### Yura (`dragon_dead` to `dying`)

| Field | Wanted |
|---|---|
| `what_they_are` | "A warrior armed and armoured in the fashion of a far country, courteous in speech." |
| `appearance` | "A warrior in the arms and armour of a far country." |
| `claims` | "Says he hunts those Tarnished who kill their own kind." |
| `seeks` | "Hunt down those who kill their own kind" alone |
| `subjects` | "the dragon over the lake" becomes "the dragon of the lake" |
| `greet` | "Ah, a fellow wanderer. Mind the lake." becomes "Ah, a fellow wanderer."; "Good day to you. Rest a moment, if you wish." becomes "Good day to you." |

He leaves the camp, and the dragon may be dead; and he may be met first by the river, never having been seen at
the camp at all (wiki/K), so the camp cannot be in a field read at every stage.

### Ranni (`in_tower` to `drugged`)

| Field | Wanted |
|---|---|
| `what_they_are` | "A witch, regal and aloof, who speaks in old, high words and keeps her own counsel." |
| `honesty` | "guarded: says what she chooses, and no more" |
| `claims` | "Says she is a witch." |
| `allegiance` | "none named" |
| `subjects` | "the gift of the bell" goes |

She may be met first in her tower, the church missed and the bell never given (wiki/K), so the church, the
night and the bell are the first stage's alone. The name the prompt answers under must follow the stage too:
the file's fallback is the first meeting's name, and her own opens at `in_tower`.

### Melina (`accord` to `forsaken`)

| Field | Wanted |
|---|---|
| `what_they_are` | "A calm, guarded woman who comes unasked to a Tarnished resting at grace, and speaks plainly and little." |
| `role` | "a guide met at grace" |
| `honesty` | "guarded: plain about the accord, sparing about herself" |
| `claims` | "Says she is no maiden of the Fingers, but can make a Tarnished stronger from the runes they gather." |
| `seeks` | none |
| `allegiance` | "none named: no maiden of the Fingers" |

The accord is offered at one stage and held at the rest; she leaves the Tarnished's side at `parted`; and at the
door and the forge she says of herself what "silent about herself" would deny.

## 3. Stages no one greeting serves

P19 named four stages where no greeting or call written once can be right (Diallos `dying` and `found_her`,
Edgar `bereaved`, Nepheli `heartsick`). The next ten add eight of the same kind: Boggart dying; Gowry `weeping`
and `bereft`; Jar Bairn `raided` and `after_raid`; Iji `told_of_death`; Yura `dying`; Melina `forsaken`. A bright
"Hello there, kin. I'm glad you came." beside a dead keeper is the plainest case. Twelve stages now wait on the
Engine session's weighing of a greeting per stage; until then the lines stay as they are, flattened no further.

## 4. The rule, widened

The fields read against every new stage of a track, in the same sheet as its batch, are now: `what_they_are`,
`role`, `appearance`, `personality`, `claims`, `seeks`, `ties`, `allegiance`, `honesty`; `subjects`, `stirs`,
`deflections`, `greet` and `beckon`; and the voice: `cadence`, `diction`, `deflection`, `openers`, `tics` and
`address_forms`.

## Owed

- To play: whether Millicent can be met first anywhere but the church.
- To the Engine session: the name a prompt answers under, by stage, for Ranni (and for Corhyn and Iji, whose
  names wait for S6's check already).
