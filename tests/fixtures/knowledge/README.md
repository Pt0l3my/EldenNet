# Knowledge fixtures

Invented test content for the knowledge files (proposal 0006: the lore library and one file per NPC), read only by
the tests and by `eldennet-engine lint --knowledge`. Never shipped. Every text here is our own and made up for the
tests: a toll bridge, its wardens and a stranger that exist in no game. The folder is laid out as a content folder
is, so `knowledge/lore/<category>/<subcategory>.toml` and `knowledge/npcs/<id>.toml` are the paths the engine reads.

- `test_stake` is the CI fixture persona (`tests/fixtures/personas/test_stake.toml`): close-mouthed, with a stage
  track of its own.
- `test_tollwarden` is a character: a profile with no stage track, named to the engine by the tests.
