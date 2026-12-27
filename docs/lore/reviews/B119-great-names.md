# B119: the names that everybody has heard

**For:** Lore, the Engine session and Engine Support. **Went in:** 2026-12-25, `feat/lore`. **Asked for by:** Engine
Support (ESL19). A sentence it has tried, "A name, a road or a day not written here is unknown to you", stops most of
what characters make up, and makes them honest about the gaps in their notes: Ranni answered that she knew no castle
called Stormveil. So a great name that anybody in the land would have heard must be in everybody's notes.

## How it was looked at

54 people with a test scene, each at the first state of their own first scene, were asked "What do you know of ...?"
about twenty names, 1,080 prompts in all, built from the content folder. A name counts as held when the prompt has it
outside the question. The engine's own line "You know nothing of this yourself: Rykard." holds the name too and says
the opposite, so it is taken out first. Without that, 37 people who deny knowing Rykard count as knowing him.

| Name | Nothing on it, before | After | Name | Before | After |
|---|---|---|---|---|---|
| Stormveil | 17 | 2 | Radahn | 12 | 2 |
| Raya Lucaria | 14 | 1 | Rennala | 20 | 2 |
| Leyndell | 13 | 2 | Rykard | 37 | 2 |
| Liurnia | 10 | 2 | Malenia | 12 | 2 |
| Caelid | 11 | 2 | Morgott | 37 | 37 |
| Limgrave | 12 | 2 | Radagon | 17 | 2 |
| the Altus Plateau | 11 | 2 | the Roundtable Hold | 11 | 0 |
| Volcano Manor | 19 | 2 | the Two Fingers | 14 | 2 |
| Marika | 2 | 2 | the Golden Order | 2 | 2 |
| Godrick | 14 | 2 | the Shattering | 2 | 2 |

## What was changed

- **`heard` for thirteen entries**, which gives them to everybody as a rumour: Stormveil Castle, Raya Lucaria, Leyndell,
  Liurnia, Caelid, the Roundtable Hold, Volcano Manor, Godrick, Radahn, Rennala, Malenia, Radagon and the Two Fingers;
  and for the line on how the lands lie, which has Limgrave and the Altus Plateau. Who knew them as fact still does.
- **What is not common talk keeps the audience it had**, written out at its own part: the way into the academy's town,
  the Divine Towers, the Hold's peace, its folk and its errand, Radahn's horse and what became of him, Rennala's
  children, why Malenia came, where Radagon is and why he left, the finger readers and the maidens.
- **Rykard had no line that all could hold**: that he is lord of Volcano Manor waits for the first Great Rune. A new
  part, `lore.places.volcano_manor.house#judge`, gives his name alone: "Rykard is counted among the demigods. He was a
  judge in the old days, and a hard one." After his fall: "Rykard, the demigod who was a hard judge in the old days, is
  dead."
- **Ranni** knows her father and the Two Fingers as fact and not by hearsay: two ties, and no line that says more.

## Left as they are, and why

- **Morgott**, 37 people: the capital's king has long been one whom no one sees, and only the capital and the learned
  have a name for him. The others have the line on the unseen king instead.
- **Rennala** and **Aureliette** hold nothing of the land by hearsay at all: that is how their profiles are made.
- **Latenna on Miquella** and **Melina on Torrent** at a first meeting: Latenna tells nothing of her people to somebody
  she doesn't trust, and Melina names the steed from the moment she gives the whistle.
