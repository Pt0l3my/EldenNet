# Review sheet: the middle of the game, read as prompts (B64)

2026-12-24, by Lore. What B60 did for the first hours, done for the stretch from Liurnia to the capital: the lake, the
rot country, the plateau, the manor, the Hold in between. 50 meetings were scripted and 49 built; the fiftieth asked
the beast at the sanctum before he is first fed, when he refuses all talk, and so it should be. Each was asked what a
player would really ask of that person there. What was read is what they are told, not what a model answers. After the
mending 21 more meetings were read, most of them those with a fault, at the right step.

Every gap was checked on the saved wiki pages for what the person says in the game at that step; every line is in our
own words, and three drafts that stood too near the game's were written again before anyone else read them.

## Mended (Lore's own files)

| Asked | What was wrong | Now |
|---|---|---|
| "She lost a necklace.", "What did you lose?", "What do you carry inside?" | `lost`, `lose`, `dropped`, `carry` alone brought the coin's lines to any loss and any load | Those words count only with runes beside them ("lost my runes") |
| A jar: "What is inside you?" | Nothing: the line answers to "inside a jar" | It answers to "inside you" as well |
| Gowry: "What are those giant dogs?" | Wolves and trolls, and not Caelid's own swollen beasts | Caelid's line is among them |
| Rya on the plateau: "What is that golden city?" | Nothing | The capital |
| Seluvis: "Who lives in the other towers?" | Nothing | The three towers and whose they are |
| Miriel: "I have done something bad. Can I be forgiven?" | Nothing, and nowhere did it say how. He is the one who tells it in the game | A new part, `church_of_vows#dew`: a fact to him, hearsay to the lake country and to the faithful |
| Thops: "What kind of key do you need?" | Nothing | The academy's key |
| Latenna: "Can you walk?" | Nothing | What becomes of the older kind of her people |
| Varré at the Rose Church: "What is this place?" | The lake, and not the church he stands before | The Rose Church first. "What is this church?" still brings the grassland's: that word is in `aliases.toml` and waits until V22 has been run |

A fresh set of 24 questions, written after the words were chosen, was put once: 9 found their line, 5 before the
change. A few plain words were added from what it missed, and the same set now finds 18; that second figure only shows
how well a known question is mended. Of 120 everyday sentences put to ten people none brings one of the changed lines
where it does not belong, and 220 lines that had come to such sentences no longer do.

The six packs were exported again: two prompts of V11b and one of V22 differ, the rest are the same to the letter.
V21's older arm loads the library of its day, so a tie may not name a part that is newer than it: the pastor's tie names
his whole church, and the new part's audience names that tie.

## In the Engine's files (e466): read by Engine, 2026-12-24 (K613)

Five as they stood, two with changes: Rya tells of the tunnel as what she knows and not as an errand already given, and
Gideon says who keeps hidden "as far as he knows", since the player may have found one of them first.

| File | Stage, level | Why |
|---|---|---|
| `boggart.toml` | `in_the_shack`, 0 | The player comes for the necklace; he was not told that he has it |
| `rya.toml` | `invited`, 1 | "Where is this manor?" found nothing, and she tells the way at that very meeting |
| `blaidd.toml` | `sworn`, 2 | "How do I get to Nokron?" found nothing; it is what the two set out for |
| `diallos.toml` | `joined`, 2 | "What did they promise you?" found nothing |
| `ranni.toml` | `church_by_night`, `in_tower`, `sent_away`, 0 | Anyone can see four arms, and a model asked about them would make up a reason. The line gives none |
| `ranni.toml` | `in_tower`, 2 | "What do you need from me?" found nothing, at the meeting where she makes her offer |
| `gideon_ofnir.toml` | `capital_reached`, 2 | He was "ready to name" the hidden shardbearers and held no names |

## Read and right

Thops, Miriel's teaching, Boc in service, Iji before and after his lady is named, Tanith, Hewg, Enia after two Great
Runes, Nepheli, Fia, Yura, Millicent, the Dung Eater, Albus, Latenna, Hyetta, Corhyn, Alexander at the festival and
stuck again, Jerren as herald, the beast at the sanctum once he is fed. Where something is held back, it is one of the
three reasons of O235.

## Known and waiting

- **Melina** past the plateau's talk is not told why she leaves: her step `plateau_told` has no number yet. It is
  asked for in the next run, with the other twenty stages that still have none.
- **Hyetta**, "Why do you keep going?": "keep" is also a castle's keep in `aliases.toml`, so Stormveil comes. It waits
  with the other words in that file.
- **Sellen**, "Why did they throw you out?": she says no more than that she was, until her first lessons (as decided).
- **Varré's lord** is told only once he invites the Tarnished to be a knight, as in the game.
