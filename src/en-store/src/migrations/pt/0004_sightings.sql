-- Whom the Tarnished has met (NPC §4.7, §1.4; S15.1.c): one row for each named character the first time in a journey,
-- when they stood in talking reach, when their boss bar showed, or when they invaded and fought. Numbers only: the name
-- is read from the player's own game each time it is shown. `bar` is 0 for no bar and `entity` 0 for none; `name_id` is
-- the row's name, 0 when the game did not give it; `foe` is 1 for one met in a fight alone. Additive (MEM §10): an older file has none. Applied by en-store's
-- runner in one transaction, after its backup of the file: no transaction or journal-mode statement belongs here.

CREATE TABLE sightings (
  journey INTEGER NOT NULL,
  param INTEGER NOT NULL,
  entity INTEGER NOT NULL,
  bar INTEGER NOT NULL,
  name_id INTEGER NOT NULL,
  first_pt INTEGER NOT NULL,
  foe INTEGER NOT NULL,
  PRIMARY KEY (journey, param, entity, bar)) WITHOUT ROWID;
