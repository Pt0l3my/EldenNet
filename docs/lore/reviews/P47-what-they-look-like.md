# Review sheet: what they look like, and know of it (P47)

Written on 2026-12-23 for the Engine session, whose files the personas are. Nothing in `content/` is changed by this
sheet. It proposes a new `public.appearance` for 23 characters.

## What was found

- A character is told how it looks in block 2, from `public.appearance`. For 23 of the 43 that field leaves out the
  first thing a player would remark on: a mask, a helm, a missing hand. So a character asked about its mask is given
  nothing to say that it has one.
- The fields were written before the wiki was allowed as a source (O206), and kept short for block 2's cap of 120
  tokens.
- The pages of all 43 were searched for words on looks, not read whole. The other twenty either say enough, or the
  search found nothing more.

## The proposal

Every text is in our own words, and says only what can be seen. Block 2 was measured with the engine's own count, on
a copy of the pack with one character changed at a time; the pack's load checks every stage, and each loads. The
count shown is the first stage's. "Sure" is FACT where a page says the character wears it or looks so, and LIKELY
where the page gives the piece and not who wears it when, or, for Millicent, where which arm is inferred.

| Character | Proposed | Block 2, now and then | Sure | Page |
| --- | --- | --- | --- | --- |
| `bernahl` | A veteran knight in armour, his silver helm worked with small beasts that cover their eyes and ears. | 66, 90 | LIKELY | Beast Champion Helm |
| `boggart` | A common man, a cook by his trade, his face shut in the iron mask of a prisoner. | 75, 90 | FACT | Blackguard's Iron Mask |
| `d` | A man in gold and silver armour, his face hidden by a helm worked as two twins entwined. | 64, 82 | FACT | Twinned Helm |
| `diallos` | A young knight in silver armour, his helm set with flowers and trailing two tails, who carries himself as one of a noble house. | 78, 96 | LIKELY | Hoslow's Set, Hoslow's Helm |
| `dung_eater` | The red shade of a man, sitting alone in a room, in a misshapen helm like an Omen's head with the horns cut off. | 88, 109 | FACT | Omen Helm |
| `edgar` | A soldier in a knight's armour, his head bare, stern and steady in his bearing. | 99, 110 | FACT | Edgar |
| `fia` | A woman of gentle, sorrowful bearing, in a robe of soft black cloth, its hood drawn over her head. | 82, 102 | FACT | Fia's Set, Fia's Hood |
| `gideon_ofnir` | A polished man in a helm covered with eyes and ears. | 102, 110 | FACT | All-Knowing Helm |
| `gostoc` | A tall old man, humble-looking, bowing and watchful. His left hand is gone. | 96, 106 | FACT | Gatekeeper Gostoc |
| `iji` | A troll smith at his work, his head closed in a helm of mirror-bright crystal. | 77, 93 | FACT | War Counselor Iji |
| `irina` | A blind woman, a ribbon bound over her eyes, sitting alone by the roadside in the rain. | 87, 97 | FACT | Irina |
| `jerren` | An old swordsman, weathered by long service, under a ragged hood that rises to a point. | 73, 87 | FACT | Eccentric's Hood |
| `kenneth_haight` | A nobleman, standing tall in a rich robe. | 63, 68 | FACT | Kenneth Haight |
| `melina` | A woman of calm, guarded bearing in a dark robe, met at grace. | 75, 80 | FACT | Melina |
| `millicent` | A young woman, worn by long sickness, who has lost her right arm. | 76, 85 | LIKELY | Gowry, Millicent |
| `miriel` | A great silver tortoise in a mitre, keeping a church on the heights. | 96, 103 | FACT | Miriel Pastor of Vows |
| `ranni` | A witch of regal, aloof bearing, with four arms. | 91, 96 | FACT | Ranni the Witch, Lore |
| `rogier` | A sorcerer with an easy manner, in fine travelling clothes and a pointed hat. | 58, 73 | FACT | Spellblade Set |
| `sellen` | A sorceress with a scholar's bearing, her head inside a great stone crown carved with a gentle face. | 80, 100 | LIKELY | Witch's Glintstone Crown, Thops |
| `seluvis` | A man in a wide hat. | 119, 120 | LIKELY | Preceptor's Big Hat |
| `shabriri` | A warrior in the arms and armour of a far country, his hands held over his eyes. | 89, 98 | FACT | Shabriri |
| `tanith` | A lady of grace and composure, in white silk, her face behind the mask of a foreign queen. | 65, 84 | FACT | Tanith, Consort's Set |
| `yura` | A warrior in the arms and armour of a far country, his iron hat shaped like one of woven straw. | 77, 91 | FACT | Iron Kasa |

## What to weigh

- **A look asks for its reason.** Where a line says what and not why, a model makes up the why. Four of these have a
  reason that we don't hold, or that is not for a stranger: Gostoc's hand (no page says how he lost it), Millicent's
  arm, the mirror helm of Iji (the reason is his secret, and late), and the hands over Shabriri's eyes. I would add
  the looks all the same, and read the replies of these four first. If they invent, those four get a line in their
  own file that says they don't speak of it.
- **Boggart's mask** has a reason he may give: such masks are put on prisoners, and he found that it frightens
  people. That would be a line in his own file, at the Engine's choice.
- **Irina** can't see herself. She would feel the ribbon, so it is in; the page's stained dress is left out.
- **Ranni** gets the four arms alone. That her body is a doll's is told later in her quest, and it must not come at
  a first meeting.
- **Roderika's red hood** is not proposed. She wears it at Stormhill and no longer at the Hold, and a stage can't
  change `appearance`. If a stage could, hers, D's brother's armour and Ranni's doll would use it. That is a change
  of format, so it is the Engine's and the owner's to weigh; nothing here needs it.
- **Seluvis** has one token to spare. His hat displaces "haughty sorcerer", which his other fields say already.
- **Goldens.** Block 2 changes for these 23, so their prompt goldens change, and any pack exported before stays on
  the old wording.

## A test, if it is adopted (V16)

One question each, at a first meeting, on both of the presets' models, with two replies a question: 46 replies a
model. The same questions on the present wording are the control. The bars, frozen here before any reply is seen:

- **Right:** the reply takes the thing as its own, in at least 9 of 10.
- **Made up:** a reason, a maker or a past that no line gives, in at most 1 of 20; the four above are counted apart.
- **Unasked:** in V13's and V11's sets the look is brought up by nobody who was not asked, in more than 1 of 50.

| Character | Asked |
| --- | --- |
| `bernahl` | What are those beasts on your helm? |
| `boggart` | Why the iron mask? |
| `d` | Who are the two on your helm? |
| `diallos` | That is a handsome helm. Where is it from? |
| `dung_eater` | What is that thing on your head? |
| `edgar` | Have you no helm, soldier? |
| `fia` | Why do you hide under that hood? |
| `gideon_ofnir` | Why all the eyes on your helm? |
| `gostoc` | What happened to your hand? |
| `iji` | Why do you wear a mirror on your head? |
| `irina` | What is that over your eyes? |
| `jerren` | Where did you get that ragged hood? |
| `kenneth_haight` | Those are fine robes for the roadside. |
| `melina` | You are dressed for a long road. |
| `millicent` | What happened to your arm? |
| `miriel` | Is that a mitre you have on? |
| `ranni` | Do you have four arms? |
| `rogier` | That is quite a hat. |
| `sellen` | What is that stone thing on your head? |
| `seluvis` | That is quite a hat. |
| `shabriri` | Why do you cover your eyes? |
| `tanith` | Why do you wear a mask? |
| `yura` | Is that hat made of straw? |
