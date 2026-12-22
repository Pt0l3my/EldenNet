# Review sheet: the roster's first nine profiles (P33)

Written by Lore, read field by field by the Engine session as the second reader (O226; its message K333,
2026-12-22), and applied by Lore the same day in the drafts under `docs/authoring/lore/npcs/roster-batch-01/`. The
nine move to `content/eldenring/characters/` once the Engine session's next batch is in. The tenth of the batch,
D's twin, is a persona and has his own track (`tracks.md` §33).

| Profile | Changed |
|---|---|
| Rennala | her identity no longer doubts her from outside; five fields shortened to fit two caps; she holds sorcery's own lore alone, and stands outside the land's common talk (`apart`); what is told of her and of her wedding is kept from her |
| Pidia | the summary shortened to fit its cap |
| Aureliette | nothing in her own prompt tells her what she is; outside the common talk; `young`, so that no talk of courting reaches her |
| Margit | the library's line on the warden at the bridge is kept from him |
| Nerijus | the library's entry on the bloody fingers is kept from him; a detail of dress without a source is out |
| Istvan, Agheel, Darriwil, the Twin Maidens | nothing |

## Rules for the batches to come

- **A tie keeps something back only from inside.** `when = ["false"]` needs `inside = true`; a plain tie adds a path
  and takes none away. An entry about the character is kept from them by `about` in the entry itself.
- **Read what each one would hold, from `explain`,** for any line that speaks of the character themselves, or of what
  their own claims say they know nothing of.
- **`learned` and `noble` bring the whole land's hearsay.** One who knows one place takes neither, and `apart = true`.
- **An identity is how they know themselves,** never the writer's view of them.
- **`young = true`** for a child, or one who speaks as a child. Of the 83, Aureliette alone; of the personas, the jar
  child.
- **Caps are counted on the prompt's blocks, not the fields:** block 2 (who they are and what they look like) 120
  tokens, block 4 (manner and voice) 230.
