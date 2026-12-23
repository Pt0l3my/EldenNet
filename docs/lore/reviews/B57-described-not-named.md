# Review sheet: a thing described, not named (B57)

Drafted on 2026-12-23. Synonyms for the pick (Lore's own file), and one rule in the pick, built the same day by Lore
under the Engine's terms (K506, K514). No line of text is new.

## The gap

Asked by name, the library's things are found (sheet V18: 194 of 194). A newcomer doesn't know the names. 48
questions that describe a beast or a thing were put to six characters' built prompts by script, then 48 more about
the same things in other words. The second set was written and measured before anything was changed. A question
counts as found when a line of the expected entry stands in the prompt.

A third set of 50 on peoples, powers and customs was written after the rule and after the first eleven synonyms. Its
first two figures were taken with those eleven in, and they were chosen for beasts and things only.

| In the engine | First set | Second set, in other words | Third set: peoples, powers, customs | Fresh set |
|---|---|---|---|---|
| Before | 22 of 48 | 9 of 48 | 18 of 50 | 10 of 38 |
| With the synonyms | 39 of 48 | 26 of 48 | 46 of 50 | 11 of 38 |
| With the synonyms and the rule | 43 of 48 | 32 of 48 | 47 of 50 | 16 of 38 |

**How to read it.** The synonyms were chosen after the first three sets had been read, so their figures there say
how well a known question is mended. The fresh set was written after both the synonyms and the rule were done, and
put once. There the synonyms help one question in 38 and the rule five. So a thing described in new words is found
somewhat less than half the time, and 22 of the 38 are still missed.

## The synonyms

43 new rows and three longer ones in `knowledge/aliases.toml`: toad for basilisk, charm for talisman, a treasure
chest, a glowing gate, a red ghost for an invader, glass people for the crystal folk, writing on the ground for a
summon sign, and the like. Lint finds no word that stands for two topics.

A plural's ending is set aside, so "leaves" would have caught "Leave me alone". That word, "gather" and plain "hurt"
were made longer. The new rows were then tried on 55 lines of everyday talk, "Did I hurt you?" among them: none is
caught.

## The rule

- **When:** the newest line of the Tarnished's holds a question mark.
- **What:** among the library's units open to the speaker that no topic word has found, take those whose text or
  topics hold two or more of the question's own words. Each shared word counts one divided by the square root of the
  number of units in the whole library that hold it, and the sum must be 0.6 or more. So two words that stand
  everywhere are not enough.
- **How many:** the best three by that sum (`described = 3` in `knowledge/aliases.toml`; 0 or no key turns the rule
  off). They come last.
- **Where the ten lines are full,** each takes the place of the last line that neither the talk nor the moment
  found: one that stands beside another line, or is about the ground they stand on. A line a topic word found never
  makes room.
- **Words:** three letters and up, less a list of words that say nothing ("happened" among them). A plural is set
  aside, and also the endings -ing, -ed, -er, -en, -y and -e. An entry's own search words stand with its first text,
  not with each of its parts.

It opens nothing: it chooses among what is open to the speaker already, as every topic word does. It makes no line
strong, brings no neighbours and gives the turn no key (the Engine's terms, K506).

### Changed the same day, before it was built

The rule first proposed took one rare word as enough, and left out every question with "you" in it. Its test on
small talk was at fault: nearly all thirty lines had "you" in them or were no question, so the rule never ran. On 36
idle questions without "you" ("Is it always this quiet?") put to two characters, it brought stray lines to 34 of 72.
The rule above brings them to 1 of 72. It needs no word about "you", so "Do you know what that is?" does as well as
the plain question.

| Everyday questions, in the engine | Given a stray line |
|---|---|
| 36 idle questions, two characters | 1 of 72 |
| The first thirty lines of small talk, three characters | 3 of 90 (one question, on a mask) |
| 30 fresh ones, written after the sum was set, three characters | 0 of 90 |

The sum of 0.6 was chosen by simulation, on the idle questions and the first three sets. In the engine two things
came to light. The ten lines were often full of neighbours, so a described line had no room: hence the last point
but one of the rule. And "What happened to your people?" brought the fate of another people's village, by "happened"
and "people": hence that word on the list.

## What it costs

- **Lines:** about 0.2 more for a described question, within the block's ten lines and its cap.
- **Time:** the 146 questions of the first three sets in one loop, the median of 15 loops, taken three times: 336 ms
  with the word list as it was before B57, 344 ms with the synonyms and 356 ms with the rule as well. The rule adds
  3.5 in a hundred, both together 6.
- **Not known yet:** what a model does with the lines. V22 asks after that.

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

### The fresh set

- `kale`: What are those giant stone men that wake up when I walk past? Why does the wind lift my horse into the air
  there? What do these little trinkets with old legends on them do? Who are the big men pulling the carts? What was
  the shrieking woman who grabs people, all hands? What was the thing that vomited black stuff on me? What are the
  glowing insects by the water? Who are the pale ones blowing horns? What does a man eat out here? Who paints in a
  place like this? What are the iron cages with blades, rolling about? Who are the fellows with pumpkins on their
  heads?
- `rogier`: What can cure me of this sickness in my veins? How do I put a new skill on my blade? Who are the fat men
  with the black fire? What are the small people who live in caves and shriek? Why do ghosts come when I ring this?
  Who are the men with horns that are locked in the sewers? What is that swollen thing growing out of the dead? Who
  are those that walk about in pots?
- `thops`: Who are the students with stone heads? Who are the shiny people I can see through? What are those big
  crabs in the lake? Who are the grey folk without proper legs? Where does the blue gem in a staff come from?
- `d`: Why won't the dead stay down? What became of burying people properly? Who are the ones that eat the hearts of
  dragons? What was the death that was locked away?
- `sellen`: Who taught the very first spells? Who got thrown out of the school? Do the lights in the night sky mean
  something?
- `kenneth_haight`: Who are the rich people stumbling along the road? Why do soldiers still march with no one to
  lead them? Who are the winged half beasts in that castle?
- `jerren`: What is the red stuff eating this land? Where do two warriors settle who is better? Who fought here, and
  who won?
