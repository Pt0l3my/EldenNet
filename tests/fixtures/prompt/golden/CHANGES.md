# Prompt goldens: changes

Every prompt golden (`<name>.prompt.txt`, the dialogue prompt a fixture of `tests/fixtures/prompt/` gives, with its
budget, each block against its cap and the trim) changes only with an entry here naming the fixture and the file's new
hash, which `eldennet-engine golden update <fixture>.prompt.json` prints; `golden check` fails without it, as a route's
golden does (ARCH §8.12). Newest first. The fixtures' persona, names and lines are invented.

- 2027-01-02 `pilot_start` fnv1a64:9365cb295599b859: one limit on a reply's length for everybody, 60 words as shipped, in
  place of each profile's own number (O289).
- 2027-01-02 `pilot_middle` fnv1a64:7ee8bf2d9984a60f: the same.
- 2027-01-02 `pilot_late` fnv1a64:7c932c94e4762800: the same.
- 2027-01-02 `first_meeting` fnv1a64:51aa0bceeb6d3b50: the same.
- 2027-01-02 `long_talk` fnv1a64:180405515f0fa2ef: the same.
- 2027-01-02 `crowded_regen` fnv1a64:5100e313c27826ee: the same.
- 2027-01-01 `pilot_middle` fnv1a64:0b295bca0adda84d: the news of the castle's lord names the castle, Stormveil, so that
  it isn't taken for another castle's (V131).
- 2027-01-01 `pilot_late` fnv1a64:546cef3d430e08b2: the same.
- 2026-12-28 `pilot_start` fnv1a64:2be1e4219ed8bfb7: a seller's list begins with where a price stands, so that none is made
  up (V122).
- 2026-12-28 `pilot_start` fnv1a64:b3d7a63d53b481cc: Kalé sells to those who come for his goods, and no longer turns an
  unwanted question toward trade (V119).
- 2026-12-28 `pilot_middle` fnv1a64:857be7e03f8073d6: the same.
- 2026-12-28 `pilot_late` fnv1a64:43edaea0b0cc3b39: the same.
- 2026-12-27 `pilot_start` fnv1a64:a3ee7853c0d21075: the task asks for the spoken words "on a new line" after the
  Recall line, for the smaller model at times ran on without one (V113).
- 2026-12-27 `pilot_middle` fnv1a64:dfbb286ca76f7b69: the same.
- 2026-12-27 `pilot_late` fnv1a64:ed6f39d792885aee: the same.
- 2026-12-27 `first_meeting` fnv1a64:04ad26eb770c0ac2: the same.
- 2026-12-27 `long_talk` fnv1a64:e334fa04c240bcd9: the same.
- 2026-12-27 `crowded_regen` fnv1a64:09cd5c21926baef0: the same.
- 2026-12-27 `over_cap` fnv1a64:45c9085bd1b80790: the same; only the count of tokens moves.
- 2026-12-27 `pilot_middle` fnv1a64:b7a3617ca3c74420: the standing news says that the red general is dead, where it said
  that he has fallen (B197).
- 2026-12-27 `pilot_late` fnv1a64:bf1009d35760ceda: the same.
- 2026-12-27 `pilot_middle` fnv1a64:75a29e1256dbebd8: the line on Limgrave's road begins with the land it speaks of (B190).
- 2026-12-27 `pilot_late` fnv1a64:153ac9eba9fdb0c8: the same.
- 2026-12-27 `pilot_start` fnv1a64:4e049ddf81b984c8: Kalé's cadence puts a price on goods and none on news, and has him
  name one or two when asked who is about (V92).
- 2026-12-27 `pilot_middle` fnv1a64:8429211a54433dd1: the same.
- 2026-12-27 `pilot_late` fnv1a64:109cf600a315ecbf: the same.
- 2026-12-27 `pilot_middle` fnv1a64:2afc92dd723c0efd: "the road" finds Limgrave's road only where the two are known to stand in
  Limgrave (B164), and this scene names no land. In a scene that does, the same four lines come as before.
- 2026-12-26 `pilot_start` fnv1a64:0e7c3eda23ef54d0: block 1 says what is unknown to the persona: a name, a road or a day not
  written in their notes (WHY§1923); "from the inside" gave way for the room.
- 2026-12-26 `pilot_middle` fnv1a64:1bc9594a9700cd79: the same.
- 2026-12-26 `pilot_late` fnv1a64:9783fb0e09a83774: the same.
- 2026-12-26 `first_meeting` fnv1a64:16f47953137298ec: the same.
- 2026-12-26 `long_talk` fnv1a64:c953bbcfb4039574: the same.
- 2026-12-26 `crowded_regen` fnv1a64:00f8c03d3a66be3a: the same.
- 2026-12-26 `over_cap` fnv1a64:75a4123b06dbdd2c: the same.
- 2026-12-25 `pilot_start` fnv1a64:9223c9750858af8a: block 1 has a sentence for a player who speaks in earnest of
  hurting themselves or ending their life (WHY§1872). 41 tokens more.
- 2026-12-25 `pilot_middle` fnv1a64:94a0d6cd637606d6: the same.
- 2026-12-25 `pilot_late` fnv1a64:0e7689573d296081: the same.
- 2026-12-25 `first_meeting` fnv1a64:0ad90aa9570552f1: the same.
- 2026-12-25 `long_talk` fnv1a64:b8ac2fbcf298ea1b: the same.
- 2026-12-25 `crowded_regen` fnv1a64:c5918e11ae554a37: the same.
- 2026-12-25 `over_cap` fnv1a64:6296e1409df3a695: the same.
- 2026-12-25 `pilot_start` fnv1a64:802879c4025df2b7: the next two changes together: the Recall line in few words, and the
  pilot's own sentence and next steps.
- 2026-12-25 `pilot_middle` fnv1a64:69ac36c6722a2d98: the same.
- 2026-12-25 `pilot_late` fnv1a64:71da05a5538712ed: the same.
- 2026-12-25 `pilot_start` fnv1a64:dddb665f4b680660: block 11 asks for the Recall line in few words, the words above that
  answer this or "nothing" (O181, WHY§1870). 13 tokens fewer.
- 2026-12-25 `pilot_middle` fnv1a64:740da0b0c3ae5d20: the same.
- 2026-12-25 `pilot_late` fnv1a64:2ebb5ce75c604978: the same.
- 2026-12-25 `first_meeting` fnv1a64:bc02c274a1929f35: the same.
- 2026-12-25 `long_talk` fnv1a64:765c4e64b8b6f5c7: the same.
- 2026-12-25 `crowded_regen` fnv1a64:a3a79146c4ffa96c: the same.
- 2026-12-25 `over_cap` fnv1a64:839d711c2e12c307: the same.
- 2026-12-25 `pilot_late` fnv1a64:be8236ff78168cec: the pilot's own sentence on how he speaks stands in the register's
  place, and his wants are next steps (Lore's sheet B102). 6 tokens fewer.
- 2026-12-25 `pilot_middle` fnv1a64:12eb1d89f2ef2067: the same. 6 tokens fewer.
- 2026-12-25 `pilot_start` fnv1a64:76740aee1d7c80e5: the same. 7 tokens fewer.
- 2026-12-25 `pilot_middle` fnv1a64:fc008f8bc3471b03: block 9 tells what was otherwise at the last meeting ("At your
  last meeting: in other armour."; WHY§1861). 12 tokens more.
- 2026-12-25 `pilot_middle` fnv1a64:2dec5cb5e880c522: in block 7 the line that meets the talk best stands last, next to
  what the Tarnished says, and what only stands around fills a turn up to six lines (WHY§1859). 120 tokens fewer.
- 2026-12-25 `pilot_late` fnv1a64:57d715c2a9c1f314: the same order; and from a talk's second exchange on the stage's mood
  is told as how the talk began ("When this talk began you felt ..."). 6 tokens more.
- 2026-12-25 `long_talk` fnv1a64:6d8c783eb0568f8f: the mood, as above.
- 2026-12-25 `crowded_regen` fnv1a64:1ad588fe5fffff15: the mood, as above.
- 2026-12-25 `over_cap` fnv1a64:cbc015dd7af195a7: the mood, as above.
- 2026-12-25 `pilot_late` fnv1a64:6eba8b79949014c6: the next five lines' change and B107's ruins together.
- 2026-12-25 `pilot_start` fnv1a64:0cc2bcb5c9a0be10: the ready-made openers and sayings leave block 4, where "may" became
  nearly every reply (the owner's report on the prompts). Block 11 lends one opener on one turn in five and one saying on
  one in eight, by the talk and the turn, and else says "Begin with the matter itself." Block 5 no longer offers a
  trailing "...", nor says the reply's length a second time.
- 2026-12-25 `pilot_middle` fnv1a64:16ab0f4259492f99: the same.
- 2026-12-25 `pilot_late` fnv1a64:ae4bad8f05cc0738: the same.
- 2026-12-25 `first_meeting` fnv1a64:3fd302d5a0ecd9d6: the same.
- 2026-12-25 `long_talk` fnv1a64:f6d6acf410345dd2: the same.
- 2026-12-25 `crowded_regen` fnv1a64:05ce837228df012c: the same.
- 2026-12-25 `over_cap` fnv1a64:2ad49afaa0805321: the same.
- 2026-12-25 `pilot_start` fnv1a64:e91c3ddd3465fc56: every prompt opens with who the person is, by name, then their past
  and voice, and only then how people speak in the land (the owner, O254). Block 1 has a heading of its own, block 2
  none, block 2's cap is 130, and the first of the two cache marks stands after block 5. No other word changed.
- 2026-12-25 `pilot_middle` fnv1a64:f5e7696906f56c30: the same.
- 2026-12-25 `pilot_late` fnv1a64:1748020e7ae3a920: the same.
- 2026-12-25 `first_meeting` fnv1a64:1e30b2822fd84e46: the same.
- 2026-12-25 `long_talk` fnv1a64:154cfbf28a13eceb: the same.
- 2026-12-25 `crowded_regen` fnv1a64:136bcf673158c3e0: the same.
- 2026-12-25 `over_cap` fnv1a64:90bbf59f7de4ce98: the same.
- 2026-12-25 `pilot_late` fnv1a64:f47c0b5bfd121b9f: asked about the Mistwood, Kalé also has its ruins (Lore's sheet B107). 23
  tokens more.
- 2026-12-24 `pilot_late` fnv1a64:97dad485815b232b: Kalé always knows what is not for sale at his fire (Lore's sheet B94).
- 2026-12-24 `pilot_middle` fnv1a64:1350df72e9d5315d: Kalé always knows what is not for sale at his fire (Lore's sheet B94).
- 2026-12-24 `pilot_start` fnv1a64:0d19d83e7c3393e8: Kalé always knows what is not for sale at his fire (Lore's sheet B94).
- 2026-12-24 `pilot_start` fnv1a64:98a36aa772b3e8f1: the remedy in Kalé's list is said by what it does (Lore's sheet B93).
- 2026-12-24 `pilot_start` fnv1a64:19aafb920b03aaaf: Kalé's list of goods is whole, and says so (Lore's sheet B92). 25
  tokens more.
- 2026-12-24 `pilot_start` fnv1a64:2ec715412b2f95fb: both of the day's changes together, the mark of B73 and the goods of B78: 1499
  tokens.
- 2026-12-24 `pilot_start` fnv1a64:2386a37da4a18878: block 4 marks the words the speaker calls the Tarnished by. "You
  call the Tarnished Tarnished" could not be read at once (Lore's sheet B73). One or two tokens more.
- 2026-12-24 `pilot_middle` fnv1a64:81a4aaf0eecbf342: the same.
- 2026-12-24 `pilot_late` fnv1a64:516836286e3a5700: the same.
- 2026-12-24 `first_meeting` fnv1a64:12dc744219c5a94a: the same.
- 2026-12-24 `long_talk` fnv1a64:589bf8503d876e90: the same.
- 2026-12-24 `crowded_regen` fnv1a64:fbf14def146d0112: the same.
- 2026-12-24 `over_cap` fnv1a64:b86e57a587bfa39c: the same.
- 2026-12-24 `pilot_start` fnv1a64:507c5b858dcb4b23: asked what he sells, Kalé has his own goods alone, without the
  library's lines on trade in the land (Lore's sheet B78): 1,497 tokens.
- 2026-12-24 `pilot_start` fnv1a64:8664b6903f68c175: Kalé names the goods that his shop has (Lore's sheet B73): 1,586
  tokens.
- 2026-12-23 `pilot_middle` fnv1a64:59d7930a95793ebd and `pilot_start` fnv1a64:aec4e2f9a65f33f5: block 7 no longer
  points at block 8 for whether the two have met. Where that block was empty, a model filled the pointer with a past of
  its own (Lore's e398); block 8 says it itself.
- 2026-12-23 `pilot_middle` fnv1a64:5e2e5e23d3fef01b: block 7 alone. Among lines of one score, the ones that hold more
  of the question's own words go first: asked for the talk on the road by one back from the east, the lines on that road
  and its east stand where those on cellars, black riders and the hearts of dragons stood.
- 2026-12-22 `pilot_start` fnv1a64:ac272235210964cb: block 7 names the place he stands in as the map does, the Church
  of Elleh (Lore's sheet B36); three tokens more.
- 2026-12-22 `pilot_middle` fnv1a64:6b3681dba01fdf39: the same.
- 2026-12-22 `pilot_late` fnv1a64:e4f3b50dff1605dc: the same.
- 2026-12-06 `pilot_late` fnv1a64:582d29499112a684: sheet A1's addendum (A2): the trader's own line for the castle's
  fall follows the stage's new line and no longer says "masterless" (block 5b 171/200, 167 before; 1,810 tokens,
  1,806 before).
- 2026-12-06 `pilot_middle` fnv1a64:3c1cff8d46e8eff5: the same line (block 5b 159/200, 155 before; 1,886 tokens, 1,882
  before).
- 2026-12-06 `pilot_late` fnv1a64:c4fc9c6d72eb7de8: B18 (the middle of the journey): asked of the Mistwood after the
  star has fallen, the trader now holds where it fell, and as hearsay what its pit leads down to (block 7 295/1000,
  226 before; 1,806 tokens, 1,738 before).
- 2026-12-06 `pilot_middle` fnv1a64:eb40016f71d6e6a3: O204 (the owner, 2026-12-06): block 7's cap is 1,000 tokens for
  now (280 before), and the target and the hard cap rise by the same 720 (3,520 and 4,220). The four lines the pick
  chose and the old cap trimmed now stand (block 7 384/1000, nothing trimmed; 1,882 tokens, 1,765 before).
- 2026-12-06 `pilot_late` fnv1a64:2dad3d4f0d1172db: O204's caps in the header, as in `pilot_middle`; the text is
  unchanged.
- 2026-12-06 `pilot_start` fnv1a64:36764dcc313b5974: O204's caps in the header; the text is unchanged.
- 2026-12-06 `first_meeting` fnv1a64:ae116ffff788d819: O204's caps in the header; the text is unchanged.
- 2026-12-06 `long_talk` fnv1a64:271afb39cad864ee: O204's caps in the header; the text is unchanged.
- 2026-12-06 `crowded_regen` fnv1a64:d0255a63d34dda3e: O204's caps in the header; the text is unchanged.
- 2026-12-06 `pilot_late` fnv1a64:e8e9785c9bd7f1d8: the pilot read field by field on Lore's sheet P8: his second
  subject (plain goods, not named stock), his appearance (a road trader's dress, a fire, a pack beast) and his
  `where` ("beside your fire").
- 2026-12-06 `pilot_middle` fnv1a64:bb8b2084e2a80ba3: sheet P8's wordings, as in `pilot_late`.
- 2026-12-06 `pilot_start` fnv1a64:4e443301db4575d3: sheet P8's wordings, as in `pilot_late`.
- 2026-12-05 `pilot_late` fnv1a64:cfb1f409993dab49: the base stage's `where` in the second person, as block 7 reads
  it ("You are ... beside your pack", not "his"); the same fix in Bernahl's, Edgar's and Hewg's files. One token more.
- 2026-12-05 `pilot_middle` fnv1a64:e180e2b30b0b6aa4: the base stage's `where` in the second person, as in
  `pilot_late`.
- 2026-12-05 `pilot_start` fnv1a64:7d92ba3a1ddda563: the base stage's `where` in the second person, as in
  `pilot_late`.
- 2026-12-05 `pilot_late` fnv1a64:5aadd991eb6d338b: Kalé's lore is derived (proposal 0009, the switch; sheet P6). The
  two lines of the library that stood in every prompt of his (what a Tarnished is, the old road) are picked like any
  other, and only his own line stands; the wood's lines come as what he knows, since the wood is his ground, with
  its well (block 7 226/280, nothing trimmed).
- 2026-12-05 `pilot_middle` fnv1a64:d46bb8c97640cf5b: Kalé's lore derived, as in `pilot_late`: the road's three
  lines by the talk, and the dragons' first line beside the lake's (block 7 267/280).
- 2026-12-05 `pilot_start` fnv1a64:316a8db225fd4593: Kalé's lore derived, as in `pilot_late`: the talk is of his
  trade, so the wayside trade's three lines come whole and the two that stood are not chosen (block 7 247/280,
  nothing trimmed).
- 2026-12-05 `pilot_late` fnv1a64:e4cfcd65a3715f30: the pick (proposal 0010 §2.2, Lore's): the turn's lines are no
  longer held to three by topic, so one more is chosen, and block 7's trim takes it (topic lines 1); the prompt's
  text does not move.
- 2026-12-05 `pilot_middle` fnv1a64:b2296a11ee495549: the pick, as in `pilot_late`: four more chosen and trimmed
  (topic lines 4); the prompt's text does not move.
- 2026-12-05 `pilot_start` fnv1a64:d395c9b0a3c0ac0d: the pick, as in `pilot_late`: one more chosen and trimmed (topic
  lines 2, from 1); the prompt's text does not move.
- 2026-12-05 `pilot_late` fnv1a64:641ad9bc6c781537: O193's two fields for Kalé (Lore's F1): block 2 says what he is
  in his summary's place (WHY§963; 102/120, from 97), and block 3 whom he serves (346/350, from 318): 1,780 tokens.
- 2026-12-05 `pilot_middle` fnv1a64:15c21c4e95607665: O193's two fields for Kalé, as in `pilot_late` (block 2 102/120,
  block 3 346/350); no other block moves.
- 2026-12-05 `pilot_start` fnv1a64:e5181357ae1460d8: O193's two fields for Kalé, as in `pilot_late` (block 2 102/120,
  block 3 346/350): 1,590 tokens; no other block moves.
- 2026-12-04 `pilot_late` fnv1a64:3a1c5fe416ee41d2: block 7's knowledge lines carry the map's names (N1, O191): the
  same six units as before, reworded (274/280, from 279); no other block moves.
- 2026-12-04 `pilot_middle` fnv1a64:33cef64c68ced5f5: block 7's knowledge lines carry the map's names (N1): the same
  six units as before, reworded (275/280, from 276); no other block moves.
- 2026-12-04 `pilot_start` fnv1a64:9c75380a7eb36b5b: block 7's knowledge lines carry the map's names (N1): the same
  units as before, reworded (251/280, from 256); no other block moves.
- 2026-12-04 `pilot_late` fnv1a64:57d8c6a71c8440e9: block 7 gains its knowledge lines (proposal 0006 step 2, M2): the
  pilot's three `always` units and, for talk of the woods to the east, three by topic (279/280); no other block moves.
- 2026-12-04 `pilot_middle` fnv1a64:50cb3db3d2ae9506: block 7 gains its knowledge lines (M2): three `always` units and
  three by topic for talk of the road (276/280); no other block moves.
- 2026-12-04 `pilot_start` fnv1a64:4fbd41e2d3d3e113: block 7 gains its knowledge lines (M2): three `always` units and,
  for "What do you sell here?", two by topic, the third trimmed to the block's 280 (256/280); no other block moves.
- 2026-12-04 `crowded_regen` fnv1a64:22680f0374291c39: block 11 opens with the Recall ask (O181: one line beginning
  "Recall:", what the Tarnished's line takes for granted and whether the memory above holds it, then the reply), 56
  tokens more, and its cap rises from 70 to 130 (123/130 with its tic note and the promise reminder); block 6's cap
  falls from 900 to 840, so the caps still sum to 3,490: 1,569 tokens in all.
- 2026-12-04 `first_meeting` fnv1a64:a642527fa4654578: the Recall ask (O181) in block 11 (82/130), block 6's cap 840:
  1,247 tokens.
- 2026-12-04 `long_talk` fnv1a64:cb08ca39414c669f: the Recall ask (O181) in block 11 (101/130); block 6's 825 tokens are
  within its new 840, so the trim takes nothing more: 2,088 tokens.
- 2026-12-04 `over_cap` fnv1a64:c7042c33c91ffcfa: still refused past the hard cap, by the Recall ask's 56 tokens more
  (about 5,702).
- 2026-12-04 `pilot_late` fnv1a64:1b99d7c60cda1705: the Recall ask (O181) in block 11 (77/130), block 6's cap 840:
  1,566 tokens.
- 2026-12-04 `pilot_middle` fnv1a64:cbae2d34ba392478: the same (77/130): 1,549 tokens.
- 2026-12-04 `pilot_start` fnv1a64:a90562754d88729f: the same (77/130): 1,395 tokens.
- 2026-11-29 `pilot_middle` fnv1a64:8a9bcfedde5b2160: Kalé's tie line for the castle's fall tells it by place and
  deed, with no title (WHY§765: "lord" was the castle's, the manor's and the blood lord's alike): block 5b 155 tokens.
- 2026-11-29 `pilot_late` fnv1a64:8e4eac2eda7a0620: the same tie line (WHY§765): block 5b 167 tokens.
- 2026-11-23 `pilot_start` fnv1a64:95e89ce7671406db: first golden (S11.3.c, d): the pilot, Kalé, from the shipped
  persona at `fresh`: block 5b his road alone.
- 2026-11-23 `pilot_middle` fnv1a64:f26343acd29aaa7a: first golden: the pilot at `after_radahn`, block 5b as NPC §3.6
  renders it (152 tokens), an earlier talk's lines in block 6.
- 2026-11-23 `pilot_late` fnv1a64:6416733abf2af777: first golden: the pilot at `erdtree_burned` with his talk about the
  howl set: his `howl_told` stage in block 7, four lines in block 5b (164 tokens), and block 9's "you, now" line.
- 2026-11-22 `crowded_regen` fnv1a64:e3c324ab19b937f7: block 11's cap rises from 40 to 70 tokens and carries one tic
  note at most, the newest (WHY§388): of the two spent tics only the last is noted, and the note loses "in this talk"
  so the ask, a note and the promise reminder fit (67/70); 1,517 tokens in all.
- 2026-11-22 `long_talk` fnv1a64:e940e657a3239436: block 11's cap rises to 70 (WHY§388), so its one note is within it
  (46/70), and the note loses "in this talk".
- 2026-11-22 `first_meeting` fnv1a64:e61106e8951bf2c2: block 11's cap rises from 40 to 70 (WHY§388); its text is
  unchanged.
- 2026-11-22 `first_meeting` fnv1a64:58ce3b5f3d01b03d: first golden (the first conversation's part A).
- 2026-11-22 `long_talk` fnv1a64:a5bb610a80f26900: first golden (the first conversation's part A).
- 2026-11-22 `crowded_regen` fnv1a64:f3a2c0c4f2f64ee5: first golden (the first conversation's part A).
- 2026-11-22 `over_cap` fnv1a64:b4c49dc0da0b9ed3: first golden (the first conversation's part A).
