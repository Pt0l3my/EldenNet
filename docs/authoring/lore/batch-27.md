# Library batch B27: what the roster's characters would be asked about

Drafted 2026-12-22 by Lore, second-read the same day, mended below. The notes on the roster's 83 characters showed
things a person in the game might well be asked about on which the library says nothing. These units answer the ones
that others can know. They change the prompts' reference texts, so they land on `feat/lore` with the first nine
profiles, after the Engine session's current batch. Facts are from the wiki's pages (read 2026-12-22) and the
roster's notes; the words are ours.

| Unit | Level | Opens when | Held by | Text |
|---|---|---|---|---|
| `places.altus.shaded_castle` (new) | 1 | `runes >= 1` or in the region | `home:altus`; `home:gelmir`, `home:leyndell`, the learned, as rumour | "The Shaded Castle, in the north of the Altus Plateau, stands in a marsh of poison." |
| `…shaded_castle#lords` | 1 | the same | `home:altus`; nobles and the learned, as rumour | "The Shaded Castle was long the seat of House Marais, headsmen from father to son." |
| `customs.war.arenas` (new) | 0 | always | warriors; folk and the learned, as rumour | "A great round arena stands in the north of Limgrave, and there are others in the lands beyond." |
| `…arenas#rite` | 0 | always | the same | "The fights once held in the great arenas were a rite as much as a contest." |
| `places.caelid.arena` (new; first drafted as a part of the arenas) | 1 | `runes >= 1` or in the region | `home:caelid`; `home:dragonbarrow`, warriors, as rumour | "Before the arena in the north of Caelid sits a jar of huge size, and whoever greets it is put to the proof." |
| `places.liurnia.manor#knights` | 1 | `runes >= 1` or in Liurnia | `home:liurnia`; sorcerers and soldiers, as rumour | "The knights of the lake country's royal house were few, and fought with sword and sorcery together." |
| `powers.sorcery.first_masters` (new) | 2 | `runes >= 2 && reached('gelmir')` | `home:raya_lucaria`; sorcerers and the learned, as rumour | "Masters of the academy once went looking among the stars for the source of all sorcery; they lost themselves in it, and the academy put them out." |
| `powers.dragons.communion#wyrms` | 1 | `runes >= 1` | hunters and the learned, as rumour | "Those who eat dragon hearts past all measure are said to end as wyrms, wingless things of the lava and the old mines." |
| `places.dragonbarrow.heights#mother` | 1 | `runes >= 1` or in the region | `home:dragonbarrow`; `home:caelid`, hunters, as rumour | "The dragons of Dragonbarrow are said to be the brood of one grey mother of vast age, who lay down long ago by the fort there." |
| `peoples.nobles.hoslow` (new) | 0 | always | nobles, as rumour; Diallos from inside | "House Hoslow is an old fighting house, known for knights who carry the whip." Inside: "Your house is an old fighting house, known for knights who carry the whip." |
| `places.limgrave.fort_haight` (new) | 0 | always | `home:limgrave`; folk, as rumour; Kenneth from inside | "Fort Haight stands on a cliff in the south-east of Limgrave." Inside: "Fort Haight, on its cliff in the south-east of Limgrave, is your house's." |

## Ties, subjects and headers

- **Sellen** and the first masters: a tie from inside, `since('first_master')`, with "Your two old masters went
  looking among the stars for the source of all sorcery, and the academy put them out for it." From inside, because
  a plain tie adds a path and keeps nothing back. The unit's topics hold neither "heresy" nor "cast out", and its
  subjects do not name her: another's answer must not be what she refuses to teach in the cellar.
- **Blaidd and Ranni** and the royal knights: ties from inside, his from `since('sworn')` and hers as her other
  lines of the house have it.
- **Rennala** and the same knights: a tie from inside behind `false`, in her profile. She would not hear of her own
  house's knights as a rumour, and has nothing to say of them.
- **Patches** and the shaded castle: a plain tie `since('wounded')`, since that is where he lies then.
- **Diallos** and his house, **Kenneth** and his fort: ties from inside, `when = ["true"]`; each entry names its man
  in `subjects`.
- `peoples/nobles.toml`'s header says that no house is named, and `powers/dragons.toml`'s that what too many hearts
  do is not there: both change with the units.

## Weighed, and not written

- The serpent once prayed to on Mount Gelmir: dropped after the second reading. It rests on one item's text, and
  beside what the library says of the manor's lord it points at what he became (level 3).
- The Fingers' confessors, and the dragons of the frozen heights: one item's text each, and no one who would tell
  it.
- The two old commanders, the capital's perfumer, the grafted prisoner: each is a person's own story and stands in
  the profile's notes.
- Vyke's nearness to the throne: it leads to the flame, and Roderika's and Hyetta's roads hold what must be said of
  that.

## The second reading (batch 43)

Eight musts and thirteen lesser points over eleven units, all taken but one. Changed: the wyrms' line (it followed
two items' texts, and its opening failed the lint); the grey mother's (false once she is killed); House Marais in
the past; the first masters without a number, and Sellen's tie from inside; the royal knights moved to the manor's
entry, with Blaidd's and Ranni's ties; Fort Haight and House Hoslow as entries of their own; the arenas in two
parts, with no far site named at level 0. Not taken: a second look at whether the wyrms' line repeats
`beasts.dragons.dragons#hearts`. It does in part, and it is the only one that says what a wyrm is.

## Found when the landing was tried (2026-12-22)

- The library lets a line open by region in a `places` entry only, so the jar before Caelid's arena stands in
  Caelid's file, as an entry of its own.
- A tie to a whole entry holds back every part of it, but gives only the parts that name no narrower audience.
  Whoever is to hold a narrower part needs a tie to that part: so Blaidd's and Ranni's ties name `manor#knights`.
- Tried on a copy of the content with the first nine and the second batch: the lint finds nothing but the rule on
  the second person, which the Engine session's next build corrects. Who holds each line was read with `explain`.
