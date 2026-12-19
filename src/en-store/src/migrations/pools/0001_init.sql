-- The bark pools' file (NPC §9.5; MEM §8.1, §8.4): pools.sqlite, global, shared by playthroughs. Our own schema.
-- No transaction control here: the runner wraps each migration in one transaction (MEM §10).

CREATE TABLE meta (k TEXT PRIMARY KEY, v TEXT NOT NULL) WITHOUT ROWID;
-- keys: app='eldennet.pools', schema_min_reader, created_by, last_opened_by

-- One generated line. `key` is the full pool key, `{card}@{card_hash}/{variant}/{trigger}/{ctx}`; `norm` its
-- normalised text, the dedupe key. `retired` is 0 for a live line, else the unix ms it was retired at: a changed
-- card_hash retires the old lines, kept 30 days for audit and never served.
CREATE TABLE pool_line (
  id INTEGER PRIMARY KEY,
  key TEXT NOT NULL,
  card TEXT NOT NULL, card_hash TEXT NOT NULL, variant TEXT NOT NULL,
  trigger TEXT NOT NULL, ctx TEXT NOT NULL,
  text TEXT NOT NULL, norm TEXT NOT NULL,
  model_fp TEXT NOT NULL,
  created_at INTEGER NOT NULL,
  retired INTEGER NOT NULL DEFAULT 0,
  served INTEGER NOT NULL DEFAULT 0,
  UNIQUE (key, norm)
);
CREATE INDEX pool_line_key ON pool_line (key) WHERE retired = 0;

-- A key's generation state: ok, failed (with its backoff) or pending.
CREATE TABLE pool_key (
  key TEXT PRIMARY KEY, status TEXT NOT NULL,
  attempts INTEGER NOT NULL, next_try_at INTEGER, last_error TEXT
);
