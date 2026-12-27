"""soak_store.py FROM.sqlite COUNT OUT.sqlite: a playthrough's file whose one character holds COUNT memories.

For the long play by hand (harness.py, EN_SOAK_STORE). FROM is the file that a case of the stand-in game left behind
(launcher-eldennet-graceui-recall does), so its form is the engine's own; all that is in it is put fifty minutes back,
for the next start to find it in the character's past. The memories are the recall set's (tests/recall/memories.txt),
told again where COUNT asks for more than it has. They stand without their numbers: the engine makes those as it runs.
"""
import json
import os
import shutil
import sqlite3
import sys

BACK_MS = 3_000_000  # fifty minutes, of the hour that the stand-in game's save has been played


def bodies(count):
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "recall", "memories.txt")
    with open(path, encoding="utf-8") as f:
        rows = [line.rstrip("\n").split("|") for line in f if line.strip() and not line.startswith("#")]
    for i in range(count):
        _, weight, subjects, text = rows[i % len(rows)]
        if i >= len(rows):
            text = "%s, and said so %d times." % (text.rstrip("."), i // len(rows) + 1)
        at = i * (600_000 // count)
        yield {"about": "tarnished", "actors": ["player"], "basis": "said", "check_key": None, "emotion": "calm",
               "id": "k%d" % (i + 1), "keys": [], "place": 6100100, "refs": ["e:5"], "since_pt": at,
               "subjects": [s.strip() for s in subjects.split(";")], "tags": [], "text": text, "type": "talk",
               "updated_pt": at, "weight": float(weight)}


def main(source, count, out):
    for tail in ("", "-wal", "-shm"):
        if os.path.exists(source + tail):
            shutil.copy2(source + tail, out + tail)
    db = sqlite3.connect(out)
    back = lambda table, column: db.execute("UPDATE %s SET %s = %s - ? WHERE %s > ?" % (table, column, column, column),
                                            (BACK_MS, BACK_MS))
    tables = db.execute("SELECT name FROM sqlite_master WHERE type = 'table' AND name NOT LIKE 'sqlite%'").fetchall()
    for table, in tables:
        for column in [row[1] for row in db.execute("PRAGMA table_info(%s)" % table)]:
            if column.endswith("_pt") or column in ("t_play_ms", "t_play_end_ms"):
                back(table, column)
    db.execute("UPDATE npc_facts SET value = CAST(CAST(value AS INTEGER) - ? AS TEXT) WHERE key LIKE '%pt'", (BACK_MS,))
    db.execute("UPDATE meta SET v = CAST(CAST(v AS INTEGER) - ? AS TEXT) WHERE k = 'first_seen_pt'", (BACK_MS,))
    db.execute("UPDATE meta SET v = (CAST(v AS INTEGER) - ?) || substr(v, instr(v, ' ')) WHERE k LIKE 'first_frame.%'",
               (BACK_MS,))
    db.execute("UPDATE memory_jobs SET state = 'done'")
    (journey, persona), newest = (db.execute("SELECT journey, persona FROM npc_journal").fetchone(),
                                  db.execute("SELECT max(id) FROM events").fetchone()[0])
    db.execute("UPDATE memory_progress SET watermark = ?", (newest,))
    say = lambda what: json.dumps(what, separators=(",", ":"), ensure_ascii=False)
    made = list(bodies(count))
    db.execute("DELETE FROM memory_vectors")
    db.execute("DELETE FROM memories")
    db.executemany("INSERT INTO memories (journey, persona, item, version, state, body) VALUES (?, ?, ?, 1, 'held', ?)",
                   [(journey, persona, one["id"], say(one)) for one in made])
    short = sorted(made, key=lambda one: (-one["weight"], -one["updated_pt"]))[:12]  # the list that a job is shown
    db.execute("UPDATE npc_journal SET keepsakes = ?, next_keepsake = ?, upto_event_id = ?",
               (say(short), count + 1, newest))
    db.commit()
    db.execute("PRAGMA wal_checkpoint(TRUNCATE)")
    db.execute("VACUUM")
    db.close()
    print("%d memories, %d KB" % (count, os.path.getsize(out) // 1024))


if __name__ == "__main__":
    main(sys.argv[1], int(sys.argv[2]), sys.argv[3])
