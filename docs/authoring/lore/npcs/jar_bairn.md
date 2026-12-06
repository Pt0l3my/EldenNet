# Research note: Jar Bairn's knowledge

For the character's `[belongs]` table (proposal 0009), written by Lore into the persona file once a profile exists
for it (the Engine session's). Rests on the primer's `questlines.jar_bairn`. Ids are
`lore-note:npcs.jar_bairn.<section>`. A child of its kind: nothing here is said of it that could not be said of a
child, and what comes to its village later is level 2 and is not here.

## What our documents hold

- [F ER04§2.2 s1] A child jar in the hidden village of jars under the lake country's cliffs (Jarburg, as the map
  names it), who wants hands that are right to tend the jars. Childlike, and greets a stranger as kin (ER04 §2.2's
  table).
- [GK s2] A young knight comes to tend the village; poachers come; he does not live.
- [GK s3] Given a great warrior jar's innards, the child sets out to become a warrior.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (26 words): A small living jar, a child of its kind, in the hidden village of jars under the
  lake country's cliffs, who greets a stranger as kin.
- `allegiance` (14 words): none: a child of the village of jars, with no lord and no cause
- `tags`: `race = "living_jar"`; no faction
- What holds them: ER04 §2.2: the village, the childlike manner, the greeting.

## What it can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each.

### Own lines

None. That it wants the right hands to tend the jars is its first stage's road, the profile's to say.

### Held as fact

Its own village; its own people, told from inside (what a living jar is, that its kind seeks battle and honours
great warriors, what a jar carries within); and what everyone knows, as any child of the land would have it told.

### Heard (rumour)

Nothing of the country outside: it has not left the village, and no note holds what it has been told of the lake.
So the table has no ground and no `heard`.

### Leaves out

- `peoples.jars.living_jars#poachers`, from inside: that poachers break its kind is its second stage's (they come to
  the village). Kept back behind `false` until the stage track.
- The knight who comes, the village's end and its own setting out (levels 2 and 3).
- Whose innards it is given, and what that jar was to it: no note holds a kinship, so none is written.

### Waits (for the stage track, then for S6)

- With a keeper come to the village: the poachers' line, from inside (S14.1.c). After S6: the village's end, and the
  road it takes.

### Test questions (C9 and the review)

Who tends the jars now; whether anyone has come to harm the village; what it wants to become.

## The table (proposal 0009), as tried

```toml
[belongs]
ground = []                         # a child of a hidden village: the country outside is not its own

[[belongs.tie]]                     # its own village
to = "lore.places.liurnia.jarburg"

[[belongs.tie]]                     # its own people, from inside (the entry's `inside` texts)
to     = "lore.peoples.jars.living_jars#base"
when   = ["true"]
inside = true

[[belongs.tie]]                     # its own people, from inside
to     = "lore.peoples.jars.living_jars#warriors"
when   = ["true"]
inside = true

[[belongs.tie]]                     # its own people, from inside
to     = "lore.peoples.jars.living_jars#filled"
when   = ["true"]
inside = true

[[belongs.tie]]                     # those who break its kind: with the stage that meets them
to     = "lore.peoples.jars.living_jars#poachers"
when   = ["false"]
inside = true
```

Tried in a scratch layer on 2026-12-06 (the trial stand-in also takes `race = "living_jar"`, which the persona's
tag gives): 35 units, 32 as fact and 3 as rumour. 30 are what everyone knows; one is the village; four are its
people's, three open and one kept back. No kind: it shares none of the land's common life, so the beasts, the roads' folk and the soldiery are
not its to tell.

Later (2026-12-06): the profile landed (feat/engine d027920c, sheet P10 applied). Its unlock golden holds 35 library
units over the eleven states, 32 as fact and 3 as rumour: the trial, line for line.
