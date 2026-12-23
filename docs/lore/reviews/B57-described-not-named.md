# Review sheet: a thing described, not named (B57)

Drafted on 2026-12-23. Synonyms for the pick (Lore's own file), and a proposal for one rule in the pick (the
Engine's code). No line of text is new.

## The gap

Asked by name, the library's things are found (sheet V18: 194 of 194). A newcomer doesn't know the names. 48
questions that describe a beast or a thing were put to six characters' built prompts by script, then 48 more about
the same things in other words. The second set was written and measured before anything was changed. A question
counts as found when a line of the expected entry stands in the prompt.

| | First set | Second set, in other words |
|---|---|---|
| Before | 22 of 48 | 9 of 48 |
| With the synonyms (in the engine) | 37 of 48 | 20 of 48 |
| With the synonyms and the rule (by simulation) | 44 of 48 | 35 of 48 |

The synonyms were chosen after both sets had been read, so their gain on the second set flatters them a little. The
rule was not fitted to either set: its simple form, without the synonyms, took the second set from 7 to 28 in the
simulation.

## The synonyms

Eleven new rows and one longer one in `knowledge/aliases.toml`: frog and toad for basilisk, insect and bug for
beetle, a door full of fog, a treasure chest, charm and pendant for talisman, plants and leaves for herb, hurt and
wounded for heal, a metal woman, a huge hand, a glowing gate, a weapon made stronger, and the strongest sword. Lint
finds no word that stands for two topics.

## The rule proposed

- **When:** the newest line of the Tarnished's holds a question mark and none of the words you, your, yours and
  yourself.
- **What:** among the units open to the speaker that no topic word has found, take those whose text or topics hold
  two or more of the question's own words, or one that is rare: it stands in at most three units of the whole
  library.
- **How many:** the best three, by the sum over the shared words of one divided by the square root of the number of
  units that hold the word. They come after every line a topic word found.
- **Words:** as `asking_words` has them, but from three letters up, with a longer list of words that say nothing. A
  plural is set aside as now, and also the endings -ing, -ed, -er, -en, -y and -e.

It opens nothing: it chooses among what is open to the speaker already, as every topic word does.

## What it costs

- About 1.3 lines more for a question it applies to, within the block's ten lines and its cap.
- **Small talk stays clean.** Thirty small-talk lines were put to three characters. Without the limit on "you", the
  rule brought 0.47 unrelated lines each (thanks for help brought a tale of a girl by the lake). With the limit it
  brought none, and no description was lost by it.
- Not measured: the time a turn takes, and what a model does with the extra lines. A set with and without the rule
  can measure the second.

## The simulation's limits

It reads the units open at each character's barest state from the unlock goldens and matches words as the engine
does. For the present pick it gives 21 and 7 where the engine gives 22 and 9, so it can be trusted to within a few
questions.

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
