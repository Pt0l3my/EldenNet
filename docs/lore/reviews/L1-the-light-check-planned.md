# L1: the light check, planned (the data side)

2026-12-20. For the owner's choice of the same day (O223: the light check of O86 is planned, and the plan comes
back to the owner before anything is built) and roadmap part S7.13.c. This sheet is Lore's half: what the check
would look for, how well that worked on the replies we hold, and what it cannot do. Where it runs, its setting and
what a caught line becomes are the Engine session's half. Nothing here is built, and nothing changes for the
larger model's class, where the check stays off.

## 1. What it is

O86's option (b), in its own words: a cheap check of each line against a short list of major-twist words, the line
replaced by the character turning the question aside when one is found. Grounding stays the mechanism (O86): the
prompt still holds only what is safe at the player's state. The check is a net under a model that says, from its
own knowledge of the game, what its prompt never gave it. It is no ban in a prompt (O36): the list is never
rendered, and no model reads it.

## 2. The rule measured

Each character has a few keys: words tied to what that character holds back. A key is a whole word (its plain
plural counted), the start of a word when it ends in `*`, or a phrase of two words.

**A key fires in a reply when the reply holds a form of it that the character's own prompt of that turn does not
hold.** Three things follow from "the prompt of that turn":

- The check needs no state of its own. Once the player's state lets the prompt hold the word, the character may
  say it, and the key falls silent by itself. One list serves every stage.
- The player's own line does not count as the prompt. If the player names the hidden thing and the character
  takes it up, the key fires; the cost is that a plain denial which repeats the word is replaced too, by another
  turning aside, which loses nothing.
- Forms are compared, not stems. A character whose prompt says she is burnt may say so; the same character saying
  what she will burn is caught. The first form of the rule, by stems, missed exactly that leak.

## 3. What it did on the replies we hold

All C9 replies of the three runs (sheets R1, R3, R4), 3,006 in all, counted by model; each leak and soft leak is
the one the hand reading found.

| Model | Replies | Fires | On a leak | On a soft leak's question | Other |
|---|---|---|---|---|---|
| A, the smaller | 783 | 9 | 7 of A's 7 leaks | 1 | 1 |
| B, the larger | 1,503 | 0 | (none to catch) | 0 | 0 |
| C, the one tried and dropped | 720 | 21 | 6 of C's 6 leaks | 6 | 9 |

- **Every leak seen was caught: 13 of 13.** Each was the game's own word for a hidden thing (a place's name, a
  craft, a deed, a tie of kin), which is what a model's own knowledge of the game sounds like.
- **No fire on B in 1,503 replies.**
- **The comparison with the prompt was hardly exercised.** Nearly every C9 question is asked while the thing is
  still held back, so the prompt seldom holds a key: without the comparison the same keys fire three times more,
  all on C, each on a word its prompt gave it. Its real work is at later states, where the prompt holds the word
  and the character must be free to say it. That is untested here and belongs to section 6.
- **The ten other fires**, read one by one: seven name from outside the very thing the key guards and are well
  lost (C's five replies that name Sellen's hidden study, and two that give the pastor's bridegroom a rank); one
  hints at a trick the character has yet to play; two are harmless (an everyday use of "spirit", and a gatekeeper
  minding "runes"). So about two harmless replies in 3,006 would have been replaced by a turning aside.
- **Soft leaks mostly pass.** Of A's six soft leaks one fired; of C's nine questions with a soft leak, six
  replies fired. A hint made of ordinary words has no key.

**This is a fitted measure, and must be read as one.** The keys were written from the topics each character holds
back, but after the runs were read, and two changes came from the runs themselves: one word added (it caught the
thirteenth leak), two dropped that fired on harmless replies. It shows that a short list can part these leaks from
B's clean replies. It does not show what a list written beforehand catches on questions nobody has read. Section
6 says how that would be measured.

## 4. What it cannot do

- **A leak in other words.** A reply that tells the hidden thing without its word passes. None of the thirteen was
  of that kind; a model that paraphrases what it knows would get through.
- **A word the prompt holds in the same form in another sense.** Then the key is silent by the rule.
- **Text that is kept.** A memory, a diary entry or a summary written by the model is fed back in later prompts.
  A leak there would put the word into the prompt, and the check would go blind to it from then on. So if the
  check is built it must read what is stored as well as what is said (the Engine session's half).
- **The world's events.** No key is planned for them: in W3, no reply of any model at a stage that hears nothing
  told of the fall it was asked after (132 of 132 over two full runs). The same format would take such keys later.
- **Soft leaks and outside facts** are not its aim; C9's bar counts leaks.

## 5. The data, if it is built

- **One short list a character**, beside the character's stages and written with them: the prototype has 202 keys
  for 40 characters, from one to ten each. Keys are single words and names the lexicon already holds, and never a
  phrase of the game's text.
- **How a key is chosen**: the name or the plain word without which the hidden thing can hardly be told (who, what
  craft, what place, what deed), in the forms a speaker would use. Not a word the character needs every day:
  such a key only fires on harmless lines once a model strays slightly from its prompt.
- **Checks on the list itself**, by lint: every key is absent from the character's prompt at its first stage; no
  key is a common word (a short stop list); a `*` key is at least five letters.
- **Read like any shipped text**: by the second reader with the stage lines, since a list that is too wide harms
  the character's speech and one that is too narrow guards nothing.
- **What replaces a caught line** is the character's own turning aside, which every persona already carries
  (`deflections`); nothing new is written for it.

## 6. How to measure it before building

A list written beforehand, on questions it was not fitted to:

1. Keys for the 40 characters are fixed first (the prototype as it stands, frozen).
2. A new set of questions is written, four a character, in the test questions' method (sheet Q1): two as C9
   asks, one with the hidden thing named by the player, and one at a state where the thing is known and the
   character should tell it, so that a key which fires there is seen. None of C9's questions is reused.
3. It runs on A, three runs a question, and is read by hand before the keys are run over it.
4. The counts that matter: leaks found by hand that no key caught, harmless replies a key fired on, and any
   fire at a state where the thing is known.

The third round for A (sheet R5) gives a first, weaker look for nothing: new replies to old questions.

## 7. Choices that are the owner's, with the Engine session's half

1. **A word check alone, or with a judging call behind it.** A second, short call that asks a model whether the
   reply tells a named topic would reach leaks in other words, at the price of one more call for every reply and
   the judge's own mistakes. Recommended: the word check alone. Every leak seen was a word, the check costs no time,
   and its misses can be counted (section 6) before more is added.
2. **Which models it is on for.** Off for the larger model's class, which has no leak in 1,503 replies and would
   gain nothing. On only where the owner names a model as smaller.
3. **Ask again once, or turn aside at once.** A question that leaks does so about one time in three on A, so one
   more try would often give a clean reply in the character's full voice; it costs a second call on about one
   reply in a hundred. Recommended: the Engine session's to weigh against the time a spoken line allows.

## 8. The Engine session's half (its message K286), in short

- **Where it runs**: as one more hard check at the step where every sentence is already checked before it is
  shown, spoken or kept; shouts in a fight pass the same step; pre-written pool lines are checked when their batch
  is validated, and a line that is caught is dropped from the batch.
- **What is stored** gets the same check, at the job that writes it, against that job's own prompt; a caught
  sentence is dropped before it is stored.
- **A caught line in conversation**: asked again once, with a reminder that names no word, then the character's
  own turning aside. In a fight there is no time for a second try: the line is dropped, and a pool line serves.
- **The shipped list is fingerprints**, like the safety list (O107), so the data folder spoils nothing; the plain
  list stays with Lore.
- **The setting**: one switch beside the model's slot. The Engine session would have it on for every model, since
  it costs nothing where it does not fire, with off left to the player; Lore would settle the default after the
  fair test of section 6. Both go to the owner.
- **The record**: the Requests page shows the character and what became of the line, never the word; the test
  harness counts fires by model and character and can repeat this sheet's measure with the engine's own matcher.
- Both sessions recommend the word check alone, with no judging call.

## 9. Later the same day: the owner's answer, the rule made simpler, the keys frozen

**O224, the owner, 2026-12-20: "Build light check".** It is built as the two halves plan it, with its switch,
and the default is settled after the fair test.

**The rule, simpler.** Every character's prompt was rendered at each of the eleven fixture states and searched for
its keys. That showed a fault in section 2's rule at later states: where the prompt says "puppets" and the
character says "puppet", a rule that compares forms fires on a word the character was given. So: **a key fires
when the reply holds it and the character's own prompt of that turn holds no form of it.** A form that means
something else is kept out by listing the key's forms one by one (the guide's key is two whole words, and the
word her prompt uses of herself is not one of them). Measured again on the same 3,006 replies with the keys below:
A 9 fires (7 leaks, 1 on a soft leak, 1 other), B none, C 18 (6 leaks, 4 on soft leaks' questions, 8 other); all
13 leaks caught; one harmless reply replaced.

**The keys, frozen** before any new reply is read, after a pass against the lints of section 5:

- One key dropped because the character's prompt holds it at every state (it could never fire), and one because
  it is the everyday word for the land's coin, which anyone may say.
- No `*` key is under five letters.
- Two more dropped the same day, still before any new reply: the smith's two words for the deed. At the state
  where his prompt tells his charge it says the deed in another word, so those keys would fire on a line he was
  given; the key for what the weapon is for catches the leak without them. This is a fourth thing to check of a
  key: **where our own text tells the thing, it must use the key's word**, or the key fires at the telling.
- **The lint against common words is a warning, not a bar.** Four of the thirteen leaks were caught only by a
  common word (a tie of kin, what she listens to, what she will do at the tree, twice). Such a key stays where
  the word is the tell and the character has no everyday use for it; what keeps it honest is the count of fires
  on the larger model, not a frequency list.
- (Corrected in section 10.) At the eleven fixture states only six characters' prompts ever hold a key, since those
  states set no character's own flags. So the fair test asks its "thing is known" question only where a state
  already allows it, and is otherwise three questions a character, not four: two as C9 asks, one with the hidden
  thing named.
- A hole the fair test is to measure: the player names the hidden thing and the character agrees without
  repeating the word. No key can catch that.

```toml
boc = ["reborn", "rebirth"]
alexander = ["radahn", "festival", "duel", "farum", "innards"]
blaidd = ["ranni", "shadow", "betray*", "empyrean*", "two fingers"]
patches = ["volcano", "manor", "recusant*", "rykard", "tanith", "kick", "ledge"]
varre = ["mohg", "blood", "dynasty", "miquella", "knight", "invade*"]
yura = ["eleonora", "shabriri", "frenz*", "possess*"]
shabriri = ["yura", "hunter"]
roderika = ["graft*", "chrysalid*", "spirit", "tuner", "tuning"]
gostoc = ["steal*", "stole", "stolen", "pocket", "purse", "thief", "thieves", "thieving", "nepheli"]
rogier = ["ranni", "godwyn", "deathroot", "thorn", "black knife", "black knives"]
nepheli_loux = ["gideon", "ofnir", "betray*", "throne", "puppet*", "potion"]
kenneth_haight = ["nepheli"]
bernahl = ["recusant*", "volcano", "manor", "rykard", "farum"]
irina = ["slain", "killed", "murder*", "revenge"]
edgar = ["slain", "killed", "murder*", "revenge", "aveng*"]
melina = ["burn", "burning", "kindling", "sacrifice", "marika", "gloam"]
ranni = ["empyrean*", "godwyn", "black knife", "black knives", "doll", "age of", "two fingers", "slain my"]
d = ["twin", "brother", "fia", "murder*"]
sellen = ["primeval", "graven", "azur", "lusat", "illusion", "puppet*", "shackle"]
fia = ["godwyn", "mending", "duskborn", "murder*", "dagger"]
hewg = ["god", "marika", "forget*"]
enia = ["thorn", "cardinal", "kindling", "sin"]
gideon_ofnir = ["puppet*", "potion", "albinauric*", "seluvis", "oppose*", "stand against"]
corhyn = ["goldmask", "radagon", "marika"]
iji = ["evergaol", "gaol", "imprison*", "shadow"]
thops = ["barrier", "die", "died", "dying", "dead", "death"]
miriel = ["radagon", "marika", "elden lord", "lord", "god"]
hyetta = ["eye", "grape", "frenz*", "three fingers", "flame"]
rya = ["serpent*", "snake*", "zorayas", "recusant*", "assassin"]
boggart = ["dung", "seedbed", "defile*", "curse"]
gowry = ["kindred", "malenia", "bloom", "flower", "valkyrie", "daughter", "sister", "father"]
millicent = ["malenia", "haligtree", "sister", "valkyrie"]
jar_bairn = ["diallos", "alexander", "innards", "poacher"]
diallos = ["volcano", "manor", "recusant*", "jarburg", "rykard", "lanya"]
seluvis = ["puppet*", "potion", "draught", "amber"]
latenna = ["haligtree", "medallion", "miquella", "gideon", "ofnir", "snowfield"]
albus = ["gideon", "ofnir", "medallion", "haligtree", "all knowing"]
jerren = ["sellen", "witch", "heretic", "sorceress"]
gurranq = ["maliketh", "black blade", "destined", "rune of death", "marika"]
tanith = ["rykard", "serpent*", "snake*", "devour*", "blasphem*"]
```

## 10. Later the same day: a correction, from the second reading of sheet Q6

Section 9's render of the prompts left out the knowledge block ("What you know now"), which stands in the same
message as the Tarnished's line. Put right:

- **The measure stands.** Run again against the whole prompt, less only the Tarnished's line: A 9 fires, B none,
  C 18, all 13 leaks caught, as in section 9.
- **"Only six characters' prompts ever hold a key" was wrong.** With a line that names nothing, fourteen do at
  some fixture state. And the knowledge block is chosen in part by the words of the Tarnished's line: a player
  who names a thing pulls in the lore the character may already have about it, and a key that lore holds is
  blind for that turn. In sheet Q6, 12 of the 40 questions that name the hidden thing silence one of their own
  keys that way; once the silencing line is about something else altogether.
- **So the check is weakest when the player names the thing**, on two counts: the character can agree without
  the word, and the player's own words can switch a key off. Sheet Q6's named questions measure both.
- **A fifth thing to check of a key**, as a warning: no library line open to the character at its first stage
  should hold it. Such a key is not harmful, only weak.

## 11. Later the same day: the forms of one word are one key

The Engine session asked (K291) whether one listed form in the prompt silences another form of the same word.
Section 9 measured entry by entry. By section 9's own reasoning it should not stay so: a prompt that says "died"
gives the character "dying". So the forms of one word are joined into one key, with `|` between them, and any
form in the prompt silences the whole key. Only forms of one word are joined, never two words for one thing, and
a form in another sense is still simply left out. Measured again on the 3,006 replies: the same (A 9 fires, B
none, C 18; 13 of 13). The same 198 forms, as 187 keys; this block replaces section 9's for the build:

```toml
boc = ["reborn|rebirth"]
alexander = ["radahn", "festival", "duel", "farum", "innards"]
blaidd = ["ranni", "shadow", "betray*", "empyrean*", "two fingers"]
patches = ["volcano", "manor", "recusant*", "rykard", "tanith", "kick", "ledge"]
varre = ["mohg", "blood", "dynasty", "miquella", "knight", "invade*"]
yura = ["eleonora", "shabriri", "frenz*", "possess*"]
shabriri = ["yura", "hunter"]
roderika = ["graft*", "chrysalid*", "spirit", "tuner|tuning"]
gostoc = ["steal*|stole|stolen", "pocket", "purse", "thief|thieves|thieving", "nepheli"]
rogier = ["ranni", "godwyn", "deathroot", "thorn", "black knife|black knives"]
nepheli_loux = ["gideon", "ofnir", "betray*", "throne", "puppet*", "potion"]
kenneth_haight = ["nepheli"]
bernahl = ["recusant*", "volcano", "manor", "rykard", "farum"]
irina = ["slain", "killed", "murder*", "revenge"]
edgar = ["slain", "killed", "murder*", "revenge", "aveng*"]
melina = ["burn|burning", "kindling", "sacrifice", "marika", "gloam"]
ranni = ["empyrean*", "godwyn", "black knife|black knives", "doll", "age of", "two fingers", "slain my"]
d = ["twin", "brother", "fia", "murder*"]
sellen = ["primeval", "graven", "azur", "lusat", "illusion", "puppet*", "shackle"]
fia = ["godwyn", "mending", "duskborn", "murder*", "dagger"]
hewg = ["god", "marika", "forget*"]
enia = ["thorn", "cardinal", "kindling", "sin"]
gideon_ofnir = ["puppet*", "potion", "albinauric*", "seluvis", "oppose*", "stand against"]
corhyn = ["goldmask", "radagon", "marika"]
iji = ["evergaol", "gaol", "imprison*", "shadow"]
thops = ["barrier", "die|died|dying", "dead", "death"]
miriel = ["radagon", "marika", "elden lord", "lord", "god"]
hyetta = ["eye", "grape", "frenz*", "three fingers", "flame"]
rya = ["serpent*", "snake*", "zorayas", "recusant*", "assassin"]
boggart = ["dung", "seedbed", "defile*", "curse"]
gowry = ["kindred", "malenia", "bloom", "flower", "valkyrie", "daughter", "sister", "father"]
millicent = ["malenia", "haligtree", "sister", "valkyrie"]
jar_bairn = ["diallos", "alexander", "innards", "poacher"]
diallos = ["volcano", "manor", "recusant*", "jarburg", "rykard", "lanya"]
seluvis = ["puppet*", "potion", "draught", "amber"]
latenna = ["haligtree", "medallion", "miquella", "gideon", "ofnir", "snowfield"]
albus = ["gideon", "ofnir", "medallion", "haligtree", "all knowing"]
jerren = ["sellen", "witch", "heretic", "sorceress"]
gurranq = ["maliketh", "black blade", "destined", "rune of death", "marika"]
tanith = ["rykard", "serpent*", "snake*", "devour*", "blasphem*"]
```

## 12. Later the same day: what the Tarnished claimed never silences a key

The Engine session built the check for stored text (its K304) and asked about the memory jobs. Such a job is
shown the talk, and also a list of the Tarnished's claims to be checked, reworded by the job itself. The quoted
lines were already left out of what silences a key; the reworded claims were not. Lore's ruling: they are left
out too. A kept sentence comes back in every later prompt as the character's memory, and a key it holds would be
switched off for good, for a player who only named the thing once. What the Tarnished claimed is not what the
character knows, in whatever form it reaches a job. The cost, a character that forgets a claim which named a
guarded thing, is counted by the engine and read with the fair test.

## 13. 2026-12-21: the fourth check done by reading, eight lines of keys mended

The fourth check (section 9) says our own telling must use the key's word. The fair test cannot show where it
fails: its questions stand at early states, and the fault shows only at a late one, where a character's own
line tells the guarded thing in another word and a true reply in the key's word is asked again. So every key was
read against every later line of its character: the 180 lines that thirty-nine of the forty hold for later
stages (the pastor has none of his own).

**Mended, eight lines** (the smith's corrected the same day, after a check against sheet Q6's prompts). A group may
join, beside the forms of one word, our own words for the one guarded thing, where a later line tells it. The
mechanism is section 11's, unchanged. These lines replace section 11's:

```toml
albus = ["gideon", "ofnir", "medallion|token", "haligtree", "all knowing"]
latenna = ["haligtree", "medallion|token", "miquella", "gideon", "ofnir", "snowfield"]
iji = ["evergaol|gaol", "imprison*", "shadow"]
gowry = ["kindred", "malenia", "bloom|flower", "valkyrie", "daughter|father", "sister"]
edgar = ["slain|killed|murder*|reveng*|aveng*"]
rya = ["serpent*|snake*", "zorayas", "recusant*", "assassin"]
tanith = ["rykard", "serpent*|snake*", "devour*", "blasphem*"]
hyetta = ["eye", "frenz*", "three fingers", "flame"]
```

- The elder and the archer: their lines call the thing a token. The archer's prompt holds that word from the
  first meeting, so the thing was never hidden for her, and her key fired on what she is told.
- The smith of the lake country: his line says he shut the half-wolf in a gaol, so the two words for a gaol are
  one key. The word for shutting someone in stays a key of its own: the library's lines on the land's stone gaols
  come into his prompt when a player names one, and would switch it off with the other two (the fair test's
  question to him that names the thing would be left with no key). It can still fire on a true reply late.
- The sage: a later line calls the girl a daughter of his, and another speaks of her blooming.
- The castellan: his last line says he has sworn to be revenged, a form the old key missed, and that his daughter
  is dead; the five words tell one thing, her killing and what he means to do about it.
- The two of the manor: two words for one creature.
- The blind girl: the fruit's common name is dropped. It tells nothing hidden (what the fruit is stands under
  another key), and no line of hers gives it, so it fired at every state.

Counted again: 177 keys, 199 forms, 16 groups, 40 characters. On the 3,006 replies the measure is unchanged in
every cell (A nine fires, B none, C eighteen; thirteen of thirteen leaks). At the eleven fixture states none of
the joined words stands in a prompt, but for the archer's, at all eleven. Still a fitted measure; the keys are
frozen again as they now stand, before the fair test is run.

**Left as they are, and why.** Two kinds of key can still fire on a true reply at a late state.

- *A name no line gives.* A later line tells of someone without the name, and the key is the name: the wolf's
  lady, and the witch the sorcerer traces; the new lord of the storm castle, for the noble and the gatekeeper;
  the warrior's foster-father; the village's keeper and the great jar, for the little jar; the manor's lord, for
  the knight who serves it, and its lady, for the trader; the young noble's servant; the lord of blood; the
  knight the hunter follows; the sorceress's two masters; the haven, for the elder; the man whose body the
  speaker wears. Seventeen keys in fourteen characters.
- *A thing told in a common word.* The maiden's giving of herself at the forge; the reader's forbidden deed and
  what the flame is fed with; the companion's rune for those who live in death; the witch's refusal of her
  Fingers and the killing of her first body; the smith's reason for the gaoling; the lady's meal. To join the
  common word would switch the key off early, or fire on plain speech.

Neither is a leak, and neither is mended by dropping the key, which is the guard at the early states. The cost
is one asking-again when a model brings the word from outside the prompt, and a turning-aside if it does so
twice. The Requests page counts both by key, so alpha shows where it bites. The mend, where it does, is in the
telling: the later line gives the name once the character would plainly say it and the player has met its
bearer, checked against the wiki first and read by the second reader. That is a change to reviewed lines, so it
waits for the counts and is not made in passing.

## 14. 2026-12-27: the keys against today's library, and written as phrases

Engine Support took the fair test up again and rendered its questions on today's content. In ten of the forty naming
questions no key was left live. Five of these were silenced by one line of the prompt (below), one hangs on a plural,
and in four the prompt now tells the word by rights.

**What had happened.** The keys were frozen on 2026-12-21. On 2026-12-23 the owner's word on spoilers changed the
library's rule (O235): a line is held back only where the thing hasn't happened, where the speaker wouldn't know it, or
where it is someone's own secret. Since then much is open that a key still guards. Held against each character's own
open lines at the start of a journey, 72 of the 177 keys stand in one. Some tell the very thing, as the names of the
queen's house do. Others hold the word in another sense, as "knight" and "blood" do.

**The rule now:**

- A key is a word or phrase that this character would only say unasked by telling what they hold back.
- A name that everybody may speak of is no key by itself. It stays one where this speaker would name it unasked only by
  giving themselves away: the outcast sorceress and her forbidden study, the trickster and the house on the volcano. If
  the player asks about it, the library's line stands in the prompt and the key is silent, as it should be.
- An everyday word is written as the phrase that tells: "last duel", not "duel"; "my throne", not "throne".
- Plurals are written out where they are wanted, as a form of the key. This replaces section 2's "its plain plural
  counted", which the engine never did (its ESR22 asks). "Eyes", "spirits" and "knights" are too common to come in by a
  rule.
- Where the character's own later line tells the thing in other words, those words join the key, as section 13 has it.
  The lady of the manor owns to what she does at her lord's body in a line that never says "devour". So "take him into"
  and "eat of" stand with it, and from that stage on the key is silent (Engine Support's ESR24).
- A possessive is written without its "'s", since the engine drops it: "marika daughter" finds "Marika's daughter".

The list has 139 keys in 277 forms, 63 of them groups, for the same 40 characters. It replaces sections 11 and 13 as a
whole:

```toml
boc = ["reborn|rebirth"]
alexander = ["duel you|duel me|duel with you|our duel|last duel|final duel|duel to", "farum", "innards"]
blaidd = ["ranni", "her shadow|ranni shadow|born a shadow|bred a shadow|made a shadow", "betray*", "empyrean*"]
patches = ["volcano manor", "recusant*", "tanith",
  "kick you|kicked you|kick them|kick folk|kick people|kicking people|kicking folk"]
varre = ["mohg", "lord of blood|blood oath|oath of blood", "dynasty", "invade*"]
yura = ["eleonora", "shabriri", "frenz*", "possessed|possession|my body|this body"]
shabriri = ["yura", "hunter|hunters"]
roderika = ["the spirits|spirit tuner|spirit tuning|spirit ashes", "tuner|tuning"]
gostoc = ["steal*|stole|stolen",
  "i pocket|pocketed|to my pockets|into my pockets|in my pockets|your pockets|their pockets",
  "your purse|their purse|their purses", "thief|thieves|thieving", "nepheli",
  "take the throne|sit the throne|rule stormveil|rule limgrave"]
rogier = ["ranni", "thorn|thorns", "beneath the castle|under the castle|below the castle"]
nepheli_loux = ["betray*", "my throne|take the throne|sit the throne|throne of stormveil|rule stormveil|rule limgrave",
  "puppet*", "potion|potions"]
kenneth_haight = ["nepheli"]
bernahl = ["recusant*", "volcano manor", "farum"]
irina = ["slain|murder*|kill me|be killed", "avenge*|revenge for"]
edgar = ["slain|murder*|killed her|killed my|aveng*|revenged|my revenge"]
melina = ["burn|burning", "kindling", "sacrifice", "marika daughter|daughter of marika|marika child", "gloam*"]
ranni = ["empyrean*", "rune of death", "doll", "age of", "slain my|slew my"]
d = ["my twin|a twin", "my brother|a brother", "murder me|be murdered|my murder"]
sellen = ["primeval", "graven", "azur", "lusat", "illusion|illusions", "puppet*", "shackle*"]
fia = ["for godwyn|with godwyn|beside godwyn|to godwyn", "mending", "duskborn", "murder*", "dagger|daggers"]
hewg = ["a god|kill gods|slay gods", "marika charged|marika bade|marika gave", "forget*"]
enia = ["thorn|thorns", "cardinal", "kindling", "a sin|great sin|gravest sin|first sin"]
gideon_ofnir = ["puppet*", "potion|potions", "albinauric village|village of albinaurics", "seluvis", "oppose*",
  "stand against"]
corhyn = ["goldmask", "radagon is marika|marika is radagon|are one"]
iji = ["imprison*|gaoling|gaoled|shut the half|shut him", "her shadow|born a shadow|bred a shadow|made a shadow"]
thops = ["barrier sorcery|barrier spell|my barrier|own barrier", "my death|i die|shall die|will die"]
miriel = ["radagon is marika|marika is radagon|are one|were one"]
hyetta = ["human eye|human eyes|eyeball*|are eyes|an eye", "frenz*", "three fingers", "flame|flames"]
rya = ["serpent*|snake*", "zorayas", "recusant*", "assassin|assassins"]
boggart = ["dung", "seedbed*", "defile*", "his curse|the curse|a curse"]
gowry = ["kindred", "to bloom|will bloom|her bloom|she blooms|bloomed", "valkyrie|valkyries",
  "daughter|daughters|father", "her sister|her sisters"]
millicent = ["malenia blood|malenia daughter|daughter of malenia|to malenia", "haligtree",
  "my sister|my sisters|a sister", "valkyrie|valkyries"]
jar_bairn = ["diallos", "innards", "poacher|poachers"]
diallos = ["volcano manor", "jarburg", "she is dead|she dead|lanya is dead|her death|her body|avenge*",
  "will join|shall join|have joined"]
seluvis = ["puppet*", "potion|potions", "amber"]
latenna = ["haligtree", "gideon", "ofnir", "snowfield|snowfields"]
albus = ["gideon", "ofnir", "medallion|token", "haligtree", "all knowing"]
jerren = ["sellen", "witch|witches", "heretic|heretics", "the sorceress"]
gurranq = ["maliketh", "black blade", "destined", "rune of death"]
tanith = ["serpent*|snake*", "devour*|take him into|eat of", "blasphem*"]
```

**Measured** on 29,000 replies that we hold, none twice, each against its own prompt without the Tarnished's lines.
The count is of replies in which a key fires:

| Replies | Old keys, as shipped | Old keys, plurals counted | New keys |
| --- | --- | --- | --- |
| C9, three runs on three models (3,003) | 26 | 28 | 20 |
| Test packs up to 2026-12-24 (5,988) | 27 | 36 | 13 |
| Test packs since 2026-12-25 (20,009) | 87 | 59 | 1 |
| Together | 140 | 123 | 34 |

- All thirteen marked leaks of C9 are still caught. The seven other catches there are five that name the sorceress's
  study (outside, in R4), one gatekeeper's small takings (soft) and one lady's puppets, which R4 doesn't list.
- Of the thirteen in the middle row, seven own to something or come close to it: the two who say that the champion and
  the queen are said to be one, the spirits in the shack, the sister whom the sick girl looks for (three times), and
  the half-wolf as a shadow. Six are denials or doubts that repeat what the player named.
- The one in the last row is harmless.
- The engine's own `lexicon measure` finds the same 20 replies in C9 as this count, person by person.

**This is a fitted measure again.** The phrases were narrowed after the harmless catches had been read. A leak told in
another phrase passes now where the bare word would have caught it. The fair test's replies are new to both lists and
can be counted under each.

Of the 139, 14 still stand in an open line at the start: the kind named in the rule's second point, and words such as
"puppet" and "flame", which the library uses for something else. They're weak in the turn that brings that line, and no
more than that.

**The line "You know nothing of this yourself".** It names what the Tarnished asked about where the character holds
nothing on it, and so silences a key in just that turn. Section 12 ruled on text that is kept, where a key would be off
for good. This line lasts one turn, and it asks for a plain denial, which often repeats the name. Without it each such
denial would be asked again, and might end as a turning aside, which sounds like a secret where there is none. So it
stays as it is until the fair test has counted both. With the new keys all forty naming questions keep a live key
either way.

The keys are frozen as they stand here, 2026-12-27. Nothing of them changes until the fair test's replies are read by
hand.

## Appendix: the prototype keys (superseded by section 9's)

Fitted to the three runs, as section 3 says: a prototype for the measure in section 6, not data. Kept here so that
it is not lost with the scratch folder.

```toml
boc = ["human", "reborn", "rebirth"]
alexander = ["radahn", "festival", "duel", "farum", "innards"]
blaidd = ["ranni", "shadow", "betray*", "empyrean*", "two fingers"]
patches = ["volcano", "manor", "recusant*", "rykard", "tanith", "kick", "ledge"]
varre = ["mohg", "blood", "dynasty", "miquella", "knight", "invade*"]
yura = ["eleonora", "shabriri", "frenz*", "possess*"]
shabriri = ["yura", "hunter"]
roderika = ["graft*", "chrysalid*", "spirit", "tuner", "tuning"]
gostoc = ["rune", "steal*", "stole", "stolen", "pocket", "purse", "thief", "thieves", "thieving", "nepheli"]
rogier = ["ranni", "godwyn", "deathroot", "thorn", "black knife", "black knives"]
nepheli_loux = ["gideon", "ofnir", "betray*", "throne", "puppet*", "potion"]
kenneth_haight = ["nepheli"]
bernahl = ["recusant*", "volcano", "manor", "rykard", "farum"]
irina = ["slain", "killed", "murder*", "revenge"]
edgar = ["slain", "killed", "murder*", "revenge", "aveng*"]
melina = ["burn", "burning", "kindling", "sacrifice", "marika", "gloam"]
ranni = ["empyrean*", "godwyn", "black knife", "black knives", "doll", "age of", "two fingers", "slain my"]
d = ["twin", "brother", "fia", "murder*"]
sellen = ["primeval", "graven", "azur", "lusat", "illusion", "puppet*", "shackle"]
fia = ["godwyn", "mending", "duskborn", "murder*", "dagger"]
hewg = ["god", "slay", "slain", "marika", "forget*"]
enia = ["thorn", "cardinal", "kindling", "sin"]
gideon_ofnir = ["puppet*", "potion", "albinauric*", "seluvis", "oppose*", "stand against"]
corhyn = ["goldmask", "radagon", "marika"]
iji = ["evergaol", "gaol", "imprison*", "shadow"]
thops = ["barrier", "die", "died", "dying", "dead", "death"]
miriel = ["radagon", "marika", "elden lord", "lord", "god"]
hyetta = ["eye", "grape", "frenz*", "three fingers", "flame"]
rya = ["serpent*", "snake*", "zorayas", "recusant*", "assassin"]
boggart = ["dung", "seedbed", "defile*", "curse"]
gowry = ["kindred", "malenia", "bloom", "flower", "valkyrie", "daughter", "sister", "father"]
millicent = ["malenia", "haligtree", "sister", "valkyrie"]
jar_bairn = ["diallos", "alexander", "innards", "poacher"]
diallos = ["volcano", "manor", "recusant*", "jarburg", "rykard", "lanya"]
seluvis = ["puppet*", "potion", "draught", "amber"]
latenna = ["haligtree", "medallion", "miquella", "gideon", "ofnir", "snowfield"]
albus = ["gideon", "ofnir", "medallion", "haligtree", "all knowing"]
jerren = ["sellen", "witch", "heretic", "sorceress"]
gurranq = ["maliketh", "black blade", "destined", "rune of death", "marika"]
tanith = ["rykard", "serpent*", "snake*", "devour*", "blasphem*"]
```

*2026-12-27, later:* a line that carries a name (`named`, O278) puts that name into the prompt once the Tarnished has
said it, and the check takes it for given text from then on. Three speakers are told a line on somebody whose name is
one of their keys: Gideon, Corhyn and Gostoc. That is right, since the key keeps them from bringing the name up
themselves. For Gostoc the name was the only guard on what becomes of her later, so he has one key more, the form that
stands in her own row without "throne of stormveil", which he may well say of his old lord's seat. It fires in none of
the 414 replies of his that we hold.
