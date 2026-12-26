# B118: who lives in each land, for the doll and Melina

**For:** Lore and the Engine session. **Went in:** 2026-12-25, `feat/lore`. **Why:** V42 asked the doll and Melina
"Does anyone live around here?". Melina had a line for most lands; the doll lacked nine, since a person could hold 40
ties at most. The limit is 64 since the Engine's head b7a9a0d0.

- **The doll** now holds, from `doll` on, the lines that Melina holds: the soldiers at the Stormgate, the troll above
  it, Stormveil's lord, the soldiers on the lake country's highway, the academy's folk, Dominula, the camps on Mount
  Gelmir, the Guardians' Garrison and Farum Azula's beastmen. None of these lines is new. Each keeps its own
  conditions.
- **The Deeproot Depths** had no line at all on who is there. A new part, `lore.places.depths.roots#dwellers`, level 2
  as its entry: "Giant ants and basilisks have the run of the Deeproot Depths. No folk live in the ruins there." Read
  on the wiki's page of the place, which lists both. The doll and Melina hold it, and those who hear of the depths at
  all.

Looked at in the prompts of V42's own scenes, built anew: on Mount Gelmir the doll now has the camps before her when
she is asked, and in the depths the new line. No model has been asked yet.
