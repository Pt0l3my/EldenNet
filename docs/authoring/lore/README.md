# The lore library: the authoring kit

How the library's texts are researched and written (proposal 0006 §9.1; O171 to O180). The library is
`knowledge/lore/<category>/<subcategory>.toml` in the content; this folder holds the research notes its entries are
written from. Notes are never shipped and never reach a prompt.

## 1. The rules, in short

- **Our own words.** Nothing here or in the library is game text: no line, description or caption, quoted or closely
  paraphrased. A note says what is so in the land, plainly, as we would explain it to a friend.
- **Names** of characters are spelled as the design's documents already spell them. A note that needs a name the
  documents do not hold describes the thing instead ("a recusant's quarry in Altus").
  **The personas' names are free to use** (owner, 2026-12-04: "I would like to give freedom with names, make the
  LLM aware which part is the name and the rest is title, and it can choose to use it or just mention name"). A line
  may name Kalé, Boc, Blaidd, Alexander, Patches and Varré. A character's data holds the name and the title apart,
  the prompt says which is which, and the speaker chooses; our own lines use the plain name, each at the spoiler
  level where it is learnt. A name or a title is a name only: nothing else the game says of the character is used.
  **The land's great figures follow the same rule** (B10): a figure's plain name stands in its entry's `lexicon`, at
  the level where the game gives it. A name that is itself part of a reveal, or has nothing to say below level 2, is
  held back until its stage; the sheet tells the owner of any name set lower than an earlier note had it.
- **Places are named as the game's map names them** (owner, 2026-12-04: "I see no issues naming places, that's not
  a secret and player can see them on map and hear from NPCs", and a large region's subareas may be named to be
  specific). A region's name joins the public lexicon; a site's name goes in its entry's own `lexicon`. A name is a
  name only: what the map or a caption says about the place is still game text and is never used.
- **The game scan gives ids and counts only** (the census, the devkit, DataPiler's share files): which places and
  characters exist. Never a name or a text from it.
- **Notes come first.** An entry is drafted from its note alone (one offline call reading the note, the schema and
  the caps), then edited and accepted by a person, part by part and version by version.
- **Nothing unlocks on general knowledge.** A claim labelled GK or LIKELY may shape what a text leaves out, and may be
  written into an entry, but its criteria unlock at spoiler 2 or more only on flags verified in game (O173, S6).
- **The wiki is ground to build on until alpha testing** (owner, 2026-12-06: "Fextralife wiki database is pretty
  reliable, should be okay to build upon for our spoilers until alpha testing. Just make sure you investigate and
  research all lore, characters, quests, etc. to required depth."). A claim read on the Fextralife wiki is labelled
  `W`, and texts of spoiler 2 and 3 are written from it now, in our own words as ever: the wiki's sentences are no
  more ours to use than the game's. The wiki gives a quest's steps and their order, never a flag id, so what
  `verified` means does not change: a unit of spoiler 2 or more is written and tested against the fixture states,
  and opens in the game once alpha testing has seen its flags.
- **What is past, or how the world is, waits on nothing** (owner, 2026-12-23: "just because the player is new, the
  inhabitants of the world still have their own knowledge and know the past of the lands between"). A line is held
  back only because it has not happened yet, because the speaker would not know it (the audience's work), or because
  it is someone's own secret or a hidden place. Never hold back what someone in the game tells earlier: look up who
  tells it, and when (sheet B46). The next rule holds for what is left.
- **What has happened asks `passed()`, never `flag()`** (2026-12-23, WHY§1670). The game takes a character's step back
  when the next one comes, so `flag('x.step')` is true only while they stand at it. A line on what they did, or on what
  the Tarnished did for them, asks `passed('x.step')`; only a line about the step they stand at now asks flag().
- **Levels 2 and 3 open on more than one condition** (O207; owner, 2026-12-06: "I think this should be added more
  than one condition. That way we'd have better control over how far the player can progress before higher tier
  spoilers are unlocked."). A unit of spoiler 2 opens on two Great Runes held and the place it tells of reached:
  `runes >= 2 && reached('<region>')`, with `reached('altus')` for a line about no one place. A unit of spoiler 3
  opens on the capital's king fallen and its place reached: `flag('boss.morgott') && reached('<region>')`, with
  `reached('mountaintops')` for a line about no one place. Either opens on its event seen alone (a boss's fall, a
  world stage's news, an outcome flag): what the Tarnished has seen spoils nothing. `reached()` is our own record
  of the regions the Tarnished has stood in this journey, and reads no game flag. `knowledge/floors.toml` holds the
  two floors and KN12 refuses a unit that asks neither. The lint cannot tell a line's own place from another's, so
  the review reads that. A line about a person is about no one place, even where it names one. A part with a later
  version on the news lists both on the part (`["runes >= 2 && reached('x')", "world('y')"]`) and gives its first
  version the floor, so the news opens the later version alone. In the research notes, "once the journey is well
  on" means this floor at level 2; notes written before the rule say "two Great Runes held" for it.

## 2. Evidence labels

Every claim in a note carries one, with its spoiler level.

| Label | Means | May it open a unit? |
|---|---|---|
| `F` | FACT in our research documents (cite the section: `F ER07§4.2`) | Yes, by the flags that section verifies |
| `L` | LIKELY: our documents hold it as likely, or two independent kinds of evidence agree | At spoiler 0 or 1 |
| `GK` | General knowledge of the game: what a player who finished it would tell; unverified by us | At spoiler 0 or 1 |
| `W` | Read on the Fextralife wiki (the note's header gives the date and how it was read); `W?` where two readings disagreed or one gave nothing | At any level; in game once its flags are verified |
| `S` | SPECULATION, or lore the game leaves open | Never as fact: `belief` or `rumour`, or left out |

Spoiler levels are the content's (MEM §5.1): **0** public (true to a stranger at the first grace), **1** early (the
first regions and what the land says of itself), **2** major (a demigod's fall, a late region, a quest's turn),
**3** a reveal or an ending.

## 3. A research note

One file per subcategory, `docs/authoring/lore/<category>/<subcategory>.md`, one section per entry-to-be. A note's
id is `lore-note:<category>.<subcategory>.<section>`, which an entry's `src` cites.

```
### <section>: <title>
- **Held to be so:** the claims, one per line, each `[label s<level>]`.
- **Who would know it, and from when:** kinds of people and regions; the earliest state (a world stage, a boss, a
  place reached), in words. Criteria are written later, from this line.
- **Versions:** what changes in what is held, and after which event (each a version-to-be, in order).
- **Leaves out:** the later truths a text at each level must not hold or hint at.
- **Test questions:** two or three questions a player might ask that the text must not answer too early (the
  topics only; C9 and the review use them).
- **Lexicon:** the proper nouns a text would introduce.
```

The **primer** (`primer/*.md`) is wider and flatter: six notes over the whole base game, claim by claim, so that
later notes agree with each other. A subcategory's note cites the primer's claims it rests on and adds its own.

## 4. From a note to an entry

1. Write the note; label every claim.
2. Draft the entry from the note (the roster's method, DESIGN §7.8): `text` at most 300 characters, impersonal,
   standing alone; at most 8 parts and 4 versions to a part. **A unit is one short sentence, about 110 characters:**
   block 7 held 280 tokens for the since-line, the cue, the stage's lines and the knowledge lines together when
   this rule was set, and holds 1,000 for now (O204, 2026-12-06: room to develop in, to be trimmed back later), so
   a unit stays this short: the entry's own text says the one thing everybody knows and each further thing is a
   part, found by its topics.
3. Set `when` and `spoiler` from the note's "who would know it" and "versions" lines. A library entry reads no
   region and no NPC: its `world('x')` means "the NPC that holds it has that news". **What is open at every state is
   spoiler 0** (KN5 refuses a linked unit of spoiler 1 or more whose chain has no criterion): a spoiler-1 unit names
   what it waits for, such as a piece of news or a Great Rune held.
4. Give each unit **topics that are specific**: the words a player would use for this thing and for little else. A
   plural's ending is set aside when matching, so a short common word finds its unit in the wrong talk (`ring` in a
   remembered gift, `goods` in "good evening"); use the phrase (`elden ring`) or leave the word out. Other forms of a
   word (`wolves` for `wolf`, `fortress` for `castle`) go in `knowledge/aliases.toml`. A word that is said of other
   things all day is no topic either (`rest`, which found a line about grace in "the rest of the road"): use the
   phrase (`to rest`, `site of grace`).
5. `eldennet-engine lint --knowledge` (KN1 to KN12), then read the unlock golden at each fixture state: the
   character's own file, `tests/knowledge/golden/unlock/<npc>.txt` (`golden update --unlock` writes it, and lists
   it in the index beside the folder). Its first section is the state at which the character holds the fewest
   lines, in full; each other state lists what it opens (`+`) and shuts (`-`) against that one.
   **A new entry reaches every character of its audience** (§4.3), so read each golden that moves, not one file's.
   A part answers to its entry's topics as well as its own, so give a side line topics of its own, or a line the
   talk did not ask for comes beside the one it did (K2: the lesser trees answered "the great tree"). Run
   `golden check --pick`, compare the C11 and C14 job packs before and after, and explain every item that moves.
   Write the packs from a tool rebuilt after the content changed: the tool carries the content it was built with.
6. The review (0006 §9.2): could this person, at this state and in this place, know and say it? A second reader
   reads every unit of spoiler 2 or more. `drafted` and `review` record it; until then `review = "pending"`, which
   `lint --knowledge --release` refuses (KN10), so nothing unreviewed ships.
7. **Who reviews (owner, 2026-12-04; O194).** "Don't need to ask me about approving descriptions, my input is needed for
   doubts and complex decisions." Lore reviews each batch's descriptions itself, by step 6's question, and records
   the review by its sheet's name; the sheet still lists every unit and says who reviewed it. The owner is asked,
   as a question with a recommendation and never as a sheet to approve, only where there is a doubt or a complex
   decision: a first use of a character's name, a unit of spoiler 2 or more, a line whose lore is uncertain or
   that the sources dispute, anything that bends a rule of §1, and any change of format, cap or method.

### 4.1 Starting a character's knowledge

A new character gets a `[belongs]` table in its persona file (§4.3), and a knowledge file only for its own words:
its `self` lines, its news, a line of its people or its trade as it would tell it. Nothing is linked by hand
(until 2026-12-05 every line was: O179). The tables below were the starting lists for hand links; they stay as a
check of the derived result. Read the new character's golden against its region's table and its note: does it
hold what its neighbours hold, as `fact` where it has seen or lived it and as `rumour` where it has heard? Does
it hold anything its note leaves out? A line wrongly held or missing is put right in the entry's audience or the
character's `[belongs]`, never by a link.

| Held by | Links |
|---|---|
| nearly all | `places.limgrave.roads` (`#base`, `#dragon`), `places.limgrave.castle` (`#base`, `#lord`), `figures.golden_lineage.godrick#lord`, `powers.grace.tarnished#base` |
| most | `beasts.wolves_and_hounds.wolves`, `peoples.soldiery.hosts`, `places.liurnia.lake_country#base` |
| half | `beasts.bears.bears`, `beasts.vermin.vermin`, `customs.roads.night_roads`, `history.shattering.war#base`, `places.limgrave.roads` (`#lie`, `#soldiers`), `powers.spirits.ashes#base`, `things.crafts.smithing#making` |

A character of another region is checked against that region's entries in the same way: its roads and its seat,
the lord's name, and the country next to it as rumour.

**The lake country** (planned from B16's entries, 2026-12-05; to be measured like the grassland's when its first
files land). Its own ground is level 1, so every line of it waits on the library's criterion as well as the file's.

| Held by | Links |
|---|---|
| nearly all, as fact | `places.liurnia.lake_country` (`#base`, `#academy`), `places.liurnia.shallows` (`#base`, `#gate_town`), `places.liurnia.highways#base`, `places.liurnia.highways#soldiers`, `places.raya_lucaria.academy`, `powers.grace.tarnished#base` |
| most | `beasts.shore_and_marsh.shallows`, `places.liurnia.shallows#lobsters`, `peoples.sorcerers.academy_folk#base`, `figures.carian.rennala#queen`, `places.liurnia.manor`, `places.liurnia.highways` (`#bellum`, `#west`) |
| by the character | `places.liurnia.church_of_vows`, `places.liurnia.albinauric_village`, `places.liurnia.jarburg`, `places.liurnia.academy_ways`, `places.liurnia.academy_ways#base`, `history.age_of_the_tree.lake_wars`, `powers.moon_and_stars.stars#moon`, `peoples.sorcerers.academy_folk#shut` |
| the countries next to it, as rumour | south: `places.limgrave.castle` (`#base`, `#lord`), `figures.golden_lineage.godrick#lord`; north: `places.liurnia.lift`, `places.altus.plateau` |

**The rot country** (planned from B17's entries, 2026-12-05, in the same way).

| Held by | Links |
|---|---|
| nearly all, as fact | `places.caelid.rot_country`, `powers.rot.scarlet_rot` (`#base`, `#sick`), `places.caelid.swamp`, `places.caelid.highway`, `places.caelid.redmane_castle#host`, `powers.grace.tarnished#base` |
| most | `powers.rot.scarlet_rot#coming`, `history.shattering.caelid_battle`, `places.caelid.sellia#base`, `places.caelid.redmane_castle`, `figures.redmane.radahn#general` |
| by the character | `places.caelid.sellia#church`, `places.caelid.cathedral`, `powers.dragons.communion`, `places.dragonbarrow.heights` |
| the countries next to it, as rumour | west: `places.limgrave.roads#base`, `places.limgrave.castle` (`#base`, `#lord`); north: `places.dragonbarrow.heights` |

### 4.2 A file along its character's stage track

Once a persona has a stage track, its knowledge file follows it with `during('s')` and `since('s')`. The rules are
in [tracks.md](tracks.md) §1, with the five v0.5 personas worked through stage by stage: what a stage adds (`self`,
`known`, `news`), a link that turns from rumour to fact as two segments, the first meeting's own truths at level 0,
a trap never in the prompt before it is sprung, and a hidden loyalty opened once at its stage.

### 4.3 An entry's audience, and a character's `[belongs]` (proposal 0009)

Since proposal 0009 a character's lore is derived, not linked by hand, and every shipped character has been moved
over (review sheet P6). The table is part of the profile, in the persona file; beside it the knowledge file links
nothing. A derived line never stands in every prompt: only a character's own text can (`mode = "always"`).

**Every new entry names its `audience`:** who in the land knows it without being told, and how surely.

- `all` is for what no one alive in the land lacks (the tree, the Ring, the war, burial, coin). Use it sparingly.
- `kind:folk` is for the everyday world and for what folk say; `kind:folk~rumour` for what the land has only
  heard. Those who live apart from the land's talk lack the kind, and so lack these lines by rule.
- A calling's knowledge goes to its kind (`kind:warrior`, `kind:faithful`, `kind:death_wise`), a people's to its
  `race:`, a faction's to its `faction:`, a country's to `home:<region>`. Any selector may end `~rumour` or
  `~belief`. `heard` is everyone, as rumour.
- A `places.<key>` entry needs no audience: its own ground holds it as fact, its neighbours as rumour. Give it
  one only to say otherwise, and then name its ground too (`home:<key>`), since the audience stands in the rule's
  stead. A tale of the place that even its residents only hear is a part with `home:<key>~rumour`.
- A part may name a narrower audience than its entry. Do so where a part tells what only some would say: what
  folk say of the queen is `kind:folk`, though the entry is `all`.
- Kinds are a closed list in `content/eldenring/knowledge/audience.toml`, with the regions' neighbours; races
  and factions are the words of `identity/types.toml`'s `[tags]` (the Engine session's file: ask for a word).
  `far` is the kind of one who trades or wanders widely: it takes as rumour every level-0 line no other path gives,
  save one whose audience is only `faction:` or `tie:`. Give such a line `kind:trader~rumour` too where it travels.

**A character's `[belongs]`** says what it is, in closed words: its `ground` where that is not its home, where it
has `been`, the countries it has only `heard` of, its `kinds`, a later membership (`also`), and its involvements
(`tie`).

- **`heard`** (O203) is for one who knows a country only as it was told: blind, bedridden, held, a child. It gives
  what `been` would give, as rumour at best: the country's places by the place rule, and its residents' lines
  (`home:<key>`). Write it only where the note says the character has not seen the country, and give `ground = []`
  with it where the persona's home is that country, since the home would otherwise be its ground. It is not the
  audience word `heard`, which is everyone.

- A tie gives the thing it is a tie to. Write `inside = true` where the character is in the thing itself: a hidden
  loyalty (tracks rule 6), or a part that tells of its own kind as others see it. The account others give is then
  never its own, and the thing opens only with the tie's criteria (`false` until its stage track exists).
- **A people's account as strangers tell it is not its own people's.** One of a people takes that people's entry
  by a tie from inside, kept back behind `false` until the entry has `inside` texts (sheet I1 has the first four
  peoples'), and no line of its own file repeats what an `inside` says. The same goes for a line that tells of
  the character's own doing as others tell it (a howl heard in a wood, a cave where travellers are robbed).
- **A tie may name one part** (`to = "lore.<...>#part"`), and then gives that part whatever audience the part has.
  With `inside = true` and a criterion of its own it makes one line the character's to tell at the right time
  (`when = ["met >= 2"]`: the trader's way round the castle, for a customer who has come back).
- **A text's `inside`.** Beside any `text` of the library (an entry's, a part's or a version's) an `inside` holds
  the same thing as it is told to one who is in it, in the second person and under the text's cap:

  ```toml
  text   = "The lake's royal house keeps sworn swords, bound for life."
  inside = "You are sworn to the lake's royal house for life, and you chose it."
  ```

  One who holds the line by a tie from `inside` is given the `inside`; everyone else, and one inside where no
  `inside` is written, is given the text. Write one only where the line would read falsely to someone it is about:
  an oath, an errand, a people seen from within. It opens nothing: the same criteria stand over both.
- **A tie to a whole entry holds back every part, but gives only the parts that name no narrower audience.** For a
  narrower part write a second tie, to that part (B27: the royal house's knights).
- **`about = "<id>"`** on an entry of `figures/` names the one profiled person it is about. It is then never told to
  them, as rumour or as fact, unless a tie of their own gives it. Use it for someone's fame; use a tie from inside for
  a people's or a house's account. The loader takes one id, and no other category (seen at the landing of 2026-12-22).
- **To keep any other unit from one person**, give them a closed tie to it: `inside = true` with `when = ["false"]`, or
  with the stage from which they may hold it. A plain tie with a later `when` keeps nothing back from someone who hears
  the unit anyway, by their ground or their kind.
- **A manner of speaking names no act.** `cadence` and `deflection` say how the words sound, or where the talk goes.
  "A bow, a pause, then the words" was acted out in 18 replies of 24 (V2), and the game strips such a stage
  direction only when it is marked as one.
- **A person who tells no lie needs something true to say** about what they keep back, or the refusal itself in
  their claims. Told only to say nothing of it, they deny it (V2).
- **`apart = true`** in `[belongs]` is for one who has nothing to do with the land's common talk (the academy's queen,
  a child on a ruin): what everyone knows does not reach them. It says more than leaving out `folk`.
- **`young = true`**, at the top of a profile, is for a child or one who speaks as a child. The prompt then says so
  in its own words, and courting is turned aside whoever starts it.
- **`hears`** in `[awareness]` says which of the world's news reaches one who lives where no news comes: `all` where
  it is left out, `sky` for what is seen from everywhere, `none`. A person's own fall is no reason for it: `about`
  on the world stage names whose fall it is, and that news never comes to them (rule KN13).
- **A stage's `summary`** stands in for the profile's from that stage on, for what others see. Write one only where
  the first has become false (sheet P18, Later).
- **A line may open by region (`region('<key>')`) in a `places` entry only**, and only for that entry's own region.
  Since B46 none does: whose ground it is, or who has travelled there, is the audience's to say.
- Where one character alone seems to need a line, or must not have one, the audience or that character's
  `[belongs]` is what is wrong: no list of exceptions exists.
- **A line that answers a question uses the question's own words**, and no line before it uses them for something
  else. The smaller model read an offer to bear a stranger anew as one of the births it had just been told of, and
  never found it (V5b, V5c).
- **A raw reply is not what a player hears.** The engine works on it first: its check strips an opening that is the
  last reply's, the sanitiser drops stage directions, and a note tells the model which saying has had its turn. Read
  those before a run is planned, and count what is shown (V2, V4 and V6 counted openings that no player would hear).

**The checks.** `eldennet-engine explain --knowledge <content> --npc <id> [--unit <ref>]` prints why a character
holds a line, or the audience it does not meet. The golden per character is the review: switching a character to
`[belongs]` must lose no line it holds today unless its sheet says why, every "leaves out" of its note is read
again, and a changed certainty is settled by a rule, never by a list. Read the notes' "Leaves out" by eye as well
as by reference: most name a line in its short form or in prose, which a match on full references misses (P6).

### 4.4 An entry's `subjects` (proposal 0010)

The pick chooses a turn's lines by what each is about, so an entry that is about someone, somewhere or some fall
says so: `subjects = ["npc:<profile>", "region:<key>", "boss:<alias>", "w:<world stage>", "q:<track>"]`, on the
entry or on the one part it is true of.

- Write none for what needs no word: the entry itself, a place's own region, a figures entry's own profile. Other
  entries it bears on go in `see`.
- Name a character only where the entry tells of that character's trade, people or post as a stranger meets it
  (the merchant for the road's traders, the smith for smithing). **Never name a hidden tie**: a line picked
  because that character stands near would point at it. A relation deeper than the entry's own level is not a
  subject of the entry.
- Name a boss and its world stage on the figure and on the place that fall changes, so that the fall brings their
  lines.
- A fight with a boss brings the lines that name it once `knowledge/bosses.toml` holds the name its bar shows
  (the game's id, the catalogue's alias). **Write a row only for an id verified in game** (S6; O48): a guessed id
  is never written, and until its row exists the boss is simply no key.
- The same keys are stamped on memories (0010 §2.5), so a memory and a library line about one thing share a key:
  a subject written here is also how a later version recalls what an NPC lived through with it.
- `see` now chooses lines too: when the talk is on an entry, the entries its `see` names come beside it, and so do
  the entries whose `see` names it (0010 §2.4). Name in `see` what one would speak of in the same breath, and no
  more.
- After a change of `subjects`, `see` or topics, run `eldennet-engine golden check --pick` (the fixture turns are
  `tests/knowledge/pick/cases.toml`) and read the diff as the unlock golden's is read.

## 5. Subcategories

The eight categories are closed (O174). Subcategories are ours to add; these are the first plan, to be cut or split
as the batches show. A subcategory is a file, so its key is lowercase, at most 32 characters.

| Category | Subcategories |
|---|---|
| `places` | The region keys of `regions.toml`, one file each: `limgrave`, `stormhill`, `weeping_peninsula`, `stormveil`, `liurnia`, `raya_lucaria`, `caelid`, `dragonbarrow`, `altus`, `gelmir`, `volcano_manor`, `leyndell`, `mountaintops`, `snowfield`, `haligtree`, `farum_azula`, `roundtable`, `underground`, `depths` |
| `peoples` | `tarnished`, `merchants`, `commoners`, `soldiery`, `nobles`, `clergy`, `sorcerers`, `hunters`, `demi_humans`, `misbegotten`, `omens`, `albinaurics`, `jars`, `giants`, `beastmen`, `ancients`, `deathbound`, `recusants`, `invaders`, `blood_sworn`, `flame_touched` |
| `figures` | By house or allegiance: `golden_lineage`, `carian`, `redmane`, `capital`, `manor`, `haligtree`, `blood`, `roundtable`, `wanderers`, `ancients` |
| `history` | By age: `before_the_tree`, `age_of_the_tree`, `night_of_knives`, `shattering`, `stalemate`, `journey` |
| `powers` | `grace`, `erdtree`, `ring_and_runes`, `golden_order`, `fingers`, `death`, `moon_and_stars`, `rot`, `blood`, `frenzy`, `giants_flame`, `dragons`, `sorcery`, `spirits`, `crucible`, `sleep` |
| `beasts` | By kind: `wolves_and_hounds`, `birds`, `bears`, `dragons`, `the_dead`, `rot_born`, `shore_and_marsh`, `giants_kin`, `spirit_beasts`, `vermin`, `grazers` |
| `things` | `arms`, `armour`, `relics`, `runes_and_coin`, `flasks`, `crafts`, `ashes`, `keys_and_tokens`, `glintstone`, `wayside` |
| `customs` | `trade`, `faith`, `burial`, `roads`, `law`, `war`, `oaths`, `festivals`, `sayings` |

`history/journey` holds what the land says of the present journey's great events only as lore (how folk speak of a
fallen castle a season on); the events themselves stay world stages and news, which are `known(P)`'s (the owner's
note on O171).
