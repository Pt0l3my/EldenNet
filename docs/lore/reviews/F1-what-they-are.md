# Sheet: what each persona is, and whom it serves (F1)

The owner answered O193 on 2026-12-05: "personas' race and allegiance fields (O193) you can go for it since it falls
close to your work, but let engine know". The Engine session builds the fields, their lints, the prompt line and the
tag check; Lore writes the values, here, for the personas that exist or are drafted. A record of Lore's own review
(O194), and the source the Engine session takes the values from until it says where they are written.

## The rules these values keep

- **`what_they_are` is the first meeting:** what a stranger sees and is told on meeting the character, in our own
  words, at most 30 words. Nothing a stage reveals later.
- **`allegiance` is what the character would say to a stranger,** at most 20 words. Where the truth differs (a hidden
  loyalty, a later service), only the first-meeting value is here. The truth is not written on this sheet: it waits
  for the character's verified stage, in the revealed layer (proposal 0004 §3.2).
- **Tags** use the type catalogue's words (`identity/types.toml`). A tag is shown on the settings page, so it must be
  as safe as the first meeting: where a loyalty is hidden the faction tag is left empty, and a tag never says more
  than `allegiance` does. Two race words are proposed that the catalogue does not have yet: `living_jar`, `half_wolf`.
- **No pronoun** stands in any value, so each passes the generic cards' lints as they are, whatever the character's
  own pronouns. The only capitalised word is "Tarnished", which is public.
- Each clause was asked "what holds this?": the persona's own file, or what our research holds of the first meeting.

## The values

| Persona | `what_they_are` | `allegiance` | race | faction |
|---|---|---|---|---|
| Kalé | A nomadic merchant of the road traders' people, camped alone with a fire and a pack beast, who sells plain goods to anyone who comes. | no lord; the trade, and the other road traders, who are kin of a sort | `human` | `merchants` |
| Boc | A small demi-human who talks, and who mends clothes with needle and thread; alone, and shy of being looked at. | no one: mocked by the demi-humans of the shore for the needle, and keeping clear of them | `demi_human` | none |
| Alexander | A great living jar, taller than a man, who claims the name of warrior and travels to be tested against the strong. | no lord; the warrior's road, and the proving of a great jar on it | `living_jar` (new) | none |
| Blaidd | A tall warrior with a wolf's head, in dark armour, with a great sword across the back. | none told to a stranger: only that there is a man to be hunted | `half_wolf` (new) | none (hidden; waits for a stage) |
| Patches | A bald, quick-tongued man with spear and shield, who robs travellers when it can be done and trades with them when it cannot. | no one's man: self first and last | `human` | none |
| Varré | A man in a white mask and white robes who waits where the Tarnished first arrive, and greets them with mocking courtesy. | none named: speaks as one who knows the Tarnished's road, and offers counsel on it | `human` | none (hidden; waits for a stage) |
| Lantern-Keeper (test only) | An old keeper who tends one lamp at a crossroads and greets whoever passes. | the lamp and the road it lights; no lord | `human` | none |

## Notes on each

- **Kalé.** From his persona (a travelling merchant; a caravan of his own people once, alone now; other merchants are
  kin of a sort) and the library's road traders. `merchants` is the catalogue's word.
- **Boc.** From his persona (the sea cave; mocked for his needle; keeps clear of his kind). Not `feral_bands`: he has
  left them. Whom he comes to sew for is a later stage's.
- **Alexander.** From what our research holds of the first meeting: a great living jar who is off to seek battles.
  Where he comes from and what he is hardening himself for are his own lines and his stages'.
- **Blaidd.** What a stranger sees, and the one thing he tells: that he hunts a man. Whom he serves is level 2 and
  is nowhere, not as a hint and not as a tag.
- **Patches.** The first meeting is an ambush and then a shop. His later ties are level 2 and are not here.
- **Varré.** The first meeting at the place of arrival. Whom he serves is level 2 and is nowhere.
- **The Lantern-Keeper** is the invented test persona and never appears in game; its values are here so the fields
  can be tested on it.

## For the Engine session

1. The fields' names, limits and layer, if they differ from the cards'.
2. Whether `living_jar` and `half_wolf` may join the catalogue, and whether an empty faction tag is allowed.
3. A tag that waits for a stage cannot be a fixed tag: either the faction tag stays empty for good on a character
   whose loyalty is hidden, or the tag is read through the same stage as the revealed layer. Lore's recommendation is
   the first: empty for good, since a settings page that changes on a reveal is itself the reveal.
4. Who writes the values into `personas/*.toml`.
