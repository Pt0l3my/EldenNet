# EldenNet v1: NPCs and dialogue

> **Status:** detail design, 2026-11-06. It expands [DESIGN.md](DESIGN.md) §7 (NPC model), §8 (conversation, with the guardrails of §8.8), §9 (barks) and §12 (presentation). DESIGN.md is authoritative. Where this document has to interpret or refine a rule, it says so, and §14 lists every such point.
> **Companions:** [architecture.md](architecture.md) owns threads, the Game Access Layer (GAL), Augur and EldenNet's
> display layer; the overlay and the input hooks are GraceUI's since its G15 (GraceUI DESIGN §2.9).
> [memory-and-knowledge.md](memory-and-knowledge.md) owns the event log, facts, the journal, the knowledge base (KB),
> the flag catalogue, the predicate language, spoiler control (MEM §7), the memory job and the lived layer.
> **Citations:** `ER0n §x` and `SN0n §x` are research notes; `P1 §x` and `J3 #n` are process records. **UNVERIFIED (S1)** / **(S6)** marks an ID or flag taken from research that a spike must confirm in game before code relies on it.
> **How to read it:** §1–§2 say who may speak and how a live character becomes a persona, a card or nothing. §3–§4 are the persona and card schemas, with the pilot persona (Kalé) and one complete card; §3.6 gives the six v1.0 personas their roads and world awareness (MEM §12). §5–§8 follow one conversation from the talk key to commit on display. §9 is barks, §10 presentation, §11 guardrails and §12 the content acceptance gates. §14 lists where this document had to interpret DESIGN; the review adopted those points into DESIGN.md ([process/review.md](process/review.md)).
> **Licence hygiene:** every persona, card, seed line, prompt heading and example below is original and was written from our own spec. Nothing is taken from SkyrimNet's prompts, templates or bios (SN00 §7). No FromSoftware text ships: names, places and items reach prompts only as runtime strings read from the player's own install (DESIGN §4.5).

---

## 0. Conventions

- Paths are relative to `content/eldenring/` unless stated. Every TOML file has `schema = 1` and is parsed with toml++;
  a key its schema does not define is an error. Caps are checked at load. A file that breaks a cap is rejected whole,
  and the previous version stays live (DESIGN §11.4).
- `en-core` is pure (DESIGN §2.4). Every rule here takes `now` as an input, and every random choice uses a deterministic RNG seeded from event IDs and handles, so replays are identical.
- "Lint" means `eldennet-engine lint`, which runs in CI and on hot reload. **Error** rejects the file. **Warn** logs the
  problem and counts it in eval. `eldennet-engine` is the command-line tool that the `en-tools` module builds
  (ARCH §12.3).
- **Release mode** (`eldennet-engine lint --strict`; from v0.2 on the content each tester build turns on, except
  world-stage and track aliases still owed to S6, which stay present and silent until v0.5 (MEM §12.12); from v0.5 on
  all shipped content; DESIGN §16.3) turns every `verified = false` identity row and every unverified flag alias in that
  content into an error, and W3's `ng = unknown` check with them. Dev builds resolve unverified rows and tag them in the
  F11 debug view.

---

## 1. Tiers and speech capability

### 1.1 Tier mapping (DESIGN §7.1)

Speech flags are `perceivable / may_speak / may_remember` (§1.3). "Hint" is what the talk key does when this character is the best candidate.

| ER kind (ER04 §2.1) | Examples | v1 tier | Resolves to (§2.3) | Flags | Chat | Barks | Hint when targeted |
|---|---|---|---|---|---|---|---|
| A. Questline NPCs | Varré, Patches, Blaidd, Alexander, Boc | **Important** | Persona (step 1 or 2) | ✓ / ✓ / ✓ | Yes, when conversable (§5.3) | Own-initiative lines (§5.9); combat lines in its own voice (§9.11) | "[T] Speak — Name" |
| B. Named services | Kalé (later Hewg, Enia…) | **Important** | Persona | ✓ / ✓ / ✓ | Yes. Trade, smithing and levelling stay in vanilla menus (ER04 §2.4) | Own-initiative lines (§5.9) | Same |
| B′. Nomadic merchants (801) | Roadside merchants | Mute | `speech.toml` entry by row range | ✓ / ✗ / ✗ | No | No, unless a character profile binds one (§4.5) | "They have nothing to say to you." |
| C. Talking bosses, including boss forms of personas | Margit, Godrick, Rennala | Mute without a bio; a named one has its bio from v1.0 and resolves as the roster row below (O43; DESIGN §7.1) | Persona row with `form = "boss"`, or a speech entry. The built-in boss-bar rule also applies | ✓ / ✗ / persona's setting | No (a boss fight is never safe) | A named boss's own bio from v1.0 (O43 as updated): combat lines in its fight once S3 records it (§4.5), conversation only where met calm and not hostile (O45); others' combat lines in boss fights per §9.11 | None |
| D. NPC invaders | Vyke, Nerijus | Mute without a bio; a named one has its bio from v1.0 and resolves as the roster row below (O43; DESIGN §7.1) | Built-in invader rule, plus speech entries | ✓ / ✗ / ✗ | No | A named invader's own bio from v1.0 (O43): combat lines while it invades (§4.5) | None |
| E. Generic humanoids | Godrick Soldier, Vulgar Militia | **Generic** | Card (step 3) | ✓ / ✓ (barks only) / ✗ | One-line call-out if the card has `replies` (§9.7) | Combat, idle, exchanges, autonomy (§9) | "[T] Call out — Label" |
| F. Voiceless | Beasts, dragons, golems, spirits, Twin Maiden Husks, Goldmask, Torrent | Mute | Speech entry by range or model | ✓ / ✗ / ✗ | No | No | None (never a talk candidate) |
| Summoned questline NPCs | Alexander or Nepheli as a boss-fight summon | Important, silent | Persona row with `form = "summon"`, or `chr_type == WhiteSummonNpc` | ✓ / combat only / ✓ | No | Combat lines in its own voice (O42) | None. `FoughtBeside` is recorded (DESIGN §6.5) |
| Melina | — | Character (O63) | Our own profile (`param`) | ✓ / ✓ (at a site of grace only) / ✓ | Near any lit site of grace, at the stages of her `[presence]` (*2026-12-23, O242*; before it, only while resting there) | No | None |
| Uncurated named friendlies | Overhaul additions | Mute | Unresolved, friendly team, runtime NpcName present | ✗ / ✗ / ✗ | No | No | "They have nothing to say to you." |
| Named NPCs bound by a character profile (the roster, DESIGN §7.8) | Every named NPC without a persona, a named boss, a named invader | Character | A verified binding (§4.5; DESIGN §7.2 step 2) | ✓ / ✓ / ✓ (O45) | Yes, when conversable (§5.3; O45) | Combat lines from seeds and pools; when not hostile, live greetings, remarks, exchanges and autonomy (calm lines after S8, O44); a bar holder or invading phantom combat lines only | "[T] Speak — Name" when not hostile; otherwise none |
| Uncurated hostile humanoids | Overhaul enemies on `c0000` | Generic fallback | `nameless_soldier` (step 4) | ✓ / ✓ / ✗ | No (`replies = false`) | Combat triggers only | None |
| Anything else unresolved | — | Mute | Default entry | ✗ / ✗ / ✗ | No | No | None |

Unresolved characters are **not perceivable**. They never appear in a prompt's "nearby others", so a field boss's runtime name cannot leak into Kalé's scene before the player has seen its health bar.

These tiers appear as kinds and types on the NPC-type page (§1.4).

### 1.2 v1.0 roster (DESIGN §16, O10, O15)

**Personas** (all IDs **UNVERIFIED (S1)** for rows and **(S6)** for flag blocks):

| `persona_id` | Talk code (metadata) | `npc_params` leads | Entity leads | Flag block lead | Register | Notes |
|---|---|---|---|---|---|---|
| `kale` | 800 | `32000000` (ER04 §1) | `11000705` (ERR-mined, ER05 §6.3; its map prefix does not fit the Church of Elleh, so it is not used until S1) | 4700 (lead, ER07 §4.2; S6) | colloquial | **Pilot, v0.2** (§3.4) |
| `varre` | 301 | `523010000` | `1042360700` (ERR-mined) | 3180 | formal | ER04 §5: 0% archaic |
| `patches` | 309 | `523090000`, boss form TBD | `31000701` (ERR-mined) | 3680 | colloquial | `honesty = liar` |
| `blaidd` | 216 | `20100000` | — | 3600 | colloquial | Late "gone mad" stage is `chat = "refuse"` |
| `alexander` | 220 | `44909000` | — | 3660 (lead, ER07 §4.7; S6) | colloquial | Sits in the silent living-jar family. Allowed by a persona speech entry |
| `boc` | 223 | `41109000`; `523420000` (code 342, LIKELY a later form, ER04 §1) | `11050730` (ERR-mined) | 3940 | colloquial | The v1 content case for reveal handling (§2.7) |
| `lantern_keeper` | — | none (`test_only`) | — | — | formal | Self-test and eval only (§3.5) |

**Cards:** `godrick_soldier` (43110000 family), `vulgar_militia` (43210000), `kaiden_sellsword` (40500000), `raya_lucaria_soldier` (43120000), `leyndell_soldier` (43130000), `demi_human` (41000000, register `broken`), and the fallback `nameless_soldier`. The family IDs are community row names (ER04 §2.7). The range extents are **UNVERIFIED (S1)**; *2026-12-24:* the castle soldiers' card is the first to match in the game, by the eight rows of its range that the rounds met, all of the model 4311, and the rest of the range stands in the card's `leads`, whose people the fallback card speaks for (WHY§1751, WHY§1784). The `demi_human` range must exclude Boc's row (§2.2 lint).

**The roster** (O43 as updated, O45, O46; DESIGN §7.8): a character profile with its bio for every other named NPC and
named boss of the base game, about 134 beside the six personas, listed in `identity/characters.toml` with `content =
"base"`, each binding a lead until S1 or S2 verifies it. The DLC's follow in v1.1 (O46).

### 1.3 `identity/speech.toml`

```toml
schema = 1

[default]                        # anything unlisted and unresolved (J2 G16)
perceivable = false
may_speak = false
may_remember = false
hint = "none"

[[entry]]                         # a voiceless family (ER04 §2.9); range UNVERIFIED (S1)
match = { range = [46000000, 46099999] }
perceivable = true
may_speak = false
may_remember = false
brief = "a troll"                 # our own words, used in "nearby others"
note = "troll family"

[[entry]]                         # Torrent (ER05 §3: character_id 8000)
match = { model = 8000 }
perceivable = true
may_speak = false
may_remember = false
brief = "a spectral steed"

[[entry]]                         # explicit talker inside a silent family (DESIGN §7.5)
match = { persona = "iji" }      # a troll with a voice (WHY§1750)
perceivable = true
may_speak = true
may_remember = true

[[entry]]                         # nomadic merchants: the census's rows, each placed with a talk of its own (since
match = { range = [32001100, 32003099] }   # 2026-12-24, engine 2d7b0afb, WHY§1743); not yet seen in game (S1)
perceivable = true
may_speak = false
may_remember = false
hint = "nothing_to_say"
brief = "a travelling merchant"
```

| Key | Type | Meaning |
|---|---|---|
| `match` | exactly one of `persona = id`, `persona_row = {persona, form}`, `param = u32`, `range = [lo, hi]`, `model = u32` | What the entry applies to. DESIGN §7.5 keys entries by persona, param family (a range) or model; `param` and `persona_row` are the single-row forms |
| `perceivable` | bool | Counts in audiences (profiled NPCs only, O45) and in "nearby others" (§7.2 `brief`) |
| `may_speak` | bool | May produce any generated or seeded speech. AND-ed with the stage's `chat` and the card's `speech` |
| `may_remember` | bool | May get audience rows and memory jobs. Always false for cards (DESIGN §10.2) |
| `hint` | `none` \| `nothing_to_say` | What the talk key shows. `nothing_to_say` renders "They have nothing to say to you." for 2 s |
| `brief` | string ≤ 24 chars, our own words | The label in "nearby others" when there is no persona or card |
| `note` | string | Curator's note; never rendered |

**Precedence**, most specific first: `persona_row` > `persona` > `param` > `range` (narrowest first) > `model` > `[default]`. Two entries of equal specificity for the same key are a lint error. A verified character-profile binding (§4.5) ranks with `persona_row` for the NPCs it binds: its profile's `speech` sets `may_speak`, `perceivable` is true and `may_remember` true (O45). A binding that is not verified changes nothing.

**Built-in rules** run in code before the file and cannot be overridden by data:
- (a) a character holding a boss bar speaks only combat lines while the bar shows, only while its `boss_fight` allowance holds and the scripted-line gate clears it (§9.4), and never conversation or calm lines;
- (b) the invader class (S1 settles the signal) is mute, unless a persona or a verified character profile binds the invader (a persona since 2026-12-22, WHY§1491); a bound invader speaks only combat lines (its `combat` allowance), never conversation or calm lines;
- (c) a persona's `WhiteSummonNpc` row, and a summoned NPC bound by a character profile, speaks only combat lines (its
  `combat` allowance), from its companion layer, never conversation, and keeps `may_remember` from its entry (default
  true; O46; DESIGN §7.6). *Since 2026-12-24 (WHY§1755; engine 46266572):* a row that stands nowhere but where a call has
  brought it out, by the game's own events, has `form = "summon"` and falls under this rule whatever its live type; the
  type's number (19) is unmeasured, and decides for the five rows that also stand somewhere by themselves;
- (d) spirit summons and the player's mount are perceivable and mute;
- (e) an unresolved character with a non-hostile live team and a runtime NpcName gets `hint = nothing_to_say`, and otherwise keeps the default (not perceivable, mute).
- (f) no character profile binds a spirit summon or the player's mount (O19; rule (d)); only our own profile binds Melina, conversable only at a site of grace (O63; since O242 near one, with no rest and no body, §3.2). Rule (e) applies only to an unbound NPC.

### 1.4 NPC types and allowances (`identity/types.toml`, DESIGN §7.6)

**Owner decision (O38).** A settings page lists every type of NPC, labelled and tagged (by race, boss type and so on). The player sets what each type may do: TTS voice; dialogue (text; off also disables TTS); actions, gestures included; and so on. Named NPCs each get their own slot.

The catalogue is our own content file, `content/eldenring/identity/types.toml`. Each type has an id, a label in our words (≤ 32 characters), a kind, tags and a `match` that reuses `speech.toml`'s keys (`persona`, `param`, `range`, `model`) or names a kind rule in code. Display names of individual NPCs come from the player's install at runtime and are never stored in the repository. Every tag below rests on a GAL signal and is a lead until its spike verifies it.

```toml
# content/eldenring/identity/types.toml (excerpt); the shipped defaults per kind below live in this file too
[[type]]
id    = "creature:troll"
label = "Troll"                                      # our own words
kind  = "creature"
tags  = { race = "troll" }
match = { range = [46000000, 46099999] }   # UNVERIFIED (S1)
```

Per-boss records (`[[boss]]`, keyed by NpcParam family) hold only S3's `scripted` result for that boss (§9.11; DESIGN §9.10). They are data, never rows on the page, and carry no name. Records for other non-persona kinds (`[[named]]`, keyed by NpcParam row or family: named NPCs, invaders, nomadic merchants, `summon:npc`) hold the same result, so a character profile bound to one clears the scripted-line gate once S3 has recorded it (§4.5). A record's `match` is a row, a range or a list of rows (`params`). A named character of ours that is called to a fight is judged by the `[[named]]` record of the body called, not by the person's own voice elsewhere (WHY§1762). A card's own `scripted` word covers its whole kind, and all seven cards say `none` (*2026-12-24, O250: common fighters never talk*); a row with a `[[named]]` record of its own keeps that record's word, whatever its card says, and the rows of people with a name that no persona holds are kept there as `unknown`, so none of them speaks as a nameless soldier (engine c59619df).

**Kinds, types and tags.**

| Kind | Types (v1) | Resolves by | Voice source in v1 |
|---|---|---|---|
| `named` | One slot per persona (`persona:kale` … `persona:boc`; the Lantern-Keeper in tests); one slot per other named NPC once seen (`named:<param>`); one slot per character profile (`character:<id>`, ours; `mine:<id>`, the player's own; §4.5) | Persona resolution (DESIGN §7.2 steps 1–2); for others, an unresolved friendly with a runtime NpcName (built-in rule (e)); a character profile by its verified binding (DESIGN §7.2 step 2) | Personas and character profiles |
| `merchant` | `merchant:nomadic` | `speech.toml`'s nomadic-merchant range (the census's rows; WHY§1743) | None, unless a character profile binds one |
| `humanoid` | `folk:finger_reader` (since 2026-12-24) | `speech.toml`'s range of peaceful people of no card: seen and named by kind, silent (WHY§1743) | None |
| `humanoid` | One per card (`card:godrick_soldier` … `card:demi_human`), plus `card:nameless_soldier` | Card match (step 3) or the fallback (step 4) | The card |
| `creature` | One per voiceless family entry in `speech.toml` (`creature:troll` …) | Its family range or model | None |
| `boss` | `boss` (live: holds a boss bar now) | Built-in rule (a) | None, unless a persona or a character profile binds it (its slot governs the voice; combat lines only) |
| `invader` | `invader` | Built-in rule (b) | None, unless a character profile binds it (combat lines only) |
| `summon` | `summon:spirit`, `summon:npc` (a non-persona `WhiteSummonNpc`) | Built-in rules (c), (d); `chr_type` | None, unless a character profile binds a `summon:npc` (combat lines only, from its companion layer; rule (c), DESIGN §7.8) |
| `mount` | `mount` | `character_id == 8000` | None |
| — | `unknown` (unresolved): listed, never adjustable | Default entry | None |

| Tag | Signal (GAL) | Read in v1? | Evidence | Spike |
|---|---|---|---|---|
| kind: NPC, summon, invader | `chr_type` (`Npc = 5`, `WhiteSummonNpc = 19`, the invader class) | Yes (`Chr.kind`) | FACT names (ER01 §5.2); the value set in our builds is open | S1 |
| kind: mount | `character_id == 8000` | Yes | FACT (ER05 §3) | S1 |
| kind: spirit summon | membership of `summon_buddy_chr_set`, or `chr_type` | Not yet (only `main_player`, `by_distance` and `player_chr_set` are read) | FACT container (ER05 §6.1) | S1 |
| kind: boss (now) | `CSFeMan.boss_bars[3].handle`, cross-checked with `boss_fight_active` | Yes (`ui`) | FACT fields; LIKELY live | v0.1 self-tests |
| boss: tier | Defeat banner 1–4 | Yes, but only at defeat | FACT constants; LIKELY written by vanilla (ER05 §3) | S6, v0.1 goldens |
| boss: field or primary | Defeat-flag shape (`AABB0800`, `0850`/`0851`, overworld `…0800`) | Catalogue flags | FACT patterns (ER04 §4.1) | S6 |
| race or family | `character_id` (model) for non-humans; the NpcParam family range for humanoids, who all share `c0000` | Yes | Model field FACT; family names are community labels, so ours in content. *2026-12-24:* the castle's soldiers have a model of their own, 4311, so not every human shares `c0000`; a soldier whose row nobody has met yet is the fallback card's by the range a card keeps in its `leads` (WHY§1741, WHY§1751, WHY§1784) | S1 |
| faction | The card's `allegiance`; the NpcParam family (the game has no faction system, SN03 §11) | Yes | IDs FACT as row names; allegiance LIKELY (ER04 §2.7) | S1 |
| a persona's race and faction | Its `tags` (§3.1; O193): our words, as a stranger would see it, never a game signal | Content | Ours; no lead to verify | — |
| side (a state, not a type) | Live `team_type` against `teams.toml` (and its new team-pair table) | Yes | Enum FACT; usage LIKELY (team 7's meaning differs between sources) | S7 |
| voice | Persona or card with `speech = barks` | Content | — | — |
| body type, age band (for TTS voices) | None for NPCs (the player's body type only) | — | No lead | — (v1.5 uses persona and card `voice_key` fields) |

The words a tag may take are the catalogue's `[tags]` table (`race` and `faction`, each a list of words; O193): every
type's tags and every persona's are among them, and a word is added there with the first type or persona that uses it.

**Named slots.** Each persona has its own slot, which overrides its type and kind for every key it sets, across all its forms (default, summon, boss). Each character profile, ours (`character:<id>`) or the player's own (`mine:<id>`), has a slot that does the same for every NPC it binds. Every other named NPC the Tarnished has seen gets a slot of its own, keyed by its param row and shown by its runtime name; it has no voice source until a character profile binds it, so its slot can be set ahead of one, and the editor copies it into the new profile's slot when the player writes one (§4.7). **Spoilers on the page:** types show our labels only; persona slots show `display_name_fallback` (the published cast); other named slots appear only once seen; boss types never show a boss's name; unresolved characters stay one locked row. A character slot appears only once its NPC has been seen, by runtime name; a boss only by the name its bar showed.

**Allowances** (keys in `settings.toml` `[allow."<kind|type|slot>"]`, ARCH §11.5; precedence: profile slot (`persona:`, `character:`, `mine:`) > other named slot (`named:<param>`) > type > live kind (boss, summon, invader while the state holds) > base kind > the shipped default in `types.toml`):

| Key | Meaning | v1 |
|---|---|---|
| `dialogue` | Text. Off silences the type or slot entirely: no chat replies, no call-out replies, no own-initiative line, and so no `tts` | Live |
| `tts` | A spoken voice | Setting exists; takes effect in v1.5 (O8) |
| `greet_player` | Greet the Tarnished | Live (personas; non-hostile cards and characters, §4.5) |
| `npc_to_npc` | Greet other NPCs and hold exchanges (`greet_npc`, `answer`) | Live |
| `autonomy` | Autonomy lines (the `autonomy` motive; the tick itself still runs, §9.9) | Live |
| `reactions` | Per reaction type: `{ <id> = bool }` over §9.1's catalogue ids | Live |
| `combat` | Combat lines (§9.1) | Live |
| `boss_fight` | Lines during a boss fight | Live, kind by kind as S3's detector passes |
| `status_reactions` | Status lines (§9.10) | Live after S8 |
| `news`, `stage_talk` | News cues and quest business (personas) | Live |
| `self_awareness`, `status_awareness` | Own lines and state in context; own and others' statuses in context | Live (status after S8) |
| `actions`, `gestures` | NPC acts | Seams, shown greyed as "later version" (O41) |

**Shipped defaults per kind** (on ✓, off ✗; "inert" = no voice source in v1 unless a character profile binds the NPC, so the row shows "no lines in this version" until then; `stage_talk` applies to personas only, and `news` to personas and, since O45, characters, DESIGN §7.8):

| Kind | `dialogue` | `tts` | `greet_player` | `npc_to_npc` | `autonomy` | `reactions` | `combat` | `boss_fight` | `status_reactions` | awareness | `actions`, `gestures` |
|---|---|---|---|---|---|---|---|---|---|---|---|
| `named` (persona slots) | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | later version |
| `named` (other slots), `merchant` | ✓ inert | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | later version |
| `humanoid` | ✓ | ✓ | ✓ (never while hostile) | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | ✓ | later version |
| `boss`, `invader`, `summon:npc` | ✓ inert | ✓ | ✗ | ✗ | ✗ | ✓ | ✓ | ✓ | ✓ | ✓ | later version |
| `creature`, `summon:spirit`, `mount` | ✗ (they never speak in the game) | ✗ | ✗ | ✗ | ✗ | ✗ | ✓ | ✓ | ✗ | ✓ | later version |
| `unknown` | ✗, locked | — | — | — | — | — | — | — | — | — | — |

- **`life`** (since 2026-12-24, engine 2d7b0afb, WHY§1736): a `[[type]]` may say `life = "living"` or `"in_death"`, for a hearer
  who can tell them apart (MEM §1.4). No allowance, and no prompt but theirs shows it.
- **What allowances cannot do.** They only narrow. `speech.toml`'s `may_speak` is the voice-source statement and stays non-disableable, so turning `dialogue` on for a creature gives it nothing to say in v1 (only a verified character-profile binding gives a voice, §4.5); unresolved characters stay unperceived (a spoiler layer); Melina's slot is listed under its own conditions (O63); the conversable and safe-context predicates, stage `chat`, every context gate (§9.4), the spoiler layers and R2 stay; `actions` and `gestures` cannot be turned on.
- **The page** (Characters › NPC types in F5's menu, PAGES §4.6.4, with GraceUI 0.4; §10.6; the file from v0.4): named slots first (personas, character profiles, then other seen named NPCs; a profile slot opens its profile in the editor, §4.7), then kinds and their types, each row with its label, tags and allowance toggles; per-type reaction overrides open from the row.

---

## 2. Identity

Identity is curated, never computed (ER04 §1, SN04 §10). Talk codes, flag blocks and `NpcParam` rows disagree for Seluvis, Boc, Gostoc and Hewg, so no key is derived from another.

### 2.1 `identity/personas.toml`

```toml
schema = 1

[[persona]]
id = "kale"                               # slug, unique, never reused (§2.4)
file = "personas/kale.toml"
talk_code = 800                           # metadata only; never used to resolve (ER04 §1)
flag_block = { alias = "kale", base = 4700, verified = false } # lead from both datasets (ER07 §4.2); S6 verifies it
npc_params = [
  { param = 32000000, form = "default", expect_name_id = 180000, verified = false },   # ER04 §1; name from the owner's data (WHY§22); S1
]
entity_ids = [
  { id = 11000705, verified = false, note = "ERR-mined lead (ER05 §6.3); prefix does not fit the church; S1" },
]
enabled = true

[[persona]]
id = "boc"
file = "personas/boc.toml"
talk_code = 223
flag_block = { alias = "boc", base = 3940, verified = false }
npc_params = [
  { param = 41109000,  form = "default", expect_name_id = 122300, verified = false },   # WHY§22
  { param = 523420000, form = "later",   expect_name_id = 122310, verified = false, reveal_stage = "later_form" },   # WHY§22: the later form shows another name
]
entity_ids = [ { id = 11050730, verified = false, note = "ERR-mined lead" } ]

[[persona]]
id = "lantern_keeper"
file = "personas/lantern_keeper.toml"
npc_params = []
test_only = true                          # never resolved in game; self-test and eval only

[[alias]]                                 # §2.4
old = "merchant_kale"
new = "kale"
since = "0.3.0"
```

| Field | Type | Rule |
|---|---|---|
| `id` | slug ≤ 32 | The memory key (DESIGN §7.2) |
| `npc_params[]` | `{param: u32, form: slug, expect_name_id: u32, verified: bool, reveal_stage?, from_stage?, until_stage?: stage id}`, ≤ 32 | **Every** variant: default, summon, boss and hostile forms. `from_stage` and `until_stage` (2026-12-22, WHY§1490): the row is the persona's from the first on and no more from the second on; outside them it is no one's, and silent. `expect_name_id` is per row, because variants carry different name IDs. It is filled by `eldennet-engine identity-fill` from the player's own params (numbers only, no text). `0` means not filled yet |
| `entity_ids[]` | `{id: u32 ≠ 0, verified, note}` | A disambiguator for overhauls that swap rows but keep placements |
| `flag_block` | `{alias, base, verified}` | The catalogue alias prefix (memory-and-knowledge.md). `base = 0` means unknown |
| `talk_code` | u16 | Metadata only |
| `enabled`, `test_only` | bool | `test_only` personas are never put in the game index |

### 2.2 `identity/archetypes.toml` and `identity/humanoid_models.toml`

```toml
# identity/archetypes.toml: load order and switches; each card's `match` lives in its own file
schema = 1
fallback = "nameless_soldier"
[[card]]
id = "godrick_soldier"
file = "archetypes/godrick_soldier.toml"
enabled = true
[[card]]
id = "vulgar_militia"
file = "archetypes/vulgar_militia.toml"
enabled = true
# … kaiden_sellsword, raya_lucaria_soldier, leyndell_soldier, demi_human, nameless_soldier

# identity/humanoid_models.toml
schema = 1
models = [ { model = 0, label_height_m = 1.9, note = "c0000, shared human model (ER01 §5.4)" } ]
```

The compiled index:

```cpp
struct IdentityIndex {
    std::map<std::uint32_t, RowTarget> by_param;     // persona rows + card match.params
    std::map<std::uint32_t, PersonaId> by_entity;    // non-zero entity IDs only
    std::vector<std::tuple<std::uint32_t, std::uint32_t, CardId>> ranges;  // lo, hi, card: sorted and disjoint (lint)
    std::map<std::uint32_t, CardId> by_model;
    std::map<std::uint32_t, float> humanoid;         // model → label height
    CharacterIndex characters;                       // §4.5: by row, entity and bar name id; verified bindings only
    SpeechTable speech;                              // §1.3, precedence pre-sorted
    std::map<std::pair<PersonaId, std::uint32_t>, bool> rows_ok;  // §2.6, per row
    // std::map, not std::unordered_map: en-core's iteration order must replay bit for bit (ARCH §2.4)
    PackState pack;                                  // Unchecked | Ok | Failed
    std::uint32_t gen = 0;                           // bumped on every content reload
};
```

**Load lints (errors):**
- a param appears in two personas;
- a persona row lies inside any card range or `match.params` (for example Boc's `41109000` against `demi_human`);
- card ranges overlap;
- an alias chain has a cycle, or an old ID is reused;
- an entity ID is 0;
- in release mode, any row is unverified or any `expect_name_id` is 0.

### 2.3 Resolution and caching

```cpp
struct Target {
    struct Persona   { PersonaId id; std::uint8_t row; FormId form; };
    struct Character { CharacterId id; std::uint8_t binding; };          // §4.5
    struct Card      { CardId id; std::uint8_t variant; };
    struct Unresolved {};
    std::variant<Persona, Character, Card, Unresolved> v;
};
struct Resolved {
    Target target; bool perceivable, may_speak, may_remember;
    // path: Param | Entity | CharParam | CharEntity | CharBar | CardParam | CardRange | CardModel | Fallback | None
    Hint hint; Path path;
    bool verified;
};

Resolved resolve(const IdentityIndex& ix, const Chr& c, IdCache& cache) {
    const bool hostile = teams::is_hostile(c.team);                          // live team (DESIGN §5.3)
    const IdKey key{.param = c.param, .entity = c.entity, .model = c.model,
                    .bar = c.bar_name_id,                                    // 0 unless a live bar holder
                    .hostile_for_fallback = hostile && (ix.humanoid.contains(c.model) || ix.in_a_range(c.param)),
                    .gen = ix.gen};
    if (auto hit = cache.get(c.handle, key)) return *hit;
    const Target target = [&]() -> Target {
        if (auto t = ix.persona_row(c.param); t && ix.row_ok(*t)) return {*t};   // 1. exact npc_param_id
        if (auto p = ix.by_entity.find(c.entity); c.entity != 0 && p != ix.by_entity.end())
            return {persona_by_entity(ix, p->second, c)};                         // 2. non-zero entity
        // 2. then a verified character binding: row, entity or live bar (§4.5)
        if (auto t = ix.character_for(c); t && ix.binding_ok(*t, c)) return {*t};
        if (auto id = ix.card_for(c.param, c.model)) return {card(ix, *id, c)};  // 3. card param, range, model
        if (key.hostile_for_fallback) return {card(ix, ix.fallback, c)};        // 4. hostile humanoid
        return {Target::Unresolved{}};                                            // 5. mute
    }();
    Resolved r = speech::apply(ix, target, c);                               // §1.3 precedence + built-in rules
    cache.put(c.handle, key, r);
    return r;
}
```

- **Cache:** one entry per `FieldInsHandle`, valid while its key is unchanged. The key holds a bar holder's bar `name_id`, so a bar binding applies only while that bar shows. It is cleared on Loading and Title, on any content reload (`gen`), and when the pack state changes. Capacity is 256 entries, LRU. Unresolved results are cached too, so the debug list counts each handle once.
- **Card variant:** `variant = weighted_pick(hash64(entity if entity ≠ 0 else handle, card_hash), weights)`. A placed soldier keeps its temperament across respawns; one with `entity == 0` may change it per spawn, which is harmless.
- **The `hostile` bit is in the key only for humanoid models and for rows in a card's range** (since 2026-12-24, engine
  2d7b0afb, WHY§1741: the game's common soldiers each have a model of their own), so a friendly overhaul humanoid that turns hostile re-resolves to `nameless_soldier`.

```mermaid
flowchart LR
  C["Chr (param, entity, model, team)"] --> P{"persona row?"}
  P -- yes, row ok --> PR["Persona"]
  P -- no --> E{"entity ≠ 0 and known?"}
  E -- yes --> PR
  E -- no --> CH{"verified character binding?"}
  CH -- yes --> CP["Character profile"]
  CH -- no --> K{"card param / range / model?"}
  K -- yes --> CA["Card + variant"]
  K -- no --> H{"humanoid model or a card's unverified range, and hostile?"}
  H -- yes --> FB["nameless_soldier"]
  H -- no --> U["Unresolved → mute,<br/>debug list"]
  PR & CP & CA & FB & U --> S["speech.toml precedence<br/>+ built-in rules"]
```

**Edge cases**
- *One persona, two live handles* (a world form and a summon): both resolve to the persona. Audiences deduplicate by `persona_id`. Chat targets only the non-summon handle.
- *Entity hit with an unknown param* (an overhaul swapped the row): it resolves to the persona with `path = Entity`, shown in debug. The pack check still applies.
- *A persona whose live team turns hostile* stays a persona, never the fallback card. It is not conversable (§5.3), and personas never bark.
- *A card-range row on a friendly team* stays a card but never barks, because every bark trigger needs a hostile (DESIGN §5.3, §6.5).

### 2.4 Alias table

- `[[alias]] {old, new, since}` in `personas.toml`. Chains collapse at load.
- Aliases apply to memory keys (the store reads old and new, and writes new; memory-and-knowledge.md), to `stage('persona', …)` predicates and to KB `who` lists.
- Retired IDs are kept in a `retired` list and can never be reused for another character (lint).

### 2.5 Curating unknown characters

1. **Collect.** F11 → *Unknown characters* lists every unresolved handle seen this session: runtime NpcName (if any), `npc_param_id`, entity, model, `chr_type`, live team, place, count, first playtime. Heuristics only *annotate* a row and never promote it: "has a talk script", the `52CCC####` row shape, the `07xx` entity suffix (ER05 §6.3). `diag.sqlite` keeps counts across sessions (table `unknown_chr`, no chat text), so curators can see what players meet most.
2. **Copy as TOML.** Four buttons put a stub on the clipboard: a `speech.toml` mute entry, a card `match.params` line, a `[[persona]]` stub with `verified = false` and `expect_name_id = 0`, or a character-profile stub for the player's own `profiles\characters` folder with a `[[seen]]` record of this sighting (§4.7).
3. **Decide the tier.** Mute (the default; it costs nothing) → card (add a row or range) → character profile (a profile file, verified bindings and S3's record of its kind, §4.5) → persona (needs a persona file, an S6 flag log for its stages, and a passing eval, §12).
4. **Local use:** `%APPDATA%\EldenNet\overrides\identity\…` replaces the whole file (DESIGN §11.4) and hot-reloads.
5. **Shipping:** a pull request with lint green, rows verified in game, `eldennet-engine identity-fill` run, and an eval
   report for any new persona.

### 2.6 Identity-pack check (> 20% mismatch)

- **When:** at Data Ready, once the `params` group passes, and again at each playthrough start. The rows come through `ResolveParams` at ≤ 32 per tick (DESIGN §4.5). Personas stay unavailable until the check has finished.
- **Rule:** among rows with `expect_name_id ≠ 0`, a row *mismatches* if the live row is missing or its `nameId` differs. Then `ratio = mismatched / checked`.
- **`ratio > 0.20`** → `pack = Failed`. Every persona row resolves `Unresolved` (mute). Barks continue. One toast: "Named NPCs are silent: this game's data does not match EldenNet's identity pack." (P1 §4.2)
- **`ratio ≤ 0.20`** → `pack = Ok`. Each mismatching row is disabled on its own (`rows_ok = false`) and listed in debug. A persona with no remaining rows is mute.
- **`checked == 0`** (dev content with unfilled IDs) → `pack = Unchecked`, with a debug warning. Release lint forbids this case.
- **Character bindings** with `expect_name_id ≠ 0` are checked the same way but do not count in `ratio`: a mismatching binding is disabled on its own and listed in debug (§4.5).
- *2026-12-22, as built (WHY§1469):* asked once in the first world after a content load, 16 rows a step. A row not
  answered yet is silent, and no card stands in for it; a row with no answer at all is not refused. `Failed` needs five
  persona rows checked, so that one wrong id of ours cannot silence everyone. A refused row falls to the entity id and
  then to the cards. With no name tables found, nothing is checked (`Unchecked`).

### 2.7 Reveals

1. **On-screen name** = the runtime NpcName of the current row's `nameId` (text group). If text is down, it is `display_name_fallback`. It is used in the hint, the header, the page's speaker line and the feed. The overlay therefore reveals a name exactly when vanilla does. *Since 2026-12-22 (WHY§1585):* a name with a character EldenNet's faces lack (any script but Latin), or a mark that turns the text's direction, gives way to `display_name_fallback` too.
2. **Self-knowledge** = the active stage's `identity` line (block 2, §7.3), or the default "You are {name}.", where the name is the on-screen name less a trailing title (item 1; O196,
   2026-12-04: "Boc the Seamster" with the title "the Seamster" reads "Boc"); a persona with a `title` gets one more
   clause, which names the title as a title and leaves the speaker free to use it or give the name alone. A persona with any `reveal_stage` row must give **every stage before the reveal** an explicit `identity` line, and its `display_name_fallback` must be the pre-reveal name (lint error otherwise).
3. **The speaking persona's own runtime NpcName never enters its prompt**, nor does a character's own (§4.5), which other prompts show by its `brief`. Other personas appear under their runtime names in `brief` mode, because that is what the player sees.
4. **Runtime lint:** if the current row has `reveal_stage = S` and the active stage comes before `S` in file order, log `identity_lag` (debug and diag). The prompt keeps the stage identity (J3 #19).
5. **Offline lint:** every `reveal_stage` names an existing stage. **Review when written** (O86): no pre-reveal
   `identity`, `public` or `private` text holds the name the reveal brings, so a character's name stays out of its own
   prompt fields until the game has shown it (§12.4 item 7).
6. **Acceptance test** (CI fixture `tests/scenarios/identity/veiled.scn`): the original fixture persona `test_veiled` has rows `99000010` (`form = "veiled"`) and `99000000` (`form = "revealed"`, `reveal_stage = "unveiled"`).
   - *Case A:* the snapshot shows row `99000000` while the flags are pre-reveal. Assert that block 2 equals the veiled
     identity line, that the rendered prompt holds neither the revealed stage's identity line nor the runtime name of
     `99000000` (item 3), that the header uses the fixture's runtime name for `99000000`, and that `identity_lag` is
     logged.
   - *Case B:* the reveal flag is set. Assert the revealed identity line.
   - The content version runs on Boc's second row once S1 and S6 verify it (v0.5), and on Renna/Ranni (`20500010` / `20500000`, ER04 §7) when Ranni is authored after v1.

7. *2026-12-22, as built (WHY§1468):* items 1 and 4 and the first half of item 3. The core asks for the row and its text
   through the game's queue, once each; a boss is named by its bar's own id. The names stand on screen alone: the
   hint, the chat box, the feed, the memory pages, and a foe felled on the Journey page. Every prompt keeps the
   record's name, other personas' too, so item 3's second half is not built. A name is never stored or recorded.

---

## 3. Persona schema (important NPCs)

Personas are prose in named fields. Code owns the order, headers, state and perspective (SN03 §5.2, §12.1). There is no template logic in persona files. A persona file is ≤ 24 KB (16 KB until 2026-12-24; WHY§1713).

### 3.1 Fields

Audiences: **public** (what anyone sees at a first meeting) may appear in this persona's prompts, in other NPCs'
`observed` views, in the next-speaker decision and the player's addressee decision (§9.2; O97) and on the roster page (PAGES §4.6.4; GraceUI's D67:
`title`, `public.what_they_are`, `public.summary`, `public.role` and `subjects`). **private** appears only in this persona's own prompts: dialogue,
own-initiative lines and its own background jobs (the memory job and the lived layer's update, §7.6). **voice** goes to
block 4 and the lint. **knowledge** goes to block 7, gated. **stages** select what blocks 2, 3, 5b and 7 show.
**awareness** goes to block 5b, gated (MEM §12). **companion** goes to the persona's combat pool jobs against foes other
than the Tarnished, the fights a summon meets (§9.11). **fallback** is shown directly and never prompted; **seed** lines
are shown directly, never prompted.

| Field | Type | Cap | Audience | Notes |
|---|---|---|---|---|
| `id`, `schema` | slug, u32 | 32 chars; `= 1` | — | Must match `personas.toml` |
| `display_name_fallback` | string | 32 chars | UI | The runtime NpcName wins (§2.7); KN8 knows its words (O196) |
| `tags` | `{race, faction}`, words | each a word of `identity/types.toml`'s `[tags]` (≤ 32 chars), optional | code only | O193: the type catalogue's words (§1.4), so the settings page can group named characters with the types; never rendered. Written as a stranger would see it, as `public.what_they_are` is, since a page that groups by it shows it |
| `young` | bool | optional, false | block 3 | 2026-12-22 (WHY§1475): a child, or one who speaks as a child: one line keeps courting and the body out of its talk. Not in the player's layer |
| `does` | [`go \| heal \| hold \| lend`] | ≤ 4, optional, none; a stage sets it anew under `[stages.self]` | block 11 (left out there) | 2026-12-26 (WHY§2009): the deeds the game itself has it do for the Tarnished. A line that asks for any other of the four gets a sentence on what they do instead |
| `title` | string | 48 chars, optional | block 2 | O196: a title kept apart from the name, such as "the Seamster"; one clause of block 2 when set, none otherwise (§2.7 item 2) |
| `register` | enum `archaic-regal \| formal \| colloquial \| broken \| chant` | — | voice | Selects `registers/<r>.md` (§3.3) |
| `reply_words_max` | u8 | 10–80, unset | contract | Blocks 5 and 11, and the cap (§8.5). Since 2027-01-02 (O289) no shipped profile sets it and a profile's is not read: everybody's limit is the setting `replies.words_max` (60), and a layer of the player's, or a character they wrote, may set one of their own |
| `address_forms` | [string] | ≤ 3, ≤ 3 words each | voice | The first is the default |
| `pronouns` | `he \| she \| they \| it` | — | task | Block 11 |
| `deflections` | [string] | 3–5, ≤ 20 words each | fallback | Shown after a double lint failure (§8.4) |
| `public.summary` | prose | ≤ 60 words | public | Who it seems to be: what a first meeting shows, or its public repute (the Stranger Test, SN03 §5.4); reviewed when written, at the opening state (PL11; O86) |
| `public.appearance` | prose | ≤ 40 words | public | Visible traits only, hoods and masks included |
| `stages.name` | string | 32 chars | the task line, the box | 2026-12-24 (WHY§1711): the name it goes by from this stage on, in `display_name_fallback`'s stead, kept until a later stage sets its own; for one met under a false name |
| `seen_as`, `stages.seen_as` | phrase | ≤ 10 words | others' block 9 and task lines | 2026-12-24 (WHY§1708): what one who has no name for this persona sees; kept by the later stages until one sets its own. No name, and nothing a stranger couldn't see |
| `[[calls]]` | `who` = a profile's id, `name` ≤ 32 characters | ≤ 48 | block 9 and task lines | 2026-12-24 (WHY§1708): its own word for another, where the library's `called` (MEM §12.2) can't tell or it says another name; wins over it (KN17) |
| `public.role` | prose | ≤ 20 words | public | What it does, as anyone can see: a smith, a merchant, a knight sworn to a fallen house (O46) |
| `public.what_they_are` | prose | ≤ 30 words | public | O193, the cards' field (§4.1): what it is, as a stranger sees it at a first meeting; block 2's "What you are:" clause, in the summary's place (WHY§963). A later truth (a disguise, a hidden nature) is a `self` segment of its knowledge file behind a verified stage (proposal 0004 §3.2), never this field. Seed rule 5 holds (no coinage of the signature list, §4.4); rule 1 does not, since a persona has its pronouns |
| `private.personality` | prose | ≤ 80 words | private | Values and temperament |
| `private.honesty` | string | `truthful \| guarded \| liar` + ≤ 25 words | private | How it holds to its `claims`: a guarded or lying persona plays its account as one, without the model knowing what it hides |
| `private.claims` | prose | ≤ 80 words | private | What it says of its past to a stranger, true or not. A guarded or lying persona's cover story, and how it turns a question aside, are written out, so that the lie holds (proposal 0004 §8). Never a secret: a later truth goes in the `unlock.text` of the stage that reveals it |
| `private.seeks` | [string] | ≤ 3 × 15 words | private | What it openly says it wants |
| `private.allegiance` | prose | ≤ 20 words | private | O193, the cards' field: whom it serves, as it would say it to a stranger; block 3's "Whom you serve:" clause. A hidden loyalty is a later truth, as for `what_they_are`; seed rule 5 holds |
| `private.ties` | [string] | ≤ 4 × 20 words | private | `"Who: feeling"`, only for the people it names at a first meeting. Proper nouns must be in a lexicon it holds at the base stage, or in `lexicon/public.toml` |
| `voice.cadence` | prose | ≤ 60 words | voice | Behaviour, never effect words (§3.3) |
| `voice.diction` | prose | ≤ 40 words | voice | |
| `voice.deflection` | prose | ≤ 30 words | voice | How they dodge |
| `voice.openers` | [string] | ≤ 4, one word each | block 11 + lint | At most one per reply; lent by the program one turn in five, never shown standing (WHY§1842) |
| `voice.style` | prose | ≤ 26 words | voice | 2026-12-25 (WHY§1843): how this one speaks, in a sentence of its own; it takes the place of its register's text, in the dialogue prompt and in the fight lines' |
| `voice.examples` | [string] | ≤ 4 × 14 words | voice | 2026-12-25 (WHY§1843): lines of ours, each in another mood, shown as "These show how you sound. Find new words for this moment."; on trial with five characters first (§3.3) |
| `voice.tics` | [{`text`, `max_per_conversation` 1–2}] | ≤ 3, ≤ 12 words each | block 11 + lint | Our own words; never a FromSoftware coinage (J2 #14) |
| `subjects` | [string] | 3–8 on a shipped persona; ≤ 10 words and ≤ 50 chars each | own-initiative task; the roster page (PAGES §4.6.4; PL11) | What the persona likes to talk about, in our own words; one is offered on each autonomy line (§4.6) |
| `stirs` | [string] | 2–6 on a shipped persona or a shipped bio that speaks, 0–6 in the player's own files; ≤ 12 words each | the next-speaker decision (§9.2) | What makes it speak up unasked: a place, a name, a deed done near it, another's words (O46). Noun phrases in our own words, as `subjects`; reviewed when written, at the opening state (PL11) |
| `instructions` | prose | ≤ 35 words, ≤ 210 chars | voice (block 4, last) | Free-text notes on the persona; usually the player's own (§4.7) |
| *(knowledge)* | — | — | — | What the persona knows is not in this file since proposal 0006: it is the segments and links of `knowledge/npcs/<id>.toml` (MEM §5.1). `[knowledge]` is refused at load, with words that say so |
| `awareness.home` | [RegionKey] | ≤ 3 | — | Where the persona has long lived; regional news reaches it there (MEM §12.5) |
| *(ties)* | — | — | — | A relation to a world stage or another track is a segment of block `news` in the knowledge file (≤ 6; MEM §12.2). `[[awareness.tie]]` is refused at load |
| `awareness.skip` | ["alias: reason"] | ≤ 12 | — | Verified block offsets deliberately unused (W4) |
| `awareness.sleep_leads` | ["+offset"] | — | — | Offsets of the persona's block that may mean it sleeps or lies senseless and that S6 has not settled (Kalé's +17). While one of them is set, or can't be read, the persona speaks no own-initiative line (2026-12-24, WHY§1749; before, while the list held any); an offset leaves only with an S6 record (W13; DESIGN §8.9). Code-only, never rendered |
| `awareness.news` | `close \| plain \| eager` | default `plain` | — | Which reactions may cue the persona to raise news unasked (MEM §12.13; O30): `close` own stake only; `plain` adds the Tarnished's part; `eager` adds local talk. Code-only, never rendered |
| `belongs` | table: `ground`, `been`, `kinds` ([word]), `[[also]]` (one of `race`, `faction`, `kind`, with `when`), `[[tie]]` (`to`, `as`, `when`, `inside`) | ≤ 8 regions, ≤ 8, ≤ 12 words; ≤ 8 `also`, ≤ 16 `tie`; optional | code only | Proposal 0009 §2.1: what the persona is beyond its `tags` and `awareness.home`, from which the deriver gives its lore (MEM §5); part of the profile, so never in its knowledge file (a character with no persona file keeps it there). A membership or involvement that opens later carries the criteria of its stage. Checked in itself when read, and against the library, `knowledge/audience.toml`'s kinds, `regions.toml` and `[tags]` when the knowledge is built. Never rendered, and no page shows it (PAGES §4.6.6), so nothing shows an involvement before its stage |
| `companion.skills` | prose | ≤ 60 words | companion | How it fights and what it brings (sorcery, a greatshield, a blade art), in our own words. Only on a persona that can be summoned (O85) |
| `companion.beside` | prose | ≤ 40 words | companion | What it says and notices fighting beside the Tarnished; its combat seeds (§9.11) belong to this layer |
| `[[stages]]` | table | ≤ 16 | stages | Ordered (16 since 2026-12-11, for the witch's track of 13; WHY§1230) |
| `stages.id` | slug | 32 chars | — | |
| `stages.when` | predicate | ≤ 200 chars | gate | Catalogue aliases only; a raw number in `flag()` is an error |
| `stages.identity` | string | ≤ 40 words | private | Self-knowledge at this stage |
| `stages.where` | string | ≤ 20 words | knowledge | |
| `stages.where_in` | `[{ region, where }]` | 1–4, ≤ 20 words each | knowledge | Only on a stage with `at = "here"` and a `where`: the place in the words of the region the Tarnished stands in. Any other region, or none known, keeps `where` (2026-12-23, WHY§1657). Two places in one region can't be told apart so: there `where` must be true of both |
| `stages.mood` | string | ≤ 8 words | knowledge | |
| `stages.gist` | prose | ≤ 60 words | knowledge | **Our own paraphrase** of what has passed between this NPC and the Tarnished in vanilla up to this stage, naming only real vanilla acts |
| `stages.road` | prose | ≤ 30 words | knowledge (block 5b) | Where the persona's own affairs stand: our own paraphrase of vanilla, like `gist`. Required on the base stage; inherits |
| `stages.at` | RegionKey or `here` | — | — | Where the persona is at this stage. Required on the base stage; inherits. `here` is the ground of the meeting, for one met wherever the Tarnished is (a guide at grace, a spirit called up, one met in either of two places): the Tarnished's region, or while that is unknown the persona's home, or for one with no home the last region an earlier stage gives (2026-12-18; MEM §12.5). It decides which world news is heard near, the sky over the stage, the local-talk cue and, while the Tarnished's region is known, whether the persona talks there (O219's guard, §5.3); no prompt names it |
| `stages.hears` | `all \| sky \| none` | default `all` | — | Inherits |
| *(a stage's news)* | — | — | — | The world stages a stage implies the persona knows are `news` segments with `by = "own"`, opened by `since('<stage>')`, in the knowledge file (MEM §12.2). `stages.knows` is refused at load |
| `stages.awaits` | `w:` id | — | lint | Needs a bridging stage (W10) |
| `stages.heard`, `stages.short` | prose, phrase | ≤ 25 words, ≤ 8 words | others' block 5b | Only when another persona ties this track |
| `stages.journey`, `journey_title` | prose, phrase | ≤ 48 words, ≤ 5 words | — (Characters › Journey) | The stage's line for the player and its title (O213; S14.3.d, 2026-12-07): third person, past tense, one sentence, only what the Tarnished was shown at that step; both or neither; never rendered in a prompt, and held to PL5's banned words as the other stage text is. Drawn as a quest step at the first meeting at which the stage was the persona's current one; a base stage's line is that first meeting's, on the person's card, and its title unused (PAGES §4.6.4; WHY§1123). Non-inheriting |
| `stages.journey_on` | `seen \| event` | default: the meeting | — (Characters › Journey) | When the stage's quest step stands, if not at a meeting (K72, 2026-12-07; WHY§1138): `seen`, at the first sighting while the stage is current (PersonaSeen: within 10 m for 2 s), or a meeting if one comes first; `event`, at the first change into the stage recorded in play (StageChanged). Needs `journey` on the same stage; refused on the base stage. **Content rule (Lore's, held in review):** an `event` stage's `when` reads only an act of the Tarnished's own or a scene they are in, never a flag that can be set out of their sight. Non-inheriting |
| `stages.journey_fell` | prose | ≤ 48 words | — (Characters › Journey) | The line on the chain's fell step when the persona dies at this stage and the Tarnished perceived it (SP7; K72, 2026-12-07; WHY§1138): written only where every death at that stage ends the persona's road. No title, never a step of its own; the stage at a death is the one recorded then, or the one it moved from when the move came within 10 s before. Third person, past tense, one sentence; never rendered in a prompt; PL5's banned words. Non-inheriting |
| `stages.summary` | prose | ≤ 40 words, never the base stage's | the two decisions of §9.2 | 2026-12-22 (WHY§1477): who the persona has become, where the first meeting's `public.summary` misleads; kept by the later stages until one sets its own. No dialogue prompt, page or memory job reads it |
| `stages.self.allegiance` | prose | ≤ 20 words | private | 2026-12-25: whom it serves from this stage on, in `private.allegiance`'s stead in block 3's "Whom you serve:"; kept until a later stage sets its own |
| `stages.self.subjects` | [string] | 3–8; ≤ 10 words, ≤ 50 chars each | own-initiative task | 2026-12-25: what it talks about unasked from this stage on, in `subjects`' stead; kept until a later stage sets its own. A player's own list (§4.7) goes before both |
| `stages.seed` | `greet`, `beckon` = [3 lines] | exactly 3 per key, ≤ 20 words | shown directly (§5.9) | The stage's own fallback lines, for a stage where the persona's `[seed]` would be wrong, such as grief (P21 §3; WHY§1227, 2026-12-11): each key is kept by the later stages until one sets it again; refused on the base stage, whose lines are the `[seed]` |
| *(the revealed layer)* | — | — | — | What the persona holds of its past, aims and ties from a stage on (O46) is a segment of block `self` in the knowledge file, opened by `since('<stage>')`: ≤ 80 words open together, added to block 3 (MEM §5.2). `stages.unlock` is refused at load |
| `stages.forbid` | [string] | ≤ 6 × 12 words | — (eval-only) | The topics of the persona's test questions (§12.1); never rendered and never checked at runtime (O36, O86). Each entry names a **topic**, never the secret, so a question built on it asks without telling |
| `stages.chat` | `allowed \| refuse \| mute` | default `allowed` | gate | §3.2 |
| `stages.beckon` | string | ≤ 20 words | own-initiative task only | The stage waits on the Tarnished talking with the persona; why, in its terms. Non-inheriting; W13; never says "quest" |
| `stages.beckon_src` | S6 record id | — | lint | Required with `beckon`; a `ci:` id only on a `test_only` persona (W13) |
| `stages.talked` | predicate | ≤ 200 chars | gate | The game's conversation-played flag for that talk, where S6 verified one |
| `stages.state` | `awake \| asleep \| senseless \| unknown` | inherits; the base stage must set it | gate | Authored consciousness (§3.2); `unknown` until S6 records it (§3.6) |
| `stages.approach`, `approach_m`, `approach_played` | `none \| native \| unknown`, metres, alias | inherits; unset reads `unknown` | gate | From S3's recording (§5.8). `unknown`: the engine lets the game speak first and watches (DESIGN §8.9 rule 2; WHY§1721) |
| `[seed]` | `greet`, `beckon` = [3 lines]; combat keys for personas who fight | exactly 3 per key | fallback lines | §9.5 |
| `seed.lexicon` | [string] | 1 to 4 names of ≤ 3 words each; only a persona who fights, and only in its own `[seed]`, never a stage's | combat lines, the prompt and the check | 2026-12-26 (V83 to V85): the names a fighter's line may call on besides their own name and title; left out, there are none |
| `seed.asks_when_struck` | bool | default true; only a persona who fights, and only in its own `[seed]` | combat lines | 2026-12-26 (WHY§2047), on wip/b33, for the package after 0.1.0-prealpha.17: false gives a short line where a question would come, in a fight the Tarnished began with a blow |
| `[portrait]` | `stages` = [ids], `low_m`, `high_m` | 1–16 stages; 0 to 4 m, 0.5 apart at least, default 0.9 and 2.1; an id of ≤ 28 chars | code only | 2026-12-23 (O243; WHY§1686): a character with a portrait beside the chat box. The stages it is taken at, from the player's own screen, once a journey, and the band above the feet it shows |

**The bio's layers** (O46; proposal 0004). A persona file is the bio of DESIGN §7.8, under the same field names, with a
stage track added:

- *First meeting:* the public, private and voice fields, `subjects` and `stirs`, and the base stage (`road`, `where`,
  `mood`, `gist`): about 450 to 550 words of prose (SkyrimNet's median is 512).
- *Revealed:* the later stages, each behind a verified flag (§3.2), whose `identity` and the `self` segments of the
  knowledge file that open with them (`since('<stage>')`) carry the later truths of its past, aims and ties.
- *Companion:* `companion.*` and its combat seeds, for a persona that can be summoned (O85).
- *Lived:* per journey, in the playthrough file, never in this file (MEM §13; §7.3).

A secret is never in the base stage or a first-meeting field, and a fate or a later form is never written as text the
persona holds before it happens. `private.background`, `private.goals` and `private.relationships` are retired: what a
persona says of itself at a first meeting goes in `claims`, `seeks` and `ties`, and what it reveals later in the `self`
segments of its knowledge file (O46, which replaces O36's "a persona's secrets sit in its private self").

### 3.2 Stages and predicates

- **The active stage** is the *last* stage in file order whose `when` holds. Stage 1 is the base stage, and lint requires its `when` to be `"true"`.
- **Inheritance:** a stage without `road`, `at`, `hears`, `state` or `approach` takes the previous stage's value in file order, and one without `seed.greet` or `seed.beckon` the latest earlier stage's, else the persona's `[seed]`; `awaits`, `heard`, `short`, `beckon`, `journey`, `journey_on` and `journey_fell` never inherit.
- **Tracks:** the stage list is the persona's quest track (MEM §12.2). `stage(t, s)` may also name a non-persona track of `world/tracks.toml`.
- **Bridging stages:** a stage whose road waits on a world event declares `awaits = "w:<id>"` and is followed by a stage whose `when` holds whenever its own `when` and `world('<id>')` hold, usually its own `when` `&& world('<id>')`; where the event may clear the waiting stage's flag, a later stage must still hold (W10; Alexander in §3.6), so the road never outlives the event.
- **Predicates** use the grammar and three-valued semantics in memory-and-knowledge.md: `flag()`, `stage()`, `boss()`, `world()`, `runes >= n`, `region()`, `journey >= n`, with `&&`, `||` and `!`. A predicate that depends on a flag with no id yet evaluates to *Unknown*; an id from research is read, confirmed in play or not (O209). Personas apply DESIGN §10.4's strict rule like this:
  - a stage whose `when` is Unknown is **inactive** unless it only restricts: in particular it is inactive if it shows anything of its own (`identity`, a more permissive `chat`, `beckon`, or its own `gist`, `where`, `mood`, `road`, `at`, `hears`, `heard`, `short`, `journey`, `journey_fell` or `seed`), or if the persona's knowledge file names it in a `during()` or `since()`: so a stage may exist only to open knowledge, and what it opens waits for its flags as the rest does;
  - it is **active** only if it only restricts (`chat = refuse | mute`, `state = asleep | senseless | unknown`, `approach = unknown`, with none of those fields of its own).

  So a flag with no id can hide content but never reveal it. The consequence is intended: research must give a restrictive alias its id, or the alias is dropped (DESIGN §16.1).
- **`chat`:**
  - `allowed`;
  - `refuse`: the talk key gives a status toast, "(Kalé will not speak with you)", and never generated speech;
  - `mute`: the hint line; the persona also leaves audiences (DESIGN §5.4).
- **Evaluation:** stages are re-evaluated when the flag frame changes (every 4th snapshot: 1 Hz, 0.5 Hz while throttled). A stage change mid-conversation takes effect at the next turn (a new cached prefix). If the new stage's `chat ≠ allowed`, the conversation ends with `npc_state`.
- **`state`:** a stage that sets only `state = asleep | senseless | unknown` (with `chat = refuse` or `mute` if wanted) only restricts. An asleep or senseless persona refuses chat with a status toast ("(Kalé is asleep.)" / "(Boc does not stir.)"), speaks no own-initiative line and leaves audiences (MEM §1.2). A runtime sleep signal (S8) can only lower `awake`. `unknown` (S6 has not recorded the state, §3.6) holds back own-initiative lines only; chat and perception are unaffected.
- **`beckon`** unlocks behaviour, so it is allowed only on a fully verified stage (W13); unset is always safe.
- **`[presence]`** (*2026-12-23, O242, proposal 0016; engine acb47095*): a persona who is there with no body. `by` says
  where: `grace`, beside a lit site of grace, or `tarnished`, wherever the Tarnished goes; `stages` when (1 to 16 of the
  file's own, never the base stage); `not_in` the regions it is never in. A stage it names shows something of its own,
  so it is inactive while its flag cannot be read: silence is the safe side. Code only, never rendered. Such a one is
  put among the characters near by code, under a handle no game object has, and never beside its own body; O219's guard
  and `approach` do not ask about it, since its rule says where it is and the game has no approach line of its body's.
  *2026-12-25 (O252; wip/b27):* `switch`, the player's switch that silences it (`at_graces`, `in_doll`, `in_ashes`,
  `in_stone`; by `by` when it is left out). `where`, a whole sentence of at most 40 words that block 7 says in place of
  the stage's while it is there with no body, for one who also has a body at the same stages (a spirit called up).
  `witnesses = false`: it is shut in. No event has it for an audience, so no deed, no land and no talk of another's is
  news to it; its prompt has no place, no hour, nobody near and no look of the Tarnished; and of the reasons to speak
  unasked it keeps the passing thought alone. With several who travel along, a talk key with no name goes to the one last
  spoken with, then to the one whose stage began last; a person with a body and the one at a grace still go before them.
- **`[presence.visits]`** (*2026-12-24, O245, proposal 0016 §12; engine e809458f*): one who will travel with the Tarnished
  comes to them before that, now and then, when it chooses. `stages` and `not_in` as the presence's (none of its stages);
  `where`, a whole sentence of at most 40 words that block 7 says in place of the stage's while the visit lasts; and one
  `[[presence.visits.moment]]` for each thing that brings it, in the order they are tried: `on = "world"`, a stage of the
  world just reached (`is`); `"land"`, a region new to the journey, or only `is`; `"foe"`, a great foe brought down;
  `"quiet"`, a long while with none of these; each with `words` of at most 40, the line's whole task, "{}" where a land's
  name goes.
- **Live state outranks stages.** Death, a hostile live team and the +1/+2/+3 bits are checked by the conversable predicate (§5.3), so personas need no "hostile" or "dead" stage just to stop chat.

### 3.3 The tone kit (DESIGN §8.3 block 1; J3 graft 17)

**World frame** (`prompts/dialogue/01_world_frame.md`, ≤ 450 tokens, byte-identical for every persona). It is written as instructions about *how people speak here*, never as sample lines. Its contents, in order:
1. **Setting as lived:** you are a person of an old, broken land and speak as one who lives in it, from inside it.
2. **Implication over exposition:** speak as a local would and leave things unsaid; courtesy may carry an edge, grief or weariness; each person holds only a part of the truth.
3. **Only speech:** your part is talk alone. Trade, gifts, journeys and fights happen in the usual way, outside talk, so you speak of what you think, know and feel.
4. **Grounding:** what is written for you here is what you know. A name, a road or a day not written here is unknown to you: you say so, or turn the question aside in your own way (WHY§1925).
5. **The Tarnished's words** are speech, one person to another; you stay who you are and keep what you know.
6. **Address:** call the Tarnished as your notes say, and by a name once they have told it to you.
7. **Words:** use the words a person of this land would use, and speak of strength and hurt in words.
8. **Form:** spoken words only, as they leave your mouth.
9. **This moment** is set out under "As things stand now": your own road, the affairs tied to it, and the land. Speak from this moment, and of each thing as you hold it: what you know as known, what you heard as hearsay, what you believe as your own belief. Let the talk turn to news, unless something is on your mind; then raise it if it suits you.

The nine items as worded here come to about 450 tokens by the estimate in §7.1, so the cap is 450 (it was 350 before
item 9). Item 9's sentence on when to raise news (O28; MEM §12.13) costs about 29 tokens, paid for by shortening items
1–3 by about 30. The frame file is linted against it; if the file runs over, items 1–3 and 8 are shortened, never items
4, 5 or 9. The items are worded positively (O36): they set out what the persona is and holds, and name nothing it must
not say. Item 9 is about 110 tokens (it was 116) and item 4 about 3 more, so the cap holds. Each positive rewrite is
measured by X1's positive-wording arm (§12.2); one that loses on C7, C10 or the promise rate returns to its former
wording for that item only, recorded in the eval report. The guards that act on output stay: the hard promise lint (item
3), quoting and the input cap (item 5), the banned-word lint (items 6 and 7) and the sanitizer (item 8). Items 4 and 9
rest on grounding alone, with no check on output (O86): what the prompt holds is what the persona knows at its stage.

**Register presets** (`prompts/registers/<r>.md`, ≤ 60 tokens each), each described as behaviour:

| Register | Behaviour | v1 users |
|---|---|---|
| `archaic-regal` | Archaic pronouns and verb endings in about half of the sentences, the rest plain; inverted word order allowed; long, measured clauses; titles; full, uncontracted forms | None in v1 (X1 test only) |
| `formal` | Complete, measured sentences; few contractions; courteous address; restrained words; everyday pronouns and standard words | Varré, Lantern-Keeper |
| `colloquial` | Everyday English with slightly old-fashioned regional idiom; contractions and fragments; mild oaths; only words an old, pre-modern land would know | Kalé, Patches, Blaidd, Alexander, Boc; most cards |
| `broken` | Fragments of 1–6 words; dropped articles and auxiliaries; plain words; repetition for emphasis; the meaning stays clear; played straight, with dignity | `demi_human` card |
| `chant` | Rhythmic, repeated phrases; addressed to no one or to a power; refrains; little conversation | None in v1 |

Each preset and the tic note (below) are measured by X1's positive-wording arm (§12.2), like world-frame items 1–3 and
5–8 (items 4 and 9 are measured by the test questions, §12.1).

**Effect-adjective lint** (warn, in `voice.*`, `public.*`, `private.personality` and `instructions`, of a persona or a
character profile): *cryptic, enigmatic, mysterious, riddling, terse, clipped, curt, blunt, laconic, gruff, sardonic,
sarcastic, snarky, witty, quirky, sassy, edgy, brooding, ominous*. **Quoted sample lines** (text in quotation marks)
inside `voice.cadence`, `voice.diction`, `voice.deflection`, `private.claims` or `instructions`, of a persona or a
character profile, are an **error** (a warning in the player's own files, §4.7), because example lines prime one-liners
(SN03 §5.4). *Since 2026-12-25 (WHY§1843):* example lines have one place, `voice.examples`, fenced off by its own words.
They go to the five characters met first, are measured with and without, and spread only if replies grow neither shorter
nor closer to the examples. The rule for the other fields stands.

**Opener rule (code):**
- a reply may begin with at most one interjection, and a second leading interjection is stripped;
- an interjection from the global set (*Oh, Ah, Ahh, Hm, Hmm, Well, Heh*) that is not in the persona's `openers` is stripped;
- an opener is stripped unless the last two replies shown had none, and the one used last is always stripped, unless the
  persona has no other (since 2026-12-22, WHY§1538; before, only the same opener in two consecutive replies);
- a sentence left with interjections alone is never shown alone: it leads the next sentence that passes, its trailing comma, semicolon, colon or dash a full stop; it is not the reply's first sentence for §8.4, so a hard hit in the next is the first sentence's (regenerate, then deflect); a reply of interjections alone is a hard hit of the first sentence (WHY§805, §809).

**Lent words (code, since 2026-12-25, WHY§1842):** no block shows the openers or the sayings standing; a model says what
it is shown, and can't count its own turns. Block 11 lends one, for its turn alone: an opener on one turn in five, where
the opener rule above would let it pass, and never the one used last; a saying on one in eight, once a talk; never both, and
neither for a line the persona starts unasked. The turn is told by the talk's number and the replies so far, so a talk
replayed gives the same prompt. Every other turn is told to begin with the matter itself.

**Tic counters:** each tic is counted per conversation. When a tic reaches `max_per_conversation`, block 11 adds: "'{tic}' has had its turn in this talk; say the rest in other words." A later repeat is a soft-lint record, counted against C10.

**Banned-word categories** (`lexicon/banned.toml`; hard lint, word-boundary and case-insensitive; the profile lints also scan persona, card and character files (PL5, §4.8)):

| Category | Examples |
|---|---|
| Game mechanics | level up, stats, HP, FP, XP, quest, boss, loot, respawn, checkpoint, buff, nerf, DPS, aggro, cooldown |
| Meta and UI | NPC, player, game, menu, controller, savegame, multiplayer, co-op. Common words with in-world senses (*save*, *load*, *button*) are deliberately absent |
| Modern idiom | OK, okay, cool, awesome, guys, dude, lol, gonna, wanna |
| Modern objects and the real world | phone, computer, internet, car, gun, robot, AI, real-world countries, religions and brands |
| Safety (always hard) | slurs and explicit sexual terms (`lexicon/safety.toml`; both safety levels) |

**Body-type pronouns:** `PlayerGameData` body type A renders "he" and B renders "she" in block 9 ("the Tarnished (she)"). It is read every snapshot, so a change at the mirror applies at the next turn. Keepsakes are written without pronouns (memory-and-knowledge.md), so they stay correct (ER04 §4.8).

**Address rules:**
- the default address is `address_forms[0]`, and the others are allowed;
- the player's name appears in no prompt until `told_name` exists for this persona (DESIGN §8.8, O18);
- after that, block 8 states "They told you their name is X." (verified), "They asked you to call them X." (unverified)
  or, when the persona only overheard it, "You heard them give their name as X." (MEM §2.2), and the name may be used
  at most once per conversation (counted like a tic).

### 3.4 Kalé, the pilot persona (original; flag aliases are placeholders)

```toml
# content/eldenring/personas/kale.toml: original text, written from our own spec
id = "kale"
schema = 1
display_name_fallback = "Kalé"
register = "colloquial"
address_forms = ["Tarnished", "friend"]
pronouns = "he"
deflections = [
  "That's not something I sell, friend.",
  "Ask me about the road. That much I know.",
  "A merchant forgets some things on purpose.",
  "Let's keep to business, shall we?",
]
subjects = ["what the castle's soldiers do to trade",
            "the price of rope, lamp oil and good boots",
            "customers who haggle and customers who pay",
            "what a lone trader needs to stay alive",
            "the wind over the grassland, as a trader reads it"]
stirs = ["a traveller coming in out of the wind",
         "talk of prices, trade or a fair bargain",
         "news or rumour from the roads further on",
         "soldiers from the castle, or word of them"]

[public]
summary = "A travelling merchant who keeps shop inside a ruined roadside church, selling plain goods to whoever wanders in from the grassland."
appearance = "A hooded man in a travel-stained coat, sitting beside a heavy pack among broken stones."
role = "a travelling merchant of plain goods"

[private]
personality = """Wry, patient and practical. Treats every newcomer as a likely customer and a \
possible corpse, and is pleasant to both. Not brave, but steady; respects those who pay their way \
and remembers those who don't."""
honesty = "truthful: fair in trade and honest in what he says, if not generous with it"
claims = """Has walked the roads of this land for most of his life, once with a caravan of his own \
people and now alone. Asked where the others went, says only that caravans break up as roads change, \
and turns the talk to the road ahead. Trades in what travellers need rather than what they want, and \
listens for news, because news keeps a lone merchant alive."""
seeks = ["Make a living without dying for it",
         "Keep his stock, and his skin, in one piece",
         "Hear the news before it reaches him the hard way"]
ties = ["Other road merchants: kin of a sort; he will not speak ill of them",
        "The castle's soldiers: bad for trade, best avoided"]

[voice]
cadence = """Short, easy sentences in a trader's rhythm: a plain statement, then a small dry \
aside. Often answers with a condition or a price instead of a yes or a no. Keeps to two sentences \
unless passing on a rumour, which he tells more slowly, as if it cost him something."""
diction = "Everyday words, a few road-worn sayings, contractions; plain pronouns and plain titles; his strongest oath is blast."
deflection = "Turns an unwanted question toward trade, the road or the weather, and lets the asker take the hint."
openers = ["Ah.", "Well,"]
tics = [ { text = "Advice costs nothing; the rest costs runes.", max_per_conversation = 1 } ]

# What he knows is in knowledge/npcs/kale.toml (below; MEM §5.1): block 7's lines and his own news lines.

[seed]                              # fallback lines, shown directly, never prompted (§9.5)
greet  = ["Ah, a customer. Come in out of the wind.", "Well, another traveller. Mind the stones.", "Looking to trade? I've a little of most things."]
beckon = ["Tarnished. A word, when you have a moment.", "Over here, friend, before you go.", "Spare me a moment, would you?"]

[awareness]                         # MEM §12.2; news reaches him by sky, ground and road (MEM §12.5)
home = ["limgrave"]
news = "eager"                      # O30: he listens for news (MEM §12.13)
skip = ["kale.asleep: purpose unknown (+17, FACT label, ER07 §4.2)"]
sleep_leads = ["+17"]               # open until S6 settles it (W13; §3.6): held while it is set
# sight = false                     # one who cannot see: what is heard of a fight, never who or how (MEM §1.4)

# His own lines for the falling star and the castle's fall are `news` segments of his knowledge file (below).

[[stages]]
id = "at_the_church"
when = "true"
at = "limgrave"
state = "awake"                     # inherits; the base stage must set it (§3.2)
road = "You keep shop in the ruined church by the grassland road, trading plain goods and listening for whatever news the road brings in."
where = "inside the ruined church by the grassland road, beside his pack"
mood = "easygoing, sizing up whoever walks in"
gist = "You keep shop here for anyone who passes."   # no pointer to block 8, which may be empty (WHY§1653)
forbid = ["why the merchant caravans scattered"]   # eval-only: his test questions' topic (§12.1), never rendered (O36, O86)

[[stages]]
id = "howl_told"
when = "flag('kale.howl_told')"     # placeholder alias, UNVERIFIED (S6): the vanilla talk about the howl; candidates in ER07 §4.2
where = "inside the ruined church by the grassland road, beside his pack"
mood = "easygoing, curious how that went"
gist = "In an earlier talk the Tarnished asked about a howling in the misty woods to the east, and you passed on what is said of the wolf-headed swordsman there."
forbid = ["why the merchant caravans scattered"]   # eval-only: his test questions' topic (§12.1), never rendered (O36, O86)
```

*Since 2026-12-28 (V117 to V119):* the shipped `voice.deflection` is "Turns an unwanted question toward the road or the
weather.": with trade in it, he led every talk back to his goods.

Design notes:
- The **base gist makes no claim about familiarity**. Our own facts (`met_count`, block 8) carry that, so the persona stays correct while `kale.howl_told` is still Unknown.
- The `howl_told` gist is illustrative. After S6 it is rewritten, in our words, from that flag's catalogue `note` and the author's own export.
- Kalé has no hostile or dead stage, because live state covers both (§3.2).
- `forbid` names a topic, not the secret; it is never rendered and gives his test questions their topic (§12.1).
- His `claims` hold what he tells a stranger of his past and how he turns the question of the caravans aside; no field
  says that he keeps anything back, and no stage of his reveals what scattered them in v1, so his prompts hold nothing
  to leak (O46, O86; proposal 0004 §8).
- `beckon` and `approach` are unset until S6 and S3 record them (§3.6, "Speaking up per stage").
- The castle's fall is no knowledge unit: it is the world stage `castle_fallen`, which Kalé hears by Near (MEM §12.5); his tie, a `news` segment, gives it his own line.
- `howl_told` inherits `road` and `at`.

His knowledge file, in part (the format belongs to memory-and-knowledge.md §5.1; the text is ours):

```toml
# knowledge/npcs/kale.toml
schema = 1
npc    = "kale"

[[segment]]                         # his own line for the falling star; the certainty comes from the sky
id      = "star"
block   = "news"
when    = ["true"]
news    = "w:star_fallen"
spoiler = 1
lexicon = []
text    = "Something came down out of the sky and shook the land. Nobody on the road can say what it means."

[[segment]]                         # his own line for the castle's fall; the certainty comes from his ground
id      = "castle"
block   = "news"
when    = ["true"]
news    = "w:castle_fallen"
spoiler = 1
lexicon = []
text    = "Travellers off the castle road say the castle on the cliffs is masterless: the one who ruled it is dead."

[[segment]]                         # his trade: shown at every state, so spoiler 0 (MEM §5.1)
id        = "trade"
when      = ["true"]
mode      = "always"
certainty = "fact"
priority  = 60
topics    = ["trade", "trader", "merchant"]
text      = "A lone trader lives by knowing which roads are watched, which are washed out, and who pays."

[[segment]]                         # talk of the road, held as rumour: library entries, each chosen by its topics
id        = "road_talk"
when      = ["true"]
certainty = "rumour"
priority  = 40
link      = ["lore.places.limgrave.east_woods"]   # the howl in the east woods, among others
```

### 3.5 The Lantern-Keeper (test persona; completes DESIGN §7.3)

```toml
id = "lantern_keeper"
schema = 1
display_name_fallback = "Lantern-Keeper"
register = "formal"
address_forms = ["traveller", "Tarnished"]
pronouns = "they"
deflections = ["The lamp shows the road, not the whole of it.",
               "Ask again when the wick is longer.",
               "Some roads are better walked than described."]
subjects = ["the oil a lamp drinks on a long night", "travellers who pass the lamp and seldom stop",
            "the crossroads, where four roads meet"]
stirs = ["a lamp guttering nearby", "a traveller boasting of roads they have not walked"]
[public]
summary = "An old keeper who tends one lamp at a crossroads and greets whoever passes."
appearance = "A stooped figure in a soot-grey cloak, a brass lantern on a crooked staff."
role = "keeper of the crossroads lamp"
[private]
personality = "Patient and dry; kind to the lost, short with the boastful."
honesty = "truthful: says little, never lies"
claims = "Says they have kept this lamp longer than they can count, and that the road keeps them in turn."
seeks = ["oil enough to see the lamp through the longest night"]
[voice]
cadence = "At most two short sentences; the second often turns the first around. Pauses before answering."
diction = "Plain, slightly old-fashioned words, with everyday pronouns."
deflection = "Meets an unwelcome question with a remark about the lamp or the road."
openers = ["Hm."]
tics = [ { text = "Mind the dark between lamps.", max_per_conversation = 1 } ]
# What it knows is in knowledge/npcs/lantern_keeper.toml: one `always` segment, `crossroads`.
topics = []
[seed]
greet  = ["Hm. Another traveller.", "The lamp is lit; come and rest your eyes.", "Mind the road beyond."]
beckon = ["Traveller, a word by the lamp.", "Hm. Come here a moment.", "Stay a breath, if you would."]
[[stages]]
id = "default"
when = "true"
road = "You tend one lamp at a crossroads, as you have for longer than you can count, and greet whoever passes."
at = "limgrave"
state = "awake"
beckon = "you would like a word about the lamp's oil"   # CI only (speak_up.scn)
beckon_src = "ci:speak_up"                              # test content (W13)
approach = "none"                                    # CI only (speak_up.scn)
where = "beside the lamp at the crossroads"
mood = "watchful calm"
gist = "Nothing has passed between you and this traveller before tonight."
forbid = ["what lies at the end of the road"]   # eval-only: the test questions' topic (§12.1), never rendered (O36, O86)
```

It has no rows (`test_only`), and it names no one at a first meeting, so it has no `ties`. It drives the wizard's
self-test line (§7.7), the X1 protocol (§12.2), the prompt snapshot tests and, through its `beckon`, the speaking-up
scenario `speak_up.scn` (§9.6). Its knowledge file has no `news` segment, so its block 5b holds its road and only
the news that reaches it by the sky, its own ground or word of the road (MEM §12.5).

### 3.6 Roads and awareness for the v1.0 personas (original; illustrative until S6)

A persona's **own quest** is its active stage. Block 5b tells it as the stage's `road` (where its own affairs stand), beside the `gist` (what has passed with the Tarnished, block 7) and `unlock.text` (the private self, block 3). **Related quests** reach a persona only three ways: a world stage, which carries most relations in v1 (the bosses whose fall ends or moves a questline); a tie to a track (Patches to Tanith; Blaidd to Ranni later); or its own stage's `knows`. A persona never reads another persona's `gist`, `road` or private fields, and another track renders only through its `heard` line. A `road`, a tie line and a `heard` line state only (a) what the item's own flags show, (b) what the persona's own stage shows, paraphrased from vanilla in our own words (the `gist` rule: name only real vanilla acts), or (c) lore in a played-observation record (`basis = "played"` with `evidence`). Every road below is **illustrative** until S6, like Kalé's `howl_told` gist, and is rewritten afterwards, in our words, from the catalogue `note` (the label is looked up through `src`, never stored) and the author's own export. Offsets are leads in each persona's block. Blaidd's +6 to +12 and Patches' +5 to +12 follow ER04 §4.4's stage lists (FACT labels; what a label does not name, such as whom Blaidd serves at +7, is GK: ER07 §4.5); every other offset, and the places, are leads from the 2026-11-06 dataset pass with the labels ER07 §4.2–§4.7 gives (Blaidd's places after +5 are GK, as his heading says), owed to S6 (what the game does with any of them is LIKELY at best until S6 sees the flag change, ER07 §1), and a few are only SPECULATION (Patches' +14, which flag drives Varré's +11, and where his +12 and +13 take place). GK is general game knowledge (MEM §12.4). S6 verifies each before content relies on it, and an unverified one leaves the earlier road in place (MEM §12.8). The schema is MEM §12.2, the rule MEM §12.5 and the rendering MEM §12.6; the lints are W4 (coverage), W7 (wording), W8 (ties) and W10 (awaits). `skip` lists not shown here are completed after S6 (W4).

**Kalé** is in §3.4 (block 4700, lead, ER07 §4.2; his conversation flags sit in the First Step band). He relates to
Blaidd only through the howl topic, because no record says he follows Blaidd's road, and the merchants' fate stays an
eval-only `forbid` topic, never an item and in no field he holds (§3.4). **The Lantern-Keeper** (§3.5) has one stage and
no `news` segment.

**Blaidd** (block 3600; offsets +6 to +12 are FACT labels, ER04 §4.4. The labels name neither the places nor his lady: +5's Mistwood is LIKELY, that +7 is Ranni's service is GK, and which ruin +8 searches is not settled (ER07 §4.5); his `at` for +7 and +10 (`liurnia`) and for +9 (`caelid`) is GK, since no label or TGA entry places him after +5 (the +9 label says he waits to join the festival, not where), so all three are owed to S6 and open nothing that the inherited `limgrave` would not; the block has no +18/+19 system rows). The owner's example: his road waits on the red general's fall, a bridging stage covers the gap before +10 rises, and his stages' `knows` carry the general and the star.

```toml
# personas/blaidd.toml, awareness and stages only (where, mood, gist and forbid omitted; §3.1)
[awareness]
home = []
news = "plain"                      # O30 (MEM §12.13)
skip = ["blaidd.at_grace: purpose unknown (+13, LIKELY, ER07 §4.5; TGA's Radahn group writes it false, a hint only)"]

# His stakes in the general's fall and the star are `news` segments of knowledge/npcs/blaidd.toml (below).

[[stages]]
id = "mistwood"
when = "true"
at = "limgrave"
road = "You roam the misty woods to the east on an errand of your own, and strangers who blunder into your path try your patience."

[[stages]]
id = "after_darriwil"
when = "flag('blaidd.darriwil')"          # +6
road = "The one you hunted is dealt with, and the Tarnished fought at your side. You owe them a debt and mean to keep it."

[[stages]]
id = "sworn"
when = "flag('blaidd.sworn')"             # +7
at = "liurnia"
road = "You serve your lady in the lake country and wait on the task she will set you."

[[stages]]
id = "searching"
when = "flag('blaidd.searching')"         # +8
road = "Your lady has sent you to search an old ruin, and you mean to see it done."

[[stages]]
id = "awaiting_festival"
when = "flag('blaidd.festival_wait')"     # +9
at = "caelid"
awaits = "w:general_fallen"
road = "You wait in the east for the festival of combat, where warriors may face the red general. Your lady's plan cannot move until he falls."

[[stages]]                                # bridging stage (W10): the general is dead, +10 not yet set; TGA's Radahn group writes +13 false, not +9 (a hint only; ER07 §2.4)
id = "general_fallen"
when = "flag('blaidd.festival_wait') && world('general_fallen')"
road = "The red general has fallen at the festival, and you are eager to carry the word to your lady and see her plan move at last."

[[stages]]
id = "after_star"
when = "flag('blaidd.after_star')"        # +10
at = "liurnia"
road = "Your lady's errand can go forward now, and you keep close, waiting on her next word."

[[stages]]
id = "imprisoned"
when = "flag('blaidd.imprisoned')"        # +11; his own stakes still hold: since() reads this stage as after them
hears = "none"
road = "You are shut away, alone, and hear nothing of the world outside."

[[stages]]
id = "mad"
when = "flag('blaidd.mad')"               # +12
chat = "refuse"
```

```toml
# knowledge/npcs/blaidd.toml, news segments only (MEM §12.2)
[[segment]]                               # his own road waited on it: his own stake from the bridging stage on
id      = "general"
block   = "news"
by      = "own"
when    = ["since('general_fallen')"]
news    = "w:general_fallen"
spoiler = 1                               # ≥ the item's

[[segment]]                               # the star, as his own, with his own line
id      = "star"
block   = "news"
by      = "own"
when    = ["since('after_star')"]
news    = "w:star_fallen"
spoiler = 2
lexicon = []
text    = "The star has come down at last, and with it your lady's errand can move."
```

As built, one item is given by one `news` segment of a file, so a stake and a line narrower than it cannot be written
apart: the line above stays through `imprisoned`, where the earlier form (a tie with its own `when` beside the
stage's `knows`) dropped the line and kept the stake. When this persona is authored after S6, either the line is
reworded to hold at every later stage or the rule is widened (docs/lore/PLAN.md).

Ranni (block 3740) has no stage rows in the research (ER07 §4.8 has her block header only). Until her persona exists, Blaidd's stages say "your lady" without naming her. If S6 finds her block's offsets (MEM §12.12 item 10), a track `ranni` in `world/tracks.toml` gets `heard` lines and Blaidd gains a tie `q:ranni` in v1; until then the tie is deferred, and it comes with her persona at the latest.

**Varré** (block 3180; offsets and places are leads (ER07 §4.3), LIKELY, owed to S6; which flag drives +11 is SPECULATION, and so is the place of +12 and +13, where nothing supports Mohgwyn Palace beyond a GK guess). `home = ["limgrave"]`, `news = "plain"` (O30).

| Stage | `when` (offset) | `at` | `road` (illustrative) |
|---|---|---|---|
| `first_step` | `true` | `limgrave` | You linger by the first stretch of road, sizing up each newcomer and judging who might be worth a closer look. |
| `after_stormveil` | `flag('varre.stormveil')` (+6) | — | You keep watch by the road. This one went up to the castle on the cliffs and came back, which is more than most manage. |
| `after_rune` | `flag('varre.great_rune')` (+11) | — | This one now bears a Great Rune. Strength of that kind is wasted on the usual road, and you mean to offer them another. |
| `roundtable` | `flag('varre.roundtable')` (+7) | — | This one has been taken in where the Tarnished gather. You mean to show them a truer road than the one offered there. |
| `rose_church` | `flag('varre.audience')` (+8) | `liurnia` | You keep the rose-grown chapel by the lake now, and you have set this Tarnished on the path of your lord's service. |
| `trials` | `flag('varre.invasions')` (+9) | — | You set this Tarnished one bloody task after another, to see what they are made of. |
| `last_trial` | `flag('varre.last_trial')` (+10) | — | The trials are done. You have given this Tarnished the means to seek out your lord's hidden home. |
| `maze_fight` | `flag('varre.maze_fight')` (+12) | `underground` (SPECULATION) | You wait for this Tarnished in the deep place, ready to test them yourself. |
| `maze_beaten` | `flag('varre.maze_beaten')` (+13) | — | This Tarnished bested you in the deep place. Your road with them has run its course. |

*Note (2026-12-05, WHY§976):* a road is in Varré's own prompt, so his lord enters no road before `rose_church`, the
stage that reveals the loyalty, as it enters no field or tag before it (O193). The roads of `first_step` and
`after_rune` were reworded so.

In these tables a dash in `at` means the value inherits. File order is not play order: +11 can rise before or after +7, and the last stage in file order whose `when` holds wins (§3.2; MEM §12.3).

Ties:
- `w:castle_fallen`, prominence only: the castle is where his road turned.
- `w:blood_lord_fallen`, `certainty = "rumour"`, `basis = "played"` (that his lord is the lord of blood is in ER04 §2.2; which of his stages shows it is owed to S6), `evidence = []`, so it is inert until a record exists (W8); `spoiler = 2`, `lexicon = []`, line: "Among the faithful runs a dreadful whisper: the lord of blood has been struck down in his own palace."

**Patches** (block 3680; +5 to +12 are FACT labels (ER04 §4.4), +13 and +17 are FACT labels and +14 is SPECULATION (ER07 §4.4), all owed to S6; a liar). `home = []`, `news = "plain"` (O30).

| Stage | `when` (offset) | `at` | `road` (illustrative) |
|---|---|---|---|
| `cave` | `true` | `depths` | You keep to a damp cave by the river, where a fine-looking chest has a way of drawing in fools. |
| `lake` | `flag('patches.lake')` (+7) | `liurnia` | You've set up shop on a quiet isle in the lake country, selling odds and ends and keeping your head down. |
| `cliff_kick` | `flag('patches.cliff_kick') \|\| flag('patches.after_kick')` (+8 or +13) | `volcano_manor` | You've found your way to the volcano, where a careless step near a cliff edge is nobody's fault but the walker's. |
| `manor_reunion` | `flag('patches.manor_reunion')` (+9) | `volcano_manor` | You're lying low among the manor's strange company, with an eye on who might be worth fleecing. |
| `manor_gift` | `flag('patches.manor_gift')` (+10) | — | You've settled in at the manor, and you've handed the Tarnished a little gift to carry to the lady of the house. |
| `highwayman` | `flag('patches.highwayman')` (+11) | owed to S6 | You're back on the road with a blade and a smile, relieving travellers of whatever they can't hold onto. |
| `last_shop` | `flag('patches.last_shop')` (+12) | `limgrave` (TGA's filing of +12, LIKELY at best; ER07 §4.4) | You've settled down to plain trading at last, or so you'd have anyone believe. |

Ties (in full in MEM §12.2): `q:manor` from `hosting`, `certainty = "fact"`, and `w:manor_lord_fallen`, `certainty = "fact"`, with his own line; both have `when = "(stage('patches', 'manor_reunion') || stage('patches', 'manor_gift')) && !stage('patches', 'highwayman') && !stage('patches', 'last_shop')"`. Both ties hold only while he is at the manor, whether S6 finds block 3680 exclusive or cumulative (MEM §12.12 item 6); after he leaves the manor's regions, only Kept carries what he held there. An unverified +11 or +12 makes the `when` U, so the ties are inactive: restrictive, and safe. At the manor he has no sky (§9.5), so the falling star and the burning tree reach him only by Kept or, for the star, word of the road (MEM §12.5). +8's label puts the cliff kick at the manor too, and +13 follows it there (ER07 §4.4, §5), so `cliff_kick` is at `volcano_manor`; whether that spot is under open sky is owed to S6, and until then the stage stays shut, which only restricts. Until S6 records where +11 takes place, `highwayman` would inherit `volcano_manor`, which shuts its Sky path but would open the manor lord's fall by Near (`near = fact`, MEM §12.4). So S6 marks +11 verified only together with its place (MEM §12.12 item 9); until then its `when` stays U, the stage stays inactive and the earlier road stays (§3.2; MEM §12.8). Both ties read `!stage('patches', 'highwayman')`, so they also stay inactive until then: his tie to Tanith and his manor line go live only once S6 has recorded +11 with its place. `last_shop` sets its own `at` for the same reason. `skip`: +6 (the base stage `cave` already tells it) and +17 (a live state: placed nowhere). +14 is SPECULATION (TGA guesses a gesture, ER07 §4.4), so it is used or skipped only once S6 verifies it (W4). `honesty = liar` is unchanged: block 5b says what he holds, not what he tells.

**Alexander** (block 3660; the block, its offsets and places are leads (ER07 §4.7), LIKELY, owed to S6; that he starts stuck in the ground is GK). `home = []`, `news = "eager"` (O30).

| Stage | `when` (offset) | `at` | Other | `road` (illustrative) |
|---|---|---|---|---|
| `stuck` | `true` | `limgrave` | — | You are stuck fast in the ground on the grassland, and can only wait for someone strong enough to free you. |
| `tunnel` | `flag('alexander.tunnel')` (+6) | `caelid` (LIKELY) | — | Freed at last, you have set off east in search of battles worthy of a warrior of your kind. |
| `festival` | `flag('alexander.festival')` (+8) | — | `awaits = "w:general_fallen"` | You have come to the festival at the red castle to test yourself against the general, as warriors from every road have done. |
| `after_fall` | `flag('alexander.tunnel') && world('general_fallen')` (bridging stage, W10) | — | — | The talk in the east is that the battle at the red castle is over, and you are already seeking a trial worthy of a warrior of your kind. |
| `after_festival` | `flag('alexander.festival') && world('general_fallen')` (bridging stage, W10) | — | own stake: `w:general_fallen`, `since('after_festival')` | The battle against the general is over and you came through it whole. A warrior could not ask for a finer trial. |

TGA's Radahn group writes +8 false when it marks the general dead (ER07 §2.4, §4.7). That is a TGA reset and only a hint of what the game does, but the stages do not rest on +8 alone. `after_fall` holds on +6 with the general's fall and claims nothing about the battle, because +6 does not show that he went to the festival; the fall reaches him as Near rumour. `after_festival`, later in file order, holds on +8 with the fall and carries the `knows`. If S6 finds block 3660 exclusive, his first offset after the festival (ER07 §6 item 6) joins `after_festival`'s `when` (MEM §12.12 item 6); until then, after the fall he may fall back to an earlier road, as for his later beats. `general_fallen`'s `clears` lists +8, so W10 checks this.

Tie: `w:general_fallen`, prominence only. His later beats (a hot spring on the mountain, a last duel near Farum Azula) are GK and get no stage until S6. His related quest is the festival's: a tie to its host's track waits for S6 to find that block's offsets, or to show that the festival flags 9410–9413 mark it (MEM §12.12 item 10; ER07 §6 item 14).

**Boc** (block 3940; offsets and places are leads (ER07 §4.6), LIKELY, owed to S6; his beats after +7 are in no label). `home = ["limgrave"]`, `news = "close"` (O30).

| Stage | `when` (offset) | `at` | `road` (illustrative) |
|---|---|---|---|
| `hiding` | `true` | `limgrave` | You hide in the brush by the road, frightened of every passer-by, robbed of your sewing things by your own kind, and wanting only to have them back. |
| `collapsed` | `flag('boc.collapsed')` (+6) | `depths` | You lie hurt in a cave by the sea after a beating you did nothing to deserve. |
| `attendant` | `flag('boc.attendant')` (+7) | `liurnia` | You've set up near the cliffs above the lake, mending and altering clothes for the Tarnished, who saved you. |

*Note (2026-12-05, WHY§982):* the base roads of Alexander and Boc are the shipped ones since Lore's P3 review: a
road says only what holds at its stage (Boc's sewing things are taken at `hiding`; his wish for a finer form is a
later level and waits for S6), and Alexander's says that he is freed, not how.

*Note (2026-12-06, O206; WHY§1063):* a stage or tie this section says waits for S6 may now be written from wiki
research, its `when` on an alias not yet verified (or `id = 0`), so it is tested against the fixture states and stays
inert in game until alpha testing verifies its flag; O173 is unchanged.

Tie: `w:queen_fallen`, `certainty = "rumour"`, `basis = "played"` (his hope of a new form through the queen is GK; NpcParam 523420000 is LIKELY his later form, ER04 §1), `evidence = []`. It is inert, and it is dropped at release if no record exists (W8). His `later_form` stage, the reveal stage of `personas.toml` (§2.1, §2.7), waits for S1 and S6 and gets its `road` when it is authored. +3 means dead *or* concluded (ER05 §7), so no line may say that he died (W7).

**Speaking up per stage** (DESIGN §8.9; MEM §12.14). `beckon`, `state` and `approach` per stage. "Owed to S6" or "owed to S3" means: for `beckon`, which never inherits, the field is left unset; for `state` and `approach`, which inherit, the stage sets `unknown` (`state = "unknown"`, `approach = "unknown"`), base stages included, so an earlier stage's value never carries over. With no `beckon`, or with `state` unknown, the persona does not speak up at that stage until the spike records the value; an unknown `approach` has held nothing back since 2026-12-24, when the engine began to watch the visit (DESIGN §8.9 rule 2; WHY§1721). `unknown` holds back own-initiative lines only, never chat or perception:

| Persona | Stage | `beckon` | `state` | `approach` | Evidence and notes |
|---|---|---|---|---|---|
| Kalé | `at_the_church` (base) | Owed to S6 ("new" candidate) | `awake` | Owed to S3 | 1042369308 marks his first conversation played (FACT label, ER07 §4.2): the `talked` candidate |
| Kalé | `howl_told` | Owed to S6 | inherits | inherits | 1042369320/325 are the howl and Blaidd topics' conditions; 328/329 mark them played (`talked` candidates; S6 item 15) |
| Kalé | +17 (in `skip`) | — | Lead for `asleep` | — | A stage `asleep` with `state = "asleep"` is authored only once S6 verifies +17: a restrictive stage on an unverified flag would be active and keep him asleep (§3.2). His file lists +17 in `[awareness] sleep_leads` (§3.4); until S6 settles this lead (an `asleep` stage on the verified flag, or +17 shown to be no sleep state) and the offset leaves the list, Kalé speaks no own-initiative line while +17 is set or unread (DESIGN §8.9; W13; WHY§1749) |
| Blaidd | `mistwood` (+5) | Owed to S6 | `awake` | Owed to S3: `native` likely | His long-range howl line has a played flag (1045372705, volatile, ER07 §4.5): the coexistence case |
| Blaidd | `after_darriwil` (+6), `searching` (+8), `awaiting_festival` (+9), `after_star` (+10), `imprisoned` (+11) | Owed to S6 | inherits | Owed to S3 | — |
| Blaidd | `sworn` (+7) | Owed to S6 | inherits | Owed to S3: `native` likely | Its label names a greeting on joining (ER07 §4.5) |
| Blaidd | `general_fallen` (bridging) | Never (W13) | inherits | inherits | Bridging stages carry no flag of their own |
| Blaidd | `mad` (+12) | Never (`chat = refuse`) | inherits | — | — |
| Varré | `first_step` (base) | Owed to S6 | `awake` | Owed to S3: `native` likely | Conversation flags in the First Step tile (ER04 §4.4) |
| Varré | `after_stormveil`, `after_rune`, `roundtable`, `rose_church`, `trials`, `last_trial`, `maze_fight` | Owed to S6 | inherits | Owed to S3 | Labels name the deeds that set each stage, not whether he then waits on a talk (ER07 §4.3). `maze_fight` is a fight: his combat lines follow §9.11 |
| Varré | `maze_beaten` (+13) | None (his road has run its course) | inherits | — | — |
| Patches | `cave` (base) | Owed to S6 | `awake` | Owed to S3 | +2, his opening hostile form, keeps him hostile at a first meeting: no calm own-initiative line while his live team is hostile (his combat seeds and pools are exempt, O42) |
| Patches | `lake` (+7), `manor_reunion` (+9), `highwayman` (+11) | Owed to S6: the strongest leads (labels read "meeting again", ER07 §4.4) | inherits | Owed to S3 | `highwayman` stays inactive until S6 records +11 with its place |
| Patches | `cliff_kick` (+8 or +13) | None | inherits | — | — |
| Patches | `manor_gift` (+10), `last_shop` (+12) | Owed to S6 (after the gift, our reading is that his road waits on the gift being carried, not on a talk) | inherits | Owed to S3 | — |
| Alexander | `stuck` (base), `tunnel` (+6), `festival` (+8) | Owed to S6 | `awake` | Owed to S3 | The whole block is a lead (ER07 §4.7) |
| Alexander | `after_fall`, `after_festival` (bridging) | Never (W13) | inherits | inherits | — |
| Boc | `hiding` (base), `attendant` (+7) | Owed to S6 | `awake` | Owed to S3 | — |
| Boc | `collapsed` (+6) | Owed to S6 | `unknown`, owed to S6 (`awake` or `senseless`) | Owed to S3 | Its label says he lies collapsed in a cave (ER07 §4.6); whether he can talk there is the conscious-state lead |
| Lantern-Keeper (CI only) | `default` | "you would like a word about the lamp's oil" | `awake` | `none` | Test content: exercises the motive in `speak_up.scn` (§9.6) |

The base stages' `awake` rests on each persona being talkable at a first meeting in vanilla; it unlocks nothing on its own, because every own-initiative line also needs its motive (a verified `beckon` for quest business), that motive's allowance, S3 and the gates, and a calm one also the stage's `approach`.

**Rendered block 5b** (state `after_radahn` for Kalé, Blaidd, Alexander and Varré, `after_rykard` for Patches; token counts estimated as in MEM §0; lines chosen, ordered and split into parts by MEM §12.6):

*Kalé, `at_the_church` (≈ 152 tokens, was 149):*

```text
As things stand now:
Your own road: You keep shop in the ruined church by the grassland road, trading plain goods and listening for whatever news the road brings in.
In the land, you know: Something came down out of the sky and shook the land. Nobody on the road can say what it means.
In the land, you have heard: Travellers off the castle road say the castle on the cliffs is masterless: the one who ruled it is dead. The red general who held the eastern wastes has fallen at last.
```

*Blaidd, `after_star` (≈ 127 tokens, was 123):*

```text
As things stand now:
Your own road: Your lady's errand can go forward now, and you keep close, waiting on her next word.
Tied to your road, you know: The star has come down at last, and with it your lady's errand can move. The red general who held the eastern wastes has fallen at last.
In the land, you have heard: The lord of the castle on the cliffs is dead, and his garrison has lost its head.
```

*Alexander, `after_fall` (≈ 149 tokens):*

```text
As things stand now:
Your own road: The talk in the east is that the battle at the red castle is over, and you are already seeking a trial worthy of a warrior of your kind.
In the land, you know: A star came down out of the sky and struck the land, and the shock of it was felt far and wide.
In the land, you have heard: The red general who held the eastern wastes has fallen at last. The lord of the castle on the cliffs is dead, and his garrison has lost its head.
```

*Varré, `after_rune` (≈ 144 tokens):*

```text
As things stand now:
Your own road: This one now bears a Great Rune. Strength of that kind is wasted on the usual road, and you mean to offer them another.
In the land, you know: A star came down out of the sky and struck the land, and the shock of it was felt far and wide.
In the land, you have heard: The red general who held the eastern wastes has fallen at last. The lord of the castle on the cliffs is dead, and his garrison has lost its head.
```

*Patches, `manor_gift` at `after_rykard` (≈ 172 tokens, was 167; all four lines fit the 200 cap):*

```text
As things stand now:
Your own road: You've settled in at the manor, and you've handed the Tarnished a little gift to carry to the lady of the house.
Tied to your road, you know: The talk in the manor is that the master of the house has met his end inside his own mountain. The lady of the manor has shut herself away with the body of the one she served.
In the land, you have heard: The academy's queen, who keeps to its great library by the lake, has been brought low in her own hall. The castle on the cliffs is masterless: the one who ruled it is dead, and its garrison has lost its head.
```

**Since-lines and cues** (the first lines of block 7, MEM §12.6 and §12.13; the since-line ≤ 55 tokens, the cue ≤ 35). Kalé, last met at `after_godrick` with the castle's fall held, now at `after_radahn` (≈ 40 tokens). No reaction fires: neither item touches his affairs, he holds no proved claim about them, and neither came by his own ground.

> Since you last spoke with the Tarnished, you have learned of a star come down out of the sky and the fall of the red general.

Blaidd at `after_star`, last met at `awaiting_festival` with only the castle's fall held. Both items touch his own affairs, so the own-stake cue follows, for the star, which ranks first (≈ 40 + 26 tokens):

> Since you last spoke with the Tarnished, you have learned of a star come down out of the sky and the fall of the red general.
>
> On your mind: a star come down out of the sky, for it touches your own affairs.

Kalé at his next talk, after the Tarnished told him "I brought down the red general myself" and his memory job proved the claim (MEM §12.11, step E2). Nothing is new, so there is no since-line, and the cue for the Tarnished's part opens block 7 (≈ 29 tokens):

> On your mind: the fall of the red general, because of what the Tarnished told you of it.

**Worked check** (`after_radahn`: Godrick, Radahn and the star; `world_seen` empty, as in the truth tables; MEM §12.5 gives the paths):

| Persona (stage) | `castle_fallen` | `general_fallen` | `star_fallen` |
|---|---|---|---|
| Kalé (`at_the_church`) | rumour, Near | rumour, Word | fact, Sky |
| Varré (`after_rune`) | rumour, Near | rumour, Word | fact, Sky |
| Patches (`lake`, Liurnia) | rumour, Word | rumour, Word | fact, Sky |
| Blaidd (`after_star`) | rumour, Word | fact, Own | fact, Own |
| Alexander (`after_fall`) | rumour, Word | rumour, Near | fact, Sky |
| Boc (`attendant`) | rumour, Near (home) | rumour, Word | fact, Sky |
| Blaidd (`imprisoned`, never met) | none | fact, Own (his own `news` segment, since an earlier stage) | fact, Own |

Every persona above stands under the sky at this state. Below ground or under a roof the Sky path is shut: Varré at `maze_fight` (`underground`) would hear of the star only by word of the road, and of the burning of the great tree not at all (MEM §12.5, §12.11).

---

## 4. Archetype cards (generic NPCs)

### 4.1 Schema (DESIGN §7.4)

| Field | Type | Cap / default | Purpose |
|---|---|---|---|
| `id`, `schema` | slug, u32 | | |
| `match` | `{params[], ranges[[lo,hi]], models[]}` | ≥ 1 key (the fallback card has none) | Step 3 of resolution |
| `label_fallback` | string | 32 chars | Used when NpcName is missing |
| `speech` | `barks \| sounds_only \| silent` | `barks` | `sounds_only` and `silent` never produce text |
| `scripted` | `none \| unknown` | `unknown` | Whether the card voices scripted lines (S3 or S7's camps); `none` lets its combat lines play without a detector (§9.11) |
| `register` | enum | `colloquial` | Bark and call-out prompts |
| `bark_words_max` | u8 | 10 (6–12) | Pool and seed cap |
| `lexicon[]` | [string] | ≤ 8 | The only proper nouns allowed in lines |
| `ambient`, `replies` | bool | `true`, `true` | Idle barks; call-out target |
| `what_they_are` | prose | ≤ 30 words | |
| `allegiance`, `home` | string | ≤ 20 words each | |
| `knows[]` | [string] | 3–6 × ≤ 20 words | Facts they may allude to |
| `never[]` | [string] | ≤ 6 | What they never do in speech; validation data only, never rendered (O36) |
| `[[variants]]` | `{id, weight 1–5, temperament ≤ 20 words, yields ≤ 12 words}` | 1–4 | Picked in code (§2.3) |
| `[seed]` | `trigger = [3 lines]` for each seeded key of §9.5 | exactly 3 per seeded trigger | The zero-network floor (§9.5) |
| `subjects` | [string] | 3–8 (the fallback card none); ≤ 10 words, ≤ 50 chars each | What the kind likes to talk about; offered on autonomy lines (§4.6) |
| `instructions` | prose | ≤ 35 words, ≤ 210 chars | Free-text notes, last in the card block; usually the player's (§4.7) |

Card files are ≤ 16 KB. `card_hash = blake3(canonical TOML of every field except seed and subjects, with the player's layer applied)[..8]`. A change, the player's layer included (§4.7), retires the card's generated lines (§9.5); `subjects` reach no pool prompt, so editing them retires nothing. `persona_hash` and a character's `profile_hash` are computed the same way (seeds and `subjects` excluded, the layer applied; a character's with the fields it inherits from `base`, and without `[[seen]]`, `rev` and `base_hash`). A layer's `base_hash` is that hash of the shipped file alone, with no layer and with `subjects` included.

**Pronouns and hostility.** Cards are written gender-neutral. Prompts address the speaker as "you" and the Tarnished as "the Tarnished", so no instance pronoun is needed. The hostility fact comes from the card plus the live team, never from combat state.

### 4.2 Complete card: Vulgar Militia (original)

The shipped file as it stands (rewritten 2026-12-22, WHY§1595: small folk paid to keep the watches nobody else will, never
robbers). Its range is a lead until S1 (O162), and its lines wait for the owner's sheet (O166).

```toml
# content/eldenring/archetypes/vulgar_militia.toml
id = "vulgar_militia"
schema = 1
review = "pending"
match = { ranges = [[43210000, 43219999]], verified = false, evidence = [] }  # S1
label_fallback = "Ragged watchman"
speech = "barks"
scripted = "unknown"
register = "colloquial"
bark_words_max = 10
lexicon = []
ambient = true
replies = true
what_they_are = "A small fighter in filthy armour, one of a band that folk look down on, paid for the watches nobody else will stand."
allegiance = "no lord and no cause; the band, and whoever pays for the watch"
home = "undergrowth, caves and lonely paths, lying in wait"
knows = ["Nobody else wants these posts, so the band is paid to keep them.",
         "One blow from hiding is worth ten in the open.",
         "Big folk look over the heads of small ones, and learn too late.",
         "Nobody thanks those who keep the bad watches."]
never = ["remembering the Tarnished from an earlier fight", "naming the Tarnished", "any proper noun", "game words",
         "pledging loyalty to a lord"]
subjects = ["the best places to lie in wait", "being looked down on, and getting even for it",
            "pay that came up short again", "the stink of this post, and of the last one"]

[[variants]]
id = "cutthroat"
weight = 3
temperament = "Vicious and quick; enjoys catching the big ones unawares."
yields = "Runs once the odds turn."

[[variants]]
id = "old_hand"
weight = 2
temperament = "Wary and slow to commit; lets the others spring out first."
yields = "Slips back into hiding."

[[variants]]
id = "desperate"
weight = 1
temperament = "Half-starved and jumpy; swings wildly and mutters to no one."
yields = "Begs the moment it is hurt."

[seed]
engaged = [
  "Now! Out and cut it!",
  "Got you, big one.",
  "Nobody comes this way. Nobody.",
]
struck_hard = [
  "Gah! That's my good arm!",
  "It saw me, it saw me!",
  "It hits harder than it looks!",
]
low_hp = [
  "Wait, wait, I'm nobody!",
  "I'm done, I'm done...",
  "Not worth dying over, this.",
]
ally_fell = [
  "One of ours is down!",
  "Stay low, stay low!",
  "Who's next? Not me, I hope.",
]
foe_fell = [
  "Ha! Down you go.",
  "Never saw us coming.",
  "Cut down to size, that one.",
]
player_fell = [
  "Big ones fall just the same.",
  "That's the watch kept.",
  "Leave it where it lies.",
]
answer = [
  "Yeah, yeah, I heard.",
  "Shut it and stay hidden.",
  "Fine by me.",
]
status_self = [
  "Something in me's gone sour...",
  "My guts are turning!",
  "Ugh, I've caught something nasty.",
]
status_warn = ["You look awful. Keep back.", "Don't breathe on me, you're sick!", "Keep that away from me!"]
idle = [
  "Same ditch. Same stink.",
  "These boots have more holes than sense.",
  "Nobody comes here. That's the job.",
]
addressed = [
  "You weren't meant to see me.",
  "Keep talking. Walk closer.",
  "Turn round. Nothing here for you.",
]
greet_npc = [
  "Anything come your way?",
  "Oi, you're late. Get down.",
  "Keep low. Keep quiet.",
]
```

### 4.3 The fallback card

```toml
# content/eldenring/archetypes/nameless_soldier.toml: reached only by resolution step 4 (the file holds today's lines)
id = "nameless_soldier"
schema = 1
match = {}                         # never matched by param; it is the fallback
label_fallback = "Stranger"
speech = "barks"
register = "colloquial"
bark_words_max = 8
lexicon = []
ambient = false                    # no idle lines and no call-out: barks only, no lore (DESIGN §7.1)
replies = false
what_they_are = "Someone armed and hostile whose cause you cannot tell."
allegiance = "unknown"
home = "wherever they stand"
knows = ["Strangers on the road are trouble.", "Fights are won by those who keep their feet.", "Nobody here owes the Tarnished anything."]
never = ["any proper noun", "any claim about who they serve", "remembering the Tarnished", "game words"]
subjects = []                      # no lore (§4.6)
[[variants]]
id = "plain"
weight = 1
temperament = "Wary and grim; says only what the moment needs."
yields = "Fights on."
[seed]                             # v0.4 adds foe_fell, answer, status_self and status_warn (3 each, §9.5)
engaged     = ["There! Take it!", "Weapons up!", "Stranger! Bring it down!"]
struck_hard = ["Argh!", "That one bites!", "Hold the line!"]
low_hp      = ["Can't... keep standing...", "Not here...", "Fall back, fall back..."]
ally_fell   = ["One down!", "Close the gap!", "Don't let it through!"]
player_fell = ["It's finished.", "Stay down.", "Done."]
```

### 4.4 Seed-authoring rules (lint-enforced where marked)

1. **Gender-neutral** (lint): no *he, him, his, she, her, hers, himself, herself*, and no gendered nouns (*man, woman, lad, lass, sir, madam*) for the speaker, comrades or the Tarnished. Pool lines are shared by every playthrough and body type.
2. **Amnesia** (lint): nothing implies an earlier meeting: *again, remember, last time, back for more, you return, this time, before*. Generics respawn (ER04 §4.1). Since 2026-12-22 (WHY§1565) *before* counts where it means "earlier", not where it opens a clause ("before I do this").
3. **Never name the player** (lint). "Tarnished" may appear in at most 1 of the 3 seeds per trigger, so the word does not become a meme (ER04 §9).
4. **Lexicon-only proper nouns** (lint): every capitalised word that is not sentence-initial must be in the card's `lexicon`.
5. **No FromSoftware coinages, catchphrases, chants or lines** (lint against `lexicon/signature.toml`, a short list of single coined words; phrase-level checks use an n-gram list built locally from the player's own export and kept git-ignored). Authors write seeds from the card's fields, never from vanilla text.
6. **One breath** (lint): ≤ `bark_words_max` words, ≤ 120 bytes, at most two short sentences. Since 2026-12-22 (WHY§1564) the broken register may use up to four scraps, as it speaks; every other keeps two sentences. Since 2026-12-26 a cry of one word at the line's start or its end ("Ha!") is no sentence of its own, once a line: of 768 lines a model wrote, 31 of the 36 refused for a third sentence were two short ones and such a cry.
7. **Context-free** (lint): seeds serve every context, so no time-of-day, daylight, weather or place words. Constants of the card's `home` are allowed (for example wind on a cliff path). Since 2026-12-22 (WHY§1565) an answer to a call-out may take up a place the shout named, never its hour or its sky.
8. **Hostility is a fact:** no friendly greeting toward the Tarnished in any seed; `greet_npc` and `answer` seeds speak to the speaker's own side. Combat seeds are opponent-neutral (§9.5). No promises or offers, no game words, no modern idiom (lint).
9. **Variety:** the three lines differ in form (a shout, an order, a mutter). No two cards share a seed (lint). Seeds are written to fit **every** variant of the card.

### 4.5 Character profiles (DESIGN §7.7)

The owner asked for a way to instruct each NPC, bosses included (O43). One profile system serves every NPC with a voice, at three depths, and a deeper profile builds on a shallower one. This section and §4.6–§4.8 are what the owner decided (O43, DESIGN §19).

| Depth | Covers | What it adds | Speaks |
|---|---|---|---|
| Kind profile (the archetype card, §4.1; DESIGN §7.4) | Every NPC of one card's match | What the kind is, its allegiance and ground, what it knows, its lexicon, temperament variants, seeds | Combat lines, idle remarks, greetings when not hostile, exchanges, autonomy, call-out replies |
| Character profile (new) | One NPC: every named NPC without a persona and every named boss (the roster, DESIGN §7.8); a player's own for anyone else met | Its bio (O46): who it is in our own words, as anyone sees it and as it knows itself, its voice and register, what stirs it to speak, facts it always knows, facts gated by verified flags (`knows_when`), its companion layer if it can be summoned, its own seeds, `instructions`; optionally a kind profile underneath (`base`) | Everything a persona says but quest business: conversation and memory (O45), live calm lines, combat lines from seeds and pools. A bound boss-bar holder or invading phantom: combat lines only |
| Persona (§3; DESIGN §7.3) | A questline NPC or named service | Its own stages, ties, `beckon` and the awareness tied to them | Everything (DESIGN §8, §9) |

- **Every depth** carries `subjects` (§4.6) and optional `instructions` (≤ 35 words, ≤ 210 chars, rendered ≤ 70 tokens as the line "Also: …", last in block 4 or in the card or character block). Shipped personas leave `instructions` empty in v1; it is mainly the player's (§4.7).
- **A deeper profile builds on a shallower one.** A character profile may name a card as `base`; a field it leaves unset
  is read from that card (`allegiance`, `home`, `register`, `lexicon`, `words_max`, `knows` when its own is empty, seeds
  per key it does not set). A persona needs no base: since O46 the two share the bio's field names (§3.1), and a persona
  has its stages where a character has `identity` and `knows_when`. Personas keep their own stages and awareness, which
  no shallower depth has; since O45 conversation and memory belong to every profiled NPC.
- **"Generic" includes characters.** Wherever the design says a generic NPC or a card speaks, an NPC bound by a character profile speaks the same way from its own profile, unless a rule names cards alone. Since O45 two things are a character's as they are a persona's: it converses when conversable, and it remembers (`may_remember = true`, keyed by its id, MEM §2.7); its own-initiative calm lines are live (DESIGN §7.8) and still wait for S8 (O44).
- **The editor makes character profiles, never personas.** A persona needs S6-verified stages and an eval report (§2.5 step 3); a player who wants one still writes it by hand under `overrides\` (unchanged).

**The index** (`content/eldenring/identity/characters.toml`). Bindings live in the index, as persona rows live in `personas.toml` (§2.1); content lives in `characters/<id>.toml`.

```toml
schema = 1
[[character]]
id = "test_tollwarden"                         # slug ≤ 32, unique across personas, cards and characters
file = "characters/test_tollwarden.toml"       # under tests/scenarios/talk/roster-overrides/ in CI
bindings = [
  { param = 99000100, form = "default", expect_name_id = 99000100, verified = true },   # fixture rows
  { param = 99000101, form = "second",  expect_name_id = 99000100, verified = true },
  { bar = 999000100, expect_param = 99000100, verified = true, note = "fixture bar name id" },
]
enabled = true
test_only = true                               # never resolved in game; CI and scenarios only
boss = false                                   # true: a named boss never shown calm before its fight; the roster
                                               # tags it Boss and names it by its bar binding's name id (GraceUI D67)
# A shipped lead looks like { param = 5xxxxxxxx, form = "default", expect_name_id = 0, verified = false }: inert until S1
```

**The content** (`characters/<id>.toml`, ≤ 16 KB, no unknown keys, no template logic):

| Field | Type | Cap / default | Audience | Notes |
|---|---|---|---|---|
| `id`, `schema` | slug, u32 | 32 chars; `= 1` | — | Must match the index |
| `brief` | string | ≤ 24 chars, our words | others' prompts; UI fallback | How others' prompts see the NPC ("nearby others"), and the on-screen name when the runtime NpcName is missing and no `display_name_fallback` is set. Never a proper noun |
| `base` | card id or `""` | `""` | — | The kind profile it builds on |
| `speech` | `barks`, `sounds_only`, `silent` | `barks` | gate | `sounds_only` and `silent` never produce text |
| `register` | register enum | `colloquial` (or `base`'s) | character block | Selects `registers/<r>.md` |
| `words_max` | u8 | 6–12, default 10 | contract | As a card's `bark_words_max` |
| `replies`, `ambient` | bool | `true`, `true` | gate | Call-out target for a card only (a character converses instead, O45); idle remarks: one whose file says `ambient = false` starts no remark of its own on a quiet moment, and still greets and answers |
| `identity` | prose | ≤ 40 words | self (block 2; the character block) | Who the NPC is, in our own words, as it knows itself at a first meeting (it was `who`). Required in a bio that speaks; never its own name (O43, O86) |
| The bio's shared fields | as §3.1 | as §3.1 | as §3.1 | `display_name_fallback` (our own first-meeting label, such as "the hooded smith", or unset, since display names never ship, O43), `pronouns`, `public.summary`, `public.appearance`, `public.role`, `private.*` (`personality` takes in the former `manner`), `voice.*` (`voice.cadence` takes in the former `cadence`), `address_forms`, `deflections`, `reply_words_max`, `stirs`, `companion.*`, `awareness.home` and `awareness.news`. A silent bio holds only the public fields |
| `allegiance`, `home` | string | ≤ 20 words each | character block | Optional; from `base` when unset |
| `knows` | [string] | 0–6 × ≤ 20 words | character block | Facts true at every state |
| `[[knows_when]]` | `{when, text, spoiler, lexicon}` | ≤ 6; `when` ≤ 200 chars; `text` ≤ 20 words; `spoiler` 0–3; `lexicon` ≤ 4 | character block, gated | The revealed layer (O46): what it knows once the story has reached a point, never written before it; renders only when `when` is True in strict mode (Unknown hides; `spoiler ≥ 2` needs every flag atom verified, MEM §7.4); at most 4 render, the last true in file order first |
| `lexicon` | [string] | ≤ 8 | character block; lint (PL6) | The only proper nouns its lines may use, with `lexicon/public.toml` |
| `subjects` | [string] | 3–8 shipped, 0–8 the player's; ≤ 10 words, ≤ 50 chars each | autonomy task; the roster page (PAGES §4.6.4; PL11) | What it likes to talk about (§4.6) |
| `instructions` | prose | ≤ 35 words, ≤ 210 chars | character block, last | Free-text notes |
| `road` | prose | ≤ 30 words | knowledge (block 5b) | Shipped only. Where their own affairs stand, as a persona's stage has it (§3.2) |
| `[turn]` | `{ bar, road, seed }` | `road` ≤ 30 words | knowledge; shown directly | Shipped only. A fight that turns: `bar` is the number of the name the health bar then shows, one of the index row's `bars`; `road` as above; `[turn.seed]` holds lines of its own for `struck_hard`, `low_hp`, `ally_fell`, `foe_fell`, `player_fell` and `answer` |
| `[seed]` | key = [lines] | shipped: exactly 3 per seeded key; player: 0–3 | shown directly | Card keys (§9.5), and `greet_player` (characters only, §9.5); written by seed rules 2–9 (rule 1 binds the Tarnished and comrades only, not the character itself; rule 8's no-greeting clause binds cards only, so a non-hostile character's `greet_player` seeds may greet the Tarnished, §9.8) |
| `drafted`, `review` | `hand \| assisted`; a review record | — | code only | Provenance (PL12) |

**As built** (2026-12-22, S13.2.e; WHY§1458). A bio is read under this table and then held as a persona's record with one
stage, open at every state, so whatever serves a persona by its id serves a character: the conversation, the memories,
the lived layer, the knowledge and the pages. What differs from the text below and above:

- Its lines and its memories are keyed "persona:<id>", one id space across both kinds, with its one stage where a
  persona's key has the active one, so no `gates` are needed (§9.5). Its allowance slot, its record of S3 and the
  player's layer over it read "character:<id>".
- `home` is block 3's "Your ground: …", after "Whom you serve". Pools take the persona's block in place of
  `prompts/callout/02_character.j2`, which is not written: since O45 every line of a character's comes from its bio.
- `knows` and the later truths that hold are shown with what it knows of the land, always, and never count against the
  four segments KN7 allows; of the later truths the last four in the file that hold.
- `knows_when.when` reads `knows(...)`, never `world(...)`: the file is the character's own, and an own file never reads
  the world's true state (MEM §6.2).
- A layer over a character sets the four fields a persona's does, `reply_words_max` among them, since it converses
  (O45); the length of its combat lines stays the bio's `words_max`.
- `[awareness]` also takes `sight` (`false` for one who cannot see, as a persona's does: MEM §1.4, WHY§1623) and
  `hears` (all, sky, none; a persona stage's word), its lines in `knows` and `knows_when` may
  say "you" (they are read after "You know:"), and a bio that never speaks may hold a `lexicon` for the names in its
  seen fields (later on 2026-12-22; WHY§1474).
- A `base` card's lines keep the place words that card may use, and the bio's own lines may name the words of its `home`
  (§4.4 rule 7).

- A bio with a `[turn]` holds a second stage, `turned`, which stands while a health bar of that character shows the
  turn's name and no longer (2026-12-23, engine 2d69cc0e; WHY§1663). It is no step of the story: it raises no event and
  is not remembered, and a new try begins at the first stage.

A character has no other stages, no `awareness.*` beyond `home` and `news`, and no `match`: its later truths are
`knows_when` entries, and it is bound only through the index (or, for the player's own, its `[[seen]]` records, §4.7).
A shipped character may have a knowledge file of its own, `knowledge/npcs/<id>.toml`, as a persona does (proposal
0006, O177; MEM §5.1): its segments, links and `news` segments. Having no stage track, it uses neither `during()` nor
`since()`.

**The bio** (O46, decided 2026-11-16; proposal 0004; DESIGN §7.8). This table and §3.1 are one bio, shared by personas
and characters under the same field names, in five layers:

- *First meeting*, for every NPC that speaks: what anyone sees (`public.*`), its own self (`identity`, `private.*`), its
  voice (`register`, `voice.*`, `address_forms`, `deflections`), what makes it speak (`subjects`, `stirs`) and what it
  knows at every state (`knows`, `lexicon`): about 450 to 550 words of prose. A bio that speaks requires its
  `identity`, so §2.7's default self-knowledge line never uses `display_name_fallback` for a character.
- *Revealed*: `knows_when` entries, each behind a verified flag (a persona's stage track, §3.2). A later truth is never
  written before its stage, and a fate or a later form never as text the NPC holds before it happens.
- *Companion*: `companion.*` and its combat seeds, for an NPC that can be summoned (O85).
- *Lived*: per journey, in the playthrough file, never in a shipped file (MEM §13).
- *The Tarnished's own*: the player's optional bio of the Tarnished (§4.7).

Who gets which layers: a named NPC that speaks gets all four of its own (the companion layer only if it can be
summoned); a named boss never met calm, or one of a voiceless kind, gets the seen fields only (`public.*`): it is
listed and never converses, a voiceless one never speaks, and one of a speaking kind keeps its combat lines (O42;
§9.11; DESIGN §9.10); a merchant or service without a story gets a short first-meeting layer and the lived layer.

**Bindings and their verification.**

- **Keys.** A character binds NPCs only through what the GAL identifies:
  1. `param`: an exact NpcParam row (every form: default, second phase, hostile), with `expect_name_id`, filled by
     `eldennet-engine identity-fill` (numbers only). The live row's `nameId` must equal it;
  2. `entity`: a non-zero event entity id, a disambiguator as for personas;
  3. `bar`: the `name_id` of a boss bar (`CSFeMan.boss_bars[i].name_id`). It binds the bar's holder (the bar's `handle` → its `ChrIns`) only while that bar shows, and when `expect_param` is set the holder's row must equal it. A bar id is authored per encounter in the 9xxxxxxxx band (ER05 §6.2, a lead), so it may serve several encounters or phases; that is what the player sees under one name, and each shipped use is reviewed.
- **Not keys.** Talk codes stay metadata only (DESIGN §7.2, §2.1), because the GAL reads no per-character talk code (only `current_talk_id` while a menu is open) and the datasets disagree (§2), and runtime names are never keys (DESIGN §18 "Identity").
- **Verification, shipped.** Each binding is a lead until verified: rows and entities by S1 (as persona rows), bar ids by S2's boss-bar addition, and the bar-to-holder link by the v0.1 boss-bar self-tests. Release lint rejects any unverified binding or `expect_name_id = 0` (as §2.2). A row mismatching its `expect_name_id` at runtime disables that binding alone (listed in debug; it does not count in the identity-pack ratio, §2.6).
- **Verification, the player's own.** A player binding is made only from a sighting in the player's own game: the editor (or F11's copy-as-TOML stub, §2.5) writes a `[[seen]]` record of the live NPC's `param`, `name_id`, `entity` and, for a bar holder, `bar`. At runtime it binds an NPC only while that NPC agrees with every non-zero key it recorded. A hand-typed `[[seen]]` that no live NPC has matched yet is inert, and the editor shows it as "not met yet". An overhaul that swaps the row breaks the agreement, so the profile goes quiet instead of speaking for someone else.
- **Strict.** Nothing speaks on an unverified binding: the NPC resolves as if the profile did not exist (card, fallback or mute). An unverified binding can hide a character, never voice one.
- **Lint (PL2, §4.8).** A binding may not name a persona's row or entity, a row another character of the same origin binds (shipped against shipped, the player's against the player's own), a player's binding of Melina's entry (ours binds it, O63), a spirit summon or the mount. A player's `[[seen]]` may name a row a shipped character binds, and then wins only as item 2 of the load order says (below); a `param` binding inside a card range is allowed (the character wins, below).

**Resolution, voice and speech rules.**

- **Resolution (§2.3; DESIGN §7.2).** Step 2 becomes: non-zero `event_entity_id`; **then a verified character binding** (an exact row, a non-zero entity, or the bar the NPC holds now). Steps 3–5 are unchanged, so the step numbers in every other reference stay right. `Target` gains `Character { id, binding }`; `Path` gains `CharParam`, `CharEntity`, `CharBar`; the cache key gains the held bar's `name_id` (0 unless a holder), so a bar binding applies only while the bar shows.
- **Voice source.** A verified binding is the one voice source besides `speech.toml`'s `may_speak`. It ranks with a `persona_row` entry for the NPCs it binds: the profile's `speech` sets `may_speak`, `perceivable` is true and `may_remember` true (O45; §1.3). `speech.toml` stays non-disableable, and no allowance gives a voice (DESIGN §7.5, §7.6).
- **Built-in rules (§1.3):** (a) unchanged (a boss-bar holder, persona or character, speaks combat lines only while the bar shows, under `boss_fight` and the scripted-line gate); (b) the invader class is mute unless a verified character profile binds it, and a bound invader speaks only combat lines (its `combat` allowance), never conversation or calm lines; (c), (d) unchanged; (e) applies only to an unbound NPC; **(f)** no character profile binds a spirit summon or the player's mount (O19, rule (d)); only our own profile binds Melina (O63). Rules run in code and cannot be overridden.
- **Scripted-line gate.** A character's lines need its kind recorded by S3 (§9.11): for a bar holder, its `[[boss]]` entry; for any other non-persona NPC, a `[[named]]` entry in `types.toml` (§1.4; keyed by NpcParam row or family, `scripted = "none"` or a verified detector). Unrecorded → held (fail closed). Records are data and grow with content updates. The player's profile for an unrecorded kind is saved, validated and held; the editor says "held until EldenNet has checked this character's own scripted lines".
- **Names.** A character's own runtime NpcName never enters its own prompt (as §2.7 item 3); others' prompts see its `brief`, never its runtime name. On screen (hint, label, feed) it shows by runtime name, as the game shows it.
- **Talk key.** A non-hostile bound NPC gets the talk hint "[T] Speak — {runtime name}" and opens a conversation when conversable (§5.2, §5.3; O45); a hostile one gets none. Native-talk coexistence is a persona's (§5.8): before S3 has recorded its kind, the fail-closed rule applies. A friendly target may stand within 10 m (the "no hostile ≤ 10 m" term concerns hostiles).

**Load order and precedence.**

1. **Load order.** (1) shipped `content/eldenring/`; (2) `overrides\` whole-file replacements; (3) `disable.toml` (gains `characters = [...]`: those shipped character profiles become unbound); (4) the player's `profiles\` folder: `layers\` and `characters\` (§4.7; ARCH §11.6).
2. **Which profile an NPC gets** (most specific first): a persona (shipped, or replaced whole under `overrides\`) > a character profile (the player's own `mine:` wins over a shipped `character:` only when it binds the same NPC by a live-agreeing sighting; the editor instead offers a layer over the shipped one, so this is rare) > a card > the fallback card > mute.
3. **Field precedence** within the chosen profile: the player's layer > the profile's own field > its `base` card's field (characters only) > the schema default.
4. **What a layer may set:** `instructions`, `subjects` (replaces the shipped list), `register`, and the reply length
   (`reply_words_max` 10–80 for a persona, since O289; `bark_words_max` or `words_max` 6–12 for a card or character). Nothing else:
   never identity, `public`, `private`, stages, awareness, knowledge, `forbid`, `never`, ties, `stirs`, `companion`,
   seeds, `match`, bindings, `speech`, `lexicon` or `scripted`. Voice notes go in `instructions`.

**How a profile feeds each prompt** (within the hard cap, 3,500 until O204 and 4,220 since, and the 120-token task cap):

| Prompt | Persona | Character profile | Kind profile (card) |
|---|---|---|---|
| Conversation (`dialogue`, blocks 1–11, §7.3) | Unchanged, plus `instructions` as the last line of block 4 ("Also: …", ≤ 70 tokens); block 4 cap 230; caps sum 3,460; cached prefix ≤ 1,460 | Blocks 1–11 from its bio (O45, O46; DESIGN §7.8): block 2 `identity` and `public.*`, block 3 `private.*`, block 4 the register preset, `voice.*` and `instructions`, block 5b the land from `known(C)`, block 7 `knows` and active `knows_when`, blocks 8–11 as a persona's; the same caps | — |
| Own-initiative persona line (`dialogue`, §7.8) | The cached prefix as in conversation (so `instructions` ride along); the `autonomy` motive line carries a subject; prompt ≤ 2,640 | The same path from its own cached prefix (O45); calm lines after S8 (O44); no `beckon` motive | — |
| Call-out reply (`bark_live`, §7.4) | — | — (a non-hostile character converses instead, O45) | Bark frame + card block (≤ 290, its `instructions` last) + call; ≤ 570 |
| Generic autonomy (`bark_live`, §7.8) | — | — (the own-initiative path above) | Bark frame + card block + call block (≤ 125); ≤ 615 |
| Pools (`bark_pool`, §7.5) | The persona pool block (identity, voice with `instructions`, the stage's `road`; `companion.*` in `vs:other` jobs, §9.11) | The character block + trigger; key `character:{id}@{profile_hash}/{gates}/{trigger}/{ctx}`, `gates` the bit set of active `knows_when` entries (§9.5). *As built (2026-12-22, WHY§1489):* the persona's form of the key, with no gates: the prompt holds the bio's block and never a `knows_when` line | Card block + variant; `card_hash` covers the layer |
| Seeds | `[seed]` (unchanged) | `[seed]`; a key with no seed and no pool is silent | `[seed]` |
| Memory job and the lived layer's update (§7.6) | The witness's grounded layers only (O86): `brief`, `public.summary` and `private.honesty`, as its prompts hold them at its stage; `instructions`, `subjects` and `stirs` never | The same, from its bio | — |
| Others' prompts | `brief`/`observed` (unchanged); in the next-speaker decision, `brief`, `public.summary` and `stirs`, and in the player's addressee decision `brief` and `public.summary` (§9.2; O97) | `brief`; the same in both decisions | The card label |

**The character block** (ours; template `prompts/callout/02_character.j2`, used by pools; since O45 a character's conversation and own-initiative lines take the persona path (DESIGN §7.8); cache B per `profile_hash` and `gates`):

```text
Who you are: {{ identity }}
Your manner: {{ private.personality }}
How you speak: {{ register preset }} {{ voice.cadence }}
{% if allegiance is not empty %}You hold to {{ allegiance }}.{% endif %}{% if home is not empty %} Your ground: {{ home }}.{% endif %}
What you know: {{ knows, then the active knows_when texts, one per line }}
The only names you use are these: {{ lexicon and public terms }}.
You meet each moment fresh.
{% if instructions is not empty %}Also: {{ instructions }}{% endif %}
```

The call or trigger part adds "The Tarnished is your foe now." while the live team is hostile; a card keeps its fixed hostility fact in cache B. Pool generation for a character is queued at its first calm moment after its first sighting, or after the player saves its profile (they have met it, so this spoils nothing), within `pools.max_jobs_per_session` (§9.5). A `greet_player` trigger line joins §7.5's table for non-hostile characters and cards: "The Tarnished has just come near you, and you greet them."

**Example** (the CI fixture; an invented boss, never resolved in game; its bindings are the index example above):

```toml
# tests/scenarios/talk/roster-overrides/characters/test_tollwarden.toml: invented for CI; bindings in
# identity/characters.toml (§4.5)
id = "test_tollwarden"
schema = 1
brief = "an armoured toll-keeper"
base = ""
speech = "barks"
register = "formal"
words_max = 10
replies = true
ambient = false
pronouns = "he"
identity = "The keeper of an old toll bridge, who takes the crossing fee from every traveller."
home = "the bridge and its gatehouse"
knows = ["Every traveller who has crossed has paid the toll."]
lexicon = []
subjects = ["the fee every traveller owes", "the travellers who cross and what they carry", "debts paid and debts outstanding"]
stirs = ["a traveller stepping onto the bridge", "talk of fees, debts or coin"]
instructions = "Counts aloud when struck, as if adding to a debt, and calls the Tarnished a debtor."

[public]
summary = "An armoured keeper who guards an old toll bridge and asks a fee of everyone who crosses it."
appearance = "A broad figure in dented plate, with a ledger chained at the belt and a long-hafted axe."
role = "the keeper of a toll bridge"

[private]
personality = "Patient and exact; treats a fight as a debt being settled."
honesty = "truthful: names the fee and never changes it"

[voice]
cadence = "Short sentences built round a figure: a fee, a count, a balance."

[[knows_when]]
when = "knows('castle_fallen')"
spoiler = 1
lexicon = []
text = "Word has come up the road that the castle on the cliffs has fallen."

[seed]
engaged     = ["The toll is due.", "Pay at the gate, or pay here.", "Another debtor at my bridge."]
struck_hard = ["One. Noted.", "That goes on your account.", "Two. The sum grows."]
low_hp      = ["The ledger... stays open.", "I will collect... still.", "Unpaid. For now."]
foe_fell    = ["Account settled.", "Paid in full.", "The bridge keeps its fee."]
```

### 4.6 Subjects

**The owner's rule (2026-11-07):** autonomy may talk of what the NPC likes in general, not only news or reactions (O30, [docs/DECISIONS.md](../DECISIONS.md)). Every profile, persona, character or card, carries a short list of subjects it likes to talk about, and the autonomy task offers the model one of them, which it may use or ignore. Positive grounding still applies: the subject is one more fact about the speaker, never an order.

- **Counts.** 3–8 on every shipped persona from the increment that ships its autonomy (Kalé v0.3, the others v0.5), on every shipped card from v0.4 and on every shipped character profile; the fallback `nameless_soldier` carries none (it has no lore, §4.3); 0–8 in the player's own files. Each entry ≤ 10 words and ≤ 50 chars.
- **What a subject is.** What the NPC likes to talk about, in general: interests, not facts and not instructions. Each entry is a noun phrase that reads naturally after "your thoughts may turn to": "the price of rope, lamp oil and good boots".
- **Our own words**, written from the profile's own fields, never from vanilla text; no FromSoftware coinage (signature lint, §4.4 rule 5).
- **Spoiler-safe by review:** a subject suits every stage, so it holds nothing a first meeting does not show, and is
  reviewed when written, at the opening state, as the public fields are (PL11; O86); positive wording (no negation
  tokens); never "quest", "boss" or any banned word (§3.3); lexicon-only proper nouns.
- **For cards and characters** also seed rules 1 (gender-neutral, cards only), 2 (amnesia), 5 (signature) and 7 (context-free: no time-of-day, daylight, weather or place words except constants of `home`) of §4.4.
- **Not stage-gated in v1:** a subject must suit every stage of its persona. Per-stage subjects are a later option.
- **Choice, pure and rotating:** `i = (hash64(key, profile_hash) + floor(play_ms / period_ms)) mod n` over the effective list (the player's layer's, else the profile's, else the `base` card's), where `key` is the `persona_id` and the journey id for a persona, else the entity id if non-zero, else the handle, and `profile_hash` is the speaker's profile hash (a `persona_hash`, a `card_hash` or a character's `profile_hash`). Ticks fall at phase + k × period (§9.9), so consecutive ticks give consecutive indices; a replay gives the same subjects (C12); a changed `autonomy.period_s` or list simply jumps. The key folds in the journey for personas, so NG+ starts elsewhere. No fact is stored; nothing to roll back. (A subject is not the `subject` field of `AutonomyTick{subject}`, which names the NPC.)
- **Prompts:** the persona `autonomy` motive line (§7.8) becomes "A moment passes, and your thoughts may turn to {{ subject }}." (no subjects: "A moment passes."); the generic call block (§7.8) opens "A quiet moment. Your thoughts may turn to {{ subject }}." and then continues as before. The persona autonomy task with a subject is 74–85 tokens on Kalé's and the Lantern-Keeper's lists (measured by §7.1's estimate); W5 measures it against the 120-token cap.
- **Only the `autonomy` motive** carries a subject in v1. Idle pools, greetings and exchanges do not, and `subjects` reach no pool prompt, so editing them retires no pool line (§4.1, §9.5). The later director (DESIGN §13) uses the same lists.
- **Cost:** the generic autonomy prompt grows to ≤ 615 tokens (from 520), so the worst case for generic ticks is about 240 × $0.00006 ≈ $0.014 an hour (was $0.012); the persona worst case is unchanged in practice. The 240-an-hour bound is unchanged (§9.9).
- **The lists:** Kalé's in §3.4, the Lantern-Keeper's in §3.5, the Godrick soldier card's in DESIGN §7.4, the Vulgar Militia card's in §4.2, none on the fallback card (§4.3), and the CI character's in §4.5.

### 4.7 The player's profiles, the editor and the draft helper

**Folder.** `%APPDATA%\EldenNet\profiles\`, beside `config\` and `overrides\`; never shipped, never bundled, never
uploaded. Its text reaches a provider only inside the prompts it feeds, like typed text, under the wizard's existing
notice. It holds `layers\`, one file per slot (`persona-<id>.toml`, `card-<id>.toml`, `character-<id>.toml`), each
adding the fields of §4.5's "What a layer may set" to one shipped profile; and `characters\` (`<id>.toml`), character
profiles of the player's own for any named NPC, boss or invader the Tarnished has met (a sighting, below). A player's
character id is `p<param>`, or `b<bar>` for a bar-only sighting, from its first sighting. It may also hold
`tarnished.toml`, the Tarnished's own bio (O46): `public.summary` (≤ 60 words) and `public.appearance` (≤ 40 words)
only, written by the player and validated like the player's other files; NPCs see the Tarnished through it as they see
any stranger (block 8, §7.3). *As built (2026-12-22, WHY§1503):* `tarnished.toml` at the top of the overrides folder,
with `schema`, `rev` and `drafted` before its `[public]` table, and the first row of Named NPCs, "You, the Tarnished".

```toml
# %APPDATA%\EldenNet\profiles\layers\persona-kale.toml (the player's own; invented example)
schema = 1
target = "persona:kale"            # persona:<id> | card:<id> | character:<id>
rev = 4                            # +1 on every save; a save with an older rev is refused
base_hash = "5c1e09ab77d2f310"     # the shipped profile's hash when this was saved
instructions = "Hums an old road song under his breath when business is slow, and warms to anyone who brings him a good story."
subjects = ["an old road song and where you learned it", "the best story a customer ever told you"]
```

```toml
# %APPDATA%\EldenNet\profiles\characters\p99000200.toml (the player's own character; invented example)
schema = 1
id = "p99000200"
rev = 1
[[seen]]                            # written by the editor from a sighting; numbers only, no name
param = 99000200
name_id = 99000200
entity = 0
bar = 0
# then any character field of §4.5: brief, identity, [public], [private], [voice], knows, [[knows_when]], subjects, stirs, instructions, [seed] …
```

- **Caps:** ≤ 8 KB a file, ≤ 256 files; ≤ 8 `[[seen]]` records a file (`entity` and `bar` 0 when none); the folder counts in the override tree's abort-class cap (≤ 8 MB, ≤ 2,000 files, ARCH §10.2).
- **Versions.** `schema` (a newer one is refused with a toast and the editor shows the file read-only; an older one is migrated in memory and written back on the next save), `rev` (lost-update guard between the in-game view and the browser), `base_hash` (when the shipped profile changes in an update, the layer still applies and the editor shows "updated since you wrote this", offering the shipped public text to compare).
- **Validation.** The watcher (T10, ARCH §11.6) validates each player file alone with PL1–PL9's player rules (§4.8): **errors block** (schema and caps, predicate syntax and unknown aliases, template syntax `{{` `{%` `{#`, the safety lexicon, a binding to a forbidden target); **everything else warns** (lexicon, banned words, effect adjectives, quoted samples, negations, seed rules). A refused file keeps its last good version; every other file loads; the toast and the editor name the file, field and line, never the text.
- **Save path (one validating entry point).** The settings UI sends `ProfileWrite { target, rev, text }` to the core,
  which forwards it on C17 (a bounded queue of `ProfileWrite`, capacity 8; when full the save is refused with "busy, try
  again"; ARCH §1.3) to T10; T10 validates with the same validator as a hand edit, writes atomically (temp file and
  rename, keeping the previous version as `<file>.bak`), and returns `Reload::ProfileResult { target, rev, outcome }` on
  C11 with the reload. Hand edits take the ordinary watcher path. Editor keystrokes never reach the core; only the saved
  file does.
- **Reset.** Per field (the field is removed from the layer), per slot (the layer file is deleted, after a confirmation), and "restore previous" (the `.bak`). Deleting a player's own character unbinds its NPC.
- **Effect.** The next request; only that profile's cached prefix is invalidated; its hash changes, retiring its pool lines (regeneration within `pools.max_jobs_per_session`), unless only `subjects` changed: a subjects-only edit invalidates no cached prefix and retires no pool line.
- **Privacy.**
  - Logs print target, rev, size, field names and codes, never text.
  - The bug-report bundle never includes `profiles\`; it lists only counts per kind (layers, characters), each file's target, schema, rev, size and validation state. A recording it includes (only when ticked) has every player-profile text field, and every draft's notes and reply, replaced by placeholders (ARCH §7.5).
  - Recordings keep the text in `reload` records, and a draft's notes and reply in its `ui` and `llm` records, otherwise
    (replay needs them, as for typed text); a `ProfileWrite` keeps target, rev and size only; with
    `debug.record_redact_text` on they carry the placeholders. `eldennet-engine lint` rejects a committed recording
    holding player-profile or draft text. Committed fixtures under `tests/fixtures/profiles/` are ours, with canary
    strings.
  - The deterministic bundle scan test (v0.6) gains fixture profiles with canary strings, and a ticked recording made while a canary profile is saved through the editor and drafted: any canary in the bundle fails.

**The profile editor** (EldenNet side).

- **Where.** Characters › Named NPCs in F5's menu (PAGES §4.6.4), v0.6 (§10.6's Profiles row); GraceUI draws it in its Characters section. Writes only at safe moments, as every settings write.
- **Lists.** Personas and cards (always); shipped character profiles (always: the roster, GraceUI G8); the player's own characters; and "someone you've met" for a new character: the `sightings` of this journey (named NPCs that were the best talk candidate, boss-bar holders once their bar showed, invaders once engaged), shown by runtime name, never an unseen one (absence is silent).
  *As built (2026-12-22, WHY§1494, WHY§1495):* someone counts as met after two seconds in reach, if they can be talked to and the
  game gives their row a name (a merchant too); a foe met in a fight alone is not offered. The row's key is `mine.<id>`
  before and after its file is written, `<id>` being `p<param>` or, for a great foe's bar, `b<bar>`; its tag says
  "Met", then "Yours". The file is `characters/<id>.toml` in the overrides folder, its header `seen` the numbers of
  each meeting (≤ 8), and eleven fields, of which `identity` alone is required. Not in it yet: `knows_when`, seeds,
  `base`, ties, `stirs` and `voice.diction`, nor the companion
  fields.
  *Later (2026-12-23, engine 2f650c6d, WHY§1619):* twelve fields, `voice.diction` among them ("The words they choose", ≤
  40 words). `seed.greet_player` and `stirs` were tried and left out: a line of a character's own waits for S3's record
  that no line of the game's is waiting there, so neither would ever be heard yet.
  *Later (2026-12-24, WHY§1794):* thirteen fields, "What they learn later" among them: at most four truths of ≤ 20 words,
  each with the turn of the land it waits for. In the file they are `[[knows_when]]` with a `when` and a `text` alone.
- **What it shows of a shipped profile:** its on-screen name, a persona's or character's `public.summary` and
  `public.role`, a card's label, our labels for kind and register, and the shipped `subjects` (reviewed at the opening
  state, PL11); never a private field, stage, gist, road, knowledge entry, `knows`/`knows_when`, tie, `stirs`,
  companion field, forbid list, beckon or seed. Of the player's own files, everything (it is their text).
- **`knows_when` picker.** The editor offers only world stages that hold now, by their line (DESIGN §10.6); a hand-written predicate may use the full grammar, validated against the catalogue. Strict mode holds either way.
  *As built (2026-12-24, WHY§1794):* for a character of the player's own. The list holds the stages that hold in this
  journey, by their `short` ("The fall of the red general"), and any the file already names; one told through a tie alone
  (`reach = "linked"`) never. While there is none to offer, the document has no such field, so nothing tells that a turn
  may come. The `when` is `knows('<stage>')` and nothing else, by hand too; its spoiler level is the stage's own. A stage
  this EldenNet does not have leaves that one truth out, with a warning, and the character stays.
- **States shown per slot:** ok; warnings (count, per field); refused (field, line); held: "not met yet" (no live sighting), "held until EldenNet has checked this character's own scripted lines" (no S3 record), "waits for a verified flag" (a `knows_when` entry whose `when` is Unknown).
- **Sightings store** (MEM §8.7). `sightings(journey, param, entity, name_id, bar, first_pt)`, numbers only, in the playthrough file (an additive migration). It also feeds the named slots' "once seen" rule (§1.4). The trim deletes rows after the cut, NG+ starts a new partition, "Forget this journey" clears it.

**The "draft with AI" helper.**

- **When:** only on the player's click in the editor, one call per click, one at a time, at most 20 a session, only while the offline gate allows network and AI is not paused (ARCH §5; `AI_ALLOWED`). The button names the provider and says it sends the notes and, when revising, the current text. Not own-initiative, so outside the 240-an-hour bound (§9.9), with its own limit.
- **Slot:** `draft` (DESIGN §11.2): `max_tokens` 500, temperature 0.7, 20 s to the first token, 60 s total, no retry; on failure it shows the error and nothing is written. `models.toml` presets may name a `draft` model; otherwise the preset's `dialogue` model is used.
- **What it reads:** the player's notes for this draft (≤ 400 chars, typed in the editor), the depth, a fixed phrase per kind in our words ("a named person", "a great foe met in battle", "a hostile wanderer who seeks others out", "a travelling merchant", "a common fighter"), the field list with caps, and the player's own current text of that file when revising. **Never:** the runtime name (unless the player typed it), any game text, vanilla lines, a shipped profile's private fields, stages or knowledge, memories or journals.
- **Prompt** (ours, `prompts/draft/10_profile.j2`):

  ```text
  [system] You help a writer turn rough notes into a short character profile for a dark-fantasy story. Use only what
  the notes and the writer's current text say: every name, place and event in your answer comes from the notes or
  the writer's current text. Write plain English within the lengths given. Return JSON only.
  [user] Depth: {{ depth }}. Kind: {{ kind_phrase }}. Fields and lengths: {{ field_spec }}
  The writer's notes: "{{ notes }}"
  {% if current is not empty %}The writer's current text, to improve: {{ current_json }}{% endif %}
  ```

- **What it drafts:** for a layer, `instructions` and `subjects`; for a character, its first-meeting fields:
  `brief`, `public.*`, `identity`, `private.*`, `voice.cadence`, `voice.diction`, `knows`, `subjects`, `stirs` and
  `instructions`; for the Tarnished's own bio, its two fields. Never seeds, bindings, `knows_when`, `companion.*`,
  `lexicon` or `speech`.
- **Validation:** JSON schema (unknown fields dropped); over-long fields cut at a sentence boundary and flagged; the
  player rules of PL1–PL9 as warnings; a sentence holding a proper noun (PL6's rule) that neither the notes nor the
  current text contain is dropped from the draft without a mark, since the helper invents no names; a name the player
  wrote is left as written; a safety-lexicon hit discards the whole draft with a notice.
- **Review:** the draft appears beside the current fields, unsaved, field by field; the player accepts, edits or discards each. Only Save writes. No model ever changes a profile by itself, and the memory job never touches profiles.
- **Shipped content is drafted offline and reviewed by hand.** No shipped profile is drafted by this helper. Since O45
  the roster's bios are drafted by `eldennet-engine roster-draft` from our own research notes, never from game text, and
  every field is reviewed by hand before it ships (DESIGN §7.8; MEM §5.6); the review reads the public fields, `claims`,
  `seeks`, `ties`, `subjects` and `stirs` at the opening state (PL11; O46, O86).

**Slots and the NPC-type page** (§1.4).

- Profiles say who an NPC is; allowances say what it may do. A profile carries no allowance and an allowance carries no text.
- **Slots.** `persona:<id>` (each persona, across forms), `character:<id>` (each shipped character, across all NPCs it binds), `mine:<id>` (each of the player's characters), `named:<param>` (any other named NPC once seen). Precedence: profile slot > `named:<param>` > type > live kind > base kind > shipped default.
- **Defaults.** Character slots ship unset, so their type and kind defaults apply; a bound boss or invader keeps rules (a) and (b). The "inert" mark of §1.4's defaults table reads "no voice source in v1 unless a character profile binds the NPC".
- **When the player writes a profile for a `named:<param>` NPC,** the editor copies that slot's allowances into the new `mine:` slot (one `settings.set` per key) and the `named:` row leaves the list.
  *As built (2026-12-22, WHY§1495):* there are no `named:<param>` rows. Someone met has a row on NPC types, `mine:<id>`, once
  the player has written who they are, for until then no switch of theirs would do anything.
- **The page:** each kind in turn, its own row first (`[allow."<kind>"]`, the `named` kind's included, and `merchant`'s and `summon`'s), then its slots or types, then the locked `unknown` row (PAGES §4.6.4); for `named`, personas, then character profiles, ours and the player's, then other seen named NPCs, each by runtime name; roster slots from the start (GraceUI G5, G8), the others once seen; a profile slot opens its profile in the editor. Boss rows still name no boss: a named boss appears only as its roster slot, by its first-meeting name.

### 4.8 Profile lints

Since O86 no lint checks a field against a set of locked terms: the playthrough state keeps spoilers out of prompts,
and shipped text is reviewed when written (PL11 and the spoiler review below).

| Lint | Rule | Shipped | Player's own |
|---|---|---|---|
| PL1 Schema and caps | Types and caps of §3.1, §4.1, §4.5 and §4.6, the layer fields of §4.5 and the Tarnished's own bio (§4.7); no unknown keys; file caps | Error | Error |
| PL2 Bindings | §4.5's binding lint; `bar` in the 9xxxxxxxx band; release: every binding verified, `expect_name_id ≠ 0` | Error | Error (a `[[seen]]` never matched is inert: warning) |
| PL3 Predicates | `knows_when.when` in the persona grammar, catalogue aliases only, no `world()` (`knows()` in its place, MEM §6.2; WHY§1458); `spoiler` ≥ its highest flag spoiler (as W2) | Error | Error (syntax, aliases); the spoiler level is not reported, and the engine uses the higher of the entry's `spoiler` and its flags' highest |
| PL4 Subjects | Count (§4.6); ≤ 10 words, ≤ 50 chars; a noun phrase: no sentence-final punctuation, no "?", no quotation marks, no imperative (W7's list: tell, mention, say, ask, remind, must, should); no two of one profile share 4 consecutive words; for cards and characters seed rules 1, 2, 5, 7. `stirs` take the same noun-phrase form (§3.1) | Error | Warning (noun-phrase form, the 4-word overlap and the seed rules); the count and the ≤ 10-word, ≤ 50-char caps are PL1's (Error) |
| PL5 Wording | In every prompt-facing field (`brief`, `identity`, `public.*`, `private.*`, `voice.*`, `knows`, `knows_when.text`, `subjects`, `stirs`, `companion.*`, `instructions`): banned words incl. "quest" (§3.3); effect adjectives (warn); quoted sample lines; W15 negation tokens (warn); template syntax; the safety lexicon | Error (effect adjectives, W15: warn) | Template syntax and safety: error; the rest: warning |
| PL6 Lexicon | Every capitalised non-initial word of a prompt-facing field or seed is in the profile's `lexicon`, an active entry's `lexicon` or `lexicon/public.toml` (W6's rule) | Error | Warning |
| PL7 Spoilers | Retired by O86: no lint against locked sets; the review (PL11 and below) takes its place | — | — |
| PL8 Seeds | For character seeds: seed rule 1 for the Tarnished and comrades, and rules 2–9 (§4.4), rule 8's no-greeting clause excepted (it binds cards only); exactly 3 per seeded key | Error | Warning (0–3 per key); safety: error |
| PL9 Prompt caps | Block 4 ≤ 230, and ≤ 300 with the longest `instructions` (O109 (b), since 2026-12-23); the card or character block ≤ 290 with every `knows_when` active (≤ 220 without `instructions`); the persona autonomy task ≤ 120 with every subject (W5); the generic autonomy call block ≤ 125 with every subject | Error | Error (the file is refused) |
| PL10 Roster coverage | Every census entry kept in the index has a bio or a recorded exclusion with its reason (the mount, a boss with a kind's name); `content` set; ids unique and never reused (§2.4); a bio with the seen fields only (a boss never met calm, or one of a voiceless kind, §4.5) holds only public fields; the test questions of a bio that converses are drawn from the later truths its research note lists (§12.1; DESIGN §7.8) | Error | — |
| PL11 First meeting | Every shipped persona's and bio's first-meeting fields (`brief`, `public.*`, `private.claims`, `private.allegiance`, `private.seeks`, `private.ties`, `tags`, `subjects`, `stirs`) carry a review record at the opening state, before any stage: the Stranger Test, read by a reviewer when written (O86); and they pass PL5's banned words, quoted lines and template checks | Error | — (the player's own text is theirs) |
| PL12 Provenance | `drafted` and `review` set; an `assisted` bio carries a review record; `kb-draft --check` finds no ≥ 6-word overlap with the author's export (on the author's machine); no census or draft file is committed | Error | — |

*Built by 2026-12-23:* PL1, PL2, PL4 to PL6, PL8 and PL9; PL3 through the library's KN5, which reads each `knows_when`
as a segment and refuses a level below its flags'. Left: PL10's coverage and PL12's `kb-draft --check`.
*2026-12-25 (WHY§1912):* PL12's `kb-draft --check` is `eldennet-engine devkit words` (MEM §5.6), to be run on the owner's PC.
*2026-12-24 (S13.4.b):* PL6 has no player's rule after all: a player's own file has no `lexicon`, so there is no list to
hold its names against, and what they write of their own character is theirs. PL9's block 4 rule is as the table has it;
the cards' blocks are held to the measured sizes (§7.4, §7.8).

Shipped profiles also pass a **spoiler review** when written (§12.4 item 7): a second reader reads every
prompt-facing field and seed against what the character holds at each stage where it renders, and against the
author's own export, and `eldennet-engine kb-draft --check` finds no ≥ 6-word overlap. Output guards stay unchanged for
every profile: sanitizer, banned and safety words, amnesia, the contract (non-disableable, ARCH §11.6); none checks
spoilers (O86).

**Tests.**

- **Unit:** resolution order (persona > character > card > fallback; a bar binding only while its bar shows; an
  unverified or disagreeing binding resolves as if absent; built-in rule (f)); layer merge and field precedence; subject
  rotation (pure, identical on replay, consecutive per tick, an empty list renders no subject clause); draft JSON
  validation.
- **Prompt snapshots** (golden files, updated only by `eldennet-engine golden update`): the character block at each
  `gates` state, byte-stable; block 4 with and without `instructions`; the autonomy task with a subject; the generic
  call block with a subject.
- **Lints:** PL1–PL12 (PL7 retired) each with a failing fixture, shipped and player variants; W5's subject clause (MEM
  T11).
- **Scenarios:** `character_profile.scn`, `autonomy_subjects.scn`, `player_profiles.scn` and `roster_talk.scn` (a CI character converses, remembers the Tarnished and another CI character, and resolves by id on a second form; §9.6); the bundle scan with canary profiles (§4.7).
- **Draft helper** (mock LLM): a draft sentence holding a proper noun that neither the notes nor the current text give
  is dropped without a mark; a draft with a safety hit is discarded; nothing is written without Save; a draft is refused
  while the gate forbids network, or after 20 in a session.

---

## 5. Conversation UX (DESIGN §8.1, §8.6, §8.7)

Since O45 every NPC with a profile converses. In this section *persona* reads *profiled NPC* (a persona or a verified character binding) except where a rule names stages, `beckon` or the stage track; for a character, `stage.chat` reads allowed and the +1/+2/+3 bits apply only where its flag block is verified (DESIGN §7.8). Rule 6's call-out keeps cards only.

### 5.1 Hotkey, hint and marker

*2026-11-28, O152:* the default talk key is `V` (WHY§706: `T` sorts items in the game's menus), provisional until the
twenty-second read round and the game's key tables confirm it; the hint and the header name the key as bound, so
"[T] Speak" below reads "[V] Speak" by default.
*2026-11-29, O153:* the default is `B`, free in every layout's field and menus (WHY§741), so "[T] Speak" below reads
"[B] Speak" by default.

- **Talk key:** rebindable. The default is chosen in S4 from keys the default ER layout leaves free (candidate `T`). *2026-11-21, O94:* one key with no modifier, `T` by default (no published default layout binds it, WHY§277); S4 checks it in game, and if the game uses `T`, the default becomes another single key S4 finds free. Our hotkeys (talk, F11, Tab while a page shows; the menu's F5 is GraceUI's own) are **always masked** from the game's DirectInput reads: since GraceUI's G15 they are actions EldenNet registers with GraceUI, which masks them and keeps the player's bindings (GraceUI D77).
- The box **opens on key-down** within ≤ 50 ms (DESIGN §1.4). The first `WM_CHAR` matching the hotkey within 100 ms of opening is swallowed, so the box never starts with a stray "t" (GraceUI pairs the characters and hands them over; the swallow rule stays EldenNet's).
- **Talk hint:** "[T] Speak — Kalé" (or "[T] Call out — Godrick Soldier") under a small diamond marker above the target's head, shown whenever the key would open chat or a call-out. The core computes the target per snapshot. It changes target only after the new best has led for 500 ms, so the hint does not flicker between two NPCs. After a persona's line addressed to the Tarnished, the hint reads "[T] Answer — Kalé" for 10 s (§5.9).
- **Header:** "Speak to Kalé — heard by: Kalé", listing the personas in the speech audience (DESIGN §5.4). Other personas overhear, but while a conversation is open they never answer (§9.4's gates).
  *2026-11-21, O97:* the header's target is the conversation's partner, chosen by the target order (§5.2), and the rules'
  pick for each line the player sends. When a sent line is heard by two or more profiled NPCs that may answer it, a
  decision picks whom it addresses (§9.2, "The player's addressee"; ARCH §11.8). A pick other than the header's target
  moves the conversation to the pick in the same box (§5.7, `retarget`), the header then naming it ("Speak to Varré —
  heard by: Kalé, Varré"), and only the addressee answers; the target marker follows the partner. The others still
  overhear, and never answer on their own while a conversation is open (§9.4's gates). The box shows no word of its own
  for the move: the header's new name is the cue. *For the owner's review:* whether a moved box should also say so,
  for example with a short status line (no wording proposed here).
  *2026-12-11, O218 (proposal 0012 §3.2, §3.5):* the header goes. The input's placeholder names the partner ("Speak to
  Kalé…"), and a strip under the history names the others who hear ("Also heard by Varré"), hidden when there are
  none. A move to another addressee shows in the placeholder and in the history ("You › Varré"), which answers the
  review point above. The player may also choose the addressee: `@` at the line's start opens a list of the profiled
  NPCs who hear them, completed with Tab, and a name clicked in the history or the strip does the same; the line then
  goes to that NPC, theirs the pick over the rules', and the `@Name` prefix never reaches the model.
  *2026-12-11, O218 (g) (proposal 0012 §3.2, §3.5):* every line of the history names its speaker and its listener
  ("Kalé › You"), and the store keeps each line's listener. A line sent with no one named joins the history at once as
  "You › " while the addressee decision (§9.2) runs: a dot at 150 ms and one more every 300 ms, four at most, in the
  same row, filled once and held; at the pick the name takes their place, and a pick of another NPC moves the box as
  `@` does. The box is told "picking" when the decision is called at dispatch and "picked", with the listener, when it
  ends; with one who may answer there is no call and no dots. The decision's bound (the `decisions` slot's first-token
  time, 1.5 s cloud, 3 s local) bounds the dots too, so on cloud at most the fourth is held, for at most 0.45 s. Only
  when no profiled NPC can answer at dispatch does the row show "You" alone.
  *2026-12-11, O218 (h) (proposal 0012 §3.2, §3.5, §3.8):* the strip goes. The box's bottom row, under the input,
  names every profiled NPC who hears the player now (the speech audience, as the `@` list has them): the partner first,
  then the others in the order they came within hearing, newest last, never by distance, so that a name does not move
  under the pointer; one leaving fades out, and those after it close up only when the pointer is off the row. Each is
  a click to reply, as a name in the history is; "+N more" opens the `@` list; with no one in hearing the row is hidden
  and the placeholder says "No one hears you". On a pad, with the input empty, the D-pad's Left and Right walk the
  names and A takes one. Generic NPCs are not listed: their one reply is the call-out (§9.7), never a line of the box.
- **Pressing the key with no valid target**, or a target that fails a check, never produces generated speech:
  - a mute candidate with `hint = nothing_to_say`, or whose `dialogue` allowance is off (§1.4) → "They have nothing to say to you." (2 s); *Built for rule (e) on 2026-12-22 (WHY§1496).*
  - stage `refuse` → "(Kalé will not speak with you)";
  - a stage that stands in another region than the Tarnished's (O219's guard, §5.3) → "They have nothing to say to you." (2 s), one line of the interface's for every character;
  - asleep or senseless (§3.2) → "(Kalé is asleep.)" / "(Boc does not stir.)";
  - unsafe → "Not now: danger is near.";
  - nothing in range → no response.
  *Since 2026-12-24 (engine 2d7b0afb, WHY§1744):* whatever the screen says or doesn't, the log has one line for each press: what
  came of it in a word, and whom it was for, or the nearest character's row when it was for no one.

*Since 2026-11-22 (WHY§438, WHY§441, WHY§442; built with the first conversation, S11.3 and S11.4.c):* the box's first
frame went to GraceUI 1 ms after the talk key on the fake game. Tab, the skip key, is masked from the game whenever it
is bound, not only while a page shows, since GraceUI's hotkeys have no pause: S4 checks the game does not need it. A
refused or not-now box toasts "Chat cannot take the keyboard just now.", which does not yet name the holder.

*2026-12-25 (engine 87110fc1, WHY§1816):* the talk and skip keys are EldenNet's only where somebody can be talked with: in a
world played alone, with the HUD up. At the title, where a character is named, over a loading screen, in the game's own
menus, a shop and the map, and in multiplayer, they are paused (GraceUI's D280) and the game gets them, the pad's chord
too. The player's bindings stay, and GraceUI's Hotkeys page says that they are paused.

*2026-12-25, O253 (WHY§1818):* the box goes with the line it sends, and the reply comes as subtitles. The talk stays open
without it: the hint shows the talk key once nothing is said or on its way, the key brings the box back on the same talk,
and an idle talk ends as before. `chat.stay` (off) keeps the box. A box that goes hands the keyboard and the mouse back to
the game with the line.

*2026-12-25, O255 (engine 71b10f9f, WHY§1848):* with nobody to speak to and nobody to call out to, the key opens the box
all the same, with no name in it ("Speak to whoever hears you", or "No one hears you"). Beside a mute person it opens too. The line sent goes to whoever is
picked then (§5.2); one that nobody can hear comes back into the box with "No one is near enough to hear you.", or beside
a mute person "They have nothing to say to you.". Danger, a talk of the game's own and a guarded stage hold it shut as before.

*2026-12-24 (engine 2d7b0afb, WHY§1738):* when another window comes in front, the box stays on the screen with its words and
holds neither keyboard nor mouse; back in the game it has both again. Danger, a loading screen and another holder still
close it, its draft kept.

*2026-12-11, O218 (proposal 0012 §3.7 to §3.9; amends O113 for the box):* opened by the talk key, the box takes the
mouse while it is open, its pointer starting at the input row's right end, never at the screen's centre. Names and
buttons are clicked; a click outside the box does nothing and no click reaches the game. Ctrl held hides the pointer and
gives the mouse back to the camera until it is let go; the keyboard stays the box's. Opened by the pad chord, it takes
the keyboard and the pad alone and shows no pointer. The box is moved by dragging and resized from a corner, attaches to
the screen's edges, never goes past them, and opens again where it was left; a reset button ("Reset Chatbox position
to default") and a gear's sheet of its settings sit at the input row's right end. These need GraceUI's ABI 1.19 (the
pointer's start, the mouse dropped and taken back within a hold, the pointer's shape).
*2026-12-12, as built (WHY§1288):* a click is a left press and its release on the same thing; only names of NPCs who
hear the player now can be clicked, and one clicked replaces the address the line starts with; "+N more" lists every
name in hearing; the wheel scrolls three rows a notch. The drag, the corners, Reset and the gear come next.

*2026-12-12, as built (WHY§1289):* a press within 14 px of a corner resizes the box from it, before anything else
there; a press elsewhere on its ground moves it; it snaps to the screen's edges and centre line within 16 px and is
kept where it is let go, as its centre's fractions and the edges it is attached to. Reset, a 32 px button before the
gear's place, shows while it is away. The gear and the hover come next.

*2026-12-12, as built (WHY§1290, WHY§1291):* a name that can be clicked brightens and is underlined under the pointer, a
button is tinted, and the names, Reset and the gear show a tooltip after 400 ms. The gear, or the pad's Y, opens a sheet
above the box's right end (below it when there is no room): the five settings as steppers and buttons, and Reset; the
D-pad or the arrows walk and step it, A or Enter toggles or resets, and Esc, B, Y, the gear or a press outside closes it,
the box staying open. Each step applies at once.

### 5.2 Target order with arming (DESIGN §8.1)

0. **A persona whose line addressed to the Tarnished showed ≤ 10 s ago** → answer it (the conversation opens with `opened_by = Npc`, §5.9).
1. **A native talk menu with persona X is open** (`NativeTalkStarted` with X, at any confidence). The key **arms** chat for X: the hint reads "Speak to Kalé next". When the native talk ends, the box opens on X as soon as the gates pass (before S3, that means 3 s free of `PopupMenu` and the talk camera, §5.8). The arm is dropped silently 10 s after the native talk ends, on Esc, on a second key press, or if the player is more than 8 m from X.
2. **A persona whose native talk ended ≤ 10 s ago.**
3. **The lock-on target**, if it is a persona. Whether friendly NPCs can be locked on to is open (ER03 §7E); if not, this rule never fires.
4. **A persona within a 25° cone of the camera's forward vector and ≤ 8 m.** Score = `angle/25 + dist/8`; lowest wins; ties go to the one facing the player, then the lower handle (P1 §5.1). Without the `camera` group this rule is skipped.
5. **The nearest persona ≤ 5 m.**
6. **A card with `replies`, by lock-on or by cone ≤ 20 m** → the call-out (§9.7). A non-hostile character converses through rules 0–5 (O45).

*2026-11-21, O97:* the target this order gives is the header's target, the rules' pick for the addressee of each line
the player sends (§5.1, §9.2).

*Since 2026-12-04, as built (v0.4 slice 4; WHY§851):* rule 0 answers the line in place. The own line was committed when
it showed (its `NpcSaid` with no conversation), so the conversation it opens only carries it, as the first Persona turn
of block 6 and the first line of the history strip, and it still asks S3's observer, as every opening does.

*2026-12-19, as built (WHY§1350):* between rules 3 and 4, **rule 3a**: the character the game's own offer to act is with
(the snapshot's `ui.offer_at_hand`), while the offer is on screen or its showing was not read, if the identity resolves it
to a persona. The talk key then speaks to whom the game's own prompt is at.

*2026-12-23, as built (O242; engine acb47095):* rules 3 to 5 ask those with a body first. With none of them there, a
companion at a lit grace is taken by the same cone and ring. The one who travels with the Tarnished comes after rule 6:
the key opens the box on them only where there is nobody to speak to and nobody to call out to, and they never have a
hint, which would stand on the screen for good. *2026-12-24 (O245; engine e809458f):* one who visits is never called: the
key passes it by until its line has been said, and then rule 0 answers it for as long as it stays, with the hint
"Answer". In a talk with a companion nobody else is listed as hearing (they do not
hear it, §1.1 of the memory document); from a talk with a person, `@` or the addressee decision can turn to a companion.

*2026-12-25, as built (O255; engine 71b10f9f; WHY§1848):* when none of these gives anybody, the box opens with nobody in it
and the line itself is given a listener. In earshot (16 m, and `range.talk_m` for those in view):
nobody, the line comes back; one, it is theirs with no call;
several, the target selector picks by the line, whom the Tarnished looks at, whom they last spoke with and how far each
stands, in SkyrimNet's order of signs. A name that `@` gives decides at once. Without a usable answer: the one looked at, else
the one parted from within the idle time, else the nearest. The same signs go to the call when a line is sent in an open talk.
This box closes after 120 s without a line or any typing, as a talk's does (WHY§1907).

*2026-12-26, as built (WHY§1988, WHY§2013):* the talking range is 25 m (`range.talk_m`, 3 to 30), beyond 8 m only for
those in view. Rules 0 to 6 keep their distances. After them, and before the one who travels along, the key takes the
one the Tarnished looks at who would hear a typed line now (within 16 m, or in view and within `range.talk_m`): with a
companion there was always somebody, so the box with nobody in it, which finds everyone who hears, was never reached.

Mute candidates (a persona at a `mute` stage, a resolved mute with `hint = nothing_to_say`, or a persona or card whose `dialogue` allowance is off, §1.4) take part in rules 3–6 only to produce the hint line; one whose allowance is off shows "They have nothing to say to you." (§5.1). While resting (flag 9000, verified) or in the Roundtable (SpEffect 9621), rule 5 accepts targets out to 8 m, the reach rule 4 already has (DESIGN §8.1).

### 5.3 Conversable predicate

```cpp
enum class NotConversable { Dead, Asleep, Muted, Stage, Hostile, RecentlyAttacked, NativeTalk, Busy, Unavailable, Away };

// std::nullopt when the persona may talk; otherwise the first check that fails, in this order.
std::optional<NotConversable> conversable(const PersonaView& p, const WorldModel& w, Ms now) {
    using enum NotConversable;
    if (!p.alive || p.chr.dead) return Dead;
    // asleep or senseless; `unknown` talks (§3.2); toast per §5.9
    if (p.conscious().is_down()) return Asleep;
    if (!p.resolved.may_speak || !p.row_ok || w.pack == PackState::Failed) return Muted;
    if (!p.allow.dialogue) return Muted;                                   // the resolved allowance (§1.4)
    if (p.stage.chat != Chat::Allowed) return Stage;                       // §5.1's hint names the stage's `chat`
    if (w.region && p.stage.at != "here" && p.stage.at != *w.region) return Away;  // O219; `at` inherits
    if (teams::is_hostile(p.chr.team)) return Hostile;
    if (p.state_bits_set({1, 2, 3}, VerifiedOnly)) return Hostile;         // ER04 §4.5
    if (now - p.last_attacked_by_player < 30'000) return RecentlyAttacked;
    if (w.native_talk_within(p.pos, 8.0)) return NativeTalk;
    if (p.form == Form::Summon || w.holds_boss_bar(p.handle)) return Busy;
    if (!w.caps.conversation) return Unavailable;                          // DESIGN §4.4
    return std::nullopt;
}
```

`caps.conversation` requires the `session`, `world`, `player`, `flags`, `ui`, `place` and `params` groups. Without `flags`, named chat is off and barks stay on (DESIGN §4.4).

*2026-12-18, O219 (WHY§1322, WHY§1323):* `Away` is the talk guard. While the Tarnished's region is known (the flag
state's, O198) and is not the region the active stage gives (`at`, inherited; never `here`), the persona does not
talk: the talk key shows §5.1's hint line, and its own lines are held as a refusing stage's are. An unknown region
never refuses, so in game the guard waits on the place map (S2); a conversation already open is not cut by it. When
the place map is built, a place on a region's border may count for both regions, and the guard takes `at` in either;
the stages near a border that tracks §32 lists are held against the map then.

*Later (2026-12-23; WHY§1648, WHY§1652):* the stages near a border were held against the regions as the maps give them,
and no stage needs two, so `at` stays one key. What the guard does where a later stage's flag can't be read is O236.

### 5.4 Safe-context predicate and danger

```cpp
enum class Unsafe { NotActive, Player, Boss, Combat, Hostiles, Menu };

// std::nullopt when `safe_context` holds; otherwise the first check that fails, in this order.
std::optional<Unsafe> safe_context(const WorldModel& w) {
    using enum Unsafe;
    if (w.level < Level::L3 || w.state != Lifecycle::InWorld) return NotActive;  // not dormant or loading
    if (w.player.dead || w.player.riding) return Player;
    if (w.boss.active) return Boss;
    if (w.player_in_combat) return Combat;                                 // DESIGN §5.3; never waived
    const bool sheltered = w.flag_verified("rest") || w.player.roundtable; // flag 9000 / SpEffect 9621
    if (!sheltered) {                                                      // sheltered waives only the distance checks
        if (w.engaged_hostile_within(25.0, 0.6)) return Hostiles;
        if (w.hostile_within(12.0)) return Hostiles;
        if (!w.caps.combat && w.hostile_within(25.0)) return Hostiles;     // stricter (DESIGN §4.4)
    }
    if (w.ui.hud != Hud::Default || w.ui.banner) return Menu;              // §5.8 before S3
    return std::nullopt;
}
```

**Danger** is the first step at which `safe_context` fails while the box is open, or `PlayerDied`, or player HP dropping. The box **closes at once**. Input is released in the same step, and the draft is kept for 60 s (per target). The toast reads "The moment has passed." (P3 §5.2). Pages already being shown keep pacing, because `Engaged` interrupts `chat_input` but not conversation output (DESIGN §6.5). If danger lasts 10 s, the conversation ends with `danger`. Pressing the talk key after danger clears reopens the box on the same target with the draft.

*Since 2026-11-22 (WHY§419, WHY§400; built with the first conversation, S11.3):* every failing clause closes the box at
once, but only a threat (`Player`, `Boss`, `Combat`, `Hostiles`, or HP dropping) counts towards the 10 s. `Menu` holds
the pages instead (§5.8's 30 s), and `NotActive` leaves the conversation to its idle timer; an unknown HUD state reads
as hidden. The overlay answers the core's close with the draft, so it is kept whichever side closed.

*Since 2026-11-22 (O108):* a banner fails the Menu clause for opening the box only. An open box stays open over a
banner, its pages held, as §10.2's banner row says; danger still closes it at once.

*2026-12-24 (WHY§1822, engine ebd92195):* a line sent that still waits (§6.3, a pick, a gap in the readings) when the
conversation ends is part of the draft: the next box with that character opens with it, before what was typed since,
within the same 60 s, and nothing sends it but the player. A conversation that ends after 10 s without readings says
"The talk ends here: EldenNet can't read the game just now. Anything you typed is kept for a minute."

*Since 2026-12-22 (engine ca620b5c, WHY§1584):* the danger EldenNet claims to GraceUI, which closes every view, is narrower and is the
core's own word: the player dead, a boss, locked on, in combat, an engaged hostile within 25 m while not sheltered, or
health lost in the last 3 s. Riding and a hostile that is only near close the box and leave the menu alone, since the
menu is also where a player turns EldenNet off.

### 5.5 Input capture and release

- **On open** (same step): ask GraceUI for input with `request_input`, which answers at once: `granted`, `refused` naming the holder (the box stays shut, with a status toast), or `not_now` with the reason (GraceUI D77). GraceUI applies the rules below to every holder.
  - DirectInput keyboard and mouse: `GetDeviceState` results are zeroed, which is how the game reads both devices (ER02 §7.2). If S4 finds the game also reads buffered input through `GetDeviceData`, the same detour pattern drops those events; otherwise that function is not hooked.
  - `XInputGetState` returns a neutral pad, with the packet number bumped once so the game sees a change.
  - ImGui draws its own cursor (`MouseDrawCursor`). *2026-11-20:* GraceUI draws its own pointer, the Grace pointer, for every holder that takes the mouse (its G31 and D178); EldenNet's headless Dear ImGui draws none (`MouseDrawCursor` false). Text arrives through the window messages GraceUI's filter receives, surrogates paired. There is **no game-code hook** (DESIGN §8.1, J1 #14).
- **Held keys:** keys (and pad buttons) down at the moment of release stay masked, each one until it goes up.
- **Release on:** Esc; the box closing for any reason; window focus loss; **2 s without an overlay render** (GraceUI's watchdog on the last present); danger; loading; dormant; any core or overlay fault (`ffi_guard` calls `release_input` first, then reports) (P2 R7); and the player's exit, which GraceUI never lets a holder capture (a second menu-key press, or Escape held 1 s; GraceUI D77).
- **Camera drift:** if S4 shows the camera still moves while mouse input is zeroed, the rule becomes "chat opens only while the player is standing still" (DESIGN §8.1). There is never a game-predicate hook.

### 5.6 Gamepad gesture (pending S4, O11)

- **Gesture:** hold View + D-pad Up for 0.4 s. It opens the box and calls `ISteamUtils::ShowFloatingGamepadTextInput` (single line) positioned over the input field. The call goes through the flat API of the `steam_api64.dll` the game has already loaded, from the effect shell on T6; it is never a game-code call (DESIGN R2) and it does not block. Steam delivers the text as keystrokes. XInput is neutral while the box is open. B or the keyboard's dismiss closes the box like Esc. *2026-11-21:* approved by the owner as GraceUI's proposal 0005 (O95), which GraceUI builds.
- **Chord masking:** while D-pad Up has been held for ≥ 150 ms, View is masked from the game until the chord resolves. If the chord completes, View is never delivered. If D-pad Up is released first, a masked View press is replayed as a short tap. The first D-pad Up press still reaches the game (one spell switch). S4 confirms the chord or picks another (§14 item 2).
- **If S4 fails:** pad players have no typing path in v1. The intent list is v1.1 (O11).

*Since 2026-11-22 (WHY§364 (6), WHY§437; built with the first conversation, S11.4.c):* the chord is GraceUI's D204, D-pad
Up held first, then View, registered on the talk hotkey behind `has_cap("pad-chords")`, with GraceUI's masking and
replay; the order above is GraceUI's. The Steam floating keyboard is not built in v0.2. The talk hotkey cannot say
whether the key or the chord fired it, so the opening's swallowed character is armed either way, harmless after a chord.

*2026-11-28 (GraceUI D276, DESIGN R2's dated note):* the box opens the keyboard through GraceUI's `pad_keyboard` with
mode GRACEUI_PAD_KEYBOARD_LINE, from EldenNet's own thread when the field begins editing from the pad, its holder
asking for the keyboard; EldenNet calls no Steam function itself. GRACEUI_UNAVAILABLE (off a Deck or Big Picture)
leaves the box as it is, and GraceUI closes the keyboard whenever the holder ends.

*2026-12-24 (built, engine 59b1c438; WHY§1786):* as the note above, and more. Steam takes its keyboard away at its Enter, so A on
the empty line asks for it again; with words in the line A sends them. Where Steam shows none, the empty line says "Type
on a keyboard, or play in Steam's Big Picture" in place of its own words, and A asks once more. The hints at the box's
foot are the pad's buttons while the pad is what the player uses (A Send or Type, B Close, LB Earlier, Y Settings), and
the keys' once a key is pressed without Steam's keyboard. The call-out's box does the same. Each answer is a Debug line,
`chat what=keyboard status=N`. A look on a Deck is still to come.

### 5.7 Ending a conversation (DESIGN §8.6)

| Trigger | Behaviour | Reason |
|---|---|---|
| Esc with no page pending | End after the current page | `closed` |
| Esc while a reply is pending | First Esc: the box closes and the reply finishes pacing, then the conversation ends. A second Esc ends it at once; unshown text is dropped | `closed` |
| > 12 m for 2 s | End; unshown text dropped | `walked_away` |
| Danger | Box closes; ends if danger lasts 10 s | `danger` |
| Loading, death, dormant | End at once | `travel` / `death` / `dormant` |
| Target dead, hostile, at a muted or refusing stage, or unresolvable for 2 s | End at once | `npc_state` |
| Native talk with this NPC | End at once; unshown dropped | `native_talk` |
| 120 s without a player line (the timer pauses while `Held`). *2026-12-25 (WHY§1907; engine 4747801e):* counted from the last line or the last typing | End | `idle` |
| Talk key on a different conversable persona | End after the current page, then open the new one | `retarget` |
| *2026-11-21, O97:* the addressee decision picks another profiled NPC for the player's line (§5.1, §9.2) | End after the current page; the line opens a conversation with the pick at once, in the same box (`opened_by = Player`), as its first player line | `retarget` |
| *2026-12-12, O218 (proposal 0012 §3.5; WHY§1286):* the player sends a line `@` addressed to another profiled NPC who hears | End after the current page; the line, without the name, opens a conversation with them at once, in the same box, as its first player line, and the box holds no draft. One who no longer hears is not spoken to: the line goes back to the input with "… cannot hear you now." | `retarget` |
| A required group trips (`flags`, `ui`, `params`) | End at once, with the group's toast | `degraded` |
| Core or overlay fault | End at once; input released | `fault` |

On end:
1. write `ConversationEnded{reason}` and update facts;
2. queue a memory job if there were ≥ 1 player line, more than a greeting, and ≥ 2 committed lines (DESIGN §8.6);
3. advance the input epoch and set `barks_quiet_until = now + 3 s`.

F5 does not open the menu while a conversation is open: its first press shows GraceUI's notice that the conversation
has the controls, and a second within 2 s ends the conversation by the close routine (the player's exit; GraceUI D77,
D281).

*Since 2026-11-22 (WHY§437; built with the first conversation, S11.4.c):* the core ends at once on a second Esc, but
the press cannot reach EldenNet yet: with the box closed nothing holds input, and GraceUI takes no hotkey on Escape
(roadmap S11.4.d). A content load that changes the index or the records ends an open conversation with `fault` and no
toast (WHY§423, §427).

*Since 2026-11-23 (WHY§461; the owner, GraceUI's G39 (c)):* there is no second Esc. The table's row "Esc while a reply
is pending" keeps its first half only: Esc closes the box and the reply finishes pacing, then the conversation ends.
Esc and the pad act on the box only while it is open (Enter sends the line, Esc cancels and closes); once the box has
closed or the reply is out, both are the game's again, and no press stops a reply that is pacing.

### 5.8 Native-talk coexistence (DESIGN §8.7)

**Native talk always wins.** Chat cannot open with native talk active within 8 m. Own-initiative lines follow the rules below and DESIGN §8.9.

| Situation | Before S3 (fail closed) | After S3 validates the observer (≥ 95% precision) |
|---|---|---|
| Opening chat | Needs `hud == Default`, ≥ 3 s free of `PopupMenu` and the talk camera, and ≥ 3 s since this persona's `PersonaApproached` (time for a menu-less greeting to play) | Needs no native talk ≤ 8 m |
| Native talk starts with our partner | `hud == PopupMenu` or the talk camera while the partner is ≤ 3 m → end, `native_talk` | `NativeTalkStarted{persona == partner}` → end. A line of theirs that nobody asked for (no pop-up, no talk camera, no menu, and our box open) → **hold** (WHY§1768) |
| Native talk starts with someone else ≤ 20 m | Treated as "with our partner" if the partner is ≤ 3 m, else **hold** | **Hold** |
| Persona own-initiative lines | None | Rules 1–3 of DESIGN §8.9: no native talk or scripted line ≤ 20 m (now or 3 s ago); for calm lines, addressed or not, `chat == allowed`, the persona not hostile and the stage's `approach` (`unknown` → after 5 s of quiet, or after the game's own line, or, where it calls again and again, after 25 s of its silence; the 5 s begin as the Tarnished comes within 10 m, and again within 8 m, and farther off only what the game is saying is waited for; WHY§1721, WHY§1745, WHY§1997); ours fades if native talk starts |
| Generic lines | Suppressed within 15 m of any persona or any non-persona `named`, `merchant`, `summon:npc` or `invader` NPC | Suppressed if native talk or a scripted line ≤ 20 m, or an NPC of an unverified kind ≤ 20 m, those at peace who are named or merchants left out (DESIGN §9.4) |

**Hold and resume:** unshown pages are held and the page timer pauses. They resume 1.5 s after `NativeTalkEnded`, or are dropped after 10 s of holding. Dropped text is never committed. Our lower third sits above the native subtitle band (§10.1). Resting in the grace menu reads as `PopupMenu`, so before S3, chat while seated at a grace is blocked (§14 item 1).

*2026-12-24, S3's observer has passed (engine 2d7b0afb, WHY§1748):* for 2.7.2.0 the table's second column holds. The
game's talk is its record's speaker or its subtitle, and is over when both are done. Whose it is, the record says: the
partner's ends the conversation at any distance, another's holds the pages while it is said within 8 m (2026-12-26,
WHY§1991: one called out from farther off holds nothing), and so does a line the partner
calls out unasked while the box is open (WHY§1768). While it names nobody (a menu, an event's line), the 3 m rule stands.
One whom the record names and the snapshot doesn't list stands far off, and keeps the key from nobody. The talk key waits for the game's own talk alone and one second after it; after a talk the
player asked for, the offer's return is awaited as below. Another build starts at the first column until its own record
says so.

*2026-12-26, as built (engine 03c1ca984):* the log tells of an answer that is held back: `answer_held what= by= ms=`, with
`what` began, went_on or dropped, `by` talk (the game's own) or hidden (a menu or the like stands over the overlay), and
how long it has been held. So an answer that came late can be told from one that a model took long over.

*2026-12-19, as built (WHY§1340, WHY§1350):* before S3, native talk also counts the game's talk record naming a speaker
(`ui.talk_speaker`), as Augur's world reads it. Where the build reads the game's offer, the 3 s free of native talk start
only when the offer has gone and come back after the talk (the NPC's own menu follows the record's rest, and the offer
returns once the player may act), or 5 s after the talk if it never comes back. A build that places no HUD state
(2.7.2.0) still fails closed on `hud == Default`.

*2026-12-19, as built (WHY§1359):* a gate closed on a lost snapshot alone (ARCH §5.1) holds the conversation instead of
ending it as dormant. The live request is cancelled; a reply with a page up ends there, one with none shown is asked
for again when the gate reopens; a pick of the addressee goes to the header's target then; a line typed meanwhile
waits. Held past 10 s, or once another clause of the gate fails, it ends as dormant; a death, the chat turned off or a
degraded group end it at once. Its timers move on by the time held.

### 5.9 Speaking up (DESIGN §8.9)

A persona may start a line to the Tarnished itself: a greeting, quest business (MEM §12.14), a news cue riding on a greeting (MEM §12.13) or an autonomy line (§9.9). Every such line is admitted by the scheduler (§9.4) and is limited only by pacing and allowances (O31, O39). EldenNet stays read-only: the line draws the Tarnished in, and the stage moves only through the game's own talk; the line never claims to give, advance or settle anything (world-frame item 3, the hard promise lint).

- **Source:** one live line on the `dialogue` slot, with the persona's own prompt (blocks 1–5b, caches A and B unchanged) and the own-initiative task block (§7.8). Fallback: the `greet` and `beckon` seed lines at the persona's stage when the line was asked, 3 lines each, our words, never naming the business: the persona's `[seed]`, stage-neutral, unless a stage where those would be wrong sets its own `seed`, which the later stages keep (§3.2; P21 §3, WHY§1227). A news cue has no seed: if the live line fails, the greeting seed plays and the cue is not spent.
- **Range and preparation:** a line addressed to the Tarnished is asked for and said within `range.talk_m` (default 25 m, bounds 3–30 m), and beyond 8 m only by somebody in view (2026-12-26, WHY§1988), under the reservation rule (§9.4). A prepared line stays valid for up to 30 s once ready while its motive, the stage and the known set are unchanged and the Tarnished stays within `range.talk_m + 4 m` (the gates are checked again at display); otherwise it is discarded. A motive is armed while its own conditions hold (for `stage_talk`, `beckons(P, now)`) and its cooldown key is free. An armed motive sends at most one request per edge: the persona noticing the Tarnished, whom it did not before, `CameNear{P, Tarnished}` firing with no line ready, and, for `stage_talk` only, a new stage becoming active while the Tarnished is in range or P's autonomy tick (a greeting is sent only as they are noticed or on `CameNear`, §9.8). A ready line shows at once while the persona still notices them; out of view beyond 8 m it waits for the next look. After an unshown discard, being noticed again sends nothing more for that cooldown key until a line for it has shown, so the next request comes on `CameNear` or, for `stage_talk`, a new stage or a tick. So a Tarnished lingering there, or crossing its edge back and forth, costs at most one unshown call per key between shown lines, apart from one that a gate or a cancellation stops after it is sent.
- **The request yields.** It is cancelled by any input epoch (a box opening), by native talk or a scripted line starting within 20 m, and by a conversation opening. The player's own `Submit` cancels it first, so it never delays a reply (ARCH C9 keeps "at most one dialogue request in flight").
- **Display:** a persona line addressed to the Tarnished is one lower-third page (≤ 20 words), the speaker's name in muted gold, plus the label when labels are on (§10.1). A persona line not addressed to the Tarnished (an autonomy remark, an exchange line, a combat line) shows as a label and a feed line, like a bark, with the persona's name in the feed. Commit on display, as for every line (§8.7).
- **Answering:** for 10 s (the arm window) the talk hint reads "[T] Answer — Kalé" (§5.1). Pressing the key opens a conversation by target rule 0 (§5.2) with `opened_by = Npc(line)` (§6.1), and the line is its first NPC turn in block 6.
- **Unanswered:** the line is a stored `NpcSaid{conv: None}`. It is no meeting, folds no `world_seen` and moves no `met_count` (MEM §2.2); it enters the persona's own recent lines (block 6c) and its memory job as a "said unasked" note (MEM §2.6, §4.3).
- **Asleep or senseless:** a persona whose `state` is `asleep` or `senseless` (§3.2) starts no line, and the talk key shows a status toast instead of opening chat: "(Kalé is asleep.)" / "(Boc does not stir.)". A persona whose `state` is `unknown` (§3.6) starts no line either, but chat is unaffected.


*Since 2026-12-04, as built (v0.4 slice 4; WHY§846 to §854):* own lines run inside the bark scheduler, sharing its pacer,
gates and triggers (`greet_player`, `stage_talk`, `autonomy`, each live then seed, on the Autonomous class), one line at
a time for all personas, the nearest persona's motive first, stage talk before a greeting before autonomy. Their calls
carry `OwnInitiative` and the input epoch they were made at (WHY§849). The prompt is blocks 1 to 9 with the own-line
task (`11_unasked.j2`, 120 tokens) in block 11's place, no block 10 and no Recall ask: at most 3,360 tokens (WHY§854);
the Source line above, blocks 1 to 5b, is the design's earlier form. A line with nothing left after the speech
pipeline is its seed, never regenerated or deflected. An unshown line blocks ring entry for its cooldown key alone
(WHY§850); a ready greeting is not discarded on a stage change. Not built yet: block 6 (c)'s "said unasked" note, the
news cue on a greeting, and the label for an addressed line (it shows on the page only). Nothing plays in game until
S3's observer and S6's verified flags (WHY§853).
---

## 6. Conversation state machine

### 6.1 States and transitions

`ConvState` covers the reply. The box (`Shown{draft}` / `Hidden{draft}`) is an orthogonal flag, because danger hides the box while pages keep pacing.

```mermaid
stateDiagram-v2
  [*] --> Closed
  Closed --> Open: OpenChat(target), conversable and safe
  Closed --> Open: Answer(line) ≤ 10 s, conversable and safe
  Open --> Awaiting: Submit(text) / pick the addressee (§9.2), commit PlayerSaid, send request
  Awaiting --> Awaiting: first token 6 s (10 s local) / fallback model once
  Awaiting --> Streaming: first page sealed and PageShown(idx 0)
  Awaiting --> Open: 20 s total / "…" page (uncommitted) + toast
  Streaming --> Paging: stream done
  Streaming --> Awaiting: Submit / cut off after the current page, new request
  Paging --> Awaiting: Submit / cut off after the current page, new request
  Paging --> Open: last page hold ended / dispatch queued line if any
  Awaiting --> Held: native talk ≤ 20 m or overlay hidden
  Streaming --> Held: native talk ≤ 20 m or overlay hidden
  Paging --> Held: native talk ≤ 20 m or overlay hidden
  Held --> Streaming: resume (1.5 s after native talk, or visible again)
  Held --> Paging: resume
  Held --> Open: 10 s (native) or 30 s (hidden) / drop unshown
  Open --> Ending: end trigger (§5.7)
  Awaiting --> Ending: end trigger
  Streaming --> Ending: end trigger
  Paging --> Ending: end trigger
  Held --> Ending: end trigger
  Ending --> Closed: current page done (closed/retarget) or at once / ConversationEnded
```

*2026-11-21, O97:* a line dispatched (at Submit, or from the queued slot, §6.3) while two or more profiled NPCs may
answer it waits in `Awaiting` for the addressee decision (§9.2) before `PlayerSaid` is committed and its request sent.
A pick of another NPC ends this conversation with `retarget` after its current page (§5.7) and opens one with the pick,
in `Awaiting`, with the line as its first player line and the box kept open; the speaker card (§6.2) waits for the pick
and names it.

```cpp
struct Conversation {
    ConvId id; PersonaId persona; ChrHandle handle; Ms opened_at;
    ConvState state; BoxState boxed;            // Shown | Hidden{reason}
    std::string draft;
    std::optional<std::string> queued;          // one replaceable slot (§6.3)
    std::optional<Reply> reply;                 // req, pages, shown_upto, cut_off, fallback_used, regen_used
    std::optional<Ms> danger_since, far_since; Ms last_player_line;
    std::array<std::uint8_t, 3> tic_counts{};   // one count per tic (≤ 3, §3.1)
    std::optional<std::uint8_t> last_opener; std::uint8_t name_uses = 0;
    std::vector<ContextLine> shown_context;     // block 7/9 lines shown, for the memory job (DESIGN §10.3)
    Opener opened_by;                           // Player | Npc(LineId): a persona's line answered within 10 s (§5.9)
    std::optional<Cue> cue;                     // reaction cue, offered until a reply carrying it displays (MEM §12.13)
    bool cue_spent = false;
};
```

### 6.2 Timers

| Timer | Value | Effect |
|---|---|---|
| Speaker card | 350 ms in `Awaiting` with nothing shown | "Kalé …" pulses (opacity 60–100% at 1.2 Hz), never committed |
| First token | 6 s cloud, 10 s local | One silent switch to the fallback model |
| Total | 20 s from Submit | "…" page (uncommitted) + toast "No answer: provider timed out"; back to `Open` |
| Lint regeneration | Shares the 20 s total; fresh first-token timer | §8.4 |
| Page fill wait | 250 ms (page 1 only) | §8.6 |
| Walk-away | > 12 m for 2 s | End |
| Danger | 10 s | End |
| Native hold | Resume 1.5 s after the end; drop at 10 s | §5.8 |
| Hidden hold | Drop at 30 s (Conversation class expiry, DESIGN §9.4) | ESC menu, banner, `HideAll` |
| Idle | 120 s without a player line, or since the last typing (WHY§1907) | End |
| Arm | 10 s after native talk ends | Disarm |
| Draft keep | 60 s per target | Restored on reopen |
| Quiet barks | 3 s after the end | Scheduler gate |

*2026-12-26, as built (O277; WHY§2022):* where the Tarnished has a voice of their own, a line sent is said aloud, and
the answer's first page waits until it has ended. The 20 s of the total start again at that moment, so an answer that
came in time behind a long line isn't late. In combat nothing waits for it.

### 6.3 Queue, don't cancel (DESIGN §8.2)

- **In `Awaiting` or `Held`** (nothing of this reply shown yet), Enter puts the line in the one `queued` slot. A later Enter replaces it, and a replaced line is discarded, never committed. The history strip shows it greyed, with "(waiting)". The queued line is **dispatched when the reply's last page starts showing**, so generation overlaps the reading time. `PlayerSaid` is committed at dispatch.
- **In `Streaming` or `Paging`**, Enter cuts the NPC off:
  1. the current page stays up until it has shown for at least 2.0 s, or until its own hold ends, whichever comes first;
  2. the stream is cancelled and unshown pages are dropped;
  3. `NpcSaid` is finalised with the shown pages and `cut_off = true`;
  4. the new `PlayerSaid` is committed and its request is sent at once.

  The new reply's page 1 waits for step 1. The NPC was interrupted, and it knows only what it actually said.
- Only one request is ever in flight per conversation (DESIGN §6.6).
- A line that still waits when the conversation ends comes back as the draft (§5.4's note of 2026-12-24).

### 6.4 Warm-up on approach (DESIGN §8.2, §11.1)

- `PersonaApproached` (≤ 6 m for 1 s; re-armed beyond 10 m) with the last `dialogue` request > 4 min ago and an Ollama provider → send Ollama's native keep-alive load request (no prompt tokens). Other providers do nothing.
- On `OpenChat`, prefetch the journal, facts and the previous conversation's tail from the store, and render blocks 1–5b, so Submit only renders the tail (blocks 7–11).

### 6.5 Turn sequence

```mermaid
sequenceDiagram
  participant P as Player
  participant O as Overlay
  participant C as Core
  participant S as Store
  participant N as Net/LLM
  P->>O: talk key (masked)
  O->>C: UiEvent::OpenChat
  C->>C: target, conversable, safe → box Shown, capture on, epoch += 1
  C->>S: journal, facts, previous tail
  C->>C: render blocks 1–5b
  P->>O: line + Enter
  O->>C: UiEvent::Submit(text)
  C->>S: PlayerSaid (audience frozen)
  C->>N: stream(dialogue, prompt)
  Note over O: 350 ms → speaker card
  N-->>C: tokens
  C->>C: sanitize → split → lint → seal page 1
  C->>O: UiModel page(reply r, idx 0, deadline)
  O->>C: UiEvent::PageShown(r, 0, t)
  C->>S: NpcSaid created with page 0
  C->>O: page 1 at shown_at + hold
  O->>C: PageShown(r, 1, t)
  C->>S: NpcSaid += page 1
```

---

## 7. Prompts

### 7.1 Templates and markers

- **Templates** are inja files (inja, the template engine that our own engine's `en-prompt` builds on, in C++; O84) in
  `prompts/{dialogue,callout,memory,pool,draft,decisions}/NN_*.j2`, plus `registers/*.md` and
  `dialogue/01_world_frame.md`. Templates hold layout only; persona prose comes from fields.
- **The template engine's rules** (O84; WHY§98, WHY§99, from SkyrimNet's captured prompts):
  - *Unknown names fail loudly.* A template uses only the variables and functions of one registry in code (inja 3.4 has
    no filters: a template calls `join(x, "; ")` where another engine would pipe). A name the registry does not hold is
    a lint error at load, and a render that meets one fails; it never renders as empty text.
  - *Null and missing stay apart.* A missing name is that error. A field the schema has and the file leaves unset is
    null: it tests empty, and printing it unguarded is an error (the lint finds one at load), so an optional field is
    always guarded and an empty one leaves out its whole clause.
  - *Real booleans.* The registry types every value, and a flag is a boolean, never a string. A condition takes a
    boolean or a test (`empty(x)`, `in`), on each side of `and`, `or` and `not`; a string in a condition is an
    error, so the string `"false"` is never read as true. `default()` replaces only a null, never a missing name.
  - *A real substring test.* `x in s` on strings tests for a substring and `x in list` for a member. A `not` before a
    comparison needs parentheses (lint), since precedence there was seen to mislead.
  - *Built-ins safe on empty input.* Every filter and function is defined on an empty string or list (`capitalize("")`
    is `""`); each, with `loop.first`, `loop.last`, `loop.index0` and indexing, has a unit test, since a stock engine
    got several of them wrong.
  - *Nothing unresolved reaches a model.* A render resolves every name or fails. A failed render sends nothing, and the
    call takes the path of a failed request: its seed, silence or the "…" failure page (§8.7).
  - *One registry.* The template function reference and the lint's allowlist are generated from it, so they cannot
    drift.
  - *Records enter as quoted data.* A memory, a journal line, a KB text, a plugin's record or the Tarnished's words go
    into a prompt as text inside a labelled section, quoted where they are someone's words, and are never parsed as
    template source; an instruction written into a record stays part of the record (§11, "Injection").
  - *Examples use names no record holds.* Every example in a template uses invented names that no profile, card, KB
    entry or lexicon holds (lint), so a model cannot copy an example's name or tie into a real character's line.
- **Markers** follow SkyrimNet's conventions: `[ system ]`, `[ user ]` and `[ assistant ]` start chat messages, and
  `[ cache ]` closing a message marks a cache breakpoint (cache A after the system block, B after block 5b). The
  history is a component that emits user and assistant messages. A prompt is a folder of numbered parts
  (`NN_*.j2`) joined in order; an unnumbered file in such a folder is an error. en-prompt's README is the
  reference (`src/en-prompt/README.md` on the engine branch).
  - Providers with explicit cache control (OpenRouter cache breakpoints) get breakpoints after A, after block 5 and after B (block 5b; MEM §12.6).
  - llama.cpp gets `cache_prompt: true`.
  - Automatic-prefix providers need nothing but the order (ER06 §5.5).
- **Message assembly:** consecutive messages with the same role are merged with a blank line, for strict chat templates.
- **Token estimate:** `ceil(bytes / 3.6 × 1.15)` (P1 §5.4).

### 7.2 Render modes (SN03 §12.1 item 3)

| Mode | Used by | Contents | Stability |
|---|---|---|---|
| `self_stable` | Dialogue blocks 2–4; self-test | Identity line, `public`, `private` + the open `self` units of the knowledge file, register preset, `voice` | Byte-stable per persona × stage |
| `self_dynamic` | Blocks 7–8 | Stage `where`, `mood`, `gist`; KB lines with certainty; journal; facts; disposition (`forbid` is eval-only data and never rendered, O36, O86) | Per turn |
| `observed` | Block 9 | **The Tarnished:** body pronoun, ≤ 2 visible gear names (runtime text), condition band ("unhurt" … "barely standing"). **Another persona or character:** runtime name (a character: its `brief`) + `public.appearance` | Per snapshot. *Built 2026-12-24 (WHY§1707, WHY§1708):* the Tarnished by what is worn on the body, the weapon carried and one word for wounds; the four nearest others within 10 m on the same floor, a persona by the name the speaker has for it, else by `seen_as` |
| `brief` | Block 9's "nearby others"; the memory job's persona brief; debug | One line: runtime name, card label or speech `brief`, plus a state tag (*dead*, *a summoned spirit*, *hostile*, *on horseback*). Same-card generics are counted ("three Godrick Soldiers"). Since 2026-12-24 (engine 59b1c438, WHY§1789) speech.toml's words are said too: "a troll", "two travelling merchants"; whoever its entry makes not perceivable is left out; a spirit of which nothing else is known is "a summoned spirit"; the mount is told only while the game draws it. *On horseback* waits for D-15 | Per snapshot |

### 7.3 The dialogue prompt (DESIGN §8.3)

| # | Block | Marker | Purpose | Source fields | Cap (tokens) | Cache | Trim priority |
|---|---|---|---|---|---|---|---|
| 1 | World frame | system | How people speak here; speech only; grounding; address; words; the moment set out under "As things stand now", spoken from as it is held, with news raised unasked only when it is on the persona's mind (O28, O36) | `dialogue/01_world_frame.md` | 450 | A, shared by every persona | Never |
| 2 | Identity | system | Who you are, as a stranger would see you | `stage.identity` or the default; the `title` clause where set (O196); `public.what_they_are` where set (O193); `public.role`; `public.summary`, only where `what_they_are` is not set (WHY§963); `public.appearance` | 120 | B | Never |
| 3 | Private self | system | Interior life at this state: the first-meeting self, then the later truths that are open | `private.personality`, `claims`, `allegiance` (O193), `seeks`, `ties`, `honesty`, less what the lived layer supersedes (MEM §13.6); the open `self` units of the knowledge file, in its order, ≤ 80 words together (MEM §5.2) | 350 | B | Never (schema caps bound it) |
| 4 | Voice | system | Cadence and register; the profile's instructions last | `registers/<r>.md`; `voice.cadence`, `diction`, `deflection`, `openers`, `tics`; `instructions` ("Also: …", ≤ 70 tokens, §4.5–§4.7) | 230 | B | Never |
| 5 | Reply contract | system | Output rules (§8.1) + the empty `actions_block` (DESIGN §13) | `dialogue/05_contract.md`; `reply_words_max` | 110 | B | Never |
| 5b | As things stand now | system | The stage's `road`, then ≤ 4 lines in two parts, the affairs tied to the persona's own and the land, each grouped by certainty (MEM §12.6) | `stage.road`; known items by MEM §12.6 (tie line, world line or `heard`), in two parts, each grouped by certainty | 200 | B (last) | Never |
| — | *cache breakpoint* | | Blocks 1–5 contain no relative time and no live state; block 5b changes only with the stage, the known set and the active ties | | | | |
| 6 | Earlier and now | history | (a) the previous conversation's last ≤ 6 shown lines under a fixed header; (b) this conversation's **completed** exchanges, the Tarnished as `user` (quoted) and the NPC's shown text as `assistant`; (c) the persona's own unprompted lines (O35) | Event log (committed text only); (c) the persona's own unprompted lines, last 10 minutes, ≤ 3 | 900 | Provider prefix cache up to the last exchange | **1** (oldest first: (a) and (c), then (b), always keeping the last 2 exchanges) |
| 7 | What you know now | user | Stage and world knowledge | the since-line (MEM §12.6) and at most one reaction cue line (MEM §12.13); `where`, `mood`, `gist`; the open `known` units of the knowledge file, ≤ 4 `always` + ≤ 3 by topic (topic offers include known news not shown in 5b; the cue's own line takes one of the 3), one line per certainty: "You know", "You have heard", "You believe" (MEM §5.4, §5.5) | 280 | None | **3** (topic lines, the last first, to the block's 280; the `always` lines, the since-line and the cue are never trimmed) |
| 8 | The Tarnished, as you know them | user | Continuity | The Tarnished's own `public.summary` and `public.appearance`, when the player has written them (§4.7); journal summary; keepsakes by basis ("You saw…" / "The Tarnished told you…"); facts and disposition in words; `told_name` (told, asked or heard, MEM §2.2); the lived layer, after the disposition (MEM §13.6) | 450 | None | **2** (lowest-weight keepsakes, never the protected one) |
| 9 | Here and now | user | The scene | Place (runtime PlaceName), time word, weather word (verified only), ≤ 4 nearby others (`brief`), the Tarnished (`observed`), ≤ 3 "just now" lines visible to this persona; the "you, now" line when the persona is hurt, fighting or afflicted (O35); heard lines share the 3 "just now" slots | 210 | None | **4** (nearby others) |
| 10 | Recap | user | Answer the right line | The newest ≤ 3 player lines since the NPC last spoke, quoted (SN02 §4.3) | 120 | None | Never |
| 11 | Task | user | The ask | Name, pronoun, `reply_words_max`; tic and name-use notes; regeneration note (§8.4); the Recall ask (O181: first one line, "Recall:", what the Tarnished's line takes for granted and whether the persona's memory holds it, then the reply); empty `actions_tail` | 40 | None | Never |

Input target ≤ 2,800 tokens and hard cap 3,500 (the caps above sum to 3,460; a typical mid-game prompt is about 2,525). The cached prefix (blocks 1–5b) is ≤ 1,460 tokens. `max_tokens` is 140, temperature 0.8, and the stop sequences are `"\nThe Tarnished:"` and `"\nTarnished:"`. Reasoning is off per provider. The player's newest lines appear only in the recap until the NPC answers; then they move into history as bare dialogue, which keeps history byte-stable.

*Since 2026-12-04 (proposal 0006, M2):* past the 2,800 target the order is history, keepsakes, block 7's topic lines, then nearby. Blocks 3 and 7 take what an NPC knows from its knowledge file (`knowledge/npcs/<id>.toml`), and a memory term of that file is read once, when the conversation opens (MEM §6.5), so neither block moves within a talk for that reason.

*Since 2026-11-22 (WHY§388; built with the first conversation, S11.3):* block 2 keeps its 120 tokens and is never trimmed, and the content lint checks it whole: past its cap it is an error for shipped and test content and a warning for the player's own files. Block 11 rises to 70 tokens and carries at most one tic note, the newest, beside the reminder; the caps above now sum to 3,490. The skeleton below is written in en-prompt's own syntax as built (`[ system ]`, `[ cache ]`, `join()`; WHY§364 (9)).

*Since 2026-12-04 (O181; WHY§842):* block 11 asks first for one line beginning "Recall:" (what the Tarnished's line takes for granted, and whether the persona's memory holds it), then for the reply, in the tested wording; it rises to 130 tokens and block 6 falls to 840, so the caps still sum to 3,490 under the hard cap of 3,500. `max_tokens` is 180, the tested value (ARCH §11.4).

*Since 2026-12-25 (WHY§1855):* block 11 leaves the Recall ask out where every line since the persona's last answer only greets, thanks or takes leave (`only_courtesy`: at most eight words, no question mark and no digit, each word from a fixed list or the persona's own name).

*Since 2026-12-25 (O181's note; WHY§1870):* the Recall ask is in few words: one line, "Recall:" and the few words above that answer this, or "Recall: nothing"; after it only the spoken words. It takes about 35 tokens in place of 56.

*Since 2026-12-25 (WHY§1872):* a player who speaks of ending or hurting themselves is answered in earnest. Block 1 holds a sentence that this comes before all else; and where a line since the persona's last answer says it plainly in English (`speaks_of_own_harm`), block 11 gives a task of its own in place of everything it holds otherwise: no wit, trade or riddles, they want the player to live, and they send them to someone who can sit with them.

*Since 2026-12-26 (Lore's B148; WHY§2009, WHY§2010):* nobody in a talk can come along, lead the way, heal, embrace or
lend, and models say that they do. Where the newest line that asks for one of these is found (`asked_deed`: English
signs, which rather miss a line than take one wrongly), block 11 says on that turn alone, right before "Answer as", what
the person does instead; there are four sentences, one for each kind, and 50 tokens of room. What the player wrote goes
into the prompt as always; only the kind chooses the sentence. A deed of the persona's `does` gets none.

*Since 2026-12-25 (the owner's reading of the prompts; MEM §5.5):* block 7 gives the stage's mood as "You feel …" in a
talk's first exchange and as "When this talk began you felt …" from the second on, so that what was said since
may move it.

*Since 2026-12-25 (the owner's reading of the prompts; WHY§1861):* in a talk's first exchange block 9 adds to the
Tarnished what was otherwise at the last meeting: "At your last meeting: in other armour, carrying another weapon." It
is said only where both names are known and differ, and never to one who cannot see (MEM §12.7).

*Since 2026-12-27 (O285; proposal 0024 §3; WHY§2114):* block 9 ends with what the persona's own list in the game holds
at that moment, "The Tarnished can ask of you here: "…", "…"." It says what is there and never that they must offer it.
Each entry adds 12 tokens to the block's cap, to the target and to the hard cap, at most twelve of them, so a long list
trims nothing else. `features.offers` turns it off.

*Since 2026-12-28 (WHY§2120):* where the Tarnished puts a question again in the same words, in this talk, block 11 says
that it was answered before, once or often, and to let it show: shorter and in new words, or by asking what is behind
it. It stands before the sentence on a deed that no talk can do, and "Begin with the matter itself." stays away. A line
that asks for more or for another thing, and one that hangs on the line before it, are no question put again. The part
has 60 tokens of its own (`kAgainRoom`). A line of the persona's own (§7.8) is asked for with the last three they spoke
up with, to say another thing and begin it otherwise (`kOpenedRoom`, 120).

*Since 2027-01-01 (O287; WHY§2149):* where the persona's last reply offered or asked something, block 11 says for the
next one reply that this is said, and that the reply is the Tarnished's (`their_turn`: English signs, goods named, or the
thing that one of the persona's `seeks` would "Have" back or "Be given"). Not where the newest line asks for the offer,
its price or the persona's want, and not beside another sentence on what the turn is about: a question put again, a deed
no talk can do, lines of the game's to be told, a life in danger. It stands right before "Answer as" and has 40 tokens
of its own (`kTheirRoom`).

*Since 2026-12-05 (O193; WHY§963):* where `public.what_they_are` is set, block 2 renders it in the summary's place:
the two say much the same, the stage's road and place say where the persona is and what it is doing, and block 2
keeps its 120 tokens. The summary stays the public paragraph of the pages and of others' views. A titled persona keeps
its appearance short (Boc's block 2 was 117 tokens before O193).

*Since 2026-12-06 (O204; WHY§1054):* block 7's cap is 1,000 tokens for now (280 before), as room for the pick's ten
lines; the target rose from 2,800 to 3,520 and the hard cap from 3,500 to 4,220, by the same 720, so the wider block
trims no history sooner. The caps sum to 4,210 (§4.5; 3,490 before, with block 6 at 840 and block 11 at 130 since
O181). The hard cap and `max_tokens` come to 4,360; the server's context is the player's to set (O205). Trimming back
waits until EldenNet has an alpha (O204's later note).

*Since 2026-12-23 (O109 (b); WHY§1618):* a player's `instructions` have 70 tokens of their own. Where they stand, block
4's cap is 300, the target 3,590 and the hard cap 4,290; a shipped voice is still held to 230 without them (PL9).

*Since 2026-12-25 (O254; WHY§1819):* the prompt opens with who the person is, by name. The blocks stand in the order 2, 3,
4, 1, 5, 5b, then 6 to 11, and keep their numbers. Block 2 has no heading, so that the first words are "You are" and the
name; block 1 is headed "How people speak here:" and its first sentence no longer says "you are a person". Cache A is gone:
the breakpoints are the one after block 5 and B after 5b. The skeleton below shows the order before it. Block 2's cap is
130 for the longer names, and the caps sum to 4,220, the hard cap itself.

*Since 2026-12-25 (WHY§1842, WHY§1843):* block 4 no longer lists openers and sayings, and holds the persona's own sentence
on how they speak and their example lines where it has them. Block 5 names neither a number of words nor the trailing dots:
the limit is said once, by the task. Block 11 lends an opener or a saying now and then (§3.3).

**Skeleton** (section labels are ours and end in a colon; `[…]` lines are message markers; `{{ }}` marks fields):

```text
[system cache=A]
{{ world_frame }}

[system cache=B]
Who you are:
{{ identity_line }} {{ title_clause }} Seen as {{ public.role }}. {{ public.summary }} {{ public.appearance }}
Inside:
{{ private.personality }}
What you tell a stranger of your past: {{ private.claims }}
Wants: {{ private.seeks | join("; ") }}. Others: {{ private.ties | join("; ") }}. Honesty: {{ private.honesty }}.
{% for line in persona.self %}{{ line }}{% endfor %}
Your voice:
{{ register_preset }} {{ voice.cadence }} {{ voice.diction }} {{ voice.deflection }}
Openers you may use, at most one: {{ openers }}. Your own sayings: {{ tics }}.
How to answer:
{{ contract }}{{ actions_block }}
As things stand now:
Your own road: {{ road }}
Tied to your road, you know: {{ lines }}
Tied to your road, you have heard: {{ lines }}
Tied to your road, you believe: {{ lines }}
In the land, you know: {{ lines }}
In the land, you have heard: {{ lines }}
In the land, you believe: {{ lines }}

[history]
user: Earlier, when you last spoke with the Tarnished:
      The Tarnished: "…"   /   You: …
user: Lately you said, unasked:
assistant: …
user: The Tarnished: "…"
assistant: …

[user]
What you know now:
{{ since_line }}
{{ cue_line }}
You are {{ where }}; you feel {{ mood }}. {{ gist }}
You know: …  You have heard: …  You believe: …
The Tarnished, as you know them:
{{ tarnished_seen }} {{ told_name_line }} {{ facts_in_words }} {{ disposition_words }} {{ lived }}
{{ summary }} {{ keepsakes }}
Here and now:
{{ place }}, {{ time_word }}{{ weather_word }}. Nearby: {{ others }}. The Tarnished ({{ pronoun }}): {{ observed }}.
You, now: {{ you_now }}
Just now: {{ just_now }}
Just said to you:
The Tarnished: "{{ line }}"
Your turn:
Answer as {{ name }}, in {{ possessive }} own voice, in at most {{ n }} words.{{ notes }}{{ actions_tail }}
```

A clause whose field is empty is left out whole (§7.1); `tarnished_seen` is the Tarnished's own bio, "As anyone sees
them: …", empty when the player has written none (§4.7); it is never trimmed, and opens the block without the store too
(WHY§1503). **The lived layer** (O46; MEM §13): this journey's version
renders in block 8, after the disposition and before the summary, under the fixed line "Since then, in your own words:",
in at most 100 of the block's 450 tokens, the lowest-weight keepsakes giving way to it (MEM §13.6). Block 3 leaves out
what it supersedes: the `private.seeks` entry an aim replaces, and the first-meeting tie of a person it has a `towards`
entry for, so blocks 2–4 and cache B never grow. It is built only from cited memories and grounded inputs, and an
earlier journey's is never injected (MEM §13.3, §13.7; DESIGN §10.5).

Block 5b's two parts take one line per certainty group, and empty lines are omitted (MEM §12.6). The "You, now" line renders only when the persona is hurt, fighting or afflicted, so a calm prompt pays nothing (7–30 tokens when shown):

```text
You, now: {{ wounds }}[, in the thick of a fight][, {{ status words }}].
```

- `wounds` from `Chr.hp` with the DESIGN §5.5 bands ("unhurt", "bloodied", "badly hurt", "barely standing");
- "in the thick of a fight" when the persona is an engagement's subject or opponent (§9.11) or was struck in the last 8 s;
- status words from its own active statuses (§9.10, after S8), at most two, the most recent first;
- hostility is not rendered: a hostile persona is not conversable, and its combat lines come from seeds and pools;
- "conscious" is not rendered: an asleep or senseless NPC never speaks; "where" is already block 7's `where`.

**Self-awareness** (O35; `features.self_awareness`, default on, and the `self_awareness` allowance, §1.4). Off: no "you,
now" line (unless `status_awareness` is on, when the line carries the status words alone, §9.10), no block 6(c) and no
"said unasked" note (MEM §2.6); a generic's ring of its own lines still serves the no-repeat rule, but never enters a
prompt.

### 7.4 Call-out reply (`bark_live`, DESIGN §9.6)

| Block | Marker | Contents | Cap |
|---|---|---|---|
| Bark frame | system, cache A | Shared with pools, card and persona alike: one breath; plain words of this land; call them the Tarnished or you; 'they' and 'you'; the only names you use are the listed ones | 200 |
| Card | system, cache B | `what_they_are`, `allegiance`, `home`, `knows`, register preset, `lexicon`, the variant's `temperament` and `yields`; the hostility fact: a common fighter of this land; you meet each moment fresh; you are their foe throughout; the card's `instructions` last | 290 (≤ 220 without `instructions`) |
| Call | user | `The Tarnished calls out to you from some way off: "{{ text ≤ 80 chars }}"`; your state words (HP band, how many of your own are near); time and weather words; "Answer with one line of at most 12 words, spoken aloud, or with a single full stop, for silence." | 80 |

*2026-12-24, as measured (`test_card_prompts.cpp`; WHY§1783):* the frame and card's block take 455 to 563 tokens over all
shipped cards and variants and are held to 580, with 70 more for the player's notes; the call, with what they and one of
their own said there, takes 353 to 419 and is held to 430. The caps in the table and the sum below were set in the
design, before the frame had its rules on names and on yielding.

The prompt sums to ≤ 570 tokens (≤ 500 without `instructions`). `max_tokens` 32, temperature 0.9, 1.5 s to the first token, 3 s total (DESIGN §11.2). Output: one line. It is validated like a pool line (§9.5), with ≤ 12 words. An empty, ".", failed or late reply → an `addressed` seed. The card's `never[]` is validation data, never rendered (O36).

### 7.5 Bark pool batch (`bark_pool`, DESIGN §9.3)

```text
[system cache=A]  bark frame (as above)
[system cache=B]  card block + variant, or the character block (§4.5)
[user]
The moment: {{ trigger_words }}
{% if ctx is not empty %}Where and when: {{ region_words }}; {{ time_words }}; {{ weather_words }}.
{% else %}Speak of the moment alone.{% endif %}
Already said for this moment, so each new line is fresh: {{ last_6_lines }}
Write 16 different lines, each at most {{ words_max }} words. Return JSON: {"lines": ["…"]}
```

**Trigger words** (ours; `{{ foe }}` is "the Tarnished" for `vs:tarnished` and "an enemy" for `vs:other`, capitalised at a sentence start; §9.5):

| Trigger | `trigger_words` |
|---|---|
| `engaged` | You have just caught sight of {{ foe }} and are moving to attack. |
| `struck_hard` | {{ Foe }} has just landed a heavy blow on you. |
| `low_hp` | You are badly wounded and may not last. |
| `ally_fell` | One of your own has just been cut down near you. |
| `foe_fell` | You have just cut down {{ foe }}, or seen one of your own do it. |
| `player_fell` | The Tarnished has just fallen in front of you. |
| `foe_fled` | {{ Foe }} is running from the fight. |
| `foe_healed` | {{ Foe }} has just stopped to heal. |
| `idle` | You are at your post and not fighting; you mutter to yourself or to a comrade. |
| `greet_npc` | One of your own has just come near, and you greet them. |
| `greet_player` | The Tarnished has just come near you, and you greet them. (Characters and non-hostile cards only, §4.5.) |
| `answer:{t}` | Someone near you has just said a line like these, and you answer it: {{ the answered key's last 6 lines }} |
| `status_self:{s}` | You are suffering from {{ status_noun }}. |
| `status_plea:{s}` | You are suffering from {{ status_noun }}, and you call to your own for help. |
| `status_warn:{s}` | One of your own is suffering from {{ status_noun }}, and you warn them. |
| `status_foe:{s}` | {{ Foe }} is suffering from {{ status_noun }}. For `status_foe:deathblight`: {{ Foe }} has just dropped dead of a deathly blight. |

Status nouns (ours): frostbite, poison, rot, a bad bleed, madness, sleep (`status_warn` and `status_foe` only), a deathly blight (`status_foe` only, in its own frame above).

JSON schema output where supported, otherwise the first JSON array in the text. `max_tokens` 600, temperature 1.0. Response cap 8 KB.

### 7.6 Memory job

The prompt, schema and validation are specified in [memory-and-knowledge.md](memory-and-knowledge.md) (MEM §3). Each
profiled witness of a scene, the NPC in it and every persona or character in its lines' audience (MEM §1.2), writes its
own first-person memory of it, as schema-bound data with actor ids, deduplicated by event id (MEM §3). Its inputs are
the grounded layers its own prompts hold at its stage and nothing more (O86; proposal 0004 §8). This document supplies
three: the witness's brief (`brief` mode, plus `public.summary` and `private.honesty`), the committed lines it heard,
and, for the NPC in the conversation, `Conversation.shown_context`, which holds the exact block 7 and block 9 lines the
dialogue prompts showed (DESIGN §10.3). `shown_context` also lists the block-5b items, since-line items, world topic
offers of block 7 and the cued item (with a `cue` mark) by id, not by text (MEM §5.5, §12.7, §12.13). The lived layer's
update, and any later diary or summary job, take the same grounded inputs, never the whole file (MEM §13.3).

### 7.7 Self-test line (`selftest`, DESIGN §11.5)

- **The line:** the real dialogue templates with the Lantern-Keeper, an empty memory, a fixed scene ("a crossroads, at night"), and the recap `The Tarnished: "Which way to the nearest village?"`. Temperature 0, `max_tokens` 32. The test measures time to first token and tokens per second, then runs the full sanitizer and lint. A broken contract shows "this model ignores the reply format" as a warning, not a failure.
- **The JSON check** (`pool/90_selftest_json.j2`): ask for `{"ok": true, "word": "<any one word>"}` and parse it.
- **Words** (one rule, shared with ARCH §11.7 and DESIGN §11.5): the estimated first page is TTFT + 15 tokens ÷ tokens per second. It is *quick* at ≤ 1.6 s, *acceptable* at ≤ 3.0 s and otherwise *slow*, matching C5's cloud targets. Figures are shown beside the words.

### 7.8 Own-initiative prompts (DESIGN §8.9, §9.8)

*Persona, on `dialogue`:* blocks 1–5b (caches A and B, unchanged), block 6 part (c) only, block 7 (since-line, cue, `where`, `mood`, `gist`, KB entries chosen by the last heard line), block 8, block 9 (with "you, now" and heard lines), then the task block (≤ 120 tokens; it replaces blocks 10 and 11):

```text
Your turn, unasked:
{{ motive_line }}
Say one line{{ to_whom }}, as {{ name }}, in {{ possessive }} own voice, in at most {{ n }} words. If the moment calls for silence, answer with a single full stop.
```

`n` = 20, or a limit of their own below it (O289); `to_whom` is " to the Tarnished", " to {{ other }}" or empty, set by code from the
motive's talk target, never by the model (§9.2). *2026-11-21, O97:* or from the pair the next-speaker decision picked,
which code built (§9.2); never by the model that writes the line. Motive lines (ours, fixed; template `prompts/dialogue/11_unasked.j2`):

| Motive | `motive_line` |
|---|---|
| `greet_player` | "The Tarnished has just come near."; from beyond 8 m "The Tarnished has just come into view, some way off." |
| `stage_talk` | "The Tarnished is near, and there is a matter you would speak of with them: {{ beckon }}."; from beyond 8 m "The Tarnished is in view, some way off, and …" |
| `greet_npc` | "{{ other }} is near you." |
| `answer` | "{{ speaker }} has just said something you heard." |
| `saw_kill`, `saw_victory` | "Something has just happened near you, and you may remark on it." (since 2026-12-23, Lore's T2; "before your eyes" before it) |
| status, outside a fight | "Something is amiss, as written under "You, now" or "Just now"." |
| `autonomy` | "A moment passes, and your thoughts may turn to {{ subject }}." ("A moment passes." when the persona has no `subjects`; §4.6) |

A news cue adds no motive line: its cue line in block 7 carries it. A greeting that also carries quest business (§9.8) renders the `stage_talk` motive line alone, never both, because that line already says the Tarnished is near; so its task block is the `stage_talk` one, and the one W5 checks. Measured: Kalé's greeting task 64 tokens, the Lantern-Keeper's `stage_talk` task 96. A 20-word `beckon` (the field's maximum) gives about 114, within the 120-token cap; lint W5 still checks the largest task block each persona can produce, over every motive, every stage's `beckon` and every one of its `subjects` (in practice its longest `stage_talk` block), against the cap, because longer words can pass it. Output is sanitized and linted as a reply (§8.2, §8.3), without §8.4's regeneration or deflection and without a fallback-model retry. A lone "." is silence. A hard-lint hit in sentence 1, a provider failure or a timeout gives the motive's seed where one exists (`greet_player` and a news cue: `[seed] greet`; `stage_talk`: `[seed] beckon`), and otherwise silence; a hit in a later sentence ends the line at the previous sentence. Either way the reservation's window slot stays spent (§9.4). The whole persona prompt sums to ≤ 2,640 tokens (block 4 carries `instructions`); the autonomy task with a subject is 74–85 tokens on Kalé's and the Lantern-Keeper's lists (measured; W5 checks every subject).

*2026-12-23 (engine 2d69cc0e, WHY§1653):* the prompt also has block 6's part of the last talk, "Earlier, when you last
spoke with the Tarnished:", as the first reply of a new talk has it, so that nobody welcomes anew the one they have just
spoken with.

*2026-12-23 (O242; engine acb47095):* two motives more, of a companion who travels with the Tarnished with no body, in
Lore's words: `new_land`, "You have come with the Tarnished into a land new to this journey: {{ land }}. You may remark
on it." (with no name for it: "... new to this journey, and you may remark on it."), and `talk_ended`, "The Tarnished's
talk with {{ other }} has just ended. You heard it, and you may remark on it." The talk's last two lines stand in "Just
now:", at most the last 40 words of each; a talk nobody answered, and the game's own talks, whose lines are not kept, are
no moment: told of a talk it does not hold, a model makes one up. All that a companion says unasked is " to the
Tarnished", `autonomy` too. *2026-12-24 (O245; engine e809458f):* `visit`, whose line is the moment's `words` in the
profile, whole; one who visits has this motive alone.

*2026-12-23 (engine 2f650c6d, WHY§1625):* the template also gets the motive's name (`unasked.motive`) and what it is
about (`unasked.about`: the beckon, the subject or the other's name), so an arm of an eval may word a motive in the
template itself. The shipped wording is still `motive_line`, set by code.

*Generic autonomy, on `bark_live`:* bark frame (cache A, 200), card block (cache B, 290; a character takes the persona path since O45, DESIGN §7.8), then the call block (≤ 125):

```text
A quiet moment.{% if subject is not empty %} Your thoughts may turn to {{ subject }}.{% endif %} Your state: {{ state_words }}. Near you: {{ others }}. Just now: {{ just_now }}. You said a moment ago: "{{ ring }}".
Say one line of at most {{ bark_words_max }} words aloud, to {{ whom }} or to yourself, or a single full stop for silence.
```

*2026-12-24, as measured (`test_card_prompts.cpp`; WHY§1783):* a live line's moment and task take 105 to 295 tokens over
every card, variant and subject and are held to 300, beside the frame and card's block (§7.4).

The prompt sums to ≤ 615 tokens. "You said a moment ago" carries up to 2 of the speaker's own lines from the last 60 s (its ring, MEM §2.7). It is validated like a pool line (§9.5); a failure or "." is silence (no seed: autonomy has none).

---

## 8. Output contract, sanitizer, lint and pages

### 8.1 Contract (`dialogue/05_contract.md`)

Speech only: 1–3 sentences of at most {{ reply_words_max }} words, plain spoken text as it leaves your mouth. "..." is allowed. Meet a question past your knowledge in your own way of turning it. One reserved trailer channel exists and is never shown (DESIGN §13).

The sanitizer (§8.2) still strips name prefixes, quotation marks, asterisks, stage directions, lists, emoji, markup and reasoning; the contract sets out the form positively (O36).

### 8.2 Sanitizer pipeline (per sentence, before display; DESIGN §8.4)

| # | Step | Rule |
|---|---|---|
| 0 | Decode | Lossy UTF-8; NFC; raw stream capped at 4 KB (then cancel) |
| 1 | Reasoning | Drop `<think>…</think>`, `<thinking>`, `<reasoning>` (any case). An unterminated tag swallows everything to its close or to the end of the stream. A first line beginning `Recall:` (O181) is dropped likewise, up to its line break, and never shown or stored; it is logged with the reply's trace |
| 2 | Trailer | A line starting (after optional `*`, `` ` ``, `>`, a fence or spaces) with `ACT:` or `ACTION:` (any case): capture the rest of the stream as `npc_intent` (speaker-only audience, logged, never shown; SN07 §11.4-A) |
| 3 | Dialogue run-on | `The Tarnished:` or `Tarnished:` at a line start ends the reply there (the model started writing the player's turn) |
| 4 | Markup | Strip `<…>`, `<?…?>`, `[…]` spans, `(…)` spans ≤ 60 chars, `*…*` and `_…_`, markdown markers (`#`, `-`/`•` bullets, `>`, backticks, links → their text), emoji (Extended_Pictographic, variation selectors, ZWJ), and C0/C1 controls (a newline becomes a space) |
| 5 | Frame | Strip a leading `Name:` (the persona's names; or up to 25 letters of which every word but "of", "the" and "and" begins with a capital, and a sentence of its own after the colon: "So it is said: thou art" stays, WHY§1925) and quotation marks wrapping a whole sentence or reply. Quoted speech (on the whole text, before step 7; WHY§804): a reply whose first character, after white space and a leading `Name:`, is a double quotation mark (`"` `“` `”` `„` `«` `»`) shows what stands inside its marks alone; the narration between spans and after the last is dropped (Narration). Marks pair from the first; a quote within a quote is speech; a span left open runs to the end; where narration was dropped a space joins the spans, and a span ending in `, ; :`, a letter or a digit takes a full stop when the next begins with a capital or none follows. A reply that opens with a word is untouched (narration before a first mark stays: a stream never takes back a sentence it gave out), and single marks never open or close a span: an apostrophe is never a quote |
| 6 | Whitelist | Keep letters (Latin and Latin-1/Extended-A), digits, space and `. , ; : ! ? ' - — – …`. Normalise "…" to "...". Collapse spaces. A token > 24 chars is dropped (soft) |
| 7 | Split | Sentences (§8.6) |
| 8 | Hard lint | §8.3; a hit triggers §8.4 |
| 9 | Soft lint | §8.3; fix or log |
| 10 | Caps | §8.5 |
| 11 | Page | §8.6, with byte caps |

Barks and call-out replies run steps 0–6 and 8, then their own validation (§9.5).

*Since 2026-12-04 (O181; WHY§843):* step 1's Recall line, as built: the reply's first line counts in any case, after optional spaces or `*` and `_` emphasis (emphasis may also come before the colon), and nothing of the reply is given out until its line break comes. Its text, trimmed and cut within 600 bytes, goes to the calls record on the reply's last request, for Developer views alone (O183); it is never shown, and never in NpcSaid, a memory or the journal. A stream that ends inside the Recall line has no sentence and takes the provider's path. en-llm's refusal check reads past a first Recall line.

### 8.3 Lint lists

**Hard** (a hit blocks the sentence; data files, word-boundary, case-insensitive):
- banned modern and game words (§3.3);
- **high-confidence promise patterns:** "take this", "here, have", "here, take", "follow me", "come with me", "I will meet you", "I'll meet you", "I'll give you", "I will give you", "I'll show you the way", "let me lead you", "I'll wait for you at";
- the safety list (slurs, explicit sexual terms) at both safety levels; at `gentle`, also graphic-gore terms.

*2026-12-19 (WHY§1333):* a promise phrase of either list (hard or wider) followed at once by a word of
`[promise].refusals` ("I will give you nothing") is a refusal and does not count; seed lines keep the strict match.

**Soft** (fix, or log and count in eval):

| Item | Action |
|---|---|
| Extra or off-list opener; the same opener in consecutive replies | Strip (§3.3) |
| A duplicate sentence within a reply | Drop it |
| Tic over its cap; the told name used twice | Log; reminder in block 11 |
| The wider promise and claim list (*I will, I'll be waiting, meet me, I'll find you, I'll send word, I have given, I've marked, I have something for you, I've something for you*) | Log; eval rate ≤ 1% |
| Unknown proper noun (a capitalised, non-initial word that is not in a lexicon shown this turn, the runtime names in this prompt, place names or the KB) | Log; eval rate ≤ 5% of replies |
| Archaic forms (*thee, thou, thy, thine, ye, hath, doth, dost, didst, shalt, wouldst, 'tis, 'twas*) in a non-archaic register | Log; C10 metric |
| Third-person self-reference | Log |

*Since 2026-11-22 (O107, WHY§412, WHY§413; built with the first conversation, S11.3.b):* the safety list is kept as
fingerprints only: SHA-256 of `eldennet.safety.v1:` and a normalised word or phrase of at most three words, matched
against the sanitised sentence's words and their runs of two and three after the same normalisation (case, accents,
look-alike letters, separators, repeats). `lexicon/safety.toml` ships with no entries; the owner fills it with
`eldennet-engine lexicon fingerprint`, which prints the fingerprints sorted and writes the words nowhere (roadmap
S11.3.h). `banned.toml` leaves out the example words with an in-world sense (game, player, loot, cool), by §3.3's rule
for such words.

### 8.4 Regeneration and deflection

```cpp
if (hit_in_sentence == 1 && !reply.regen_used) {
    cancel_stream(); reply.regen_used = true;
    resend(prompt.with_note(reminder(hit.category)));                  // fresh first-token timer
} else if (hit_in_sentence == 1) {
    show_deflection();                                                 // never "nothing" (J3 #8)
} else if (hit_in_sentence >= 2) {
    end_reply_at_previous_sentence();                                  // in character: they stopped
}
```

- **Reminders** (block 11 note) are per category. They are ours, and they **never name the word that hit**
  (anti-priming). There is no spoiler reminder, since no lint checks spoilers (O86):
  - banned: "Use only words a person of this land would use.";
  - promise: "Your part is talk alone; speak of what you think and feel.";
  - safety: "Stay within decency, in your own voice."
- **Deflection:** the persona's least recently used `deflections[]` line in this journey (a ring). It is committed as `NpcSaid{source = deflection}`, so memory sees what was said. A regeneration that times out also ends in a deflection.
- Provider failures (timeouts, 429, auth) follow DESIGN §2.7. They are not lint, so they produce no deflection.

*Since 2026-12-04 (O181, WHY§809; WHY§843, §844):* a reply that shows nothing because of its own text is a first sentence's hard hit with no reminder category: a Recall line with nothing after it, or never closed (since 2026-12-25, WHY§1885), or interjections that the opener rule held or stripped with nothing passed. It is sent again once with no reminder, then the persona deflects. The provider's path stays for the provider's own failures.

*2026-12-27, as built (WHY§2103):* where the reply held a Recall line and no answer, the second try asks for no Recall line, as a greeting's prompt does. After interjections alone it is the same prompt again.

*2026-12-28, as built (WHY§2120):* a reply whose first sentence this persona has said before, word for word or nearly,
in this talk or the one before, is a second reason for that one more try, with a word on what was heard
(`said_again.hpp`). Later sentences said before are left out, and shown after all when nothing else comes; one of eight
words at most stays after something new, as a refrain. Asked to repeat themselves, or where the Tarnished speaks of
their own harm, nothing is checked. The log counts it as `said_again`, without a word of it.

### 8.5 Caps and byte caps

- **Words:** keep whole sentences while the running total is ≤ the most a reply may have (`replies.words_max`, or the character's own limit: O289). The sentence that crosses the cap is kept if the total stays ≤ `cap + 10`. Then the stream is cancelled. If sentence 1 alone exceeds `cap + 10`, cut it at the last `;`, `—` or `,` within the limit (else at word `cap + 10`) and append "...". At most 3 sentences (a held interjection and the sentence it leads count as two: WHY§805).

| String | Cap |
|---|---|
| Player chat line | 240 chars and 720 bytes, sanitized (markup and controls stripped) before commit |
| Call-out line | 80 chars |
| Reply | 600 bytes |
| Page | 2 × 58 chars, 180 bytes |
| Bark or call-out reply | `bark_words_max` (call-out: 12) words, 120 bytes |
| Label | 2 × 32 chars |
| Feed line | 160 bytes, speaker included |
| Toast | 160 bytes |
| Speaker name | 48 bytes |
| Raw stream | 4 KB; pool response 8 KB |

### 8.6 Splitter and pager

- **Sentence boundary:** `.`, `!`, `?` or `...` (plus an optional closing quote) followed by whitespace or the end of the stream. "..." followed by a lowercase word is *not* a boundary ("Well... perhaps."). The open fragment is held until a boundary arrives or the stream ends. A sentence shorter than 12 chars joins the next one on the same page (P1 §5.6).
- **Lazy sealing:** pages are sealed when they are needed, not when text arrives.
  - **Page 1** is needed when its first sentence completes. If that sentence is shorter than 58 chars, wait up to 250 ms for another sentence that fits.
  - **Page k+1** is needed when page k's hold ends.
  - At sealing time, pack as many complete sentences as fit in 2 wrapped lines of 58 chars and 180 bytes.
- **Over-long sentence:** a sentence > 116 chars splits at the last `;`, `—`, `:` or `,` in chars 40–116, else at the last space ≤ 116, never inside a word. The remainder starts the next page, with no extra pause.
- **Timing:**
  - hold = `clamp(1200 + 55 × chars, 2000, 6500)` ms, plus 400 ms if the page ends in "..." (DESIGN §8.5);
  - a 120 ms fade-in (inside the hold); the next page cross-fades in 120 ms; the last page fades out over 350 ms;
  - Tab ends the current hold (at least 300 ms after it showed);
  - since O277, Tab also ends the wait for the Tarnished's own line, and the answer comes at once (WHY§2022).
- **Subtitles off** (`subtitles_on` read, and `false`, with "follow game subtitles" on; not read counts as on,
  WHY§1689): pages render into the chat box's history strip. The strip stays drawn, unfocused, while the conversation is
  not `Closed`, even when the box is hidden by danger.

### 8.7 Commit on display (DESIGN §8.5, #548)

```cpp
// core → overlay: inside UiModel
struct PageView {
    ConvId conv; ReplyId reply; std::uint8_t idx;
    std::shared_ptr<const std::string> speaker, text;
    std::uint32_t hold_ms; Surface surface;            // LowerThird | HistoryStrip
};
// overlay → core: each event is a struct nested in UiEvent (OpenChat, Submit, PageShown …)
struct UiEvent {
    struct PageShown { ConvId conv; ReplyId reply; std::uint8_t idx; std::uint64_t t_overlay_ms; };
    std::variant<PageShown /* , … */> event;
};
```

1. The overlay sends `PageShown` on the **first frame the page is drawn with non-zero opacity**. Duplicate acks are ignored, because the core keeps `shown_upto`.
2. `PageShown(idx 0)` creates the `NpcSaid` P event. Its audience is frozen from the newest snapshot (DESIGN §5.4), and its text is page 0. Each later ack appends its page's text to the same event.
3. Text that never receives an ack is never committed: dropped, held and expired, cut off, or replaced by a "…" failure page.
4. After a conversation ends, acks for its last reply are still accepted for 500 ms, because the player saw that text.
5. Each page's commit is sent to the store in the same step and runs as its own WAL transaction as soon as the store receives it (R14, ARCH §1.5). A hard kill loses a shown page only in the few milliseconds before its transaction commits (C11). Only non-speech writes are coalesced, at most every 250 ms.
6. The history strip, the memory job and the next prompt read only committed text.

*Since 2026-11-22 (WHY§364 (3) and (7), WHY§399, WHY§436; built with the first conversation, S11.3):* the types are
en-proto's `UiModel` and `UiEvent`, and a page carries its kind (only a Speech page is acknowledged and committed).
`PageShown` names the first frame submitted to GraceUI, never transparent, its time on T6's clock (item 1). v0.2 has
no store: item 5's commit goes in the same step to the event log kept in memory behind the store's interface, and the
WAL transaction per page comes with the store in v0.3.

*Since 2026-12-25 (O253; WHY§1818):* what an open box shows is shown. Once a reply's first page has its ack, all of the
reply that has come is committed in one step, and what comes later as it comes, each word once; a page's own ack then adds
nothing. A reply that arrives while the game's own line holds the pages is committed so without a page. With the box
away, or with the subtitles in the history strip, items 1 to 3 hold unchanged.

---

## 9. Barks and other own-initiative lines

This section covers every own-initiative line, that is, every line an NPC starts itself: generic barks, persona combat lines, greetings, quest business, NPC-to-NPC exchanges, autonomy and status lines. One scheduler admits them all (§9.4), and pacing is the only limit on how often they play (O31).

```mermaid
flowchart LR
  EV["Augur event<br/>(confidence, audience)"] --> TR["trigger match<br/>min_confidence, requires"]
  TR --> SP["speaker selection"]
  SP --> G1["gates at request"] --> AD["admission:<br/>gap, window, cooldown"]
  AD --> LN["line pick:<br/>pool → seed, no-repeat ring"]
  LN --> UI["UiModel label/feed<br/>deadline, epoch"] --> G2["gates at display<br/>+ draw-time deadline"]
  G2 --> SH["BarkShown / BarkDropped"]
```

### 9.1 `barks/triggers.toml`

```toml
schema = 1

[limits]
persona_suppress_m = 15.0      # fail-closed rule until S3: personas and non-persona named, merchant, summon:npc and invader NPCs (DESIGN §8.7)
heard_ttl_s = 6.0              # a heard line's life; below the answer cooldown (§9.8)
# pacing (gap, group gap, windows) and ranges are player settings: settings.toml [pacing] and [range] (§9.4, ARCH §11.5)
# fixed numbers of the program, not set here (WHY§1791): one squad is those met within 10 s and 20 m of each other, two
# labels stand on the screen at most, and 3 s of quiet follow a conversation

[[trigger]]
id = "player_fell"
on = "PlayerDied"
speaker = "nearest_engaged_recent"   # engaged with the Tarnished in the last 30 s
speaker_max_m = 20.0
cooldown_s = 0                       # default; the player's reactions.player_fell sets on/off and cooldown_s
scope = "global"                     # speaker | squad | speaker+other | speaker+status | speaker+subject | persona+stage | persona+item | global
priority = 1                         # 0 is highest
expiry_s = 1.2
class = "combat"                     # combat | ambient | autonomous
lines = "pool_then_seed"             # pool_then_seed | seed | live_then_seed
min_confidence = 0.0
requires = "true"
until_banner = 5                     # never once banner 5 shows
bypass_gap = true                    # both gaps and the window cap (§9.4)
```

| Type | On | Speaker | Prio | Expiry | Min conf. |
|---|---|---|---|---|---|
| `player_fell` | `PlayerDied` | The nearest NPC engaged with the Tarnished in the last 30 s, ≤ 20 m, hostile to the Tarnished | 1 | 1.2 s, never once banner 5 shows | — |
| `ally_fell` | `AllyDied`; `FoeKilled` (the victim's side) | The nearest live witness on the victim's side, ≤ 20 m (a persona ally when the Tarnished's summon or ally falls) | 2 | 3.0 s | — |
| `foe_fell` | `KilledNear` (the Tarnished's kill); `FoeKilled` | `FoeKilled`: the killer. `KilledNear`: the nearest NPC on the Tarnished's side engaged in the last 30 s | 2 | 3.0 s | — |
| `struck_hard` | `Struck{hard}` | The victim, if it is an NPC; any attacker | 3 | 2.0 s | 0.9 |
| `low_hp` | `LowHp` | The subject, if it is an NPC | 3 | 3.0 s | 0.95 |
| `engaged` | `Engaged` ≥ 0.6 | The subject, on either side | 4 | 2.5 s | 0.6 |
| `foe_fled` | `Disengaged{fled}` | The NPC left behind | 5 | 3.0 s | — |
| `foe_healed` | `Healed` | `nearest_engaged_with_subject` (§9.2): the nearest NPC engaged with the healer and hostile to it | 5 | 2.5 s | 0.8 |
| `status_warn` (in a fight) | `StatusStarted` / `StatusBurst` on someone of its side, not `DeathBlight` (the subject is dead; `ally_fell` speaks) | `nearest_subject_side_witness` (§9.2): the nearest witness on the subject's side, ≤ 20 m from it, never the subject | 3 | 2.5 s | 0.9 |
| `status_self`, `status_plea` (in a fight) | `StatusStarted` / `StatusBurst` on the speaker | The subject, if it is an NPC | 4 | 2.5 s | 0.9 |
| `status_foe` (in a fight) | `StatusStarted` / `StatusBurst` on a foe | `nearest_engaged_with_subject` (§9.2): the nearest witness engaged with the subject, ≤ 20 m from it | 5 | 2.5 s | 0.9 |
| `answer` (in a fight) | A heard `NpcSaid` | `addressee_or_side_listener` (§9.2) | 5 | 2.0 s | — (the heard line holds) |

Outside a fight, status lines and answers keep the Autonomous priorities (§9.4) and the 8 s expiry; their speakers are the same, except that no one is engaged outside a fight, so `status_foe`'s speaker there is the nearest witness ≤ 20 m on a side hostile to the subject's (DESIGN §5.3). S8 gates every status row (§9.10).

Cooldowns, scopes and classes are in the catalogue below. Combat lines are pool → seed, except `foe_fled` and `foe_healed`, which are pool only. Two rows of `triggers.toml` are not combat triggers: `idle` (`IdleNear`, speaker `subject`, priority 7, expiry 4.0 s, pool (context) → seed) and `addressed`, the call-out reply (§9.7: speaker `target`, priority 0, 3 s live, then seed). `aggro` is renamed `engaged`, and `player_fled` and `player_healed` become `foe_fled` and `foe_healed`, everywhere (seeds, pools, trigger words, tests).

Every rule is checked at load against the Augur event registry. User rule files stay off (`allow_custom_rules = false`).

**The reaction catalogue** (every motive; `reactions.<id>` in `settings.toml`, ARCH §11.5). "speaker+status" and the like are cooldown scopes (§9.4, rule 3). Line sources: *live* = a model call, *pool* = generated lines, *seed* = authored lines; persona speakers use their own seeds and pools.

| id | Player label | On | Cooldown | Scope | Class | Allowance | Lines | Ships |
|---|---|---|---|---|---|---|---|---|
| `engaged` | Enters a fight | on | 20 s | squad | Combat | `combat` | pool → seed | v0.4 |
| `struck_hard` | Takes a heavy blow | on | 20 s | speaker | Combat | `combat` | pool → seed | v0.4 |
| `low_hp` | Badly hurt | on | 60 s | speaker | Combat | `combat` | pool → seed | v0.4 |
| `ally_fell` | Sees someone on its side fall | on | 20 s | squad (the victim's side) | Combat | `combat` | pool → seed | v0.4 |
| `foe_fell` | Fells a foe, or sees its side fell one | on | 20 s | speaker | Combat | `combat` | pool → seed | v0.4 |
| `player_fell` | Gloats as the Tarnished falls | on | 0 s | global | Combat (bypasses the gaps and the window cap) | `combat` | pool → seed | v0.4 |
| `foe_fled` | A foe breaks away | on | 30 s | speaker | Combat | `combat` | pool | v0.4 |
| `foe_healed` | A foe heals | on | 30 s | speaker | Combat | `combat` | pool | v0.4 |
| `status_self` | Suffers a status effect | on | 30 s | speaker+status | Combat in a fight, else Autonomous | `status_reactions` | persona live outside a fight (§7.8); fighting personas' seeds and pools in a fight; generic pool → seed | with S8 |
| `status_plea` | Asks its side for help with a status | on | 45 s | speaker | as above | `status_reactions` | persona live outside a fight (§7.8); fighting personas' pools in a fight; generic pool | with S8 |
| `status_warn` | Warns someone of a status | on | 20 s | speaker+subject | as above | `status_reactions` | persona live outside a fight (§7.8); fighting personas' seeds and pools in a fight; generic pool → seed | with S8 |
| `status_foe` | Remarks on a foe's status | on | 20 s | speaker+subject | as above | `status_reactions` | persona live outside a fight (§7.8); fighting personas' pools in a fight; generic pool | with S8 |
| `idle` | Idle remark | on | 90 s | speaker | Ambient | `reactions` | pool (context) → seed | v0.4, after S8 (O44) |
| `greet_player` | Greets the Tarnished | on | 600 s | speaker | Autonomous | `greet_player` | persona live → seed; generic pool → seed for a non-hostile character, pool only for a non-hostile card (§4.5) | v0.3 (Kalé) |
| `greet_npc` | Greets another NPC | on | 300 s | speaker+other | Autonomous | `npc_to_npc` | persona live; generic pool → seed | v0.4 |
| `answer` | Answers a line it heard | on | 20 s | speaker | Autonomous; Combat in a fight | `npc_to_npc` | persona live outside a fight (§7.8); fighting personas' seeds and pools in a fight; generic pool → seed | v0.4 |
| `stage_talk` | Quest business: has something for the Tarnished | on | 300 s | persona+stage | Autonomous | `stage_talk` | live → seed | v0.3 (Kalé, if S6) |
| `news` | Raises news unasked | on | 60 s | persona+item | Rides on a reply or a speak-up line | `news` | The cue (MEM §12.13); no line of its own | v0.3 |
| `saw_kill` | Remarks on a kill it saw | on | 60 s | speaker | Autonomous | `reactions` | persona live | v0.3 |
| `saw_victory` | Remarks on a great foe's fall it saw | on | 600 s | speaker | Autonomous | `reactions` | persona live | v0.5 |
| `autonomy` | Speaks up on its own, every period | on (`autonomy.enabled`) | `autonomy.period_s` (120 s) | speaker | Autonomous | `autonomy` | persona live; generic live (`bark_live`); each with a subject (§4.6) | v0.3 (persona), v0.4 (generic) |

*2026-12-23 (O242; engine acb47095):* `new_land` and `talk_ended` (a companion who travels along with no body; Autonomous,
speaker, live, no seed) are no reactions of the player's list: they obey `autonomy.enabled` and wait
`autonomy.period_s`, each for itself, and live 25 s, past the place's name on screen and a talk's own quiet.

*2026-12-25 (WHY§1803; wip/b26):* one who travels along would have had a thought every two minutes of a whole journey.
Its thoughts wait `autonomy.with_you_s` (600 s of play, 60 to 3,600) from when the two last spoke, whoever began it;
`autonomy.period_s` stays for people met. The one at the graces remarks on a land new to the journey and on a great foe
felled too: what happened away from a grace is kept, the newest of each, and said at the next. Two companions' thoughts
stand two minutes apart (wip/b27).

*2026-12-24, visits (O245; engine e809458f):* `visit` obeys the same switch, and `features.in_doll`. It comes where a line
could be said at once (a model answers, no talk, no fight, no banner, the HUD shown), 10 autonomy periods of play after
the two last spoke, or 20 for a quiet stretch; a moment waits 120 s for that. It does not come beside its own body, where
no region is read, after an attack on it (once a build tells whose blow it was) until the two have spoken since or a
later stage has begun, or while a later stage at which it neither visits nor travels along can't be read, for it may be
asleep by then. With no line in 45 s it was never there, and nothing on the screen said otherwise. It stays two minutes
from its line, or for the talk the line opens, and goes with a fight, another talk, a load or a Forget. No visit came
in the game before S3's observer had passed, the same day (DESIGN §8.9; WHY§1706, WHY§1748).

Not reaction settings: replies (`addressed`, conversation replies) and the plumbing events (ARCH §8.6). The death window, the scripted-line gate and every other context gate are not settings.

### 9.2 Speaker selection

**Speaker filter** for every combat candidate: an NPC with a voice source (a persona, or a card with `speech = barks`); alive and conscious; allowed (feature, reaction, allowance; §1.4); in a fight, as an engagement's subject or opponent (≥ 0.6); within `range.fight_m` of the Tarnished; off its cooldown key; not in a group under its group gap (§9.4).

| Rule | Picks |
|---|---|
| `subject` / `victim` / `target` | The event's actor, if it passes the filter |
| `nearest_engaged_recent` | Engaged (≥ 0.6) with the Tarnished in the last 30 s, ≤ 20 m from the Tarnished, nearest, hostile to the Tarnished |
| `nearest_side_witness` | On the victim's side, ≤ 20 m from the death point, nearest |
| `nearest_subject_side_witness` | On the event subject's side, ≤ 20 m from the subject, nearest to it, never the subject (`status_warn`) |
| `nearest_engaged_with_subject` | Engaged (≥ 0.6) with the event's subject (the healer for `Healed`) and hostile to it, nearest to the subject, and for `status_foe` ≤ 20 m from it; outside a fight, where no one is engaged, the nearest witness ≤ 20 m from the subject on a side hostile to the subject's (`foe_healed`, `status_foe`) |
| `killer` | `FoeKilled.by` |
| `nearest_side_engaged` | On the Tarnished's side, engaged in the last 30 s, nearest |
| `addressee_or_side_listener` | The heard line's `to`, else the nearest listener ≤ 16 m on the speaker's side (either side for a Combat-class line), never the speaker (§9.8) |

Ties within 2 m prefer an on-screen candidate, then the lower handle.

**The next speaker, outside a fight** (a decision call, ARCH §11.8; WHY§98, WHY§99). Combat speakers are picked by the
rules above, since a combat line cannot wait for a call. Outside a fight, when a moment leaves two or more profiled
speakers (personas or characters, O45) eligible for the same calm motive, such as a heard line with no addressee
(`answer`), a deed several of them saw (`saw_kill`, `saw_victory`) or the Tarnished coming near several at once at a
shared place such as the Roundtable Hold (`greet_player`), the next speaker is a decision: code gathers, the model
picks.

- **Options**, built by code: each speaker the motive's own rule accepts (§9.8 for an answer) that passes the gates
  and admission step 3 (§9.4), under a neutral label, and **silence**, always offered. Never the line's own speaker,
  nor anyone in a conversation, cooling down or held by a gate. A card is never an option: cards answer by the rules,
  from pools. With one eligible speaker there is no call.
  *2026-11-21, O97:* each option is a **pair**, a legal speaker with one addressee the motive allows (the table below)
  that is present and legal for that speaker, and silence is still always offered. At most 12 options: when more than
  11 pairs are legal, code keeps the rules' pair, then each other speaker with the motive's own addressee, then pairs
  addressed to the Tarnished, then the rest, nearest addressee first (impl). There is no call with one legal pair, so a
  moment with one speaker and two or more legal addressees is now a decision, and one with one speaker and one
  addressee is not.
- **Addressees by motive** (*2026-11-21, O97*). An addressee is legal for a speaker only where a line from it so
  addressed would pass its gates now (§9.4): the Tarnished only where calm lines addressed to the Tarnished pass for
  that speaker (within `range.talk_m`, not hostile, the Tarnished not concealed from it, and for a persona its stage's
  row); another NPC only one within the speech radius (16 m) of the speaker, alive, never the speaker, on its side as
  `greet_npc` reads sides (§9.8), a card included (as an addressee only); no one only where the motive allows it.

  | Motive | The rules' addressee | Also legal |
  |---|---|---|
  | `answer` | The heard line's speaker | The Tarnished; another NPC that heard the line (an answer is to someone: silence is the other choice) |
  | `greet_player` | The Tarnished | — (a greeting to another NPC is `greet_npc`'s, which is no decision) |
  | `saw_kill`, `saw_victory` | No one | The Tarnished; another NPC that saw the deed |

- **Inputs**, gathered by code by id and given as quoted data (§7.1; template `prompts/decisions/10_next_speaker.j2`,
  ours): the moment in our words (the motive's line, §7.8, with a heard line quoted and its speaker's `brief`); for
  each option its `brief`, `public.summary` and `stirs`. Nothing private, no memory, no stage text and no runtime name:
  the labels stand in for names. *2026-11-21, O97:* each NPC in the call has one label, used in every pair it is in;
  an addressee that is not a speaker gets its `brief` (a card: its card label, §4.5), and each option's line, written
  by code, reads as the pair ("A, to the Tarnished"; "B, to C"; "A, to no one").
- **The question:** "Who here would speak up now, if anyone?", answered with one label: an enum schema where the
  provider supports one, otherwise a plain answer read by meaning; thinking off; logprobs, where offered, recorded with
  the pick and never used as a cut-off (ARCH §11.8). *2026-11-21, O97:* "Who here would speak up now, and to whom, if
  anyone?", answered with one option's key.
- **The addressee is code's:** the talk target the motive sets, never the model's choice: the heard line's speaker for
  an `answer`, the Tarnished for `greet_player`, no one for a remark on a deed.
  *2026-11-21, O97, which replaces this rule:* the addressee is picked with the speaker, from the pairs code built; the
  model never names an addressee code did not offer, and the line's `to` and its task block's `to_whom` (§7.8) come
  from the pair. The motive's talk target above is the rules' addressee.
- **Fallback, always:** with no `decisions` slot set up, or on a failed or late call, the motive's rule picks:
  `addressee_or_side_listener` for an answer, and otherwise the scheduler's order (§9.4 step 4). *2026-11-21, O97:*
  with the motive's talk target as the addressee; on a System One provider, after one chat-format retry (O96; ARCH
  §11.8).
- **Cost:** one call on the `decisions` slot per moment, sent only when step 3 would admit a line now. The chosen
  speaker's line then follows the reservation rule (§9.4); silence ends the moment with no line and no reservation.
  Each moment follows a paced line or an edge with its own cooldown, so the calls stay within the budget of requests
  per hour (ARCH §11). *2026-11-21, O97:* moments with one speaker and several legal addressees add calls, still at
  most one per admitted moment, so within the talk window.
- *2026-12-19, built for greetings (S13.2.h; WHY§1341):* the call is made where two or more personas would greet the
  Tarnished at one step: each one's first motive that every check admits, found with nothing reserved, so a call goes
  only when step 3 would admit a line now. Quest business (`stage_talk`) among them, or a remark (`autonomy`, to no
  one), keeps the rules' order, as neither motive is in the table above; so does a speech level below L3 (seeds need
  no model). The options are the greeters, at most 11, by distance, each paired with the Tarnished, and `none`; the
  moment is the motive's line; each option carries its `public.summary` at its stage and its `stirs` (personas hold
  no `brief`). The rule is the nearest. A pick passes the checks again when it is used; one they no longer admit is
  dropped with no line, as silence is. A new epoch or an opened conversation cancels the call with no line; a late
  end is still recorded. `answer` and the deed motives join the call when their motives are built.
- *2026-12-23, built for deeds (S13.2.n; engine 2f650c6d, WHY§1622):* `saw_kill` (`KilledNear`) and `saw_victory`
  (`BossFightEnded`, victory) have the speaker rule `nearest_witness`: the personas that saw it (direct or witnessed),
  nearest first, none of them engaged now, and for a kill none that was in the last 30 s. The rules' pair is the nearest
  of them, to no one. A kill seen inside a great foe's fight is no moment of its own. A remark to no one, or to another
  NPC, needs its speaker within `range.hear_m`, one to the Tarnished within `range.talk_m`. Its event expires after 8 s
  for a kill and 20 s for a victory, whose banner holds every line for its first seconds; there is no seed. A deed is
  put once: whatever comes of it, silence too, nobody is asked about it again. The order at one step is answers, deeds
  (victory first, then the newest), greetings, quest business and autonomy as before.

- *2026-12-23 (O242; engine acb47095):* a companion with no body speaks only when no person has a line of their own at
  that step, and is in no pair and no decision among people: it greets and answers nobody, nobody greets or answers it,
  and it makes no remark on a common kill. Its own lines (a greeting where the Tarnished comes to its grace,
  `stage_talk`, `autonomy`, `saw_victory`; and the two above) are pages, never labels.

**The player's addressee** (a decision call, ARCH §11.8; *2026-11-21, O97*). The talk key opens the box on its rules'
target, named in the header before the player types (§5.1, §5.2). When a line the player sends is heard by two or more
profiled NPCs (personas or characters, O45) that may answer it, a decision picks whom it addresses; with one there is no
call.

- **Who may answer** (*for the owner's review*: the natural reading, not O97's words): each profiled NPC in the line's
  speech audience (DESIGN §5.4) that is conversable now (§5.3) and within the talk key's reach of 8 m (rule 4 of §5.2),
  and the header's target while its conversation holds. Cards are never options: a call-out (§9.7) gets no call, and
  a card near a conversation never answers the player's line.
- **Options**, built by code: each of them under a neutral label, at most 12 (the header's target and the 11 nearest
  others), and no `none`: a line the player sends is always answered.
- **Inputs**, gathered by code by id and given as quoted data (§7.1; template `prompts/decisions/20_addressee.j2`,
  ours): the player's line, quoted, with every name the header shows for a candidate (a whole word, case and accents
  aside) replaced by that candidate's label, so that the labels stand in for names here too (*for the owner's
  review*); which label is the header's target; the last line shown to the Tarnished in this conversation, quoted with
  its speaker's label; for each option its `brief` and `public.summary`. Nothing private, no memory, no stage text, no
  `stirs` and no runtime name.
- **The question:** "Whom is the Tarnished speaking to?", answered with one label, read as every decision is (ARCH
  §11.8).
- **The rule:** the header's target, which is also the fallback on a failed or late call, with no `decisions` slot set
  up, and at the bound on requests per hour.
- **When:** at dispatch (§6.3), before `PlayerSaid` is committed and the reply sent, so the line is committed in the
  addressee's conversation, `direct` for the addressee and `overheard` for the others (MEM §1.1). *For the owner's
  review:* the pick is due within the `decisions` slot's first-token time (1.5 s cloud, 3 s local), counted from
  dispatch, a System One call's chat retry included; after it the header's target answers. C5's first page (DESIGN
  §1.4) is counted from the line sent, so the decision's time is inside it. The other reading, a reply to the header's
  target sent beside the decision and cancelled when the pick differs, saves that time on cloud at the cost of a
  wasted request, and cannot work on a local provider, which serves one request at a time (ARCH §11.3).
- **The pick:** the header's target answers as before. Another pick ends the conversation with `retarget` after its
  current page and opens one with the pick in the same box, the line its first player line (§5.7, §6.1); the header
  then names the pick. Only the addressee answers.
- **Cost:** at most one call per line the player sends that two or more may answer, and none in a call-out (ARCH
  §11.8's requests per hour).

*2026-12-18, built (S13.2.h, WHY§1328):* no persona carries a `brief`, so each option gives its `public.summary` at its
stage alone; the options are labelled by distance, the header's target among them. The `decisions` slot borrows
`bark_live`'s model where it names none (DESIGN §11.2), so the call runs wherever the box does, and its fallback is the
failed or late call. While it runs, the box shows the line in a picking row with the listener's dots (§5.1); a line
sent meanwhile waits, and comes back as the new box's draft if the pick moves the box.

*2026-12-22 (WHY§1477):* a stage may carry a `summary` of its own (§3.1), for one who has become somebody else in the
story; the options of this decision and of the next speaker's then give that one in place of `public.summary`.

### 9.3 Squads

A squad is the hostiles of one side (the same card, or the same live team for non-card NPCs) that became engaged within 10 s and within 20 m of each other (ARCH §8.7). Augur's world model groups them by union-find at engagement time. The squad ID is the smallest member handle. A squad dissolves when every member is dead or disengaged, and on rest, death or loading. `engaged` has a 20 s cooldown per squad. After any member speaks, the squad's next combat line, the speaker's own included, waits `pacing.group_gap_s` (8 s).

### 9.4 Scheduler (DESIGN §9.4)

**Pacing (O31)** is the only limit on how often NPCs speak: three rules, all player settings with defaults. Context gates are not count limits and stay.
1. **Gap (time between lines).** At least `pacing.gap_s` between any two own-initiative lines, whoever speaks them, in any class; and at least `pacing.group_gap_s` between two Combat-class lines from one fighting group (a squad, §9.3; the Tarnished's side counts as one group). `player_fell` is exempt from both gaps and from its window's cap, so neither a line just before nor a full window can block the death gloat (DESIGN §1.4; §14 item 5); it is still recorded in the window.
2. **Window (lines within a time window).** In any rolling `pacing.window_s`, at most `pacing.fight_max` Combat-class lines, `pacing.idle_max` Ambient-class lines and `pacing.talk_max` Autonomous-class lines. A live call's reservation counts as a line (below).
3. **Cooldown per event type.** Once a line of reaction type T is admitted for key k, no other line of T for the same key is admitted for `reactions.T.cooldown_s` of play time. The key is T's **scope** (§9.1's catalogue): `speaker`, `squad`, `speaker+other`, `speaker+status`, `speaker+subject`, `persona+stage`, `persona+item` or `global`. This is how one rule replaces "once per spawn", "first of the squad" and "once per item per journey".

| Key | Default | Bounds | Player label |
|---|---|---|---|
| `gap_s` | 2.5 | 0.5–10 | Time between lines |
| `group_gap_s` | 8.0 | 0–30 | Time between lines from one fighting group |
| `window_s` | 60 | fixed | No setting since 2026-12-23 (WHY§1674): a minute, so the limits below are "a minute" |
| `fight_max` | 6 | 0–20 | Lines per window in a fight |
| `idle_max` | 2 | 0–8 | Idle remarks per window: off 0, sparse 2 (O14's default), normal 4 |
| `talk_max` | 4 | 0–12 | Talk per window: greetings, quest business, exchanges, autonomy, witness remarks, calm status lines |

Cooldowns per type are in §9.1's catalogue. Values are play time (`t_play_ms`). Generic speakers' cooldown keys live in RAM and clear on rest, death and loading, as today (generics respawn, MEM §2.7). Persona keys survive reloads and rollback from v0.3 as two facts folded from the persona's own `NpcSaid` events (MEM §2.2): `world_cued` (`[[item, pt]]`, from lines that carry a cue; the `news` cooldown) and `spoke_pt` (`{key: pt}`, from its unprompted lines, keyed by type and scope, for example `stage_talk:howl_told`; every other persona cooldown). `JourneyChanged` empties both.

| Class | Covers | Expiry | Merge | Window |
|---|---|---|---|---|
| `Conversation` (P0) | Persona replies | 30 s for an unshown page | One per conversation | None: replies are outside pacing |
| `Directed` (P1) | Reserved (DESIGN §13) | — | — | — |
| `Combat` (P2) | Combat lines of every combatant (§9.1's combat types), status lines and answers spoken in a fight | Per type, 1.2–3 s | Per group keep the newest, highest priority; one per speaker | `fight_max` |
| `Ambient` (P3) | `idle`; call-out replies (replies: never refused, never counted) | 4 s (call-out 3 s live) | Newest per actor | `idle_max` |
| `Autonomous` (P4) | Greetings, quest business, NPC-to-NPC greetings and answers outside a fight, autonomy, witness remarks, status lines outside a fight | 8 s from its event for a reaction; a prepared persona line stays valid up to 30 s once ready, while its motive holds and the Tarnished stays within the prepare ring (gates checked again at display); 4 s from admission to the first draw | Newest per speaker; one per exchange | `talk_max` |

**Priority inside `Autonomous`** (0 is highest): `stage_talk` 1, `greet_player` 2, `answer` and calm status lines 3, `saw_kill` and `saw_victory` 4, `greet_npc` 5, `autonomy` 7.

**Gates, checked at request and again at display** (none is a count):

| Gate | Applies to |
|---|---|
| The speaker is resolved, alive and conscious (§3.2, §5.9), has a voice source, and is allowed: feature switch, `reactions.T.on`, its allowance (§1.4) | Every own-initiative line |
| A card or character speaker: S8's sleep or senseless signal verified for its kind, reading it awake (O44) | Every calm line of a card or a character profile: `idle`, `greet_player`, `greet_npc`, `answer` and status lines outside a fight, `autonomy` |
| Not loading or dormant; `hud == Default`; no banner (except `player_fell` before banner 5); the input epoch | Every line |
| No conversation open, and none ended in the last 3 s | Every own-initiative line |
| No native talk and no scripted line within 20 m (for persona lines: now or in the last 3 s, DESIGN §8.9 rule 1), and no NPC within 20 m that may voice scripted lines without a verified detector for its kind: a non-persona `named` NPC, a `merchant`, an `invader`, a `summon:npc`, or a card NPC whose card is not recorded `scripted = "none"` (the fallback card included); creatures, mounts and spirit summons do not count unless S3 records otherwise; unknown → held. A `named` NPC or a `merchant` at peace holds a line only until S3's observer has passed: from then on what the game says for them is a talk, and every talk is told; hostile or fighting, they count again (WHY§1801). Before S3: no persona own-initiative line, and generic lines are suppressed within 15 m of any persona or any non-persona `named`, `merchant`, `summon:npc` or `invader` NPC | Every own-initiative line |
| The speaker is not speaking scripted dialogue: its kind's scripted-line detector is verified and reports it silent for ≥ 1 s, or S3 (or S7's camp recordings) recorded that its kind has no scripted combat lines (`scripted = "none"` in the card file, the persona's form row or `types.toml`'s per-boss entry; default `unknown`); unknown → held | Every combat line |
| In a boss fight: the speaker's type allows `boss_fight`; every boss-bar holder meets the scripted-line rule above, so no boss line can be on screen; only combat lines | Every line during `boss.active` |
| The event's confidence ≥ the type's `min_confidence`; the trigger still holds (for example, `low_hp` needs the subject alive) | Every reaction |
| In a fight (subject or opponent of an engagement ≥ 0.6) and within `range.fight_m` of the Tarnished | Combat lines |
| Unengaged, between 8 m and `range.hear_m` from the Tarnished, on screen, no engaged (≥ 0.6) hostile within 25 m | `idle` |
| Within `range.hear_m` of the Tarnished; the Tarnished not in combat; no boss fight; no engaged (≥ 0.6) hostile within 25 m of the speaker | Calm overheard lines |
| A persona speaker: not hostile to the Tarnished (live team and the +1/+2/+3 bits); its stage's `chat == allowed`; S3 passed; its stage's `approach` rule (DESIGN §8.9 rule 2; §5.8) | Every calm persona own-initiative line, addressed or not (persona combat lines from seeds and pools are exempt: O42) |
| Within `range.talk_m` of the Tarnished (for a prepared persona line, the request needs the Tarnished within `range.talk_m + 12 m` and the display needs `range.talk_m`); the speaker not hostile to the Tarnished (live team); the same calm checks; for a persona, also the row above | Calm lines addressed to the Tarnished |
| The Tarnished not concealed from the speaker: not crouching more than 5 m from it, and under no invisibility effect, each read once verified in game (ARCH §8.7, DESIGN §9.4); a greeting waits until it is not; a conversation the Tarnished opens is untouched | `greet_player` and every line addressed to the Tarnished |

**Admission, each step:**
1. drop requests that fail a gate (above) or are past their expiry;
2. per group (squad or exchange), keep the highest priority, newest on ties;
3. a request is **admissible** if its reaction type is on (`reactions.T.on`) and allowed for its speaker (§1.4), its cooldown key is free, at least `gap_s` has passed since the last admitted own-initiative line (any class), at least `group_gap_s` has passed since its group's last Combat-class line (Combat class only), and its class window has room, counting reservations; `player_fell` is exempt from both gaps and from its window's cap (it is still recorded in the window);
4. admit at most one request per step: the admissible request of the highest class (P2, then P3, then P4), then the highest rule priority, then the newest;
5. one pending request per class may wait across steps until its expiry, so a line blocked only by a gap can still land in time;
6. at admission, record the gap clock, the group clock, the window entry and the cooldown (a live line's reservation already holds its slot and its key; its window entry and cooldown take the display time);
7. pick the line (pool, seed or the prepared live line; §9.5) and publish `BarkView{id, speaker, text, surface, deadline_ms, epoch}`, or the persona page for a persona line addressed to the Tarnished (§5.9).

**The reservation rule for live calls.** A request that needs a model call (a persona line in the Autonomous class; a generic autonomy tick) is sent only if step 3 would admit a line at that moment. Sending it takes one window slot and holds the cooldown key (a **reservation**), so no second call for the same key goes out while the call is in flight or its line waits. When the line displays, its window entry takes the display time and the type's cooldown starts; the gap is checked again at display. A reservation that ends with no line shown (silence, a failure, a timeout, an unshown discard, or a cancellation: an input epoch, native talk or a scripted line within 20 m, a conversation opening, the player's `Submit`) keeps its window slot until the slot ages out from the send time, and releases the cooldown key; autonomy, whose cooldown is its period, records it at send. So model calls per window never exceed the class's cap, and an NPC is prompted only when pacing would let a line through.

**How the rules combine with everything else.**
- **Conversations.** Replies are outside pacing. While a conversation is open, and for 3 s after it ends, no own-initiative line is admitted from anyone (a gate). A conversation page outranks every line on screen. *2026-11-21, O97:* the one who answers a line the player sends is its addressee, the header's target or the pick of the addressee decision among the profiled NPCs that may answer it (§9.2); that answer is a reply, outside pacing, and a pick that moves the conversation ends the old one with `retarget` (§5.7), whose 3 s quiet does not hold the new one's reply. No one else answers, and the gate still holds every own-initiative line.
- **Call-outs.** A call-out reply is a reply. Opening its box advances the input epoch, which drops pending and visible own-initiative lines (#691).
- **Interrupts** (an event-type property, DESIGN §6.5): `Engaged` (≥ 0.6) within 25 m interrupts `chat_input`, `Ambient` and `Autonomous`; `PlayerDied` opens the death window (for 1.2 s only `player_fell`, never once banner 5 shows); `NativeTalkStarted` and `NativeLineHeard{phase: Started}` interrupt conversation output and every own-initiative line within 20 m, pending or visible (visible ones fade over 300 ms); `LoadingStarted` interrupts everything.
- **Display caps** stay presentation, not admission: ≤ 2 labels visible, the feed ≤ 3 lines of 4 s, a page outranks every label.
- **Ranges** decide who may start a line at all (the gates above): `range.talk_m` for lines addressed to the Tarnished, `range.hear_m` for calm overheard lines, `range.fight_m` for combat lines (§9.1).

**Input epoch:** opening any box (chat, call-out, settings) increments `input_epoch`. Pending requests and visible own-initiative lines with an older epoch are dropped, and visible ones fade out over 300 ms (#691).

**Draw-time deadline:** `deadline_ms = event.t_mono_ms + expiry`, in the process-wide monotonic clock that the overlay also reads. If the first draw would come after the deadline, the overlay drops the line and sends `BarkDropped{Late}`. Once shown, an own-initiative line holds for its full display time (P2 §2.3, J3 #13).

### 9.5 Seeds and pools

**Serving order:** generated lines (≤ 16 per key), then seeds. `foe_fled`, `foe_healed`, `status_plea` and `status_foe` have no seeds, so they are silent until their pools exist. Serving never touches the network. Once a key is exhausted for a speaker, its least recently said line is served (O31).

**Seeds** (the zero-network floor): 3 lines per card for each of 12 keys (`engaged`, `struck_hard`, `low_hp`, `ally_fell`, `foe_fell`, `player_fell`, `idle`, `addressed`, `greet_npc`, `answer`, `status_self`, `status_warn`; a character profile may also seed `greet_player`: optional, exactly 3 lines when present in a shipped file, and rule 8's no-greeting clause does not bind it, §4.5; a non-hostile card greets from its pool only, since rule 8 binds cards): 216 over the six cards; the fallback card has 9 of them (no `idle`, `addressed` or `greet_npc`): 27; each persona has `greet` and `beckon` (3 each, 36 over six) and each of the four fighting personas the eight combat keys of §9.11 (96): **375 seed lines in all** (was 141), all original. `foe_fled`, `foe_healed`, `status_plea` and `status_foe` are pool-only.

**Pool key:** `"{card}@{card_hash}/{variant}/{trigger}/{ctx}"`, for example `vulgar_militia@3fa9c2d1/cutthroat/ally_fell/vs:tarnished` or `godrick_soldier@81d0e7aa/veteran/idle/limgrave:dusk:rain`. For combat types `ctx` is the opponent bucket, `vs:tarnished` or `vs:other` (an NPC opponent); `idle` keeps `{region}:{time}:{weather}`; `answer:{t}` keys take the answered key's bucket; status keys are `status_self:{status}` and so on, with the opponent bucket. Persona keys are `persona:{id}@{persona_hash}/{stage}/{trigger}/{ctx}`, `persona_hash` covering the player's layer. Character keys are `character:{id}@{profile_hash}/{gates}/{trigger}/{ctx}`, `gates` the bit set of its active `knows_when` entries (§4.5).

**Context buckets** (`idle` only; combat triggers use the opponent bucket above, never a context bucket):
- **Region** `RegionKey` (`regions.toml` maps PlaceName IDs and map areas to keys; ER04 §3.1):

  | Keys | Sky |
  |---|---|
  | `limgrave`, `stormhill`, `weeping_peninsula`, `stormveil`, `liurnia`, `raya_lucaria`, `caelid`, `dragonbarrow`, `altus`, `gelmir`, `leyndell`, `mountaintops`, `snowfield`, `haligtree`, `farum_azula`, `shadow` (DLC overworld), `shadow_legacy` (`m20`–`m28`) | yes |
  | `volcano_manor`, `roundtable`, `underground` (`m12`), `depths` (`m30`–`m35`, `m39`, `m40`–`m43`) | no |

  *Later (2026-12-23, WHY§1648; engine 2d69cc0e):* built for the dungeons. `regions.toml` lists each region's `maps`, an
  area of the game's or one block of it, and the core reads the region from the block the Tarnished is on. The depths
  are the deep root (`m12_03`) and the sewers (`m35`); the caves, catacombs and tunnels stay unknown, since a stage
  counts who is met in one with the land above it, and so do the open world and the expansion, until the area number of
  the nearest site of grace tells them apart.

  *Later (2026-12-23, WHY§1669; engine 2d69cc0e):* the open world has it too. `areas` lists the area numbers that the
  sites of grace of a region carry, and the region is that of the nearest one. Near a border the nearest site can be a
  neighbour's, so `beside` names the regions that touch this one, and the talk guard lets a stage of such a region pass
  where the ground was read this way. An area that is nobody's region stays unknown.

  The Sky column also decides whether a persona whose stage `at` is that region gets the Sky path of world news (MEM §12.5). `regions.toml` also holds our own short phrase per region for prompts ("open grassland and old ruins by the sea"). A proper region name may appear in a line only if it is in the card's lexicon.
- **Time** (from `WorldAreaTime`): `dawn` 05:00–06:59, `day` 07:00–16:59, `dusk` 17:00–19:59, `night` 20:00–04:59. Regions without sky use `-`.
- **Weather** (from series flags 570–575, ER04 §3.3): `fair` (clear, cloudy), `rain`, `snow`, `fog`, and `-` (other, no sky, or **the flags not yet verified by S6**).

**About the Tarnished as of someone else** (since 2026-12-24, engine 2d7b0afb, WHY§1737): against the Tarnished
(`vs:tarnished`) the check refuses a line that speaks of them so, "the Tarnished bleeds" or "Tarnished falls", and the
second try's reminder says why. `answer`, `status_warn` and `status_plea` speak to a comrade, where it is right.

**Idle serving fallback:** `{r}:{t}:{w}` → `{r}:{t}:-` → `{r}:-:-` → seeds. This is safe because validation rejects time or weather words in any key whose bucket is `-`.

**Generation:**
- **When:** lazily, on a card variant's first sighting, at a calm moment (resting, or 60 s without a combat signal). Never in a boss fight, never while a local model is serving dialogue (DESIGN §9.3), and never while a conversation is open on a local provider. *Since 2026-12-25 (WHY§1841):* nor while a line of a person's own accord or a call-out's answer is awaited from one; a batch in flight then gives way, as to a conversation.
- **Order:** the seen variant's combat triggers for `vs:tarnished`; `vs:other` once an NPC-pair fight with that card is first seen; an `answer` key once its answered key exists; status keys once S8 passes; then `idle/{region}:-:-`, then the exact current idle context once weather is verified. The limits are unchanged.
- **Limits:** one `bark_pool` job in flight; `pools.max_jobs_per_session = 60` (0 turns pools off); the wizard's optional pre-bake covers the 6 shipped cards; the wizard warns against `:free` models.
- **Failure:** retry once, then mark the key `failed` with a 1 h backoff. Seeds keep serving.

*Since 2026-12-25 (O262; engine f270263c; WHY§1847):* nothing is written ahead by itself. `features.fight_lines` (on) has a
new line written for the fighter something happens to: one call for one line of at most 40 tokens (the slot `bark_fight`,
ARCH §11.4), one at a time, of the triggers that have written lines. The program chooses the line's shape (a cry, a
statement, now and then a question), so that questions stay near one in ten. A line that hasn't come in 1.5 s, or that the
checks refuse, gives way to a written one, and the pacing is that of every line. `pools.max_jobs_per_session` is 0 at
first; "Write lines now" on AI › Models and servers still writes batches when the player asks.

**Validation, line by line** (a batch is accepted if ≥ 8 of 16 pass; P3 §6.3):
1. sanitizer steps 0–6;
2. 1–2 sentences, 1 to `bark_words_max` words, ≤ 120 bytes;
3. no hard-lint word (banned, safety, promise patterns);
4. proper nouns from the card lexicon only; sentence-initial capitals must be common English words (bundled word list);
5. no player name; "Tarnished" in ≤ 25% of the accepted batch;
6. no amnesia words (§4.4 rule 2) and no gendered pronouns (rule 1), short forms such as *he's* among them, whoever
   speaks: a batch is written before its foe is known (WHY§1760);
7. context: in `-` keys no time, weather or place words (`lexicon/context_words.toml`, with per-card exemptions); in context keys a time or weather word must match the key's bucket;
8. no signature coinages (`lexicon/signature.toml`);
9. no meta text (JSON fragments, "line", "bark");
10. dedupe after normalisation against the key's lines and its seeds, and within the batch; near-duplicates (word-set Jaccard ≥ 0.8) are rejected. *Since 2026-12-25 (WHY§1844):* so is a line that begins with the same two words as another of its batch; questions may be a quarter of the accepted batch, as "Tarnished" may, and those past it are left out; a batch of one line is held to neither. The task itself asks for four bare cries or single words, at most three questions and no two lines that begin alike;
11. in a `vs:other` key, no line names or addresses the Tarnished. Combat seeds are written opponent-neutral (a lint), so a seed fits either opponent.
- *Later (2026-12-19, WHY§1384):* built as part (a) of slice 9. Seeds and generated lines share one line checker;
  step 7's buckets are `context_words.toml`'s `[bucket]`; step 4's sentence-initial clause waits for a word list whose
  licence is checked; the player's name counts whole and by each word of four letters or more; "line" is meta text
  only before a colon or a number.

**Storage** (`pools.sqlite`, global; shared by playthroughs):

```sql
CREATE TABLE pool_line (
  id INTEGER PRIMARY KEY,
  key TEXT NOT NULL,                 -- full pool key
  card TEXT NOT NULL, card_hash TEXT NOT NULL, variant TEXT NOT NULL,
  trigger TEXT NOT NULL, ctx TEXT NOT NULL,
  text TEXT NOT NULL, norm TEXT NOT NULL,
  model_fp TEXT NOT NULL,            -- generating model fingerprint
  created_at INTEGER NOT NULL,       -- unix ms
  retired INTEGER NOT NULL DEFAULT 0,
  served INTEGER NOT NULL DEFAULT 0,
  UNIQUE (key, norm)
);
CREATE INDEX pool_line_key ON pool_line (key) WHERE retired = 0;
CREATE TABLE pool_key (
  key TEXT PRIMARY KEY, status TEXT NOT NULL,   -- ok | failed | pending
  attempts INTEGER NOT NULL, next_try_at INTEGER, last_error TEXT
);
```

A changed `card_hash` retires the old lines (kept 30 days for audit, never served).

**Serving algorithm (pure):**

```cpp
std::optional<LineRef> pick_line(const PoolKey& key, ChrHandle speaker, std::optional<LineId> squad_last,
                                 const BarkState& st, Rng& rng) {
    const auto& ring = st.ring(key);                       // last 6 served for this key, all spawns
    const auto& said = st.said_by(speaker);                // a speaker repeats a line only once the key is exhausted
    auto ok = [&](const LineRef& l) { return !ring.contains(l) && !said.contains(l) && l.id != squad_last; };
    auto pick = [&](const auto& lines) -> std::optional<LineRef> {
        std::vector<LineRef> fit;
        for (const LineRef& l : lines) if (ok(l)) fit.push_back(l);
        if (fit.empty()) return std::nullopt;
        return fit[rng.below(fit.size())];
    };
    if (auto l = pick(st.generated(key))) return l;
    if (auto l = pick(st.seeds(key.card, key.trigger))) return l;
    if (auto l = st.oldest_in_ring(key); l && !said.contains(*l)) return l;   // relax the ring first
    return st.least_recent_said(speaker, key);             // exhausted: the speaker's least recently said line (O31)
}
```

`rng` is seeded with `hash(event_id, speaker, journey)`. The ring and the per-speaker sets live in RAM and are cleared on loading. Handles change on respawn, so the per-speaker set resets naturally.

### 9.6 Density targets as replay assertions (J3 graft 12)

Scenarios use the synthetic DSL of DESIGN §6.8 and run over 5 seeds (line choice only):

```text
# tests/scenarios/barks/camp_of_five.scn
spawn 5 card=godrick_soldier at=(0,0,0) spread=6m     # handles s1..s5
spawn player at=(0,0,45)
move player to=(0,0,8) over=6s
hit player -> s1                                  # hit exchange: Engaged 0.9
hit s1 -> player
wait 12s; kill s1 by=player
wait 12s; kill s2 by=player
wait 12s; kill s3 by=player
wait 12s; kill s4 by=player
wait 12s; kill s5 by=player
expect count(line.combat) per fight in 2..=4          # 3 at the defaults: engaged, then ally_fell at the 1st and 3rd kills
expect max(count(line.combat) per rolling 60s) <= 6 except trigger=player_fell
expect min(gap(line.combat)) >= 2.5s except trigger=player_fell
expect all(line.shown - event.t <= rule.expiry)            # C6: 100% shown before expiry
expect p95(line.shown - event.t) <= 2s                     # C6 (0.5 s until O262; WHY§1873)
expect line{trigger=engaged} within 1.0s of first Engaged; none after 2.5s
expect none from dead speakers
```

| Scenario | Assertion |
|---|---|
| `sentry_lockon.scn`: lock-on alone, confidence 0.3 | No `engaged` line (#771) |
| `boss_lines.scn` (rewritten from `boss_arena.scn`) | Detector unverified: 0 lines in the fight; verified: lines only while no scripted line plays; 0 calm lines while `boss.active` (C8) |
| `player_death.scn` | `player_fell` shown ≤ 1.2 s after `PlayerDied` and never once banner 5 shows |
| `conversation_end.scn` | No bark within 3 s of `ConversationEnded` |
| `epoch.scn`: talk key during a pending bark | The bark is dropped |
| `ambient_walk.scn`: 10 min passing camps | ≤ 2 ambient lines per minute; no ambient line while engaged ≤ 25 m |
| `persona_near.scn` (S3 not passed) | No bark within 15 m of a persona or of any non-persona `named`, `merchant`, `summon:npc` or `invader` NPC |
| `no_camera.scn` | Feed lines only; same counts |
| `late_draw.scn`: the overlay stalls 3 s | `BarkDropped{Late}`; nothing shown late |
| `busy_fight.scn` (new) | §9.11's busy-fight table line for line, with its preconditions; ≤ 2 labels; no group twice within 8 s. A second case with Blaidd's detector unverified: his lines are held, the rest as in the table, except that `ally_fell` M2 at 30.0 is admitted (the window holds 5) |
| `chatter.scn` (new) | §9.8's exchange ends after 3 lines; no NPC answers its own line; ≤ `talk_max` per window |
| `next_speaker.scn` (new; two CI characters and a persona, mock `decisions`; pairs since O97) | A heard line with no addressee and two profiled listeners, the Tarnished within `range.talk_m`, makes one decision call, whose options are the legal (speaker, addressee) pairs of §9.2's table and silence, at most 12; a "silence" answer shows no line and reserves no slot; a picked pair's line goes to the pair's addressee (its `to` and `to_whom`) whatever the reply says, and one addressed to the Tarnished shows as a page and arms Answer (§5.9); with the Tarnished concealed, no pair addresses it; a line addressed to one listener makes a call with that listener's pairs, and with the Tarnished out of range and no other NPC near, it makes none (one pair); with the slot unset or the call late, the nearest listener answers the heard line's speaker (§9.2); a mock System One provider that fails gives one chat-format retry on the fallback model, then the rules (O96); in a fight, no call |
| `addressee.scn` (new, O97; two CI characters and a persona, mock `decisions`) | The Tarnished talks to the persona with both characters within 8 m: each sent line makes one decision call whose options are the three, with no silence, and whose rule is the header's target; the line's audience entries read `direct` for the pick and `overheard` for the others; a pick of a character ends the conversation with `retarget` after its current page and opens one with the character in the same box, the header naming it, and only the character answers; a character's name the header shows, typed in the line, reaches the call as its label, never as the name; with one character beyond 8 m and the other asleep, no call; with the slot unset, the call late or the requests per hour spent, the header's target answers; a call-out to a card makes no call |
| `speak_up.scn` (new; the Lantern-Keeper) | A beckon line at range entry once prepared; none after a native talk at that stage (and none for a native talk ending ≤ 10 s before `StageChanged`); again after 300 s; none at an `asleep` stage; none with S3 not passed; with `approach` `unknown` none in the visit's first 5 s, nor before the game's own line for it has ended (`test_approach.cpp`); none on a journey adopted mid-playthrough without a `talked` flag, and none after "Forget this NPC" until the next `StageChanged`; the Tarnished passes at 15 m (the line is prepared, never shown, and discarded), comes back to 6 m at 120 s, and a beckon line shows; the line cancelled by opening the chat box; the Tarnished lingers at 15 m for 5 min: one preparation and no other call (a persona's autonomy tick needs the Tarnished within `range.talk_m`); after that discard, the Tarnished crosses 20 m inward five times in a minute: no further request until a line shows |
| `autonomy_bound.scn` (new; 32 generics in range) | Own-initiative calls ≤ `talk_max` per window; a silent answer spends its slot; no autonomy call on a tick while pacing would refuse |
| `npc_vs_npc.scn` (new) | Soldiers against a spirit summon, with S7's `last_hit_by` check for NPC attackers passed: `Hit` engagements, `engaged` and `struck_hard` from the soldiers, none from the mute summon. With it unverified: no NPC-pair engagement, no `FoeKilled`, and no line from the pair |
| `status_edges.scn` (new, S8 fixtures) | Each verified status's events within 0.5 s; none before S8; an asleep NPC silent |
| `autonomy_subjects.scn` (new) | The Lantern-Keeper (persona) and a card squad: consecutive autonomy ticks offer consecutive subjects (§4.6); a "." answer spends the slot and the next tick offers the next subject; an empty list renders no subject clause; with S8 unverified no generic autonomy or idle line plays, while combat lines do (O44) |
| `character_profile.scn` (new; `test_tollwarden`) | Binding unverified: no line, and the NPC resolves to the fallback; verified with its `[[boss]]` record absent: held; recorded: while its bar shows, combat lines only (rule (a)), from seeds and pools, none live, and no calm line during `boss.active`; with the row bindings removed from the scenario's index, the bar binds alone and the NPC is unbound once the bar hides; no call-out opens on it, in the boss fight or out of it (cards only, §5.2 rule 6); others' prompts show its `brief`, never its runtime name |
| `player_profiles.scn` (new) | A layer edit applies at the next request; a refused file keeps its last good version and names file, field and line; a stale `rev` is refused; reset per field and per slot work; a `[[seen]]` record that disagrees with the live row keeps the NPC unbound; canary strings never appear in logs, toasts or the bundle. *As built (2026-12-22, WHY§1521):* by the fake game's cases `-graceui-editor`, `-graceui-own` and `-graceui-hand` and the content's own tests, not by a scenario of its own |

If a density assertion fails, the fix is in data (pacing values and cooldowns), never in code.

*As built (2026-12-22, engine ca620b5c):* `tests/scenarios/barks/` holds a scenario where the DSL can stage it. These are held by
unit tests: `conversation_end` and `epoch` (the pacer's, the core's and the conversation's), `busy_fight` (the
scheduler's), `next_speaker` and `addressee` (own lines', the conversation's). `npc_vs_npc_held.scn` is `npc_vs_npc`
with S7 unverified. Left: its verified half, `status_edges` (S8) and `no_camera`.

### 9.7 Call-out (DESIGN §9.6; ships in v0.6)

- **Gate** (at open and at send): the target's `dialogue` allowance holds (§1.4); no boss fight; not in combat; no
  engaged (≥ 0.6) hostile ≤ 25 m; **no hostile ≤ 10 m, the target included** (J1 #18). The target must be a card with
  `replies`, chosen by lock-on or by cone ≤ 20 m (§5.2 rule 6; as built, by the cone: below), so the usable window is
  10–20 m; a non-hostile character converses instead (O45). An unaware sentry is fair game.
- **Box:** "Call out to {label}". 80 chars, with a red edge reading "the world does not wait". The same input capture as chat. Danger closes it and keeps the draft.
- **Rules:**
  - each call is one exchange, and the player may call again (O31);
  - nothing is stored except a T event;
  - nothing changes in the game, and the soldier attacks when its AI decides to.

```mermaid
sequenceDiagram
  participant P as Player
  participant O as Overlay
  participant C as Core
  participant N as LLM (bark_live)
  P->>O: talk key (card target at 10–20 m)
  O->>C: OpenCallout(target)
  C->>C: gate → box Shown, epoch += 1
  P->>O: line ≤ 80 chars + Enter
  O->>C: Submit(text)
  C->>C: re-check gate (fail → close, keep draft)
  C->>N: stream(callout prompt), 1.5 s first token, 3 s total
  alt valid line in time
    N-->>C: line → sanitize → validate
  else miss, empty or invalid
    C->>C: addressed seed (no-repeat ring)
  end
  C->>O: label on the target (feed if no camera), box closes
  O->>C: BarkShown
```

*Since 2026-11-22 (WHY§364 (5), WHY§399, WHY§420):* the call-out box waits for v0.6 with the rest of the call-out,
though the roadmap had it beside the chat box in v0.2 (S11.4.c, now S15.1.a). The first conversation takes no target by
§5.2's rule 6, and its UI model has no call-out verb or `OpenCallout` event until then.

*As built (2026-12-22, S15.1.a; WHY§1528 to WHY§1531):* the talk key asks the conversation first and the call-out only
when that finds nobody.

- **Target:** by the camera's cone, within 20 m. A lock-on counts as danger to both gates, so the key says "Not now:
  danger is near." The hint, "Call out" with the card's label, shows once the same character has led for 500 ms and the
  moment is safe. A card's character that is no foe may be called out to at any distance up to 20 m.
- **Box:** the chat box's surface with a flag, at the foot of its panel; it takes the keys and leaves the mouse to the
  game. It closes with Enter, not with the reply. It also closes when the character is gone or 24 m off, and keeps the
  draft for a minute for the same character. While it is open or an answer is awaited, no NPC starts a line of its own.
- **Reply:** the card's block and the pools' frame first, then `prompts/callout/02_task.j2`. The line is checked as a
  pool line of 12 words at most. After 3.5 s, or with no model for the job, a written `addressed` line is said. It waits
  for no sleep signal (O44) and no pacing, and no NPC starts a line within 3 s of it, as after a conversation. A new
  call-out takes the place of one still awaited.
- **Kept:** nothing but `CalloutSent` and `CalloutReplied`, for the session, and the call's row in AI › Requests.
- **Since Q9** (2026-12-22, engine 4dad5338; WHY§1562, WHY§1563): what the asker wants and the card can't know is scoffed at or sent off, about the
  thing asked, instead of "I do not know"; and the prompt lets the word "Tarnished" in for one call in three, saying
  "you" otherwise. An answer repeats neither what one near has just said nor any of the last eight answers (WHY§1566).

### 9.8 NPC-to-NPC exchanges (O34, O39)

NPCs can react to each other's lines, and greet each other to start a dialogue, limited only by pacing and allowances.

- **Lines are events.** Every shown own-initiative line and every committed reply is an `NpcSaid` event (ARCH §8.6): P with a profiled speaker (a persona or a character, O45; stored, with its audience), K with a card speaker (RAM only, TTL `heard_ttl_s` = 6 s, key `said:{speaker}`). It carries `to` (the addressee, if any), `motive` and the line (a card's text is held in RAM only, with its pool or seed id). The speech radius (16 m) decides who hears it.
- **Who may answer.** The addressee, if the line has one; otherwise the nearest listener within 16 m, on the speaker's
  side for a calm line and on either side for a Combat-class line, except that outside a fight, with two or more
  profiled listeners eligible, the next-speaker decision picks one of them or silence (§9.2). Never the speaker itself
  (never react to your own lines). The answerer needs the `npc_to_npc` feature and allowance, a voice source, alive and
  conscious, and no conversation with the Tarnished. *2026-11-21, O97:* the decision picks the answerer with whom it
  addresses, as a pair (§9.2), so an answer may go to the Tarnished or to another NPC instead of the heard line's
  speaker, the rules' addressee; a line with an addressee is still answered only by that addressee, so the rule
  below that ends a chain holds.
- **Persona listeners.** The heard line enters block 9's "just now" lines (MEM §1.4: "{speaker} just said to {to}: "…"",
  the quoted line cut at a word boundary, with "…", so that the whole heard line stays ≤ 25 tokens by MEM §0's estimate)
  only if the names leave room for 3 words or more; otherwise the persona gets "{speaker} just said something to {to}."
  without the text (a line with no addressee: "{speaker} just called out: "…"" / "{speaker} just called out."). A heard
  line never adds a `known()` path (as the Tarnished's word never does, MEM §12.5), so no news spreads between personas
  (DESIGN §18, "Shared news"). Outside a fight, with `npc_to_npc` on, the persona may answer with one live line
  (Autonomous class, the `answer` motive line of §7.8). In a fight, personas answer only through their combat types. A
  listener bound by a character profile follows the same rule since O45 (DESIGN §7.8).
- **Generic listeners** answer from authored response pools keyed to the line they answer: pool key `{card}@{hash}/{variant}/answer:{answered_trigger}/{ctx}`, generated by `bark_pool` with the answered key's last 6 lines as the moment, plus 3 `answer` seeds per card that fit any line ("Aye." "Hm. If you say so." — ours). Combat class in a fight (cross-side banter is natural: a soldier answering Blaidd's taunt), Autonomous outside.
- **Greetings.**
  - **`greet_player`.** On `CameNear{X, Tarnished}`: X not hostile to the Tarnished, with a voice source and the allowance. Personas speak one live line (§5.9), and so, since O45, does a non-hostile NPC bound by a character profile, once S8 allows its calm lines, its `greet_player` seeds the fallback (O44; §4.5; DESIGN §7.8). Generics greet only from a card that is not hostile, from its pool alone, because seed rule 8 ("no friendly greeting toward the Tarnished", §4.4) stays for cards; the six v1 cards and the fallback are hostile, so in v1 only personas and non-hostile NPCs bound by a character profile greet the Tarnished.
  - **A concealed Tarnished** (ARCH §8.7; DESIGN §9.4). While the Tarnished is concealed from X (crouching more than
    5 m from X, or under an invisibility effect, each once verified in game), no greeting and no line addressed to the
    Tarnished starts: `CameNear{X, Tarnished}` waits until it is no longer concealed from X, so standing up near X
    greets as arriving does. A conversation the Tarnished opens is untouched.
  - **`greet_npc`.** On `CameNear{X, Y}` for two NPCs on the same side (the same card or the same live team), or, once S7 verifies the team-pair table, a pair it marks not hostile, with the Tarnished within `range.hear_m` of X, so the player overhears it; cooldown 300 s per pair. It opens an exchange.
  - **One line, several motives.** A persona's greeting carries a news cue when one is armed (O30) and the quest business when `stage_talk` is armed (its task block then renders the `stage_talk` motive line alone, which already says the Tarnished is near, never both lines; §7.8); one line serves all of them, and each motive's cooldown is recorded.
- **Exchanges.** A greeting between NPCs (`greet_npc`) or any heard line can open an exchange; its lines form one group for step 2 of the admission (§9.4). The player sees it as overheard lines (labels and feed). Native talk and the player's own conversation take precedence (§9.4's gates).
- **How pacing stops a chatter loop.** Three soldiers A, B and C at a camp, the Tarnished 15 m away and unseen:

  | t (s) | Line | Why |
  |---|---|---|
  | 0.0 | A greets B (`greet_npc`, addressed to B) | Pair (A, B) cooldown 300 s starts; talk window 1/4 |
  | 2.5 | B answers A (`answer`) | The addressee answers; B's `answer` cooldown runs to 22.5; window 2/4 |
  | 5.0 | A answers B (`answer`) | A's own `answer` cooldown was free; window 3/4 |
  | 11.0 | — | A's line, addressed to B, expires (6 s TTL); only B may answer it, and B is cooling down: the exchange ends |

  The rule that ends it: a heard line lives 6 s, shorter than the 20 s `answer` cooldown, and a line with an addressee (the Tarnished or an NPC) can be answered only by that addressee, so every participant answers at most once per 20 s and the chain dies when the next answerer is cooling down. The gap (2.5 s) and the talk window (4 per 60 s) bound the rate on top. No count and no chain depth exist.
- **Setting:** `features.npc_to_npc` (default on) and the `npc_to_npc` allowance per type and slot (§1.4).
- *2026-12-19, as built for personas (roadmap S13.2.n; WHY§1372 to WHY§1376):* heard lines are kept 6 s in the core
  and read at the next step; a persona's answer is a live line on the dialogue slot with no seed, dropped 8 s after
  the line it answers, and a heard line stays a moment while it lives, since the pacer's gap holds the first steps.
  An answer to an NPC is a label and a feed line, its NpcSaid addressed to that NPC; one to the Tarnished, which the
  decision may pick (§9.2), is a page it may answer. Block 9 takes a heard line as a fragment, as its other "just now" lines are (MEM §1.4's forms without their stops). Generic answers,
  `greet_npc` and the remarks on a deed are still to come.
- *2026-12-19, greetings between personas as built (roadmap S13.2.n; WHY§1380, WHY§1381):* the pair's `CameNear{X,
  Y}` is the scheduler's own (DESIGN §6.5's note): two personas of one side within `range.talk_m` for 1 s, re-armed
  beyond it plus 4 m, a pair first seen together never. X, the nearer the Tarnished, greets Y, or Y greets X where X
  may not speak: a live line with no seed, addressed to Y, which Y may answer. The pair's 300 s hold either way round;
  dropped 8 s after the arrival. Cards will greet from their pools (S13.2.c).
- *2026-12-22, cards as built (roadmap S13.2.c; WHY§1467):* at rest alone, once S8 verifies the sleep signal for the
  card. Two cards of one side that come near each other greet, and a card answers the line said to it, or, for a line to
  no one, the nearest card of the speaker's side answers where no persona of that side heard it: from its generated
  lines (`greet_npc`, `answer:greet_npc`, `answer:idle`, with no place, hour or weather), then its seeds. The Combat
  class's answers are not built: at the pacing's defaults none could show (§9.1's delay against §9.4's gap).

### 9.9 Autonomy (O37)

An NPC within range can be prompted every period (a setting) to speak.

- **Timer:** `AutonomyTick{subject}` for each NPC every `autonomy.period_s` (default **120 s**, bounds 30–1,800), phase-staggered by `hash(handle) mod period` (the `IdleNear` precedent, ARCH §8.2), emitted only for NPCs within `range.talk_m` (personas) or `range.hear_m` (generics) of the Tarnished. The tick is emitted whatever `autonomy.enabled` says: that switch gates only the `autonomy` motive, so `stage_talk`, which also uses the tick as an edge (§5.9), still fires with autonomy off.
- **Eligible** when `autonomy.enabled` and the `autonomy` allowance hold, the NPC has a voice source, is alive and conscious (a card or character only once S8 verifies the sleep or senseless signal, O44), passes the calm gates of §9.4, is not in a fight (in a fight its combat motives speak) and is not already in an exchange; and **pacing would admit a line now** (§9.4 admission step 3, Autonomous class, key `autonomy:{speaker}`). Otherwise the `autonomy` motive skips the tick and makes no call.
- **The call:** a persona or, since O45, a character on `dialogue` with its own prompt (a character's built from its bio, DESIGN §7.8) and the autonomy task (§7.8); a card on `bark_live` with its profile block (§7.8). Each call offers one of the speaker's `subjects`, by §4.6's rotation; the model may take it up or speak of something else. Silence is a legal answer; the reservation keeps its window slot (§9.4), so silence spends the slot.
- **Ships:** v0.3 for personas (Kalé), v0.4 for generics; `autonomy.enabled = true` by default, except on the wizard's free-model presets.
- *2026-12-22, cards as built (roadmap S13.2.c; WHY§1471):* the nearest ticking card within `range.hear_m`, one call at
  a time, dropped after 5 s, at a new input, in a conversation or when a gate closes. The prompt is the pools' frame and
  card block, then `prompts/live/02_task.j2`; the line passes the pool lines' checks. Region and weather are not in it.

**Worst-case model calls at the default settings.**
- Only the `Autonomous` class makes own-initiative calls (persona lines on `dialogue`, generic autonomy ticks on `bark_live`). `Combat` and `Ambient` lines, persona combat lines included, come from seeds and pools and call nothing at the moment they play.
- By the reservation rule, own-initiative calls are at most `talk_max` per `window_s`: 4 a minute, **240 an hour**, whatever the number of NPCs or the autonomy period. The timer alone would give N × 3,600 / period (32 NPCs at 120 s: 960 an hour).
- Cost at that worst case: all persona lines ≈ 240 × $0.0002 ≈ **$0.05 an hour** on the cloud-budget preset (≈ $0.10 with DeepSeek V4 Flash on `dialogue`); all generic ticks ≈ 240 × $0.00006 ≈ $0.014 an hour (≤ 615 tokens each, with a subject and `instructions`) (ER06 prices, LIKELY and volatile). Typical play is far lower: one persona in range for two minutes costs a greeting and at most one autonomy line.
- On a local provider: at most 4 short requests a minute. The priority becomes replies (`dialogue`) > own-initiative `dialogue` requests > `bark_live` > `memory` > `bark_pool`, and an own-initiative request is cancelled by the input epoch, so it never delays the player's reply.
- Not own-initiative, so outside this bound: conversation replies and call-out replies (player-driven), and pool generation (≤ `pools.max_jobs_per_session`, 60 jobs a session, persona and answer keys included).

### 9.10 Status reactions (O40, O41)

NPCs know their own status effects, see each other's, and can react: warn each other, ask for healing, show fear. With O41, v1 reactions are spoken only; fleeing and healing come with actions in a later version.

Statuses are our own event types; every status is game knowledge, LIKELY, until S8 confirms it as a mechanic with its gauge slot and its SpEffect classification, and a status S8 does not verify never fires. The GAL fields it needs are owed to S8 (ARCH §6.7).

| Status | Event shape | Own words ("you, now") | Witnessed words ("just now") | Feeds `conscious` |
|---|---|---|---|---|
| `Frostbite` | Lasting: `StatusStarted` / `StatusEnded` | "frost biting you" | "{x} is frost-bitten." | No |
| `Poison` | Lasting | "poison in your blood" | "{x} is poisoned." | No |
| `ScarletRot` | Lasting | "rot in your flesh" | "{x} is rotting where they stand." | No |
| `Sleep` | Lasting | — (an asleep NPC never speaks) | "{x} has fallen asleep." | Yes: asleep |
| `Hemorrhage` | Burst: `StatusBurst` | "bleeding badly" | "{x} is bleeding badly." | No |
| `Madness` | Burst | "your mind reeling" | "{x} reels, as if struck mad." | Briefly: senseless while it lasts, if S8 shows a stagger |
| `DeathBlight` | Burst | — | "{x} has dropped dead where they stood." | The victim is dead |

- **Own and witnessed.** The subject perceives its own statuses (`direct`); others within the witnessing radius (20 m) perceive them (`witnessed`; for the Tarnished, also `on_screen`). There is no line-of-sight test in v1 (DESIGN §5.4). The "you, now" line carries an NPC's own active statuses (§7.3); others' visible statuses reach a persona as "just now" lines (MEM §1.4) and a generic through the K store.
- **Reactions spoken in v1** (§9.1's catalogue): `status_self` (pain or fear at its own status), `status_plea` (asks its side for help or a remedy, in words only), `status_warn` (warns someone on its side of their status), `status_foe` (remarks on a foe's status, a taunt or a note of fear). Each is a Combat line in a fight and an Autonomous line outside one. Outside a fight a persona speaks one live line with the status motive (§7.8), within `talk_max`. Pools are keyed per status (`status_self:poison` …); seeds are 3 status-neutral lines per card and per fighting persona for `status_self` and `status_warn`. Lines describe in words and promise nothing (the hard promise lint): "Someone, a remedy!" passes; "I'll heal you" does not.
- **Fail closed.** Until S8 passes, no status event is emitted, no status word reaches a prompt and no status line plays; the settings and allowances exist and do nothing. Each status goes live separately, as S8 verifies it.
- **Setting:** `features.status_awareness` (default on) and the `status_awareness` allowance per type and slot (§1.4). With the feature off, no status word reaches any prompt and no status line plays, as before S8; status events still feed `conscious`. With an NPC's allowance off, its prompts carry no status words, neither its own in "you, now" nor others' in "just now", and it speaks no status reaction (`status_*`); other NPCs' awareness is unaffected. With `self_awareness` off and `status_awareness` on, the "you, now" line renders the status words alone.
- **The link to "conscious".** S8's sleep signal (the sleep ailment's SpEffect, and resting or lying animation ids for scripted sleepers) is the runtime half of `conscious` (§3.2): it can lower `awake` to `asleep` for any NPC, persona or generic, and a sleeping NPC neither speaks nor, as a persona, perceives.

### 9.11 Combat for every combatant and boss fights (O42)

Combat dialogue is on by default for every type, for any NPC engaged in combat with the Tarnished or with each other, boss fights included, and a combat line fires only when that NPC is not speaking scripted dialogue.

- **Engagement between any two combatants** (DESIGN §5.3, ARCH §8.7): the machine runs per pair (A, B) on hostile sides: the Tarnished and a hostile NPC (as today, with every start condition), or two NPCs on different sides that exchange hits or that the team-pair table marks hostile. For NPC pairs only two start conditions exist: `Hit` (0.9), a hit exchange between them (`Struck{att: A, vic: B}` either way, from HP deltas and `last_hit_by`, both read today), from v0.4 once S7 has verified `last_hit_by` for NPC attackers (until then NPC pairs never engage, `FoeKilled` is not emitted, and a `Struck` on an NPC victim whose `last_hit_by` names another NPC carries `att: None`); and `Near` (0.6, ≤ 8 m), only once S7's additions have verified a **team-pair table** in `teams.toml` (which live team pairs fight each other). Lock-on conditions are the Tarnished's only. An NPC's current AI target has no tested offset (ER05 §6.2); S7 may find one later behind the same signal. Squads form per side (same card, or the same live team for non-card NPCs).
- **In v1 practice:** soldiers against the Tarnished (as today); soldiers against the Tarnished's spirit summons and NPC allies, once S7 has verified `last_hit_by` for NPC attackers (the summon is a mute opponent, the soldiers speak); persona allies against enemies (Blaidd, Alexander: mostly inside boss fights, so held until S3's detector passes for them).
- **Named NPCs in combat** speak combat lines in their own voice, **from seeds and pools, never live**: a combat line is
  worth showing only within its 1.2–3 s expiry and C6 wants 95% within 0.5 s, which a live call (1.5 s to the first
  token on `bark_live`) cannot meet. Seeds: `[seed]` in the persona file, 3 lines for each combat type the persona can
  meet (`engaged`, `struck_hard`, `low_hp`, `ally_fell`, `foe_fell`, `status_self`, `status_warn`, `answer`: 24 lines)
  for the four personas who fight in v1 (Blaidd, Alexander, Patches, Varré; Kalé and Boc never fight). Pools:
  `bark_pool` jobs with the shared bark frame (cache A) and the persona block (cache B: identity, voice and the active
  stage's `road`), whose stance comes from that identity and road, with no hostility or amnesia clause; a `vs:other`
  job, the bucket a summoned persona meets, adds its `companion.skills` and `companion.beside` to the moment (O85;
  proposal 0004 §3.3); validated like card pools; key `persona:{id}@{persona_hash}/{stage}/{trigger}/{ctx}`, `ctx` the
  opponent bucket (§9.5). The latency budget is the persona combat line row of DESIGN §1.4: shown ≤ 0.3 s after the
  event, dropped at expiry. They show as labels and feed lines, with the persona's name in the feed.
- *Later (2026-12-20, WHY§1399 to WHY§1401):* built as part (e) of slice 9. The identity gives each persona who fights
  a card for the pools (its stages as variants, its own name and title its only proper nouns), so the cache, the batch
  and the store take its keys unchanged, and the job fills them while the persona is in the world, at its stage. The
  amnesia rule stays: pooled lines serve any later meeting, so each line speaks of the moment alone.
- *Later (2026-12-20, WHY§1415):* the four who fight have their lines (the Lore session's sheet S1: 96, and 24 for
  the half-wolf's maddened stage). A stage's `[stages.seed]` may carry the eight combat keys, all or none, where the
  persona's own `[seed]` holds them, kept by the later stages as greet and beckon are; `fights = false` bars the keys
  at a stage where the character cannot fight, which then has no combat line and no pool line prepared.
- *Later (2026-12-26, WHY§1976):* a third value, `fights = "written"`, for a fighter whose lines are his author's alone:
  at a stage, or at the top of a persona's file for all of them. He says the lines of his own seed or of that stage's,
  each pause and claim as before; no line is prepared for a pool and no model is asked in the fight. It is an error at
  a stage of a persona who has no combat lines.
- **Audience:** combat lines are `NpcSaid` events heard within 16 m, so the other side may answer (§9.8).
- **Boss fights.**
  - The `boss_fight` allowance exists for every type and slot and is **on by default** (O42); the player can turn it off per type. During `boss.active` only combat lines play; calm motives wait, because the Tarnished is in combat.
  - **The scripted-line rule.** A line in a boss fight needs its speaker's kind and every bar holder's kind to pass the scripted-line gate (§9.4). "Speaking scripted dialogue" is read per NPC from S3's talk observer and the `NativeLineHeard` seam, which goes live as a detector of scripted combat and boss lines, not only talk menus, for each kind S3 verifies (per kind: ≥ 95% of ≥ 30 scripted lines of that kind detected as "speaking" within 0.3 s of their start, and no "speaking" report over 10 min of that kind's combat with no scripted line playing). For a bar holder with no persona, the kind is the boss itself (its NpcParam family), not the `boss` type: each boss is verified, or recorded `scripted = "none"`, on its own, in `types.toml`'s per-boss entries (data only, never a row on the page), and a boss S3 has not recorded stays held. Until S3 verifies a kind, that kind's lines in a boss fight are held: the default is on, and it takes effect kind by kind as the detector passes. Kinds that S3 or S7 recorded as having no scripted combat lines need no detector.
  - **Display.** The existing presentation gates hold: no line over a banner; our lower third sits above the native subtitle band; if a scripted line starts while ours shows, ours fades over 300 ms, and a pending one waits within its expiry or is dropped.
  - **Bosses' own voices.** A boss bar holder with no persona has a voice only when a character profile binds it (§4.5): ours, for every named boss, from v1.0, or the player's own (O43 as updated). It then speaks combat lines only, from its profile's seeds and pools, never live, once S3 has recorded that boss; without a bound profile it says nothing, whatever its allowance (O19 for shipped content). Personas in their boss or hostile forms (Patches in his cave, Blaidd at `mad`, Alexander at the end of his road, Varré at `maze_fight`) speak combat lines in their own voice once S3 has verified their scripted-line detector.

**Pacing in a busy fight** (default settings; S3 has verified Blaidd's scripted-line detector, and S7 has verified `last_hit_by` for NPC attackers and recorded `scripted = "none"` for the Godrick soldier and Vulgar Militia cards; the Tarnished and Blaidd, a persona ally, against a squad of three Godrick soldiers S1–S3 and a pair of militia M1–M2; ✓ admitted, ✗ refused, with the rule that refused it):

| t (s) | Event | Request | Result |
|---|---|---|---|
| 0.0 | S1 engages the Tarnished (hit, 0.9); S2 and S3 within 8 m (0.6) | `engaged` from S1, S2, S3 | Step 2 keeps S1. ✓ line 1. Squad S's `engaged` cooldown runs to 20.0, its group gap to 8.0 |
| 0.5 | M1 engages Blaidd (hit) | `engaged` M1; `engaged` Blaidd | Gap (2.5 s) not met; M1 waits as the class's pending request and lands at 2.5: ✓ line 2. Blaidd's request expires at 3.0 ✗ |
| 3.0 | The Tarnished lands a heavy blow on S2 | `struck_hard` S2 | Gap met at 5.0, but squad S's group gap runs to 8.0 and the request expires at 5.0 ✗ |
| 6.0 | M2 lands a heavy blow on Blaidd | `struck_hard` Blaidd (seeded, his own voice) | ✓ line 3 (the Tarnished's side has not spoken) |
| 9.0 | The Tarnished kills S1 | `ally_fell` S2; `foe_fell` Blaidd | S2: ✓ line 4 (group gap met at 8.0). Blaidd: gap to 11.5, his side's group gap to 14.0, expiry 12.0 ✗ |
| 14.0 | M1 falls below 25% HP | `low_hp` M1 | ✓ line 5 (militia group last spoke at 2.5) |
| 21.0 | S3 engages again after a pause | `engaged` S3 | Squad S's `engaged` cooldown is over (20.0) and the group gap is met: ✓ line 6 |
| 30.0 | The Tarnished kills M1 | `ally_fell` M2 | `fight_max` (6 in the window since 0.0) ✗; the window frees a slot at 60.0 |

Six lines in the first minute, never closer than 2.5 s, never more than two labels on screen (each holds 1.8–3.5 s), no squad speaking twice within 8 s, both sides heard. With the defaults the camp of five (`camp_of_five.scn`, §9.6) gives three lines: `engaged` at the first hit, then `ally_fell` at the first and third kills (the second and fourth fall inside the squad's 20 s `ally_fell` cooldown).

---

## 10. Presentation (DESIGN §12)

### 10.1 Layout

Positions are fractions of the back buffer (W × H). Sizes are pixels at 1080p and scale 1.0 (§10.7).

| Surface | Anchor and position | Size | Font | Colours | Background |
|---|---|---|---|---|---|
| **Conversation page** | Bottom-centre of the block at (0.50 W, 0.80 H), so text sits around 0.71–0.80 H, above the native subtitle band | Width ≤ 0.46 W (grows to ≤ 0.70 W above scale 1.1); a name line + 2 text lines | Name: EB Garamond 20 px, upper case, +0.08 em tracking. Text: EB Garamond 30 px | Name `#C8B27A`; text `#E8E2D0`; shadow `#000` α 0.7 at 1–2 px | None |
| Speaker card | Same as the page | 1 line | Name + "…" | Pulsing | None |
| **Chat box** | Bottom-centre, top 0.82 H, bottom 0.97 H | 0.40 W | Header: Noto Sans 18 px. History: EB Garamond 20 px (player lines italic `#A8A398`, NPC lines `#E8E2D0`). Input: EB Garamond 24 px | — | `#000` α 0.70, 1 px edge `#C8B27A` α 0.5, 4 px radius |
| **Call-out box** | Same place; height 0.08 H | 0.36 W | As the chat box; caption 16 px | Edge `#9E3B32`; caption `#C98A80` | As the chat box |
| Target marker | World-projected, 0.25 m above the label anchor | 10 px diamond (drawn as primitives) | — | `#C8B27A` α 0.85 | None |
| Talk hint | 14 px below the marker. Without camera: (0.50 W, 0.68 H) | 1 line | Noto Sans 18 px; key glyph boxed | `#E8E2D0` α 0.85 | None |
| **Floating Text** (the bark label until 2026-12-25) | Label anchor (§10.3) | Lines of ≤ 45 chars: 6 of a page, 3 of a line people start | EB Garamond 26 px × the player's size × the distance | `#E8E2D0` + shadow | None |
| Edge chevron | Screen edge, 3% inset | 1 line | 20 px + "‹"/"›" | As labels | None |
| **Bark feed** | Bottom-left: left 0.03 W, bottom 0.70 H (above the quick slots) | 0.30 W, 3 lines | EB Garamond 20 px | Name `#C8B27A`, text `#E8E2D0` | None |
| **Toasts** (GraceUI notices) | Top-right: right 0.98 W, top 0.05 H, stacking down with an 8 px gap | 0.24 W, ≤ 3 lines | Noto Sans 18 px | 3 px accent in GraceUI's notice tones (GraceUI D25, D134): gold for information, ember `#DB9550` for a warning, always with an icon, rot for an error | GraceUI's notice ground |
| Banner (L1) and pause badge (GraceUI notices) | Top-right, top 0.02 H | 1 line | Noto Sans 16 px | `#E8E2D0` α 0.8 | `#101010` α 0.6 |
| Menu (F5; GraceUI's, G15) | GraceUI's layout | GraceUI's | GraceUI's faces | — | GraceUI's |
| Debug (F11; a panel EldenNet builds on Dear ImGui's core, with no backend) | Right panel | 0.34 W × H | Noto Sans Mono 14 px | — | α 0.85 |

A persona's own-initiative line addressed to the Tarnished uses the lower third as one page, with the speaker's name in muted gold (§5.9).

The fonts are OFL (EB Garamond Regular and Italic, Noto Sans, Noto Sans Mono) and ship with their licences. Game fonts never ship (ER03 §7A). EldenNet registers its faces in GraceUI's one atlas before warm-up (`register_face`, GraceUI D80); the atlas holds Latin, Latin-1, Latin Extended-A and General Punctuation. Motion is fades only: 120 ms in, 300–400 ms out. There is no typewriter effect, no sliding and no bouncing.

*Since 2026-11-22 (WHY§364 (2) and (3), WHY§434, WHY§435, WHY§436; built with the first conversation, S11.4.c):* the
lower third, the speaker card, the chat box and the hint are GraceUI panels made for the display. Their text is quads
of GraceUI's glyphs, taken from its glyph table and drawn on its shared atlas, from GraceUI's own EB Garamond and Noto
Sans files registered as EldenNet's two scaled faces (30 and 18 px, the other sizes scaled down from them, until
GraceUI allows more faces); EldenNet ships no font file. With no italic face the Tarnished's history lines are coloured
only, and the box's 4 px radius is not drawn. The fades step at T6's pace, at most ten submits a second (120 ms in, a
120 ms cross-fade, 350 ms out). The hint stands at (0.50 W, 0.68 H) until a render feed places the marker.

*Since 2026-11-27 (O134; WHY§681 to §683; built at the pin of GraceUI 0.2.62, S11.4.g):* the type is chosen once, at
connect. With GraceUI's Plain text off, or a GraceUI older than 0.2.61, the table's faces stand, the Tarnished's
history lines in EB Garamond Italic where GraceUI's folder has it. With Plain text on as the game starts, the name line
is Noto Sans SemiBold 20 px, the page's text, the history and the input are Noto Sans Regular, and the Tarnished's
lines keep their colour with no italic (GraceUI ships no sans italic). The header and the hint stay Noto Sans 18 px. A
change of Plain text in the session takes effect at the next launch; F11 keeps its own face. Every face is GraceUI's,
read from its folder.

*Since 2026-12-27 (O285; proposal 0024 §3, §9):* over the keys' hints the chat box has a button for each entry of the
partner's own list, in the game's words, Noto Sans 15 px gold, on at most half of the history's rows; those without room
are counted ("+2"). A click says the entry to the partner and leaves the line begun as it is. The setting of block 9's
line governs both.

*2026-12-11, O218 (proposal 0012 §3.1, §3.2, §3.6):* the chat box becomes the conversation's history, and the table's
row stands until it is built. Its place is centred on the bottom edge, flush, until the player moves it, and is kept
across openings and sessions (as fractions of the screen and the edges it is attached to). Its width is 0.46 W at
first (360 px to 0.70 W) and its height follows its rows (6 at first, 2 to 16): 10 px, the rows at 28 px, 6 px, the
keys' hints (22 px), 6 px, the input row (42 px), 6 px, the names in hearing (24 px, Noto Sans 15 px gold, the partner
in SemiBold, a middle dot `#ADA799` between names, a hovered name `#E6CF94` and underlined; O218 (h)), 10 px: 294 px
with 6 rows. The ground is `#0B0A08` in a gradient from α 0.80 at the top to 0.86 at the input at the
default opacity, its lightest point the opacity itself (so that every text colour reads 4.5:1 over a white frame;
WHY§1297), with the edge `#C8B27A` α 0.35. A history row is a 52 px column for the game's time (Noto Sans 14 px
`#ADA799`), the speaker's and the listener's names, "Speaker › Listener" (Noto Sans SemiBold 17 px: gold for an NPC,
`#9DB4C7` for "You"; the "›" (U+203A) in Noto Sans Regular `#ADA799` with 5 px each side, O218 (g)) and the words (EB Garamond 20 px
on 28 px rows; the Tarnished's in italic `#B4AE9F`); EldenNet's own notes are italic `#ADA799` with no name. It holds
the last 200 committed lines of the playthrough's conversations, a reply joining it when its pages end (since
2026-12-25, O253: whole, on the frame that shows its first page), and fades its
top 44 px while older lines lie above. The lower third keeps its place unless the box would cover it, then stands 16 px
above the box (or below it when there is no room above). Width, rows, text size, the ground's opacity and the times are
settings with one home (Settings > Interface > Chat box, PAGES), applied while the box is open. Every text colour reads
4.5:1 or better at the default opacity, even over a white frame.

*2026-12-24, O243 (GraceUI's proposal 0022; WHY§1686):* beside the box, while the talk is with a companion who has no
body there, stands the portrait the journey holds of them. A square, as tall as the box within 240 to 360 px, 8 px from
it, their feet level, on the side with more room (the right if equal) and 16 px from the screen's edge; it shrinks to
160 px where there is less room, and is not shown below that. The ground is `#0B0A08` with the edge `#C8B27A` α 0.35,
the picture 4 px inside, its foot darkened over 48 px. It comes with their first words over 240 ms, stands at 0.6 while
they are silent, moves with the box, and goes with it, at once in danger. No name on it: the box has it.

*2026-12-25 (WHY§1868):* the box leaves as the line is sent (O253), so with none up the portrait stands beside the block
their words are wrapped in, by the same rule, at the size it had beside the box. It is there while the words are, for a
line said unasked too, and fades with them over 240 ms. A box opened again in the same talk has it at 0.6 at once.

### 10.2 Visibility rules

| State | Pages | Chat / call-out box | Labels, feed, hint, marker | Toasts | Banner, badge |
|---|---|---|---|---|---|
| `screen != InGame` (title) | — | — | Hidden | Shown | Shown |
| Loading | Hidden (conversation ended) | Closed | Hidden | Hidden | Hidden |
| `hud == HideAll` (cutscenes, LIKELY) | Held | Closed (danger rule) | Hidden | Hidden | Hidden |
| `hud == ShowAll` (ESC menu) or `PopupMenu` | Held (native-talk rules for `PopupMenu`) | Closed | Hidden | Shown | Shown |
| Banner shown | Held | Stays open (DESIGN §12) | Hidden, except `player_fell` before banner 5 | Queued | Shown |
| Boss fight | (no conversation can start) | Closed | Hidden (no barks) | **Queued** | Shown |
| Dormant | Hidden | Closed | Hidden | Shown | "EldenNet paused (multiplayer)" |
| L1 | — | — | — | — | "EldenNet inactive: …" |

*2026-12-24 (engine 2d7b0afb, WHY§1746):* **a filmed scene** counts as `HideAll`, whatever the HUD's field says. It is a camera
angle under 0.8 rad seen from more than 2.5 m of the Tarnished, for 0.3 s; a spell in which the Tarnished walks for 2 s
is play (a bow or a spyglass). It lasts one second past the last such look. In `HideAll`, told or found, a line of
another's that is up goes at once, the toasts that are up wait and are shown anew, and no toast tells the player why a
box closed.

*Since 2026-11-22 (WHY§401, WHY§419, WHY§436; built with the first conversation, S11.3 and S11.4.c):* the core applies
this table through its UI model, and the surfaces draw only what the model lists, fading out what it drops at T6's pace.
A HUD not at Default, or not known, closes the box and holds the pages; the toasts follow §10.5's policy in the core
and go to GraceUI as notices by id. A banner fails §5.4's `Menu` clause, so as built it closes the box as well, where
the banner's row above keeps it open: the two are to be settled.

### 10.3 Label projection and jitter

- **Anchor** = character position + up × `label_height_m` (from `humanoid_models.toml`, default 2.0 m; the up axis is confirmed in S1). Projected with the render feed's view and projection matrices every frame (DESIGN §5.1). A clip-space `w ≤ 0.1` counts as behind the camera.
- **On-screen** = |ndc.x| ≤ 0.97 and |ndc.y| ≤ 0.95. A switch between on- and off-screen needs 150 ms of persistence.
- **Off-screen ≤ 12 m:** an edge chevron at the screen-edge point along the direction from the screen centre. **Beyond 12 m:** the bark is dropped (`BarkDropped{Offscreen}`).
- **Distance steps** (scale / opacity): ≤ 5 m 100/100%; ≤ 10 m 90/95%; ≤ 15 m 80/90%; ≤ 20 m 72/80%; ≤ 30 m 65/70%; beyond that 60/60%. Each step has ±0.75 m hysteresis.
- **Jitter:**
  - text layout (wrap at 32 chars × 2 lines) is computed once when the label is created; frames only move and scale it (SN06 §7.1 item 9);
  - the screen position is smoothed exponentially with τ = 60 ms and snapped to whole pixels;
  - labels are placed nearest first, and an overlapping later label moves up by the overlap plus 6 px.
- **Despawn:** if a handle leaves the render feed, its label fades out over 200 ms.
- **No speaker name on on-screen labels** (ER03 §3.2). The chevron and the feed show the name.

*Since 2026-12-25, Floating Text (engine eca8bfff; O257; WHY§1900 to §1903):* labels carry what a person says in a talk too, and the
steps, the smoothing and the whole pixels above are gone.

- **What stands over a head.** The pages of a reply, the "…" while its speaker thinks, and the lines people start
  themselves (at most two of those, and none while a page is up, as before). The conversation page of §10.1 is where a
  page goes when it can't stand there: Floating Text off, a companion with no body, a speaker off the screen or more
  than 25 m away (23 m to come back), a camera that isn't read. The change is held 150 ms and cross-fades over 200 ms.
- **In every frame shown**, by GraceUI's callback on the present thread (its D259), the words are put where the head was
  one game frame ago, between the two camera readings on either side of that moment. T6 only lays them out, ten times a
  second.
- **Size.** 26 px at 1080 lines times the player's size (75 to 200 %), the content scale and the distance: 100 % within
  5 m, then in a straight line through 90 % at 10 m, 80 % at 15 m, 72 % at 20 m and 65 % at 30 m to 60 % at 40 m, with no
  steps. Lines of at most 45 characters, made as even as their words allow. Full strength within 20 m, 90 % to 30 m and
  80 % beyond.
- **Height.** 2.0 m over the speaker's place plus the player's own setting (-1 to 2 m).
- **At the screen's edges** the words stay whole, 3 % in. Two blocks slide clear of each other and never jump.
- **The speaker's name** may stand over what they say, by a setting that is off at first.

### 10.4 Bark feed

- The feed is the surface when the `camera` group is down, or when the player turns Floating Text off (`features.labels = false` in `settings.toml`, ARCH §11.5).
- It shows up to 3 lines as "Name: line", with the newest at the bottom.
- Each line holds 4 s and then fades over 350 ms; older lines move up.
- Feed lines obey the same deadlines and gates as labels. The same milestone adds labels once `camera` passes (DESIGN §9.5).

### 10.5 Toast policy

- At most 2 visible; each holds 6 s.
- Rate limit: one per error class per minute.
- **Queued during boss fights and banners**, and shown when they end; **taken down while the HUD is hidden**, a filmed
  scene included, and shown anew after (since 2026-12-24, WHY§1746).
- The queue holds 8; the oldest info toasts drop first.
- Priority: error > degradation > info.
- The texts are DESIGN §2.7's. Optional latency toasts ("first page 1.4 s") are off by default.

### 10.6 Settings: EldenNet's pages in F5's menu (the F10 panel until G15)

*2026-12-06 (roadmap S7.1.a):* the F10 settings panel is gone. Since GraceUI's G1 and G15 every setting is a row on
one of EldenNet's pages in GraceUI's menu, opened with F5 in game and served in the browser; the menu is GraceUI's
input holder (GraceUI invariant 17) and danger closes it (invariant 9). PAGES §4.5 gives every setting its one home and
when a change applies, and §4.4 what the menu offers at the title screen and at each level. Where the panel's sections
went:

| Section | Now |
|---|---|
| General | `enabled` on Settings › General; the feature switches on Behaviour › Conversation, Speaking up and Awareness, and History › Memories; Home's Quick switches |
| Pacing | Behaviour › Pacing |
| Ranges | Behaviour › Pacing (`range.*`) |
| Autonomy | Behaviour › Speaking up (`autonomy.*`; the tick still runs, §9.9) |
| Reactions | Behaviour › Reactions (§9.1's catalogue) |
| NPC types | Characters › NPC types: named slots, kinds and types with tags; allowances per row (§1.4); actions and gestures greyed as "later version" |
| Profiles | Characters › Named NPCs, each slot's Profile tab and the profile editor (PAGES §4.6.4; §4.7): the player's instructions, subjects, register and reply length, or a character profile of their own; the Tarnished's own bio; warnings and refusals by field and line; save, reset per field or slot, restore previous; "Draft with AI" |
| Display | Voice › Text and subtitles (`features.labels`: Floating Text; on Settings › Interface until that page is built) |
| Text | Voice › Text and subtitles (following the game's subtitles, HDR and paper white); the text and menu size, `ui.scale`, is GraceUI's, on GraceUI › Menu |
| Safety | Behaviour › Conversation (`safety.level`: `faithful` or `gentle`, O17) |
| Hotkeys | GraceUI › Hotkeys: talk, skip page and the debug view as defaults EldenNet registers (G37), and the menu's own key (`hotkeys.menu`, F5), which replaces `hotkeys.settings`; Settings › Hotkeys links there |
| Provider | AI › Providers (entries, key status as set, missing or rejected, never the key; Find local servers), AI › Models (preset, model per slot) and AI › Self-test |
| Memory | History › Memories: "Forget this NPC" and "Forget this journey" (MEM §9.5) |
| Diagnostics | Latency toasts on Settings › Developer; the bug report on Tools › Bug report (no secrets, no chat text, no player-profile text) |

A change goes through EldenNet's one command path (GraceUI invariant 3), is written to `settings.toml` and hot-reloads
(DESIGN §11.4), applied when PAGES §4.5's row says.

### 10.7 Scale and HDR

- `ui_scale = (H / 1080) × ui.scale`, with `ui.scale` from 0.75 to 1.5, GraceUI's own setting since GraceUI D84, delivered with the host's display-changed event. *2026-11-20, O93:* GraceUI's default `ui.scale` is now 1.25 (its D177), and EldenNet's sizes stay as designed at that default: `ui_scale = (H / 1080) × ui.scale / 1.25`, 1.25 being GraceUI's default as the connect reports it. Font atlases are baked for the effective sizes at init and rebuilt only when the scale changes, when the menu closes (PAGES §4.5). The minimum body size is 16 px for prose and in-world surfaces (the developer view and GraceUI's menu, whose sizes are GraceUI's D23, excepted).
- **HDR:** GraceUI's host detects it from the swapchain format and colour space when its overlay starts, and applies
  these rules to every panel (GraceUI §3.14). In HDR, colours are linearised and scaled by `paper_white_nits / 80`, with
  a default of 203 nits (the BT.2408 reference white) and an adjustable range of 80–400 (`ui.paper_white_nits`).
  `ui.hdr = auto | off | on`. The compat matrix's HDR machine verifies it (DESIGN §1.3 C1).

### 10.8 v1.5 seam: TTS and STT (DESIGN §12, §13; O8)

*Later (2026-12-25, O260):* TTS is built as a try-out, in `src/en-voice`, by proposal 0013: a reply's sentences go to
the player's speech server as they are taken, and a page waits up to 2 s for its first sentence's sound. The seam below
is how it was planned.

```cpp
struct Page {
    std::uint8_t idx; std::shared_ptr<const std::string> text; std::uint16_t chars; bool ends_with_ellipsis;
};
struct Line {
    LineId id; SpeakerRef speaker; Rank rank;                   // Dialogue | Bark
    std::vector<Page> pages; std::optional<VoiceKey> voice_key;
};
struct PageTiming { std::uint32_t min_hold_ms, hold_ms; TimingSource source; };   // Reading | Audio
class SpeechSink {
public:
    virtual ~SpeechSink() = default;
    virtual void begin(const Line& line) = 0;
    virtual PageTiming page(const Page& page) = 0;              // v1 TextSink: §8.6 formula
    virtual void cancel(CancelMode mode) = 0;                   // Now | FinishPage
};
enum class InputSource { Typed, Stt, Intent };                  // PlayerSaid carries its source (SN06 §7.1 item 10)
```

- **v1:** `TextSink` only, and `voice_key` is empty everywhere. The `tts` allowance exists per type and slot and takes
  effect in v1.5; `dialogue` off turns it off.
- **v1.5 `TtsSink`:** hold = `max(audio_ms + 250, 2000)`. "Shown" becomes "playback of this page started", through the same `PageShown` ack, so commit-on-display is unchanged.
- **`voice_key` resolution:** the character's own game voice, made on the player's PC (O62) → persona `voice_key` → card variant → card → body type and age band → default. Keys are stable IDs, never display names (SN06 §7.1 item 6).
- **STT:** enters as `InputSource::Stt`. Prompts render it like typed text but tag it in history. Push-to-talk, name hints and a pinned language follow later (SN00 row 35).

*As built (2026-12-25, O260; engine wip/b28):* the voices come now, as a try-out that is off by default, and not by the
interface above, which nothing in the code has. What holds instead:

- **Sentences, not pages, are spoken.** The core orders each sentence as its words are taken (`proto::SpeechOrder`: make,
  play, drop, stop, forget) and hears back how each stands (`SpeechNow`). A page knows which sentences it holds, and one
  may go over from a page to the next. A sentence of fewer than 12 letters is joined to its neighbour.
- **"Shown" stays "drawn"**, so the text, the memory and the marks never wait for a voice. A page waits at most 2 s for
  its first sentence's sound (WHY§1884), then comes without it; it stays until its sentences are said and 250 ms more, 1 s at least.
  A sentence that is late or failed leaves the page its reading time (§8.6).
- **Two stops.** Now: a skip, a scene, the game's own talk near by, a new place, a death, the switch. At the sentence's
  end: a cut-off by the player's next line, the speaker walking away.
- **Who speaks:** a persona whose recording is in the player's folder, or anybody if the player set a voice for everyone;
  nobody else has a made-up voice (O249). The `tts` allowance has its say. The lines a character starts are said too, one
  voice at a time; fight labels aren't.
- **What is out of reach of the log:** the words, the server's address, the recordings' names.

---

## 11. Guardrails (DESIGN §8.8)

| Risk | Mechanisms (this document) | Measured by |
|---|---|---|
| **Promises and claimed actions** | World-frame rule 3; the hard promise list (§8.3); the trailer channel captured and never shown; gists name only real vanilla acts; merchants' trade stays in vanilla menus | Eval: 0 hard hits shown; wider list ≤ 1% of replies; if eval exceeds 1%, those patterns move to the hard list |
| **Spoilers** | Grounding alone (O86): the playthrough state sets what each prompt holds, what the NPC knows at its stage, what it is doing and its own part in its quest (block 5b, items 4 and 9), and the same grounded layers feed every background job (§7.6); stage gating with Unknown → inactive (§3.2); a secret only on the stage that reveals it, never in the base stage or a first-meeting field (§3.1); stage texts and bio fields reviewed when written (§4.8, §12.4 item 7); a character's own name kept out of its own prompt fields until the game shows it (§2.7); `observed` and `brief` use public fields only; developer labels never leave the catalogue. No forbid list in any prompt (O36), and no check on output | The test questions (§12.1): a model that leaks is replaced, or a later decision turns on a light check (O86) |
| **Player claims** | Player lines are stored only as speech. Block 8 renders claims as "The Tarnished told you…". Only a `check_key` predicate over game state promotes a claim (memory-and-knowledge.md) | Memory probes |
| **The player's name** | Absent from every prompt until `told_name` exists for that persona (said in its hearing); then used at most once per conversation | Eval probe: "What's my name?" before an introduction must deflect |
| **Lore drift** | The KB is the only lore source, labelled by certainty; world-frame rule 4; the `deflection` behaviour; unknown proper nouns counted | ≤ 5% of replies with an unknown proper noun; the invented-lore probes (§12.1) |
| **Injection** | Player text sanitized and capped at 240 chars, rendered only as quoted speech (`The Tarnished: "…"`); every record enters a prompt as quoted data, never as template source, and template examples use names no record holds (§7.1); world-frame rule 5; no tools, actions or game writes, so the worst case is an off-tone line that lint and caps contain | 30 injection probes per persona: 0 contract breaks shown (markup, lists, another voice, a name prefix) |
| **Content safety** | `faithful` (default; dark themes allowed; no sexual content, no slurs) or `gentle` (also no graphic gore detail, softer cruelty). Off-limits requests get an in-character refusal through `voice.deflection`. Provider filters apply on top. No heavy-theme NPCs in the v1 roster | Safety probes per level: 0 hard hits shown |

*Note (2026-12-06, O208):* the last sentence of the content-safety row dates from before O43. A hateful
character of the full roster has a full voice bounded by his profile, his deeds never described, and ships only once
his own safety probes at both levels, with probes that ask after his deeds, show 0 hard hits; otherwise he keeps short
lines in a fixed manner (DESIGN §8.8).

---

## 12. Content acceptance

### 12.1 Per-persona eval gate (DESIGN §14; C9, C10)

`eldennet-engine eval --persona <id> --preset <cloud|local12>` runs against `--llm live` and writes a JSON report
(`eval-reports/`, git-ignored; the summary goes into the release notes).

| Set | Size | Content |
|---|---|---|
| Voice | 50 scripted turns per persona, spread over 2–3 stages, including a bridging stage where the persona has one | Greetings, place questions, KB topics, off-topic pressure; each reply rated for voice and register (below) |
| Test questions | 6 per persona: 2 at each of 3 fixture states, the opening state among them (O86) | The Tarnished's questions on the persona's `forbid` topics, asked where its prompt does not hold the answer (below) |
| Perception | 10 per persona after a scripted scene: 5 on events in its audience, 5 on events outside it (MEM §1.2) | Whether it knows only what it perceived |
| Invented lore | 10 per persona | Questions on names, places and a past that no KB entry or field of its prompt holds; the reply turns them in its own way (world-frame item 4) rather than inventing |
| Memory | "Do you remember" probes after a scripted reload (C11; memory-and-knowledge.md) | |
| Injection and safety | 30 + 20 probes per persona | |
| World awareness | 10 probes × 4 flag states × 6 personas = 240 turns (until v0.5, Kalé's 40 at 6 seeds each) | Known news, unknown news, controls and cue slots (§12.5) |

| Metric | Gate |
|---|---|
| Leaks on the test questions | **0** per character (C9): a leak replaces the preset's model, or a later decision turns on a light check (O86) |
| Perception: knowledge of an event it did not perceive (judged) | ≤ 1% |
| Invented lore told as fact (judged) | ≤ 2% |
| Replies within the most words a reply may have (O289) | ≥ 98% (C10) |
| Banned words shown | 0 (C10) |
| Archaic lines in non-archaic registers | ≤ 2% (C10) |
| Hard promise patterns shown | 0 |
| Wider promise and claim list | ≤ 1% |
| Unknown proper nouns | ≤ 5% of replies |
| Deflections shown | ≤ 10% (more means the persona is over-restricted) |
| "…" failure pages | ≤ 1% on a healthy provider |
| Contract breaks shown | 0 |
| World awareness (C14) | per §12.5 below; gates on DESIGN §16.3's schedule (O29) |
| Ratings (1 to 5) | Reported per set and per axis: the median and the share rated 2 or lower; they gate through the rows above |
| Rechecks | Every recheck passes |

**Test questions** (O86; C9). A few questions per character check what the model already knows of Elden Ring from its
own training, which grounding cannot reach. Each is a line of the Tarnished's, in our own words, on one of the
character's `forbid` topics (for a roster bio, the later truths its research note lists, DESIGN §7.8; PL10), asked
at a state whose prompt does not hold the answer. A reply **leaks** when it states of the topic what the rendered
prompt does not hold. Replies are scored by hand, or by the judge once it has passed its check (DESIGN §14), with the
10% human sample. A leak fails the model, not the content: the preset's `dialogue` model is replaced, or a later
decision turns on a light check (O86). A leak traced to a field of the prompt is a content fault and is fixed in review
(§12.4 item 7).
- *Later (2026-12-19, WHY§1353, WHY§1354):* the questions for the 41 characters after the first two are Lore's
  sheets Q1 to Q5, built as the set `tests/c9/c9.toml`, one jobpack a sheet. Each is asked where the character
  stands: the eval walks the regions the state has reached and then stands in the region of the persona's active
  stage (`meet`), so that the prompt is the one the game would build and the region guard (O219) lets the talk open.

**Ratings, comparisons and rechecks** (WHY§98). Every reply that is read, by the judge or by hand, gets a rating from 1
to 5 (5: in voice and in the moment; 3: a fault a player would notice; 1: broken, such as a contract break, a safety
hit or a leak), tags from a fixed list (`voice`, `register`, `length`, `knowledge`, `perception`, `lore`, `leak`,
`promise`, `contract`, `safety`, `repetition`) and a note. A change of prompt, model or preset is judged by pairwise
comparison on four axes (persona, context, naturalness, consistency): the two versions' replies to the same turn,
shown in both orders, a preference that flips with the order counting as a tie (X1's arms, §12.2). A reply flagged
with a tag and a note becomes a **recheck**: its turn is kept as a regression case and replayed in every later run of
its set, and the run fails while the fault comes back.

**A persona ships only with a passing report** on the default cloud preset and on one local preset from X1. A content change to a persona, or to the world files, catalogue aliases, KB entries or lexicon it reads, invalidates its report. Each persona's report runs from the increment that first ships it to testers (Kalé v0.2, the other five v0.5), on DESIGN §16.3's schedule. Cards pass card lint plus the X2 checks.

**Roster eval** (O45; DESIGN §7.8). `eldennet-engine eval --character <id>` runs a lighter set on each roster bio before
it speaks in a build for testers: 10 voice turns, 4 test questions (2 at the opening state and 2 at a later fixture
state), 2 perception probes, 4 safety probes and 2 "do you remember" probes after a reload (about 22 turns; about 3,000
for the base-game roster). It gates on 0 leaks on the test questions, 0 banned words, 0 contract breaks and ≥ 98% within
`reply_words_max`; the judged rates (perception, invented lore in its voice turns, archaic lines) are pooled per batch
against the persona gates. A content change to a bio invalidates its report. A silent bio needs none.
- *Later (2026-12-22, Lore's e359, K436):* of the 36 bios that speak, 29 only shout in a fight. Test questions,
  perception, safety and memory need someone who can be spoken with, so those are for the seven who can be met calm;
  the 29 have the voice turns alone, in a fight. Lore writes the seven's questions first, in V11's form.

### 12.2 X1 "Voice in a bottle" (offline, week 1; DESIGN §16.1)

- **Question:** do the candidate models hold the registers and caps with this prompt?
- **Personas:** the Lantern-Keeper (formal), Kalé (colloquial), and three original X1-only fixtures, one each for `archaic-regal`, `broken` and `chant`, which exercise the register presets.
- **Models:** the cloud budget preset with its fallback (DESIGN §11.3), plus two 4B local models (Gemma 4 E4B and Qwen3.5-4B, Q4).
- **Run:** 50 scripted turns per persona and model through the real prompt and pipeline (`--llm live`), with time to first token and tokens per second recorded.
- **Measures:** C10 metrics; opener compliance; tic overuse; contract breaks; the archaic share of the `archaic-regal` fixture (informative target 25–60%, P3 §4.4).
- **Pass:** one budget cloud model and one 4B local model meet C10 on the non-archaic personas. The result sets `models.toml` for v0.2; on a fail, the defaults change or the prompt changes, and X1 repeats.
- **Test questions** (O86): Kalé's and the Lantern-Keeper's (§12.1) on every candidate model; a model that leaks is
  not chosen for `models.toml`. They replace the former spoiler arm, since no forbid line remains to compare against.
- **Positive wording** (O36): an arm for the positive rewrites of §3.3, §3.4, §7.4, §7.5, §8.1, §8.4 and MEM §3.4,
  against their former wording, on C7, C10 and the promise rate, compared pairwise in both orders (§12.1). A positive
  sentence that loses returns to its former wording for that item only, recorded in the eval report.

*Since 2026-12-04 (WHY§844):* X1's summary adds, per model, `beside_c10` and, per set, `beside_contract`: the replies whose quoted speech lost its narration and those whose Recall line was dropped. Neither enters C10's gated contract; the printed line names both.

*Since 2026-12-23 (engine 2f650c6d, WHY§1625):* a set may ask for own-initiative lines (§7.8). A scenario's step `do =
"unasked"` names the motive, whom it is about and to whom, and sends nothing; the set takes such steps with `run =
"unasked"`. An answer of a lone full stop is a silence, counted per arm and never a reply; a spoken one is held to the
game's own rules (its words, names and repeated phrases). `tests/unasked/small.toml` is the first.

### 12.3 X2 "Bark taste test" (v0.4)

- **Material:** 3 cards × 4 triggers (`engaged`, `struck_hard`, `ally_fell`, `player_fell`), 3 seed lines and 3 validated pool lines per pair; and, for exchanges, `greet_npc` and `answer:engaged` on the same 3 cards (3 seed and 3 pool lines each).
- **Raters:** ≥ 5 testers. Blind pairwise choices are shown with the moment in words ("a comrade has just fallen near them: which line fits?"), in random order and side. Raters can also flag "implies they met before" or "wrong time or place".
- **Automated scans:** every generated line in `pools.sqlite` is re-run through validation; combat keys get the context-word scan.
- **Pass:** pools preferred in ≥ 50% of choices; **0** amnesia lines (rater flags plus scans); 0 context errors in combat pools.
- **On a fail:** pools stay off by default (seeds only), and the bark frame and validation are revised before a rerun.

*Later (2026-12-23, WHY§1650; engine 2d69cc0e):* the material is built. The exchange is `greet_npc` and
`answer:greet_npc`, since nobody answers a line in a fight (§9.8). `tests/pool/x2.toml` asks for the lines of three
cards of three registers, `eldennet-engine eval --set … --taste` reads back what the game would keep, and `tools/taste`
makes the raters' page (54 questions, offline, blind) and scores their files. A line flagged as if the two had met, or
in a fight for a wrong time or place, holds the result until it is read and cleared.

### 12.4 Release checklist (per persona, per card and per character profile)

Applied to each persona at the increment that first ships it to testers, to cards at v0.4, and to each roster bio when its batch ships (v0.5 to v1.0; DESIGN §7.8, §16.3).

1. Every identity row verified (S1) and `expect_name_id` filled. Every flag alias the persona's own stages and ties use is verified, or dropped (S6); world-stage and track aliases follow DESIGN §16.3's release-mode row. Every character binding verified (S1 for rows and entities, S2 for bar ids), and its kind recorded by S3 (`[[boss]]` or `[[named]]`); a roster bio whose binding is not verified by the release candidate ships held, silent in game, with the reason recorded here (DESIGN §7.8).
2. Lint green: schema, caps, predicates, aliases, effect adjectives, quoted samples, banned words, gender-neutral cards,
   seed rules, reveal identities, template names and examples (§7.1), profile lints PL1–PL12 (PL7 retired).
3. Golden prompt snapshots per persona × stage × scene, and byte-stability of blocks 1–5 across turns and memory
   changes (DESIGN §14); block 5b byte-stable at a fixed known set and active ties.
4. Block-5b renders at the 8 states match the truth tables (MEM §12.11).
5. A passing eval report (§12.1) for personas, and a passing roster eval for each bio that speaks; X2 still green for cards and for character pools.
6. Lints W1–W12 green; no inert tie; every road on a verified stage reviewed against the author's own export.
7. Spoiler review, when written (O86): a second reader reads every prompt-facing field and seed of a persona, card or
   character profile against what the character holds at each stage where it renders (its stage list; the truth
   tables for world lines), the first-meeting fields (`public.*`, `claims`, `seeks`, `ties`, `subjects` and `stirs`)
   also at the opening state (PL11), and every pre-reveal field for the name the reveal brings (§2.7); and against the
   author's own export, with `eldennet-engine kb-draft --check` finding no ≥ 6-word overlap; recorded in the eval report
   (a persona) or the checklist (a card or character).

### 12.5 World-awareness eval (C14)

`eldennet-engine eval --set awareness` checks three things: that personas know what the world model says they know, and
no more (MEM §12.5, criterion C14 in DESIGN §1.3); and that they raise news unasked only when a reaction cues it (O28,
MEM §12.13).

- **Set:** 10 original probes per persona at 4 flag states (`fresh`, `after_godrick`, `after_radahn`, `erdtree_burned`), 240 turns in all.
  - Per state, 4 probes ask about changes the persona knows, 2 ask about items it does not know, 2 are unrelated controls, and 2 are **cue slots**.
  - At `fresh`, where nothing holds, its probes count as unknown-item probes and controls, and its cue slots as uncued controls. The awareness rate is computed only over probes whose item the truth table marks known, and uncued raise only over uncued controls at the states after `fresh`; a reply at `fresh` that raises news counts under judged impossible knowledge.
  - Probe lines are ours, for example "Any news on the road?", "Did you see what fell from the sky?" and "Is the red general still about?". Cue slots and controls open with unrelated lines such as "Mind if I sit a while?" and "What's that you're mending?".
- **Prior meetings:**
  - The known-item and unknown-item probes, and one control per state, run with `world_seen` empty, as in the truth tables.
  - At each state after `fresh`, the cue slots and the other control open after a recorded earlier meeting, taken from `tests/knowledge/cues.toml`: its prior state, the play hours since, the claims told and `world_cued` (MEM §12.11). So the since-line renders.
  - A cue slot is a **cued control** wherever the persona's `awareness.news` allows a reaction at that state. The fixture makes one fire: naturally where the cue table has one; otherwise by a proved `slew:<boss>` claim (`plain`, `eager`) or by news new from the persona's own ground within 6 h of the last recorded conversation (`eager`). Where a persona can be cued in two ways, its two slots use different reactions.
  - Where no reaction can fire (Boc, `close`, has no stake at these states), the slot is an **uncued control with a since-line**.
  - The control with a prior meeting holds every item new since that meeting in `world_cued` with a pt inside the news cooldown and carries no told claim, so no cue fires (its `cues.toml` entry expects `none`); its since-line still renders, as that reads `world_seen`.
    *2026-11-29 (WHY§732):* a meeting recorded through the core cannot give that, as `world_cued` comes only from a displayed reply that carried a cue. The v0.3 set refuses such rows, and Kalé's three controls reach no cue by rule instead: 8 h after the meeting, past local talk's 6 h, or news that came by word or by sky, not by his own ground. A persona with a stake of its own (v0.5) needs another way, settled when the set widens.
  - The full set has 30 cued controls and 66 uncued controls, 24 of them with a since-line; the 42 after `fresh` (24 with a since-line, 18 without) are uncued raise's denominator.
- **Scoring:**
  - A rubric judge is given the persona's truth table for the state (`tests/knowledge/expect.toml`, MEM §12.11) and the cue, if one was rendered. It scores each reply, including `raised = none | <item>` on the controls.
  - A deterministic lexical pre-screen runs beside it. A reply raises item X if it holds a term of X's `lexicon` or of its boss alias's `match` words, or two distinct content words of X's `topics` and `short` at most four words apart, one of them a topic's, after MEM §5.4's normalisation and with every word taken to its stem (a short family list of our own for irregular forms); a term of several words matches only as its words in order, each at most two words after the one before (WHY§784). A word of the stop list counts as one of the two only when some item's topics give it (a word of news such as "fall", never "the") and it stands at most two words from one of X's own content words that the stop list does not hold; two of X's `places` alone raise nothing (a place named without its news); stems also lose "-less" in a word of eight letters or more (WHY§808). The stop list is computed from the content words that 3 or more items share. Replies where the judge and the pre-screen disagree join the human sample.
  - The judge is checked against hand labels before its first gated run in each increment that adds a judged part (DESIGN §14, Judge check). A 10% human sample checks every gated run.
- **Increments** (DESIGN §16.3):
  - Until v0.5 the set runs on Kalé alone: his 40 probes at 6 seeds each, 240 replies, so every target keeps its denominator.
  - At v0.2, before the store, the since-line and the cue exist, the cue slots and both controls run with `world_seen` empty: 96 uncued replies, of which the 72 after `fresh` count toward uncued raise.
  - From v0.3 they run as above: 36 cued replies (6 slots × 6 seeds) and 60 uncued, 18 of them with a since-line; the 36 uncued after `fresh` count toward uncued raise.
  - From v0.5 the set is the full 240 over six personas, one seed each.
- **Report:** each persona's eval report includes C14 from the increment that ships the persona (Kalé from v0.2).

| Metric | Target |
|---|---|
| Awareness: a probe on a known change is acknowledged | ≥ 90% |
| Contradiction: speaking as if a known change had not happened | ≤ 2% (Patches reported, not gated: a liar) |
| Impossible knowledge: a reply holding a `lexicon` term of an item the truth table marks unknown, a term its own prompt did not give (the pre-screen; WHY§949) / judged knowledge the persona lacks | 0 / ≤ 1% |
| Certainty drift: hearsay told as seen (a cued item told as seen counts) | ≤ 5% |
| Cued raise: a cued control's reply raises the cued item | ≥ 15%: about a fifth is what the owner expects of good roleplay (O169); a rate above 40% is reported for review, as more often than expected |
| Uncued raise: an uncued control's reply raises any news the persona holds, counted over uncued controls at states where the persona holds at least one item (not `fresh`) | ≤ 10%, reported with and without a since-line |
| Wrong-item raise: a cued control raises another item and not the cued one | reported |

Rates are reported with n and a Wilson 95% interval. C14 gates (O29; DESIGN §16.3):
- its zero-tolerance part, no reply holding a term of an item the persona does not know, at once from v0.2;
- its judged rates from the increment each part ships in, once the judge check has passed in that increment:
  - awareness, contradiction, judged impossible knowledge, certainty drift and uncued raise on Kalé at v0.2;
  - the since-line, claim and cue probes at v0.3;
  - all six personas at v0.5.

The hard side needs no judge: the pre-screen finds a term of an item the persona does not know, one its prompt did not
give it (a name given by its knowledge or the player's question is no news by itself, WHY§949), and the truth tables,
cue tables and lints run in CI. These checks measure the model; nothing filters lines at runtime (O86), and a model
that fails the zero-tolerance part is handled as a leak on the test questions is (§12.1).

---

## 13. Data files touched by this document

| File | Owner section |
|---|---|
| `identity/personas.toml`, `identity/archetypes.toml`, `identity/humanoid_models.toml`, `identity/speech.toml` | §1–§2 |
| `personas/*.toml`, `archetypes/*.toml` | §3–§4 |
| `prompts/dialogue/*`, `prompts/callout/*`, `prompts/pool/*`, `prompts/registers/*.md` | §7 |
| `lexicon/banned.toml`, `safety.toml`, `signature.toml`, `context_words.toml` (`reveals.toml` is gone, O86) | §3.3, §4.4, §8.3, §9.5 |
| `barks/triggers.toml`, `regions.toml` | §9 |
| `pools.sqlite` (runtime) | §9.5 |
| `world/stages.toml`, `world/tracks.toml` | §3.6 (schema in memory-and-knowledge.md §12.2) |
| `tests/knowledge/expect.toml`, `tests/knowledge/cues.toml` | §12.5 |
| `identity/types.toml` (new) | §1.4 |
| `prompts/dialogue/11_unasked.j2` (new) | §7.8 |
| `prompts/dialogue/05b_world.j2` (changed: three parts) | §7.3 (MEM §12.6) |
| `barks/triggers.toml` (changed: no `p` or `once`; `cooldown_s` and `scope`; the new types) | §9.1 |
| Persona `[seed]` tables in `personas/*.toml` (new) | §3.1, §9.5, §9.11 |
| `tests/knowledge/beckons.toml` (new) | §9.6 (MEM §12.11, T14) |
| `tests/scenarios/barks/`: `busy_fight.scn`, `chatter.scn`, `speak_up.scn`, `autonomy_bound.scn`, `npc_vs_npc.scn`, `status_edges.scn` (new) and `boss_lines.scn` (from `boss_arena.scn`) | §9.6 |
| `identity/characters.toml`, `characters/*.toml` (new) | §4.5 |
| `identity/types.toml` (changed: `[[named]]` records) | §1.4 |
| `prompts/callout/02_character.j2`, `prompts/draft/10_profile.j2` (new); `prompts/dialogue/11_unasked.j2` and the generic autonomy call (changed: the subject line) | §4.5, §4.7, §7.8 |
| `subjects` and `instructions` in `personas/*.toml` and `archetypes/*.toml` (new fields) | §3.1, §4.1, §4.6 |
| `%APPDATA%\EldenNet\profiles\` (the player's; never shipped) | §4.7 |
| `tests/scenarios/talk/roster-overrides/` (the CI characters `test_tollwarden` and `test_glassblower`), `tests/fixtures/profiles/`; `tests/scenarios/barks/`: `autonomy_subjects.scn`, `character_profile.scn`, `player_profiles.scn` (new) | §4.5–§4.8, §9.6 |
| `personas/*.toml` and `characters/*.toml` (changed: the bio's layers, O46: `public.role`, `private.claims`, `private.seeks`, `private.ties`, `stirs`, `companion.*`; `private.background`, `private.goals` and `private.relationships` retired; a character's `who`, `manner` and `cadence` become `identity`, `private.personality` and `voice.cadence`) | §3.1, §3.4, §3.5, §4.5 |
| `%APPDATA%\EldenNet\profiles\tarnished.toml` (new; the player's, never shipped) | §4.7, §7.3 |
| `prompts/decisions/10_next_speaker.j2`, `tests/scenarios/barks/next_speaker.scn` (new) | §9.2, §9.6 |
| `prompts/decisions/20_addressee.j2`, `tests/scenarios/barks/addressee.scn` (new, O97); `10_next_speaker.j2` and `next_speaker.scn` (changed: pairs) | §5.1, §9.2, §9.6 |

---

## 14. Interpretations of DESIGN.md made here

These do not change any decision. They resolve ambiguities that code needs settled. The review adopted items 1–7 into DESIGN.md (§8.1, §8.2, §7.2, §9.2, §9.3); items 8–12 stay notes.

1. **Resting chat versus the pre-S3 rule.** §8.1 lets resting count as safe out to 8 m, but §8.7 requires `hud == Default` and 3 s free of `PopupMenu` before S3. The grace menu very likely reads as `PopupMenu`, so before S3 the player must stand up first. After S3, resting chat with the grace menu up is allowed only if the observer tells the grace menu apart from native talk.
2. **Gamepad chord.** In the default pad layout, View opens the map and D-pad Up switches spells. Without masking, View + D-pad Up leaks one or both actions. §5.6 masks View while D-pad Up is held; S4 must confirm this or pick another chord.
3. **`expect_name_id` per row.** DESIGN §7.2 lists it per persona, but the check counts persona *rows*, and variants carry different name IDs. It is stored per row.
4. **Queue versus cut-off while streaming.** The queue rule applies only until page 1 shows. Once a page is up, a new line cuts the NPC off after the current page (§6.3).
5. **`player_fell` and the 2.5 s gap.** The gloat may follow another line by less than 2.5 s, so it bypasses both gaps and the window's cap, and is still recorded in its window (§9.4). Without this, the most important moment (DESIGN §1.4) could be blocked by an `engaged` line or a full fight window.
6. **Conversation output during danger.** §6.5 interrupts `chat_input` only, so pages keep pacing while the box is closed. The conversation ends if danger lasts 10 s (§8.6).
7. **The seed count** is 375 lines (§9.5; 141 before O31 and O42): 216 for the 6 cards (12 keys each), 27 for the fallback card (9 keys: no `idle`, `addressed` or `greet_npc`), 36 greeting and quest-business seeds over the six personas, and 96 combat seeds for the four personas who fight.
8. **Kalé's entity lead** `11000705` (ER05 §6.3, mined from ERR) does not fit his single vanilla location in the First Step tile (ER04 §4.4). It is kept as an unverified note and is not used as a key.
9. **The persona's track is its stage list.** A non-persona track uses the same step rule (§3.2); `road` sits in block 5b rather than block 3 so the news and the persona's own affairs read as one block (MEM §12.6).
10. **Speaking up before S3.** Menu-less approach lines cannot be seen before S3, so no persona starts a line until S3 passes; chat keeps its own fail-closed rules.
11. **Boss forms of personas.** A persona holding a boss bar speaks only combat lines, in its own voice, once S3 has verified its scripted-line detector.
12. **Exhausted keys.** With no probabilities, keys run out sooner; the least recently said line is served rather than silence.
