# Knowledge fixtures

Invented test content for the knowledge files (proposal 0006: the lore library and one file per NPC), read only by
the tests and by `eldennet-engine lint --knowledge`. Never shipped. Every text here is our own and made up for the
tests: a toll bridge, its wardens and a stranger that exist in no game. The folder is laid out as a content folder
is, so `knowledge/lore/<category>/<subcategory>.toml` and `knowledge/npcs/<id>.toml` are the paths the engine reads.
The tests read these files beside the shipped library, so a fixture file never takes a path the shipped library has
or may come to have: its subcategory is an invented one (`test_bridge`, `test_age`, `tollfolk`, `strangers`), never a
region or a people of the game, and a test tells the fixtures' entries by `review = "fixture"`, never by their count.

- `test_stake` is the CI fixture persona (`tests/fixtures/personas/test_stake.toml`): close-mouthed, with a stage
  track of its own. Its stake in the castle's fall is the news segment `castle` of its knowledge file here, opened
  by `since('castle_news')`; `tests/fixtures/personas/test_stake.knowledge.toml` is that one segment alone, for a
  test that binds the persona without this folder.
- `test_tollwarden` is a character: a profile with no stage track, named to the engine by the tests.
- `characters.toml` names that character to the tool (`--characters`), as the C++ tests name it themselves.
- `golden/unlock.txt` is the unlock golden of the two at the nine fixture flag states, made by
  `eldennet-engine golden update --unlock` (the layers are in `src/en-tools/tests/knowledge_cli_test.py`); read it,
  never edit it. `tests/knowledge/unlock.toml` is the hand-written oracle beside it.
