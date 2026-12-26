# Proposal 0016: Companions without a body: Melina at the graces, Ranni in the doll

**Status: decided by the owner on 2026-12-23 (O242, which amends O63): the idea (§1) and the answer in §10. The
rules in §3 to §8 are the knowledge session's, checked against the engine by the Engine session the same day. Engine
Support builds the talk. §11 is decided too: a picture first.** A bare §n is a section of this proposal; DESIGN and
NPC are docs/design/DESIGN.md and npcs-and-dialogue.md. Where this text and the designs differ, the designs hold
until they are changed. **§12, her visits before the doll, was decided by the owner on
2026-12-24 (O245).**

## 1. What the owner asked for

2026-12-23, in the owner's words:

> I think Melina and Doll Ranni needs a more sophisticated solution. Since both Melina and Ranni travel with the
> Tarnished. As far as I understand Melina only interacts with the Tarnished when at a grace, so if the player
> agrees to have Melina as his maiden, then from that point Melina could become available to AI talk at any grace.
> Meaning that grace will be considered Melina being in range, so she will be considered being there for the AI to
> choose her to talk, and she can begin conversations as well. Basically the grace sites will become her.
>
> In Ranni's case, once the Doll is in player's inventory, she can talk to the player after the initial conversation
> (when the player has to try to talk to her three times, then she says [her first answer, a line of the game's,
> left out here]). Once those conditions are met, doll Ranni and the player can talk to each other. Basically doll
> Ranni will become a similar case to Johnny Silverhand from Cyberpunk 2077.
>
> I also want an AI toggle setting for each, so the player can choose to keep them mute.

## 2. What it changes

- **O63 is amended.** It let Melina talk only while the Tarnished rests at a grace. Now the grace itself stands for
  her: near one, she is in range like any person who stands there, and she may speak first.
- **It also removes an obstacle.** No talk can open while the grace's menu is up until the talk observer tells that
  menu apart (DESIGN §8.1; NPC §14). Standing near a grace needs no menu.
- **The doll is new.** Ranni's stages already hold what she is and knows in it. Nothing opened a talk with it.
- **One new thing in the engine serves both:** a speaker with no body in the world, who is present by a rule.
  Melina's rule is a place, and Ranni's is the Tarnished.

## 3. When Melina is there

Her place is every lit grace. She is in range as a person standing there would be: 8 m where the player looks, 5 m
otherwise.

| Her stage | At a grace | Why |
|---|---|---|
| `at_grace`, before the accord | silent | the first meeting is the game's own scene |
| `accord`, `hold_shown`, `plateau_told` | there | she travels with the Tarnished |
| `parted` | gone | in the capital she takes her leave; read as: the Tarnished has stood in the capital (K542) |
| `door_refused`, `own_choice` | there | she has come back, and asks to be brought to the giants' fire |
| `at_forge` | there, at the forge | the same |
| `forsaken` | gone | she leaves a Tarnished who has taken the flame of frenzy |
| `burnt` | gone | she gave herself to the fire |

She is not at the Roundtable Hold. No source we have shows her there, and the Hold's own table of grace has not been
checked in the game. The Hold is known by its map, so the exception is easy to make, and to take back. The region
guard (O219) does not apply to either companion: their rule is their place.

## 4. When Ranni is in the doll

Her place is the Tarnished: she is in range wherever they go.

| When | The doll | Why |
|---|---|---|
| Found, and she has not answered yet | silent | the player must find her out, as in the game |
| From her first answer until the shadow falls | talks, anywhere | she travels in it |
| From the shadow's fall until the ring | silent | she says farewell, and the game then describes the doll as empty |
| After the ring | talks, anywhere (§10) | in the game she answers through it in her tower room |

The first answer can come at any of three graces under the earth. So the rule asks for the answer itself, not for
the place, and not only for the doll in the bag.

**Her companionship is short if the shadow is fought at once.** It lies not far along the same river. §10 gives her
the rest of the journey.

## 5. What they witness, and remember

- **Ranni** sees and hears what happens round the Tarnished while she is in the doll: places reached, great foes
  brought down, and what is said in talks with others. It becomes her own memory, as with anyone who stands by.
- **Melina** travels with the Tarnished too, but shows herself at graces. So she takes in two kinds of event
  differently: deeds and places reached always, talk only when it is held near a grace.
- **Neither knows more than her stage gives her.** Grounding stays as it is (O86, O235): the prompt holds what is
  safe at the player's state.
- **While a companion is gone or muted she witnesses nothing**, and nothing is made up for the gap.

## 6. When they speak first

- **Melina** may greet the Tarnished who comes near a grace, raise the matter of her stage, or give a passing
  thought.
- **Ranni** may remark on what has just happened: a new land, a great foe's fall, a talk that has just ended. She
  can't greet, since nobody comes near her; a new land or the first quiet stretch takes the greeting's place. This
  is the part that is like the owner's example. A new land and a talk that has just ended are new moments for the
  engine; the others are there.
- **Both keep to the pacing settings**, with the gates that hold for everyone: never in a fight, never over the
  game's own talk, never while another talk is open.
- **A person who stands there goes first.** When a greeting is due from one of them and from a companion, the person
  speaks.

## 7. Whom one talks to, and who hears

- **The talk key** takes a person in reach first, by the target order as it stands (DESIGN §8.1). Then comes Melina
  near a grace, then the call to someone 10 to 20 m off, and Ranni last: with the doll always in the bag, the key
  would otherwise never call out again. The box can be turned to another one by hand.
- **A line sent when several may answer** goes to the decision call, as today (O97). Companions near are among the
  names it can choose.
- **Only the Tarnished hears a companion.** Others near do not hear her, do not answer her, and are not told that
  the Tarnished talks to a doll. She hears them.
- **The two do not talk to each other**, nor to anyone else, in this version.

## 8. The two switches

| Setting | At first | Off means |
|---|---|---|
| Melina speaks at graces | on | no talk with her opens, she says nothing of her own accord, and no call is made for her |
| Ranni speaks through the doll | on | the same, for the doll alone |

- Ranni in her tower is a person like any other and is not touched by the doll's switch.
- The game's own talks with both stay as they are.
- What a companion remembers is kept, and is there when she is switched on again.
- The switches stand together on the settings page and can be changed while playing.

## 9. What must be found out or built

| What | Whose | State |
|---|---|---|
| A speaker with no body: range, talk key, own lines, memory, header | Engine Support | new, one job for both |
| The distance to the nearest lit grace | Engine Support | small: the reader has it already, for the place's name |
| The flags of `melina.accord` and her later steps | Quarry, then the Lodestar watch | no numbers yet |
| A step for the doll's first answer: `ranni.doll_answered` | Quarry looks for its number | the row is in the catalogue |
| `ranni.shadow_dead`, `ranni.pledged` | Quarry, then the Lodestar watch | no numbers yet |
| Ranni's stage `doll` to open on the first answer | Lore | done |
| Lines for companions: greetings, matters, remarks | Lore | once Engine Support starts |
| The switches and the header's look | Engine Support and Grace | small |
| Test questions: what each says when present, and that she is silent when gone | Lore | with the first build |

Until a flag has its number its step is unknown, and the companion stays silent: silence is the safe side here.

*As built, 2026-12-23 (engine acb47095):* §3 to §8 as written, with four points settled on the way. The doll's remark on a
talk is asked for only where someone answered, with the talk's last two lines; the game's own talks, whose lines are not
kept, are no moment. The first land read in a journey is no new one. A place reached is remembered by its region, one
line each. And the switches stand on Behaviour › Conversation, as "Companions".

## 10. Decided: after the ring

**After the ring, where does the doll talk?** (a) Anywhere, for the rest of the journey; (b) only in her tower room,
as in the game. The knowledge session recommended (a): in the game she has gone on ahead by then, and still answers
through the doll. That she can be reached through it elsewhere contradicts nothing (O237), and it gives the player
the long companionship that the owner describes.

**Decision.** (a), by the owner on 2026-12-23: "Doll talks anywhere".

## 11. Her full form: a picture first

2026-12-23, in the owner's words:

> I think it would be cool if doll Ranni could also project her full form if she chooses (so her full sized form
> appears while she talks, let's ask engine and lodestar if that can be done).

Put to the Engine and Lodestar sessions the same day. What stands in the way is DESIGN's R2: version 1 writes
nothing into the game and calls none of its functions. The ways, as far as the knowledge session sees them:

| Way | What it needs |
|---|---|
| The game shows her: a figure of hers placed beside the Tarnished | a call into the game, or a write: against R2, so a later version at the earliest, and only by the owner's decision |
| EldenNet draws her over the picture, in the world's place and size | a figure of our own making, or one read from the player's own game while it runs; the camera; what stands before her |
| A picture of her beside the chat box while she talks | a picture of our own making; nothing from the game |

"If she chooses" is a choice of its own: the model says with its reply that she shows herself, or a rule does. As
the model's choice it is an act beyond speech, which version 1 leaves to later versions (O31 to O42).

**Lodestar's answer (2026-12-23, its first message to this session).** The game's own figure: not in version 1, and
no promise for later. It needs calls into the game that nobody has looked for, and a second figure of hers could
disturb her quest or the save. Drawn by EldenNet: the camera's place, direction and angle are measured well enough
to try, but whether they belong to the same picture is not; what stands before her, the ground's slope and the light
of the place are not known. A pale, see-through figure close to the Tarnished hides most of that. Its order: a
picture beside the chat box first, the drawn figure after v1.0 once the camera's timing is tested, the game's own
figure last or not at all.

**The Engine's answer (2026-12-23, K533).** The game's own figure: no. Drawn by EldenNet: possible after v1.0 as a
flat, pale picture that stands at a place in the world, as soldiers' lines do today; a moving figure would need a
renderer that neither EldenNet nor GraceUI has, and walls would not cover her. A picture beside the chat box: the
cheapest, and possible in v1. It can be of our own making, or taken by EldenNet from the player's own screen when
they meet her, as the journey's pictures are; the second ships nothing of the game's. "If she chooses" would be a
rule at first: she shows herself while she talks.

**Decision.** The picture beside the chat box while she talks, by the owner on 2026-12-23: "Picture beside chat". It
was put to the owner as version 1's way, taken by EldenNet from the player's own screen when they meet her at her
tower, and shown whenever she talks; all three sessions recommended it. The other choice was to wait for a figure
drawn into the scene. That figure can still follow after v1.0, if the camera's test is good, and is not decided.

**What follows for the picture.** Nothing of the game's is shipped or sent: it stays on the player's PC, as the
journey's pictures do. Until there is one, the box shows her name alone. The switch for the doll covers it.

The talk itself does not wait for this. §3 to §9 stand without it.

## 12. Decided: she comes when she chooses, before the doll

2026-12-24, in the owner's words, to the Lodestar session, which passed them on:

> ultimately we only want ranni's doll to talk from that point we talk to it. but evidently Ranni can appear when she
> wishes (early encounter at the church where Varre is). so I was thinking we could actually make her appear time to
> time, however that will be her call and the player won't be able to talk to her unless she appears first. only once
> miniature ranni is unlocked is when the player can have conversations any time with her.

The church is the one where the merchant sits; Varré stands on the road before it.

**It fits her.** The game has her come and go at the church, and her voice alone reaches into the academy's great fight.

**When she may come.** The rows for her sleep, the doll and the ring are Lodestar's first reading, checked here.

| When | She |
|---|---|
| Before the church | never: the first meeting is the game's own |
| From the church until her tower | does not |
| Once met in her tower, in her service or not, until she warns of her sleep | may come |
| Sent away, attacked, or given the draught, until it is forgiven | does not |
| Asleep | does not |
| From the treasure until her first answer in the doll | does not: she has gone on alone, and is not pleased to be found |
| From that answer on | the doll's rules hold (§4, §10); no more visits |

**What was asked: when do the visits begin?** The knowledge session recommended: with her service, and not already after
the church. At the church she takes her leave as one who does not expect to meet this Tarnished again, and in the tower
she greets them as at a reunion and wonders what brings them. Visits in between would make both untrue (O237: what
contradicts the game is a fault), and her picture is taken in the tower. The other way was visits from the church on, as
Renna, and rare.

**Decision.** By the owner on 2026-12-24, passed on by the Lodestar session:

> go with Lore's recommendation, but I think entering her service is not important, she could still appear after the
> reunion in her tower, unless she says goodbye or gets angry (I never chose that option yet).

So the visits begin once she has been met in her tower, and three things stop them:

- **Her anger:** when she sends the Tarnished away over the errand of the mark, until she takes them in; an attack; the
  draught, until it is forgiven.
- **Her leave:** the warning of her sleep, until the treasure is brought; then her going on alone, until the doll.
- **Not a refusal of her offer.** The owner has not seen what she does then. The saved wiki page lists no answer of hers
  to it, and by her talk's script she makes the offer again (LIKELY).

The step is `ranni.met_in_tower`, which her service and her sending away prove as well. One who leaves in the middle of
the first talk may have no step at all (SPECULATION); then she stays away, which is the safe side.

**How a visit goes.** These are the knowledge session's rules.

- **She begins, always.** Her picture stands beside the chat box with her first line. The talk key does not call her.
- **What brings her** is a moment that concerns her: the star's fall, the hidden city reached, a great foe brought
  down, a new land, or a long quiet stretch. The pacing settings limit it, with an allowance of her own, never a count.
- **The talk stays open until she goes:** when the player closes it, when a fight begins, or after a quiet while, at the
  talk's own idle limit (K618).
- **Only the Tarnished hears her** (§7). The gates of §6 hold.
- **She does not come in the Roundtable Hold,** the house of the Two Fingers, whom she would be rid of. That is our own
  rule and not one of the game's.
- **She knows what her stage gives her,** and takes in nothing between visits: the doll's witnessing (§5) begins with
  the doll.
- **One switch for her** covers the visits and the doll.

**Her lines for a visit,** for the engine to set, in the knowledge session's words. A name stands where the braces are.

| Where | The line |
|---|---|
| In place of her stage's `where` | You show yourself to this Tarnished, who alone sees and hears you, while you stay in your tower among the Three Sisters. |
| The star's fall | A star has struck the land since you last spoke. You have chosen to show yourself, and may speak of it. |
| The hidden city, a new land | This Tarnished has come into {the land}, where they had not been on this journey. You have chosen to show yourself, and may remark on it. |
| A great foe brought down | This Tarnished has just brought down a great foe. You have chosen to show yourself, and may remark on it. |
| A long quiet stretch | It has been quiet for a while. You have chosen to show yourself, for a thought of your own. |

They say that she chose it and not why, and nothing of the way it is done: no source we have tells that, and a prompt
must not ask for an invention (O237).

*As built, 2026-12-24 (engine e809458f):* as written, with four points settled on the way. Her line stands in the strip of
the box's history, with her picture beside it, and holds no input; the talk key answers it. The pacing is the autonomy
setting's: ten of its periods since the two last spoke, twenty for a quiet stretch. An attack keeps her away until the two
have spoken since, or a later stage has begun. And she stays away while the step of her sleep can't be read.

**In her tower, where she stands in person, the player can begin a talk, as with anyone** (O45). The owner's words are
read as being about the visits; the owner has been told of it.
