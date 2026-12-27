-- Every memory a character ever made, one row a wording (O283; proposal 0023 §5.1): the journal keeps its short list for
-- the memory job, and what leaves the list stays here. A row says whose it is, the memory's number (`item`, "k12"), the
-- journal version that wrote it, whether it is held or over (the memory model let it go: it is never recalled), and the
-- memory itself, in `body`, as the journal's list writes it. The newest row of an item counts; a row goes with its
-- journal version at a rollback, so a memory gets the words back that it had then.
--
-- The four tables 0001 reserved for this were never filled. The index of words goes with them: it would keep a deleted
-- word in the file. Applied by en-store's runner in one transaction, after its backup of the file: no transaction or
-- journal-mode statement belongs here.

-- An older build must not open the file any more: its Forget and its rollback don't know these rows and would leave them.

UPDATE meta SET v = '6' WHERE k = 'schema_min_reader';

-- The journal's list holds eight of the Tarnished, themselves and the world, and beside them up to six of others (MEM
-- §2.3): 0001 took eight in all and refused the version that went over. A CHECK is changed by making the table anew.
CREATE TABLE npc_journal_wide (
  journey INTEGER NOT NULL, persona TEXT NOT NULL, version INTEGER NOT NULL,
  as_of_pt INTEGER NOT NULL, from_event_id INTEGER NOT NULL, upto_event_id INTEGER NOT NULL,
  conv_id INTEGER, summary TEXT NOT NULL,
  keepsakes TEXT NOT NULL CHECK (json_valid(keepsakes) AND json_array_length(keepsakes) <= 14),
  next_keepsake INTEGER NOT NULL,
  disposition INTEGER NOT NULL CHECK (disposition BETWEEN -2 AND 2),
  told_name TEXT, told_name_verified INTEGER NOT NULL DEFAULT 0, told_name_heard INTEGER NOT NULL DEFAULT 0,
  model_fp TEXT NOT NULL, prompt_hash TEXT NOT NULL, persona_hash TEXT NOT NULL,
  job_id INTEGER, written_wall INTEGER NOT NULL, feeling TEXT,
  PRIMARY KEY (journey, persona, version)) WITHOUT ROWID;
INSERT INTO npc_journal_wide (journey, persona, version, as_of_pt, from_event_id, upto_event_id, conv_id, summary,
  keepsakes, next_keepsake, disposition, told_name, told_name_verified, told_name_heard, model_fp, prompt_hash,
  persona_hash, job_id, written_wall, feeling)
  SELECT journey, persona, version, as_of_pt, from_event_id, upto_event_id, conv_id, summary,
    keepsakes, next_keepsake, disposition, told_name, told_name_verified, told_name_heard, model_fp, prompt_hash,
    persona_hash, job_id, written_wall, feeling FROM npc_journal;
DROP TABLE npc_journal;
ALTER TABLE npc_journal_wide RENAME TO npc_journal;
CREATE INDEX journal_asof ON npc_journal (journey, as_of_pt);

DROP TABLE memories_fts;
DROP TABLE embeddings;
DROP TABLE memory_actors;
DROP TABLE memories;

CREATE TABLE memories (
  id INTEGER PRIMARY KEY AUTOINCREMENT, journey INTEGER NOT NULL, persona TEXT NOT NULL,
  item TEXT NOT NULL, version INTEGER NOT NULL,
  state TEXT NOT NULL CHECK (state IN ('held','over')),
  body TEXT NOT NULL CHECK (json_valid(body)),
  UNIQUE (journey, persona, item, version));

-- What the search by meaning reads: one byte a number, made from the words of the row by the model named.
CREATE TABLE memory_vectors (
  memory_id INTEGER PRIMARY KEY REFERENCES memories(id) ON DELETE CASCADE,
  model TEXT NOT NULL, vec BLOB NOT NULL);

-- What the versions so far still hold, as the store would have written it version by version. Until now a number was
-- given again once its memory had left the list: a memory is its number and the time it was first written, and of two
-- with one number the newer hides the older until a rollback takes it.
WITH shown AS (
  SELECT v.journey, v.persona, v.version, k.value AS body, json_extract(k.value, '$.id') AS item
  FROM npc_journal v, json_each(v.keepsakes) k
  WHERE json_extract(k.value, '$.id') GLOB 'k[0-9]*' AND coalesce(json_extract(k.value, '$.text'), '') <> ''),
worded AS (
  SELECT *, lag(body) OVER (PARTITION BY journey, persona, item ORDER BY version) AS before FROM shown)
INSERT INTO memories (journey, persona, item, version, state, body)
  SELECT journey, persona, item, version, 'held', body FROM worded WHERE before IS NOT body
  ORDER BY journey, persona, version, CAST(substr(item, 2) AS INTEGER);

-- One that left while its group had room to spare was let go by the memory model: it is over from the next version on.
-- One that left a full list only found no room (eight; of others, two each and six in all), and is held still.
WITH shown AS (
  SELECT v.journey, v.persona, v.version, k.value AS body, json_extract(k.value, '$.id') AS item,
    json_extract(k.value, '$.since_pt') AS since,
    CASE WHEN json_extract(k.value, '$.about') GLOB 'npc:*' THEN json_extract(k.value, '$.about') ELSE '' END AS other
  FROM npc_journal v, json_each(v.keepsakes) k WHERE json_extract(k.value, '$.id') GLOB 'k[0-9]*'),
gone AS (
  SELECT s.journey, s.persona, s.item, s.other, s.body, (SELECT min(v.version) FROM npc_journal v
    WHERE v.journey = s.journey AND v.persona = s.persona AND v.version > s.version) AS after
  FROM shown s WHERE NOT EXISTS (SELECT 1 FROM shown n WHERE n.journey = s.journey AND n.persona = s.persona
    AND n.item = s.item AND n.since IS s.since AND n.version > s.version)),
left_beside AS (
  SELECT g.*, sum(r.item IS NOT NULL AND r.other = '') AS theirs, sum(r.other = g.other) AS same,
    sum(r.other <> '') AS others
  FROM gone g LEFT JOIN shown r ON r.journey = g.journey AND r.persona = g.persona AND r.version = g.after
  WHERE g.after IS NOT NULL GROUP BY g.journey, g.persona, g.item, g.after)
INSERT INTO memories (journey, persona, item, version, state, body)
  SELECT journey, persona, item, after, 'over', body FROM left_beside
  WHERE CASE WHEN other = '' THEN coalesce(theirs, 0) < 8
    ELSE coalesce(same, 0) < 2 AND coalesce(others, 0) < 6 END
  ON CONFLICT DO NOTHING;

-- No number is given again from here on: each version's next one is past all that were given up to it.
UPDATE npc_journal SET next_keepsake = max(next_keepsake, coalesce((SELECT max(CAST(substr(m.item, 2) AS INTEGER)) + 1
  FROM memories m WHERE m.journey = npc_journal.journey AND m.persona = npc_journal.persona
  AND m.version <= npc_journal.version), 1));
