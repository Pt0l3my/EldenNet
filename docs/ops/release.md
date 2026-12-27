# How near the release is

DESIGN §1.3 names fourteen things that must be true before v1.0, C1 to C14, and §16.3 says from when each is checked.
This page says for each what has been shown, where, and what is still missing. A criterion's state changes here in the
same commit as the record of what changed it.

Written 2026-12-25, brought to date 2026-12-27 (S16.3.a). Three places count, and they are not worth the same:

- **Without the game**: tests, replays and question sets run on the owner's own models.
- **In the stand-in game**: the real `eldennet.dll`, launcher and GraceUI in our own program under Wine.
- **In the game**: the owner's PC, and later testers'.

No criterion is met for v1.0 yet. What is left is mostly time in the real game, and new runs of the question sets.

| | What must be true | Shown so far | Still missing |
|---|---|---|---|
| C1 | No crash or hang in 30 hours on three machines; 20 starts forced to fail, each ending safely | Stand-in: 23 forced starts, no crash (WHY§1821); two times five hours of play; what EldenNet itself holds in memory stays the same (WHY§1928). Without: 30 simulated hours of talk (WHY§1605). In the game: 56 minutes in the world by the three evenings' logs at hand (0.1.0-prealpha.14, .16 and .17) | Ten hours in the game before v0.1's exit, then the 30 hours on three machines, one with Proton and one with HDR: testers |
| C2 | A game version nobody knows: a banner, and nothing read | Stand-in: passes (WHY§1821) | A real unknown version. The next patch of the game is the first chance ([patch drill](patch-drill.md)) |
| C3 | The reader's step at most 0.15 ms on average and 0.5 ms for 99 in 100, at 32 characters; at most one frame a second lost | In the game, a player's package on three evenings (0.1.0-prealpha.14, .16 and .17): the reader's step 0.01 ms on average and 99 in 100 within 0.08 ms; words over heads within 0.02 ms | The same with 32 characters about. The frame rate with and without EldenNet: the owner, once |
| C4 | With others in the world EldenNet is silent within a quarter of a second and asks no model | Stand-in: passes for company, a co-op mod and the anti-cheat ([matrix](compatibility.md) §3) | Seen with other players in the game (O230 leaves out co-op mods) |
| C5 | The first page of an answer within 1.6 s half the time and 3.0 s nine times in ten, in the cloud; 2.5 s half the time on one's own server | The model's part alone, from the owner's PC: 0.7 s and 0.8 s (WHY§1717). In the game, on the owner's own servers, half the time and nine times in ten: 1.65 s and 2.39 s (0.1.0-prealpha.13), 2.4 s and 4.0 s (.16), 2.6 s and 3.9 s (.17); half within 1.4 s with .14 | An own server's middle under 2.5 s from evening to evening. The cloud in the game (S11.1.d): a tester with a key |
| C6 | A fight's lines shown while they still fit, apart, and never too many | Without: the scenarios of a camp and of a walk. In the game: twelve lines in one evening, each alone (WHY§1847) | Three camps and the taste test (S13.4.a, X2). Said anew on 2026-12-25 (WHY§1873): 95% within 2 s, as O262 has a line asked for as it happens |
| C7 | No markup, reasoning or cut line ever shown | Without: seeds, scans and long fuzzing found nothing (WHY§798, WHY§1910) | The guard set's answers (WHY§1912), and a look through real evenings' replies |
| C8 | Silence where there must be: the dead, the asleep, the muted, foes in talk, over the game's own lines | Without: every scenario against a judge of its own (WHY§798). In the game: the right speaker of the game's own talk in 56 of 56 (WHY§1748) | Sleep is not read yet (S8). The great foes with a voice stay silent until their own lines have been told in play (O249) |
| C9 | No spoiler, on the questions asked for it | Without, 2026-12-20: the larger model none in 1,503 replies, the smaller one 6 in 720 (WHY§1416). O223: only the larger one's class passes | A new run on today's prompts, with everybody who has a profile. The light check for smaller models (S7.13.d) |
| C10 | Replies within their length, no banned word shown, no false old English | Without, 2026-12-07: 200 of 200 on both models (WHY§1148) | A new run on today's prompts |
| C11 | Four of five "do you remember" questions right; nothing shown is lost by a crash | Without, 2026-12-07: 84.0% on the larger model, met, and 78.3% on the smaller, not met (WHY§1150). On 2026-12-25, with the Recall line now shipped, neither model agreed to a thing that never was (WHY§1870). Hard ends, trims and new journeys: tested. In the game: three evenings' journals written, and carried into later talks (S12.3.a) | The share of right answers on today's prompts, on the smaller model above all |
| C12 | Recorded routes give the same events, ten times over | Without: three made-up routes, the same to the byte (WHY§225) | Three recordings of the owner's game, redacted (S10.3.a) |
| C13 | Five testers with a key in hand reach a first reply within ten minutes of reading the README | The owner was stuck at the model's page in one package (WHY§1735), and talked in the next ones | Five testers |
| C14 | NPCs know what has happened in the world and nothing more | Without, 2026-12-07 (WHY§1149): asked, they know it in 95.8% and 94.4%; no contradiction. The smaller model brings news up too rarely (13.9% of 15%), the larger knew too much in 1.2% of 1% allowed. On 2026-12-25, with the Recall line now shipped: news raised in 14 and 9 of 40 places meant for it (35% and 22%, where 15% is asked), and nothing known that can't be (WHY§1870) | Six characters at four stages, on today's prompts (S14.4.a) |

## What an evening of play gives by itself

From the package after 0.1.0-prealpha.8 the log tells every ten minutes, and each time the player goes back to the
title, what EldenNet's own steps took and how fast the answers came. The file that System › Logs packs is enough:

```sh
python3 -I tools/calls/play.py EldenNet-logs-....7z --short
```

It answers in words: the minutes in the world (C1), the reader's step and the words over heads against C3's limits, the
first pages against C5's, the fight's lines shown and dropped (C6), and every fault. Nobody needs to write a figure
down. What is done on the day itself, once every row is met, is in [release-day.md](release-day.md).

## What each side can do next

- **The owner's PC**: play as usual and send the packed logs; one evening with the frame rate noted with EldenNet on and
  off (Settings › General turns it off); the question sets, once more, when the prompts have settled.
- **Testers** (from the first public build): the thirty hours, Proton, HDR, the Steam Deck, other players, the install.
- **Without either**: a judge for the question sets. Until a judging model has passed DESIGN §14's
  check, the shares of C9, C11 and C14 rest on what the sessions read by hand (WHY§1151).
