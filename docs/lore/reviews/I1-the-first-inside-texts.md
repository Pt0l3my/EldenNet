# Review sheet: the first `inside` texts (I1)

A record, not a request: Lore reviewed this batch itself, as the owner delegated on 2026-12-04 (O194; the kit, §4
step 7). After the switch to derived lore (sheet P6) one of a people no longer holds that people's entry as
strangers tell it; these are the first texts that tell it to its own (proposal 0009 §2.3).

What is here, all on `feat/lore`:

- an `inside` beside each of the fourteen texts of four entries, each entry now `review =
  "I1-the-first-inside-texts"`, which is this sheet, the whole entry read again with its new lines;
- the ties from inside that open with them, in four persona files;
- two own lines retired, which said the same.

## The texts

Each `inside` tells the same thing as its text, in the second person, under the same criteria and spoiler level.

| Unit | As others know it | As one of them is told it |
| --- | --- | --- |
| `peoples.jars.living_jars` | Living jars are great clay vessels that walk and fight, and some of them talk. | You are a living jar: a great vessel of clay that walks and fights. |
| `#warriors` | Living jars seek out battle, and honour great warriors. | Your kind seeks out battle, and honours great warriors. |
| `#filled` (1) | A living jar is filled with the remains of fallen warriors, and holds itself the stronger for each. | You carry the remains of fallen warriors within you, and are the stronger for each. |
| `#poachers` (1) | Poachers break living jars for what is inside them. | Poachers break your kind open for what you carry within. |
| `peoples.demi_humans.packs` | Demi-humans are small, tailed folk who live in packs in caves and woods. Most will set on a traveller. | You are a demi-human: small and tailed, of a folk that lives in packs in caves and woods. Most of them will set on a traveller. |
| `#chiefs` | A demi-human pack follows its biggest: a chief, or in some places a tall queen. | A pack of your kind follows its biggest: a chief, or in some places a tall queen. |
| `#dark` | Demi-humans keep to their dens by day and are bolder after dark. | Your kind keeps to its dens by day and is bolder after dark. |
| `#speakers` | A few demi-humans learn speech and a trade, and are mocked for it by their own kind and by men alike. | Few of your kind learn speech and a trade, and you are mocked for it by your own kind and by men alike. |
| `peoples.merchants.road_traders` | Nomadic merchants camp by the roads, each alone with a fire and a pack beast, and sell to anyone who comes. | You are of the nomadic merchants, who camp by the roads, each alone with a fire and a pack beast, and sell to anyone who comes. |
| `#people` | The road traders are one people, alike in dress and in their music, and they say little of themselves. | Your people are one people, alike in dress and in music, and say little of themselves to others. |
| `#routes` | The road traders are found wherever a road reaches, and seem to know each other's routes. | Your people trade wherever a road reaches. |
| `#welcome` | Settled folk do not welcome the road traders, and the traders do not ask to be welcomed. | Settled folk do not welcome your people, and your people do not ask to be welcomed. |
| `peoples.misbegotten.servants` | The misbegotten are beast-featured folk, born so, whom the land keeps as slaves and servants. | You are misbegotten: beast-featured, born so, of a folk the land keeps as slaves and servants. |
| `#punishment` | The misbegotten are held to be a punishment made flesh, and are treated so. | Your kind is held to be a punishment made flesh, and is treated so. |

## The review (2026-12-05): Lore's

- **Nothing more than the text.** An `inside` turns the telling round and adds no fact: the notes hold the texts'
  claims and no others. Where the outside account says how a thing seems, the inside says less, not more: that
  the road traders know each other's routes is only how it seems to others, so the line from inside keeps to
  where they trade (a detail no note holds is left out).
- **True of each who holds it, at every stage.** The jar's first line drops "some of them talk": it is told to one
  who does. The speakers' line says "you are mocked": only a demi-human with a profile is told it, and each such
  one speaks. The misbegotten's line of punishment keeps to how the kind is held, and says nothing of what was
  done to the one told.
- **Levels.** Unchanged: the two lines of level 1 stay behind one Great Rune held, from inside as from outside.
- **No names.** None of the fourteen names anyone.

## Who holds them

| Character | Tie from inside | Opens |
| --- | --- | --- |
| `alexander` | the living jars' first line, `#warriors`, `#filled` | at once |
| `alexander` | `#poachers` | with the stage that meets them (`false` until then), as his note has it |
| `boc` | the demi-human packs, the whole entry | at once |
| `kale` | the road traders, the whole entry | at once |
| `hewg` | the misbegotten, the whole entry | at once (he held the two lines as strangers tell them, by hand and then by race) |

Two own lines said the same as an `inside` now does, and are retired so that no prompt holds the thing twice:
Alexander's `within` (the part `filled` takes its topics: "inside a jar", "inside the jar", "what a jar holds") and
Boc's `kin`. Alexander's knowledge file held nothing else and is gone; Boc's keeps his craft.

## Checked

- `lint --knowledge --release`: no finding. KN8 requires the second person in every `inside`.
- The unlock goldens of the four show the `inside` where the text stood, and no other character's golden moves.
- The pick's golden gains a turn of one asked of his own people (`kale_asked_of_his_people`): the four lines come
  as fact, from inside.
- No C11 or C14 prompt moves; the pilot's three prompt goldens are unchanged.

## Added 2026-12-06: the trolls, with the smith's profile

The troll smith's note kept his own people's lines back until they could be told from inside. With his profile
drafted (sheet P9), the three texts of `lore.peoples.giants.trolls` have their `inside`: that he is a troll, of the
lesser kin of the giants, whose people the hosts keep in chains and yoke to their carriages; that those who serve
no one wander the hills; and, behind one Great Rune held as for anyone, whose side his people took in the old war.
The same facts and levels as the texts beside them; no name; the second person throughout. The entry names this
sheet. No shipped character is a troll, so no golden and no prompt moves until his profile lands.

## Mended 2026-12-18: the jars, with the jar child

The rule above is "true of each who holds it, at every stage". When the jars' texts were written only
Alexander held them from inside. The jar child of the hidden village has held them since his track was built,
and two were untrue of him: he is a small jar, and nothing shows that he carries any warrior's remains before
the end of his road. Found by reading every text given from inside as a sentence said to each character who
holds it (method rule n), over the engine's own listing: 26 texts, listed 34 times for nine characters (32 as
the reader gives them: the albinaurics' haven is listed for two who are never given it, sheet I2). Both now
speak of the kind:

| Part | Was | Is |
|---|---|---|
| `peoples.jars.living_jars` | You are a living jar: a great vessel of clay that walks and fights. | You are a living jar: one of the clay vessels that walk and fight. |
| `#filled` (1) | You carry the remains of fallen warriors within you, and are the stronger for each. | A jar of your kind is filled with the remains of fallen warriors, and is the stronger for each. |

The same facts and levels; the texts told to others are untouched. Alexander's own lines carry what is his
alone. Every other holding was read the same way and stands: the albinaurics' four (listed for the old man in the
pot and for the archer), the recusant's two, the demi-human's four, the misbegotten's two, the troll's four, the
jars' other two (held by both jars), and the road traders' six.
