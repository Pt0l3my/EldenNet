-- What the last talk left the persona feeling, and why: one sentence in its own words, written by the memory job with the
-- version (MEM §2.4, §3.5; WHY§1862). NULL when it left nothing. Additive (MEM §10): an older build neither reads nor
-- writes it. Applied by en-store's runner in one transaction, after its backup of the file: no transaction or
-- journal-mode statement belongs here.

ALTER TABLE npc_journal ADD COLUMN feeling TEXT;
