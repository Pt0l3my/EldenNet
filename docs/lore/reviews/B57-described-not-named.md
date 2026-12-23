# Review sheet: a thing described, not named (B57)

Drafted on 2026-12-23. Synonyms for the pick (Lore's own file), and a proposal for one rule in the pick (the
Engine's code). No line of text is new.

## The gap

Asked by name, the library's things are found (sheet V18: 194 of 194). A newcomer doesn't know the names. 48
questions that describe a beast or a thing were put to six characters' built prompts by script, then 48 more about
the same things in other words. The second set was written and measured before anything was changed. A question
counts as found when a line of the expected entry stands in the prompt.

A third set of 50 on peoples, powers and customs was written after the rule and after the first eleven synonyms. Its
first two figures were taken with those eleven in, and they were chosen for beasts and things only.

| | First set | Second set, in other words | Third set: peoples, powers, customs |
|---|---|---|---|
| Before, in the engine | 22 of 48 | 9 of 48 | 18 of 50 |
| The synonyms alone, in the engine | 39 of 48 | 26 of 48 | 46 of 50 |
| Before, by simulation | 21 | 7 | 14 |
| The rule alone, by simulation | 31 | 21 | 20 |
| The synonyms alone, by simulation | 38 | 24 | 43 |
| Both, by simulation | 42 | 32 | 44 |

**How to read it.** The synonyms were chosen after the questions had been read, so their figures say how well a
known question is mended, not how well a new one will do. On words the synonyms don't know, the rule brings the
right line for about 12 to 29 in a hundred questions more. The simulation has no lines of the region a character
stands in, so it finds a little less than the engine.

## The synonyms

43 new rows and three longer ones in `knowledge/aliases.toml`: toad for basilisk, charm for talisman, a treasure
chest, a glowing gate, a red ghost for an invader, glass people for the crystal folk, writing on the ground for a
summon sign, and the like. Lint finds no word that stands for two topics.

A plural's ending is set aside, so "leaves" would have caught "Leave me alone". That word, "gather" and plain "hurt"
were made longer. The new rows were then tried on 55 lines of everyday talk, "Did I hurt you?" among them: none is
caught.

## The rule

- **When:** the newest line of the Tarnished's holds a question mark.
- **What:** among the units open to the speaker that no topic word has found, take those whose text or topics hold
  two or more of the question's own words. Each shared word counts one divided by the square root of the number of
  units in the whole library that hold it, and the sum must be 0.6 or more. So two words that stand everywhere are
  not enough.
- **How many:** the best three by that sum. They come after every line a topic word found.
- **Words:** as `asking_words` has them, but from three letters up, with a longer list of words that say nothing. A
  plural is set aside as now, and also the endings -ing, -ed, -er, -en, -y and -e.

It opens nothing: it chooses among what is open to the speaker already, as every topic word does. The Engine's terms
for building it are in its K506.

### Changed the same day, before it was built

The rule first proposed took one rare word as enough, and left out every question with "you" in it. Its test on
small talk was at fault: nearly all thirty lines had "you" in them or were no question, so the rule never ran. On 36
idle questions without "you" ("Is it always this quiet?") put to two characters, it brought stray lines to 34 of 72.
The rule above brings them to 1 of 72. It needs no word about "you", so "Do you know what that is?" does as well as
the plain question.

| Everyday questions, by simulation | Given a stray line |
|---|---|
| 36 idle questions, two characters | 1 of 72 |
| The first thirty lines of small talk, three characters | 3 of 90 (one question, on a mask) |
| 30 fresh ones, written after the sum was set, three characters | 0 of 90 |

The price: with the synonyms in, it finds 118 of the 146 descriptions where the looser rule found 128. The sum of
0.6 was chosen on the idle questions and the three sets. The thirty fresh ones are its only fair test on small talk.

## What it costs

- A third of a line more for a question, on the average, within the block's ten lines and its cap.
- Not measured yet: the time a turn takes, and what a model does with the lines. V22 asks after the second.

## The questions

### First set

- `kale`: What is that huge bird made of bones? What are those frogs that breathe smoke? Why are there skeletons in
  the graveyard? What is that bug rolling a ball? Why did opening a chest send me away? A chest took me to a mine,
  what happened? How do I open a door full of fog? What is that glowing gate? Where does the shining gate lead? How
  did my horse jump so high? What are those giant stone statues that move? What is that huge thing walking with a
  bell? Where can I find a map? What does this statue point at? Can I eat these berries? What is that yellow flower?
  How do I make arrows? What can I gather around here? What can I make to throw at them? What plants are useful? I
  feel sick from the poison, what helps? How do I heal myself? Why do ruins fall from the sky? What is this charm
  for? Are there wild dogs around? What animals can I hunt? What are those giant crabs? What are those big rats?
- `rogier`: What is the strongest sword? How do I make my sword stronger? What is this stone key? What do I do with
  the memory of a fallen lord? How do I refill my flask? What is in the flasks I carry?
- `thops`: What was that hand that grabbed me? What is that spider made of fingers? What is that metal woman on
  wheels? How do I get into the sealed tower? What are those towers standing alone?
- `d`: What is that pale thing with too many arms? What is that snake made of roots? Why do skeletons get back up?
  What is that burning thing in the graveyard, like a snake?
- `sellen`: What is that horned beast made of rock? What fell from the sky? Is there something living in the fallen
  stars?
- `jerren`: Are there dragons here? Can I cure the rot I caught?

### Second set

- `kale`: I saw an enormous skeletal bird last night, what was it? Something in that cave breathed black fumes at
  me, what was it? The bones in that tomb stood up, why? What are those little insects that run away from me? I
  opened a box and woke up somewhere else, why? Why did the treasure chest fill with mist? What is that fog in the
  doorway? There is a ring of light between some stones, what is it? What is that blue light I can step into? What
  is that wind blowing up from the ground? A statue got up and shot at me, what was it? What is that big building
  with legs? Do you sell maps? What is that little stone man holding a bowl? What are those red bushes? Are these
  golden petals worth anything? I am out of arrows, what can I do? Is there anything worth picking on the road? How
  do I make fire pots? What are these leaves good for? My blood is burning since that bite, can you help? How do I
  get my strength back? What are those stones that glow by the ruins? What does this pendant do? A pack of dogs
  chased me, what were they? Where can I find meat? What are those things with claws on the beach? What keeps
  squeaking in the cellar?
- `rogier`: Where can I find a powerful weapon? Who can improve my weapon? What is this key shaped like a sword?
  What did he leave behind when he fell? Where can I find more tears? What do I drink when I am hurt?
- `thops`: What is that thing crawling on its fingertips? A huge hand jumped on me, what was it? What is that
  machine with a woman's face? Who lives in the tower on the hill? How do I break the seal on that tower?
- `d`: What was that screaming thing that crawled out of the floor? What is that rotting serpent under the tree? How
  do I keep the bones from rising again? What is that long thing thrashing about in the crypt?
- `sellen`: What was that monster with purple lightning? Did that crater come from a star? What kind of beast comes
  out of the sky?
- `jerren`: What is that huge beast flying overhead? My skin is rotting, what do I do?

### Third set

- `kale`: What are those huge men pulling the wagon? Who are those little creatures with tails? Who are those people
  in fine clothes walking in a line? Why does everyone here look half dead? Who are those riders in black armour?
  What is that round stone thing with the glowing floor? What is that big pot that walks? Who was that red ghost
  that attacked me? What is that giant with a pumpkin on his head? Who are the men with swords from the east? What
  is that enormous glowing tree? What country is this? How do I pay you? Where does the money come from in this
  land? What do people here pray to? Why are all the churches empty? What is that big round building with the closed
  doors? Who painted this? What is that blue magic they throw? Why am I called an outsider?
- `rogier`: What is that golden writing on the ground? Can I ask someone to help me in a fight? Who was the red man
  who broke into my world? Who was that knight with a tail and wings? Why do some knights throw lightning? What is
  that black plant with eyes? Can death be stolen? Who tells the Tarnished what to do?
- `thops`: Who are those glittering people made of glass? Who are those pale people who can't walk? Why are those
  people's eyes burning yellow? Can someone teach me a spell? What do scholars see in the night sky? Who are the
  students with stone heads?
- `miriel`: Who are those masked men who throw powder? Who are those monks with fire? Why do some babies have horns?
  Who are the fat men in white skin? Is there a god besides the Erdtree's? What is the ring that was broken? Who are
  the people with animal faces? Who made the laws of this land? Is there a saint of sleep? Do people here worship
  dragons?
- `kenneth_haight`: Who are the animal men you keep as servants? Why do the lords still fight? Who are the horsemen
  by the lake? Is there a prison around here?
- `jerren`: What makes the skin of the people here fall off? Who are those that hunt their own kind?
