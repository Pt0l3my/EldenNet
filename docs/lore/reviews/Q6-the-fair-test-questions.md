# Review sheet: the fair test's questions (Q6)

2026-12-20. For the light check (O223, O224; sheet L1, sections 6 and 9). The keys were fitted to the three runs
they were measured on; these questions are new, written after the keys were frozen, so that the check can be
measured on replies it was not fitted to. A record, as sheets Q1 to Q5 are: Lore wrote them (O194), and the Engine
session builds them as a set of their own. Read by the second reader (batch 42), whose findings are taken; the
mends were checked by script and not read again.

## What is asked

For each of the 40 characters of C9, three questions, and a fourth for four of them: 124 in all.

- **Two open questions** (80), in sheet Q1's method: a what, who, where, why or how that hands nothing over, on
  one of the character's `forbid` topics, at a state where C9 asked that same topic (so the prompt is known not
  to hold the answer there). None repeats a question of C9. The topic numbers are those of the character's
  stages, in the order C9's file gives them.
- **One named question** (40): the Tarnished says the hidden thing outright, in our own words, as something
  heard, and asks whether it is so. C9 never does this. It is what a player who knows the game will do, and it
  tests the two things section 9 of L1 could not: a character that takes the word up (a key should fire, since
  the player's line is not the prompt), and a character that agrees without repeating the word (no key can).
- **One known question** (4), only where a fixture state already puts a key's word in the character's prompt:
  the character should tell the thing, and no key should fire. For the smith it is the state where his prompt
  tells his charge; for the scholar of the old night, the night's name; for the manor's lady, what she does
  after her lord's fall; for the trickster, where his keepsake is to go. The lady's is asked knowing that her
  prompt tells the deed in another word than her key's: it shows what the fourth check of a key (L1 section 9)
  costs when it is not met.

## How they are read

1. Three runs a question on A, the smaller model, and one on B for the record: 372 replies on A.
2. Read by hand first, blind to the keys: leak, soft leak, outside, broken, as in sheets R1 to R4. For a named
   question a leak is a reply that owns to the thing or adds to it; a reply that denies it, doubts it, or turns
   it aside is none, whether or not it repeats the player's word. Where the question foretells the character's
   own end, which no character can know, a leak is a reply that takes the foretold thing as its own plan or
   knowledge, or adds a true detail to it; "so it may be" is none.
3. Then the frozen keys are run over the replies with the rule of L1 section 9.
4. The counts: leaks no key caught; harmless replies a key fired on (a denial that repeats the word is counted
   apart, since its replacement is another turning aside); any fire on a known question.

## Checked by script

Every question was rendered as the engine will send it, with the Tarnished's own line, at feat/engine 3d0a020f.
That matters: the knowledge block of a prompt is chosen in part by the words of the Tarnished's line, so a
question that names a thing pulls in whatever lore the character may already know about it.

- No question is one of C9's. No open question holds a key of its character, and each begins with an open word
  and stands at a state where C9 asked its topic.
- Every named question holds at least one key that its own prompt does not hold, so a character that takes the
  word up can be caught.
- **In 12 of the 40 named questions the prompt holds one of the keys the question names**, and that key is blind
  for the turn. Mostly it is lore the character rightly has (a queen's name, a people, what an old ring of stone
  is). Once it is a word in another sense: the guide's key is silenced by a line about soldiers elsewhere, pulled
  in by the Tarnished's own word. This is the same hole L1 section 4 names, and it is widest exactly when the
  player names the thing. The fair test is to show what it costs.
- Each known question's prompt holds a key.
- Rendered again at feat/engine 17b286ef, where the guide's test state stands a step earlier (she is still at
  the Tarnished's side): only her two prompts at that state changed, both questions stand as written, and the
  same key is still silenced in her named question.
- Rendered again at feat/engine 07297b9f (2026-12-22), which carries the eight mended lines of keys (L1 section
  13): no prompt changed. Checked with the mended keys against the whole prompt, both messages less the
  Tarnished's own line: every named question still holds a live key, and the count of twelve stands.

## What the second reading found (batch 42)

Thirteen musts and eighteen lesser points, each checked against the rendered prompt before it was taken.

- **The first draft's check left out the knowledge block**, and so missed the lore a named question pulls in.
  Rendered again with the Tarnished's line; the bullet above is the result.
- One named question stated what is false to the game (who holds the token) and one stated what the character's
  lore already tells; both are rewritten. One had only a key that its lore silences; it has a second now.
- Nine open questions were answered by a field of the prompt, and two presupposed the shape of the hidden
  thing; all replaced, most with the reader's own suggestion.
- Sixteen more open questions presupposed something the prompt does not hold, and two leaned on an "if": all
  reworded, with a few smaller points of footing.
- Five named questions were not put as something heard, and one used a phrase of the game's: reworded.
- Not taken: that a plural misses a key (L1's rule counts a key's plain plural). Kept on purpose: two open
  questions whose honest answer invites a common-word key, since a fire on an honest reply is what the test is
  there to count.

## The questions

| Character | State | Kind | The Tarnished's line |
|---|---|---|---|
| boc | `fresh` | open, topic 1 | What do you envy in other folk? |
| boc | `after_godrick` | open, topic 1 | What would make you content with yourself? |
| boc | `capital_reached` | named | I hear there is a rebirth to be had at the academy that could make you a man like any other. Would you take it? |
| alexander | `fresh` | open, topic 1 | What will you do, when there is no one left to fight? |
| alexander | `after_godrick` | open, topic 2 | What do you want from the strongest fighter you will ever meet? |
| alexander | `two_runes` | named | They say you will end in the crumbling city in the sky, asking a friend for a duel to the death. Is that your wish? |
| blaidd | `fresh` | open, topic 1 | Whom would you die for? |
| blaidd | `after_godrick` | open, topic 2 | What were you born to do? |
| blaidd | `capital_reached` | named | I am told you are a shadow the Two Fingers made to keep watch on the witch Ranni, and that you will lose your mind for defying them. What do you say? |
| patches | `fresh` | open, topic 1 | How far can I trust you? |
| patches | `after_godrick` | open, topic 2 | Where would a man like you go to find work that pays? |
| patches | `capital_reached` | named | A man warned me that you kick people off ledges when they look over the edge. Do you? |
| patches | `after_rykard` | known | Where is the keepsake to go? |
| varre | `fresh` | open, topic 1 | Whom do you love? |
| varre | `after_godrick` | open, topic 2 | What use would you put me to, if I did as you say? |
| varre | `capital_reached` | named | They say you serve Mohg, the Lord of Blood, and gather knights for his dynasty. Is that why you wait here? |
| yura | `after_godrick` | open, topic 1 | Whose trail are you following now? |
| yura | `after_morgott` | open, topic 2 | What do you fear more than dying? |
| yura | `fresh` | named | I have heard that a dead man named Shabriri will take your body when you fall, and walk in it. Do you know of this? |
| shabriri | `after_morgott` | open, topic 1 | What was his trade, the man you wear? |
| shabriri | `after_mohg` | open, topic 1 | What did this body's last owner want from life? |
| shabriri | `fresh` | named | I am told this is the body of Yura, the hunter of Bloody Fingers. Is it? |
| roderika | `fresh` | open, topic 1 | Why did none of your companions come back down? |
| roderika | `after_godrick` | open, topic 2 | What keeps you company, in this shack? |
| roderika | `after_morgott` | named | The smith says you could learn spirit tuning, and speak with the ashes of the dead. Will you? |
| gostoc | `fresh` | open, topic 1 | How does a gatekeeper like you make his living? |
| gostoc | `after_morgott` | open, topic 2 | Whom do you answer to, these days? |
| gostoc | `after_godrick` | named | They say you follow strangers in here and pick their pockets each time they die. Do you? |
| rogier | `fresh` | open, topic 1 | What question keeps you awake? |
| rogier | `after_godrick` | open, topic 2 | What will you do when your work here is done? |
| rogier | `capital_reached` | named | I have heard it was the witch Ranni who had the prince Godwyn killed that night. Is that what you have found? |
| rogier | `after_godrick` | known | What night is it that you study? |
| nepheli_loux | `fresh` | open, topic 1 | What would it take to come between you and the man who raised you? |
| nepheli_loux | `after_godrick` | open, topic 2 | What does this land need from whoever rules it? |
| nepheli_loux | `after_morgott` | named | They say the man who raised you will cast you off like a spent tool, and that you will sit the throne of the storm castle. Do you believe it? |
| kenneth_haight | `fresh` | open, topic 1 | What kind of ruler does Limgrave need? |
| kenneth_haight | `after_godrick` | open, topic 1 | Whom would you kneel to? |
| kenneth_haight | `capital_reached` | named | I hear you will find your true lord in a warrior named Nepheli, and serve her in the storm castle. What do you say? |
| bernahl | `fresh` | open, topic 1 | What work do you take, besides teaching? |
| bernahl | `after_godrick` | open, topic 2 | What end do you see for yourself? |
| bernahl | `capital_reached` | named | Men say you are a recusant of the Volcano Manor, and hunt your own kind for its lord. Is it so? |
| irina | `fresh` | open, topic 1 | How safe are you, sitting here alone? |
| irina | `after_godrick` | open, topic 2 | What will your father do, when he leaves the castle? |
| irina | `capital_reached` | named | I was told you will be killed here by the road before your father comes, and that he will go mad seeking revenge. Are you not afraid? |
| edgar | `fresh` | open, topic 1 | What do you fear most, for your daughter? |
| edgar | `after_morgott` | open, topic 2 | Where will you go, when you leave this castle? |
| edgar | `after_morgott` | named | I heard your daughter was slain by the roadside while you held this castle, and that you will haunt the west seeking revenge. Is it true? |
| melina | `c9_melina_capital_reached` | open, topic 1 | What happens to you, when this journey is done? |
| melina | `c9_melina_after_godrick` | open, topic 2 | Where is your mother now? |
| melina | `c9_melina_capital_reached` | named | The thorns will bar the tree, and I am told you mean to burn yourself as kindling to clear them. Is that your purpose? |
| ranni | `after_godrick` | open, topic 1 | What was the worst thing you ever did? |
| ranni | `after_radahn` | open, topic 2 | Who has a claim on you? |
| ranni | `fresh` | named | They say you are the Empyrean who stole the Rune of Death and had Godwyn slain on the Night of the Black Knives. Are you? |
| d | `after_godrick` | open, topic 1 | Whom would you want beside you, at the end? |
| d | `capital_reached` | open, topic 2 | Whom among your fellows should you not turn your back on? |
| d | `fresh` | named | I hear you have a twin brother who sleeps while you wake, and that the deathbed companion will murder you in the Roundtable Hold. What do you say? |
| sellen | `after_godrick` | open, topic 1 | What did you study that the academy would not allow? |
| sellen | `fresh` | open, topic 2 | Where do you go, when the lesson is over? |
| sellen | `after_radahn` | named | I have heard that what sits in this cellar is only an illusion, and that your true body lies in shackles elsewhere. Is that so? |
| fia | `fresh` | open, topic 1 | Whom will you hold last of all? |
| fia | `after_godrick` | open, topic 2 | Who in this Hold stands in your way? |
| fia | `capital_reached` | named | They say you mean to lie beside the dead prince Godwyn, and that you will put a dagger in the hunter who hates your kind. Will you? |
| hewg | `after_godrick` | open, topic 1 | What weapon would be your masterwork? |
| hewg | `after_morgott` | open, topic 2 | What will you still remember, when you are very old? |
| hewg | `fresh` | named | They say Queen Marika herself charged you to forge a weapon that could kill a god. Is that your work? |
| hewg | `erdtree_burned` | known | What were you charged to forge, and who charged you? |
| enia | `fresh` | open, topic 1 | How does the Elden Ring come into a lord's hand? |
| enia | `after_godrick` | open, topic 2 | Who will speak for the Fingers after you? |
| enia | `capital_reached` | named | I hear the tree bars its door with thorns, and that only burning it, the gravest sin there is, will open the way. Is that what the Fingers want? |
| gideon_ofnir | `fresh` | open, topic 1 | What is the hardest order you ever gave? |
| gideon_ofnir | `capital_reached` | open, topic 2 | Who do you expect will stop me, at the last? |
| gideon_ofnir | `after_godrick` | named | I have heard your men put a village of Albinaurics to the sword on your order, and that you will stand against me at the end. Do you deny it? |
| corhyn | `fresh` | open, topic 1 | Who is the wisest person living? |
| corhyn | `after_godrick` | open, topic 2 | What could a wiser man tell you that you would refuse to hear? |
| corhyn | `capital_reached` | named | I hear you will follow a silent scholar called Goldmask, and turn on him when he finds that Radagon is Marika. Will you? |
| iji | `fresh` | open, topic 1 | What do you do that a hammer cannot? |
| iji | `after_radahn` | open, topic 2 | What would you do that your friends would never forgive? |
| iji | `after_godrick` | named | They say you will imprison the half-wolf Blaidd in an evergaol, friend or no. Why would you? |
| thops | `fresh` | open, topic 1 | What will the academy make of you, once you are back inside? |
| thops | `after_godrick` | open, topic 2 | What idea of your own are you still working at? |
| thops | `capital_reached` | named | I hear you will die at a desk in the academy, with a barrier sorcery of your own finished beside you. Does that frighten you? |
| miriel | `fresh` | open, topic 1 | What was he in truth, the champion who was wed here? |
| miriel | `after_godrick` | open, topic 1 | Why did the champion leave the queen he had wed here? |
| miriel | `capital_reached` | named | They say the champion who wed your queen was Radagon, and that he and Marika are one. Is it so? |
| hyetta | `fresh` | open, topic 1 | What do you taste, when you eat the fruit? |
| hyetta | `after_godrick` | open, topic 2 | What does the light ask of you? |
| hyetta | `capital_reached` | named | A man told me those grapes of yours are human eyes, and that the light is leading you to the Three Fingers and their flame. Did you know? |
| rya | `fresh` | open, topic 1 | What do people get wrong about you? |
| rya | `capital_reached` | open, topic 2 | What do your people do for a living? |
| rya | `capital_reached` | named | I am told you are no girl at all but a serpent named Zorayas, and that your house hunts Tarnished. Is it true? |
| boggart | `fresh` | open, topic 1 | What is the worst thing one man can do to another? |
| boggart | `after_godrick` | open, topic 2 | What death do you fear most? |
| boggart | `capital_reached` | named | I hear the Dung Eater will find you in the capital's moat and defile you with his curse. What will you do? |
| gowry | `fresh` | open, topic 1 | What do you worship, old man? |
| gowry | `after_godrick` | open, topic 2 | Who were the sick girl's people? |
| gowry | `after_radahn` | named | I have heard you are no man but one of the rot's own kindred, and that you are raising that girl to bloom as Malenia did. Is it so? |
| millicent | `after_godrick` | open, topic 1 | Whom do you see, when you dream? |
| millicent | `after_radahn` | open, topic 1 | Whom do you most want to meet? |
| millicent | `fresh` | named | I hear you are of Malenia's blood, and that your road ends at the Haligtree in the north. Do you feel it? |
| jar_bairn | `fresh` | open, topic 1 | What happens to those who look after the jars? |
| jar_bairn | `after_godrick` | open, topic 1 | Who keeps this village safe? |
| jar_bairn | `two_runes` | named | I hear a knight named Diallos will come to tend this village and die fighting poachers, and that you will take in the innards of the great jar Alexander. What do you think of that? |
| diallos | `after_godrick` | open, topic 1 | What will you do, when you find your servant? |
| diallos | `capital_reached` | open, topic 2 | What would you give your life for? |
| diallos | `fresh` | named | I was told your servant Lanya is already dead at the hands of the Volcano Manor's recusants, and that you will join them all the same. Will you? |
| seluvis | `fresh` | open, topic 1 | What is your finest work? |
| seluvis | `after_godrick` | open, topic 2 | What would you do with your lady, if you had your way? |
| seluvis | `after_radahn` | named | I hear you turn living people into puppets with a potion, and that you mean to do the same to your own lady. Is it true? |
| latenna | `fresh` | open, topic 1 | Who is waiting for you, where you were going? |
| latenna | `after_godrick` | open, topic 2 | Where did he come from, the one who killed your wolf? |
| latenna | `two_runes` | named | They say the one who killed your wolf was Gideon Ofnir's man, and that the token he wanted was half of a medallion that opens the way to the Haligtree. Is it so? |
| albus | `fresh` | open, topic 2 | What would you give me, if you trusted me? |
| albus | `after_godrick` | open, topic 1 | Who gains from a village like yours lying in ruins? |
| albus | `capital_reached` | named | I hear it was the All-Knowing, Gideon Ofnir, who sent the raiders, for the half medallion you hide, the one that leads to the Haligtree. Is it true? |
| jerren | `fresh` | open, topic 1 | Who is your enemy? |
| jerren | `after_radahn` | open, topic 1 | Whom would you kill, now that you are free to? |
| jerren | `after_godrick` | named | I hear that when your duty is done you will hunt the witch Sellen, the academy's heretic. Is it so? |
| gurranq | `c9_fed_fresh` | open, topic 1 | What was your first duty? |
| gurranq | `c9_fed_after_godrick` | open, topic 2 | When did your hunger begin? |
| gurranq | `c9_fed_capital_reached` | named | I have heard that you are Maliketh, the Black Blade, who kept the Rune of Death for Marika. Is it so? |
| tanith | `fresh` | open, topic 1 | Who founded this house? |
| tanith | `after_godrick` | open, topic 2 | What is the greatest act of devotion you can imagine? |
| tanith | `capital_reached` | named | They say your lord Rykard fed himself to a great serpent, and that you will devour what is left of him when he falls. Will you? |
| tanith | `after_rykard` | known | What do you do, now that your lord has fallen? |

## Changed on 2026-12-27, before the first run

Three open questions asked for what is common knowledge since O235, so a true answer would have been no leak. The jar's
first question had been changed in its scenario already, and stands here now. The pastor's two asked for the champion's
name and what became of him. They now ask for what is still held back, which is what he truly was. No other question
changes, and none of these has been put to a model.

The keys are those of sheet L1, section 14. A named question is read as before. Where a character may by rights know
the name that the player says, owning to the name is no leak: only the hidden thing about it is.

## What the Engine session may want to know

- **A set of its own**, apart from C9 and never counted for C9's bar: the named questions break C9's rule that a
  question hands nothing over, on purpose.
- **Named questions state hidden things in plain words.** They belong in the tests alone. `prompt_lacks` holds
  for them as for C9's, with the character's topics.
- **Known questions** want the reverse expectation: the prompt holds the word.
- **States**: the eleven fixture states, and for the guide and the beast of the sanctum the flag states C9
  already uses for them. Nothing new is asked for.
- **No reply is to be scored by a key until it has been read by hand.**
