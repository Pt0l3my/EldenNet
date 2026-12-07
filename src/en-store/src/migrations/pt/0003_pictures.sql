-- The journey's pictures (S14.3.e; WHY§1129; GraceUI D369): one row for each picture GraceUI took for a moment, kept
-- in GraceUI's store under the key j<journey>.s<event id>. No pixels and no path, which GraceUI keeps: the moment and
-- the picture's size alone, for the count a journey's limit reads and for naming a step's picture. A row goes with its
-- event (a journey's forget, an NPC's forget, a rollback). Additive (MEM §10): an older file has none. Applied by
-- en-store's runner in one transaction, after its backup of the file: no transaction or journal-mode statement belongs
-- here.

CREATE TABLE pictures (
  event_id INTEGER PRIMARY KEY REFERENCES events(id) ON DELETE CASCADE,
  journey INTEGER NOT NULL,
  width INTEGER NOT NULL CHECK (width BETWEEN 1 AND 512),
  height INTEGER NOT NULL CHECK (height BETWEEN 1 AND 512));
CREATE INDEX pictures_journey ON pictures (journey);
