// Every memory a row of its own (playthrough.hpp; proposal 0023 §5.1): written with the journal version that made it,
// one row a wording, read whole for the core, and given its vector for the search by meaning while the store is idle.
#include <utility>

#include "en/store/playthrough.hpp"

namespace en::store {

using proto::Unexpected;

namespace {

// The newest wording of each memory in the file: beside a max(), SQLite reads the other columns from its row.
constexpr std::string_view kNewest =
    "(SELECT id, journey, persona, item, max(version) AS version, state, body FROM memories "
    "GROUP BY journey, persona, item)";

}  // namespace

Result<void> keep_memories(Playthrough& pt, const proto::db::CommitJournal& c) {
  const proto::JournalVersion& v = c.version;
  // What the list and what lies beyond it hold that no newest row says word for word.
  for (const std::string* list : {&v.keepsakes, &c.beyond}) {
    auto s = Stmt::prepare(
        pt.db,
        "INSERT INTO memories (journey, persona, item, version, state, body) "
        "SELECT ?1, ?2, json_extract(k.value, '$.id'), ?3, 'held', k.value FROM json_each(?4) k "
        "WHERE json_extract(k.value, '$.id') GLOB 'k[0-9]*' AND coalesce(json_extract(k.value, '$.text'), '') <> '' "
        "AND (SELECT m.state || m.body FROM memories m WHERE m.journey = ?1 AND m.persona = ?2 "
        "AND m.item = json_extract(k.value, '$.id') ORDER BY m.version DESC LIMIT 1) IS NOT 'held' || k.value "
        "ORDER BY k.key ON CONFLICT DO NOTHING");
    if (!s) return Unexpected{s.error()};
    s->bind(1, std::int64_t{v.journey}).bind(2, std::string_view(v.persona)).bind(3, std::int64_t{v.version});
    s->bind(4, std::string_view(*list));
    if (auto r = s->run(); !r) return r;
  }
  // What no longer holds: a further row that says so, for a rollback to before it to take away again.
  auto over = Stmt::prepare(pt.db,
                            "INSERT INTO memories (journey, persona, item, version, state, body) "
                            "SELECT journey, persona, item, ?3, 'over', body FROM memories WHERE journey = ?1 "
                            "AND persona = ?2 AND item = ?4 ORDER BY version DESC LIMIT 1 ON CONFLICT DO NOTHING");
  if (!over) return Unexpected{over.error()};
  for (const std::string& item : c.over) {
    over->reset();
    over->bind(1, std::int64_t{v.journey}).bind(2, std::string_view(v.persona)).bind(3, std::int64_t{v.version});
    over->bind(4, std::string_view(item));
    if (auto r = over->run(); !r) return r;
  }
  // The room of one character on one journey.
  auto room = Stmt::prepare(
      pt.db,
      "DELETE FROM memories WHERE journey = ?1 AND persona = ?2 AND item IN (SELECT item FROM "
      "(SELECT item, max(version), state, body FROM memories WHERE journey = ?1 AND persona = ?2 GROUP BY item) "
      "WHERE (state = 'over' OR coalesce(json_extract(body, '$.weight'), 0) < 0.7) "
      "AND item NOT IN (SELECT json_extract(k.value, '$.id') FROM json_each(?3) k) "
      "ORDER BY state = 'held', json_extract(body, '$.weight'), json_extract(body, '$.updated_pt') "
      "LIMIT max(0, (SELECT count(DISTINCT item) FROM memories WHERE journey = ?1 AND persona = ?2) - ?4))");
  if (!room) return Unexpected{room.error()};
  room->bind(1, std::int64_t{v.journey}).bind(2, std::string_view(v.persona)).bind(3, std::string_view(v.keepsakes));
  room->bind(4, kMemoriesMax);
  return room->run();
}

Result<std::vector<proto::MemoryRow>> memories_of(const Db& db, std::uint16_t journey, const std::string& persona) {
  auto s = Stmt::prepare(db,
                         "SELECT m.id, m.item, m.version, m.body, coalesce(v.model, ''), v.vec FROM "
                         "(SELECT id, item, max(version) AS version, state, body FROM memories WHERE journey = ?1 "
                         "AND persona = ?2 GROUP BY item) m LEFT JOIN memory_vectors v ON v.memory_id = m.id "
                         "WHERE m.state = 'held' ORDER BY CAST(substr(m.item, 2) AS INTEGER)");
  if (!s) return Unexpected{s.error()};
  s->bind(1, std::int64_t{journey}).bind(2, std::string_view(persona));
  std::vector<proto::MemoryRow> out;
  for (;;) {
    auto r = s->step();
    if (!r) return Unexpected{r.error()};
    if (!*r) return out;
    out.push_back(proto::MemoryRow{s->i64(0), s->text(1), static_cast<std::uint32_t>(s->i64(2)), s->text(3),
                                   s->text(4), s->blob(5)});
  }
}

Result<std::uint64_t> change_rows(Playthrough& pt, const proto::db::ChangeMemory& c) {
  constexpr std::string_view kWhich = " WHERE journey = ?1 AND persona = ?2 AND item = ?3";
  const auto run = [&](const std::string& sql) -> Result<std::uint64_t> {
    auto s = Stmt::prepare(pt.db, sql);
    if (!s) return Unexpected{s.error()};
    s->bind(1, std::int64_t{c.journey}).bind(2, std::string_view(c.persona)).bind(3, std::string_view(c.item));
    if (c.weight) {
      s->bind(4, *c.weight);
    } else if (c.text) {
      s->bind(4, std::string_view(*c.text));
    }
    if (auto r = s->run(); !r) return Unexpected{r.error()};
    return static_cast<std::uint64_t>(pt.db.changes());
  };
  // With an older memory of the same number behind it (migration 0006), which would come forward else; vectors go along.
  if (!c.text && !c.weight) return run("DELETE FROM memories" + std::string(kWhich));
  // As in the journal's versions: a claim's check belongs to the words it was made of.
  auto rows = run(std::string("UPDATE memories SET body = ") +
                  (c.weight ? "json_set(body, '$.weight', ?4)"
                            : "json_remove(json_set(body, '$.text', ?4), '$.check_key')") +
                  std::string(kWhich) + " AND json_extract(body, '$.since_pt') IS (SELECT json_extract(m.body, "
                  "'$.since_pt') FROM memories m WHERE m.journey = ?1 AND m.persona = ?2 AND m.item = ?3 "
                  "ORDER BY m.version DESC LIMIT 1)");
  if (!rows || c.weight) return rows;  // its numbers are its words'
  if (auto gone = run("DELETE FROM memory_vectors WHERE ?4 <> '' AND memory_id IN (SELECT id FROM memories" +
                      std::string(kWhich) + ")");
      !gone) {
    return gone;
  }
  return rows;
}

Result<std::vector<proto::RowId>> without_vector(const Playthrough& pt, const std::string& model) {
  auto s = Stmt::prepare(pt.db, "SELECT m.id FROM " + std::string(kNewest) +
                                    " m LEFT JOIN memory_vectors v ON v.memory_id = m.id WHERE m.state = 'held' "
                                    "AND v.model IS NOT ?1 ORDER BY m.journey = ?2 DESC, m.id DESC");
  if (!s) return Unexpected{s.error()};
  s->bind(1, std::string_view(model)).bind(2, std::int64_t{pt.journey});
  std::vector<proto::RowId> out;
  for (;;) {
    auto r = s->step();
    if (!r) return Unexpected{r.error()};
    if (!*r) return out;
    out.push_back(s->i64(0));
  }
}

Result<std::string> words_of(const Db& db, proto::RowId row) {
  auto s = Stmt::prepare(db,
                         "SELECT json_extract(body, '$.text') || coalesce(' (' || (SELECT group_concat(k.value, '; ') "
                         "FROM json_each(body, '$.subjects') k) || ')', '') FROM memories WHERE id = ?1");
  if (!s) return Unexpected{s.error()};
  s->bind(1, row);
  auto r = s->step();
  if (!r) return Unexpected{r.error()};
  return *r ? s->text(0) : std::string();
}

Result<void> put_vector(Playthrough& pt, proto::RowId row, const std::string& model, std::string_view vec) {
  auto s = Stmt::prepare(pt.db,
                         "INSERT INTO memory_vectors (memory_id, model, vec) SELECT id, ?2, ?3 FROM memories "
                         "WHERE id = ?1 ON CONFLICT (memory_id) DO UPDATE SET model = excluded.model, "
                         "vec = excluded.vec");
  if (!s) return Unexpected{s.error()};
  s->bind(1, row).bind(2, std::string_view(model)).bind_blob(3, vec);
  return s->run();
}

}  // namespace en::store
