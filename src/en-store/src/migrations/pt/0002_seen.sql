-- The Tarnished's audience (DESIGN §5.4; MEM §8.7's `seen`; v0.3): 1 when the Tarnished perceived the event, on the
-- same radii and in the same area as a persona's, else 0. Additive (MEM §10): an older file's events read 0, so a
-- death the Tarnished never perceived, or one written before this column, never reads as seen. Applied by en-store's
-- runner in one transaction, after its backup of the file: no transaction or journal-mode statement belongs here.

ALTER TABLE events ADD COLUMN seen INTEGER NOT NULL DEFAULT 0 CHECK (seen IN (0, 1));
