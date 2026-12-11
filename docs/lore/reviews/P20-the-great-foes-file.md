# Review sheet: the great foes' file (P20)

A record, not a request: Lore reviewed this itself, as the owner delegated on 2026-12-04 (O194; the kit, §4 step 7).
The Engine session built `content/eldenring/knowledge/foes.toml` (roadmap S14.3.f; O216) on `feat/engine` at
9b53ac9, from `docs/authoring/lore/tracks.md` §24 and its later part. This sheet reads the whole file. Nothing is
changed in it by Lore.

## The reading

- **Lore's own lines.** Forty-three entries, one for each row of §24's two tables. Every `title`, `faced` and
  `felled` is word for word in `tracks.md` (checked by script). Passes.
- **Falls with no line.** The eight entries with no `felled` are exactly the eight rows whose fall line is
  "(none)" in §24. Right: their step is marked felled and says no more.
- **Grounds.** Each `ground` follows the row's "on the road by": a gate or a required fight is progression, a
  remembrance is story, a character's road is quests. Passes.
- **Bosses named by alias.** The twelve entries that name a boss of `bosses.toml` name the right one. The omen on
  the bridge and the capital's king are two entries, as they are two names on two bars; the omen of the sewers
  and the omen of the blood palace likewise.
- **Gideon.** His entry takes the title and line of his own stage `bars_the_way` ("In the ashen capital": he
  stood to bar the way and said the throne was not to be taken). That is what the fight's opening shows, so it
  serves as the foe's line as faced; his `felled` line is §24's. Passes.
- **Lexicons.** The three are right: two entries name the Haligtree, one the Deathroot.

## One change: `region` wherever the name stands on another fight

The file gives `region` "only where two entries share a name on their bars". That is too narrow. A name can also
stand on a fight that has no entry, and without a region that other fight would be taken for the great foe: its
step would stand, with a title and line that describe a different place. The wiki's pages (read again for this
sheet) give five such entries:

| Entry | The name also stands on | `region` wanted |
|---|---|---|
| `drowned_mariner` | four more mariners: in the lake country, at a ruin, on the mountaintops, and one in the later lands | the grassland (the drowned village) |
| `catacomb_assassin` | three more: another catacomb, a cave and a hero's grave | the lake country (Rogier's road) |
| `gate_sentinel` | a second sentinel in the falling city | the capital's outskirts |
| `windmill_one` | a second of its kind under the tower of the rotted east | the plateau (the windmill village) |
| `cellar_keeper` | a second fight at another ruin | the grassland (the teacher's cellar) |

The region keys are the Engine session's to choose. The file's comment on `region` wants the wider rule: given
wherever the name on an entry's bars also stands on a fight that is not that foe's.

Three notes that change nothing now:

- **The two knights** (`manor_knight`, `haligtree_knight`). By the wiki their bars read differently, so their
  ids will differ and the regions may prove unneeded. They are harmless and may stay.
- **The warrior of gold light and the first lord, returned** (`gold_warrior`, `first_lord`). The wiki labels
  the first as a shade of the second; whether their bars carry one name id or two is for research. If one, a
  region will not part them (both stand in the capital): the tell is the world's stage, since the shade is
  faced before the capital's king and the lord himself only in the capital of ash.
- **The one in the manor's temple** (`temple_one`). A second of its kind stands on a bridge in the lake
  country, but the wiki says that one shows no bar, so no step can stand for it.

Two entries are fought twice under one name, as planned: the omen on the bridge (again before the capital) and
the witch's dragon (again at the moonlit height). Each is one entry; the step stands at the first facing.

## Owed to research, none of it a change now

- Every bar id (the file is inert until then, as its header says).
- Whether a bar seen at a second, different fight under an entry's name adds a try to the first step's count
  ("Faced twice before it fell") or is left out. For the mariner and the assassin the regions settle it.
