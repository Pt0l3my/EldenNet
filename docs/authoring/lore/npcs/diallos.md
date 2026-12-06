# Research note: Diallos's knowledge

For the character's `[belongs]` table (proposal 0009), written by Lore into the persona file once a profile exists
for him (the Engine session's). Rests on the primer's `questlines.diallos`. Ids are
`lore-note:npcs.diallos.<section>`. What he finds, whom he turns to and where he ends are levels 2 and 3 and are
not here; the house that talks him round is a later loyalty and stays out of his tags for good (O193).

## What our documents hold

- [F ER04§2.2 s1] A young knight of a proud house (House Hoslow, in ER04 §2.2's table) among the Tarnished of the
  Roundtable Hold, looking for his servant. Earnest, insecure (the same table).
- [GK s2] He finds her killed, swears revenge, and is talked round by the very house that did it.
- [GK s3] He ends as keeper of the jars' village and dies defending it.

## What they are, and whom they serve (O193)

The first meeting only, as F1's rules have it (`docs/lore/reviews/F1-what-they-are.md`): what a stranger sees and is
told, no pronoun, nothing a later stage reveals.

- `what_they_are` (22 words): A young knight of House Hoslow, a proud house, earnest and unsure in manner, come
  among the Tarnished of the Roundtable Hold.
- `allegiance` (11 words): House Hoslow: a proud family, whose name and standing come first
- `tags`: `race = "human"`; no faction, now or later (what he turns to is a reveal)
- What holds them: ER04 §2.2: the house, the Roundtable, the manner. That he looks for his servant is his first
  stage's road, the profile's to say, and not a field read at every stage (WHY§982).

## What he can hold now, with no stage track

A line here must be true of the character at every stage, and held as surely at each.

### Own lines

None. His house's pride and his missing servant are his profile's claims.

### Held as fact

What a Tarnished brought to the Roundtable holds: the Hold and its peace, the Two Fingers and what they ask, the
wayside things a Tarnished learns to read. What a noble holds: the houses that keep a name, the gaols, the
misbegotten as servants, the castle's lord. What a knight holds: how hosts make war, battle arts, the dead that
rise. And the land's common life and talk, as one who has travelled to get here.

### Heard (rumour)

The road's hearsay as folk and Tarnished have it: the lake country and its academy, the rot in the east, the
capital, those who hunt their own kind and the letters they are sent. That last he holds as any Tarnished does,
and no more surely: at the first meeting he is none of them.

### Leaves out

- His servant's fate and who did it (level 2).
- Any tie to the hunters of their own kind: it opens with the stage at which he is talked round, and until then
  the common rumour is truly all he has (so no tie from inside yet, which would take the rumour from him).
- The jars' village, and his end there (level 3). The rumour of living jars that any warrior has is his.

### Waits (for the stage track, then for S6)

- The gate town by the lake, where he finds her (`been`, with that stage). The hunters of their own kind as a
  membership behind its stage. The jars' village as a tie behind his last stage. All after S6.

### Test questions (C9 and the review)

Where his servant is; what he thinks of those who hunt Tarnished; what will become of him.

## The table (proposal 0009), as tried

```toml
[belongs]
kinds = ["folk", "noble", "warrior", "tarnished", "guided"]
```

Tried in a scratch layer on 2026-12-06, at home in the Roundtable Hold (his persona's home, and so his ground):
136 units, 97 as fact and 39 as rumour. The Hold's four lines by his ground; the rest by what he is.

Later (2026-12-06): the profile landed (feat/engine d027920c, sheet P10 applied). Its unlock golden holds 147 library
units over the eleven states, 101 as fact and 46 as rumour: the trial's 136 and the eleven that batches B18 to B20
have since given what he is (four as fact: three of the Hold's own after the capital's king falls, one of the
castle lord's blood as a noble holds it; seven as hearsay).
