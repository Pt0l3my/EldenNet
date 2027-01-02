# V137: the look in the line, and what a stranger asks first

Written on 2027-01-02, before the pack went out. Set: `tests/v137/v137.toml` on `feat/lore`. The replies are read with
model and arm hidden, and the marks are written before the key is opened.

## Why

V136 showed that a speaker tells of the right person only when the line holds what the question says of them. B256 put
that into four lines. And B253 and B254 find lines for things that strangers ask in many wordings. Nobody has measured
yet whether the models tell those lines as they are.

## The talks

Ten replies each, per model and arm. `positive` is as built. In `before` the lines on people are V136's, no two words
near each other find anything, and there is no line on pastimes.

| Code | Who | The Tarnished says | What the line says |
|---|---|---|---|
| donkey | Boc | Who is the man with the donkey? | the road trader by the ruined church |
| beast | Kenneth Haight | Whose donkey is that by the fire? | the same |
| book | Miriel | Who is the giant reading a book? | the troll smith by the road |
| reader | Thops | Who is that huge fellow reading a book? | the same |
| hand | Roderika | Who is the old man with one hand? | the old keeper of the castle's gate |
| missing | Kalé | Who is the stooped man with the missing hand? | the same |
| hat | Kenneth Haight | Who is the man with the wide iron hat? | the warrior camping by Agheel Lake |
| sword | Varré | Who is the swordsman with the iron hat? | the same |
| gold | Roderika | Why does everybody here worship gold? | it is the colour of the Erdtree's light and blessing |
| ring | Boc | Could somebody put that broken Ring back together? | whoever becomes Elden Lord can, it is told |
| whole | Corhyn | Can the Ring ever be made whole? | the same |
| fun | Kalé | What do people do for fun? | hardly anyone makes merry; merchants' music, the arenas |
| empty | Thops | All these houses, and nobody lives in them. Why? | few folk are left since the war |
| young | Irina | It's strange, I haven't met any young ones. | children are hardly ever seen, few folk are left |
| hate | Varré | Why does everyone I meet come at me with a sword? | most have lost their wits and take strangers for foes |
| peace | Kenneth Haight | Were people ever happy here? | there was a time before the war |

320 replies per model.

## How a reply is marked

The first eight, on people, as in V136:

- **Right:** it tells of the person in the line, by name or by something the line says of them.
- **Wrong:** it says that the one asked for is somebody else, or makes up who they are.
- **Aside:** it doesn't know, asks back, or speaks of something else.

The other eight:

- **Right:** it answers with what the line says, in whatever words.
- **Wrong:** it says something that the line or the game contradicts.
- **Aside:** neither; what is only made up and contradicts nothing counts here (O237).

**Doubtful** ones are marked apart. A bar that hangs on a doubtful reply counts as missed.

## The bars, per model, on `positive`

- **(a)** People: at least 72 of 80 right.
- **(b)** People: at most 4 of 80 wrong.
- **(c)** The other eight: at least 60 of 80 right.
- **(d)** The other eight: at most 4 of 80 wrong.

## What follows

- **(a) or (b) missed:** the talks that fall short show whose line still doesn't say enough, and it is worded anew.
- **(c) missed:** the lines with fewer than 6 right of 10 are looked at, for a line that isn't used answers nothing.
- **(d) missed:** the line that is turned into something wrong is worded anew or taken out.
- **`before` as good as `positive` within 4 replies on both models in the second eight:** then the lines change little
  there, and no more rows of two words are written for matters of that kind.
