// The bark pools' file (pools.hpp; NPC §9.5).
#include "en/store/pools.hpp"

#include <algorithm>
#include <system_error>

namespace en::store {

namespace db = proto::db;
namespace fs = std::filesystem;

namespace {

bool part_ok(std::string_view s) { return !s.empty() && s.find('/') == std::string_view::npos; }

bool status_ok(std::string_view s) { return s == "ok" || s == "failed" || s == "pending"; }

// A card variant's keys are those from `{card}@{card_hash}/{variant}/` up to the same text ending in '0', the byte
// after '/': one range of the key index, compared bytewise.
std::pair<std::string, std::string> variant_range(const db::PoolQuery& q) {
  std::string lo = q.card + "@" + q.card_hash + "/" + q.variant + "/";
  std::string hi = lo;
  hi.back() = '0';
  return {std::move(lo), std::move(hi)};
}

}  // namespace

std::string pool_key_text(const db::PoolPut& p) {
  return p.card + "@" + p.card_hash + "/" + p.variant + "/" + p.trigger + "/" + p.ctx;
}

Result<void> put_pool_lines(Pools& pools, const db::PoolPut& p) {
  if (!part_ok(p.card) || !part_ok(p.card_hash) || !part_ok(p.variant) || !part_ok(p.trigger) || !part_ok(p.ctx) ||
      p.card.find('@') != std::string::npos || p.lines.size() > db::kPoolKeyLines) {
    return Unexpected{Fault::Invalid};
  }
  for (const db::PoolLine& l : p.lines) {
    if (l.text.empty() || l.norm.empty()) return Unexpected{Fault::Invalid};
  }
  const std::string key = pool_key_text(p);
  auto ins = Stmt::prepare(pools.db,
                           "INSERT OR IGNORE INTO pool_line (key, card, card_hash, variant, trigger, ctx, text, norm, "
                           "model_fp, created_at) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10)");
  if (!ins) return Unexpected{ins.error()};
  for (const db::PoolLine& l : p.lines) {
    ins->bind(1, std::string_view(key))
        .bind(2, std::string_view(p.card))
        .bind(3, std::string_view(p.card_hash))
        .bind(4, std::string_view(p.variant))
        .bind(5, std::string_view(p.trigger))
        .bind(6, std::string_view(p.ctx))
        .bind(7, std::string_view(l.text))
        .bind(8, std::string_view(l.norm))
        .bind(9, std::string_view(p.model_fp))
        .bind(10, pools.now_ms);
    if (auto r = ins->run(); !r) return r;
    ins->reset();
  }
  auto k = Stmt::prepare(pools.db,
                         "INSERT INTO pool_key (key, status, attempts, next_try_at, last_error) VALUES (?1, 'ok', 1, "
                         "NULL, NULL) ON CONFLICT (key) DO UPDATE SET status = 'ok', attempts = attempts + 1, "
                         "next_try_at = NULL, last_error = NULL");
  if (!k) return Unexpected{k.error()};
  k->bind(1, std::string_view(key));
  return k->run();
}

Result<void> put_pool_key(Pools& pools, const db::PoolKeyState& s) {
  if (s.key.empty() || !status_ok(s.status)) return Unexpected{Fault::Invalid};
  auto k = Stmt::prepare(pools.db,
                         "INSERT INTO pool_key (key, status, attempts, next_try_at, last_error) "
                         "VALUES (?1, ?2, ?3, ?4, ?5) ON CONFLICT (key) DO UPDATE SET status = excluded.status, "
                         "attempts = excluded.attempts, next_try_at = excluded.next_try_at, "
                         "last_error = excluded.last_error");
  if (!k) return Unexpected{k.error()};
  k->bind(1, std::string_view(s.key))
      .bind(2, std::string_view(s.status))
      .bind(3, static_cast<std::int64_t>(s.attempts))
      .bind(4, s.retry_after_ms ? std::optional<std::int64_t>(pools.now_ms + std::max<std::int64_t>(*s.retry_after_ms, 0))
                                : s.next_try_at)
      .bind(5, s.last_error);
  return k->run();
}

Result<std::uint64_t> retire_pool_lines(Pools& pools, const db::PoolRetire& r) {
  if (!part_ok(r.card) || !part_ok(r.card_hash) || r.card.find('@') != std::string::npos) {
    return Unexpected{Fault::Invalid};
  }
  std::uint64_t changed = 0;
  auto up = Stmt::prepare(pools.db,
                          "UPDATE pool_line SET retired = ?3 WHERE card = ?1 AND card_hash <> ?2 AND retired = 0");
  if (!up) return Unexpected{up.error()};
  up->bind(1, std::string_view(r.card))
      .bind(2, std::string_view(r.card_hash))
      .bind(3, std::max<std::int64_t>(pools.now_ms, 1));  // 0 would read as live
  if (auto x = up->run(); !x) return Unexpected{x.error()};
  changed += static_cast<std::uint64_t>(pools.db.changes());
  const std::string any = r.card + "@";
  const std::string kept = any + r.card_hash + "/";
  auto del = Stmt::prepare(pools.db,
                           "DELETE FROM pool_key WHERE substr(key, 1, length(?1)) = ?1 AND "
                           "substr(key, 1, length(?2)) <> ?2");
  if (!del) return Unexpected{del.error()};
  del->bind(1, std::string_view(any)).bind(2, std::string_view(kept));
  if (auto x = del->run(); !x) return Unexpected{x.error()};
  changed += static_cast<std::uint64_t>(pools.db.changes());
  return changed;
}

Result<std::uint64_t> purge_pool_lines(Pools& pools) {
  auto del = Stmt::prepare(pools.db, "DELETE FROM pool_line WHERE retired <> 0 AND retired < ?1");
  if (!del) return Unexpected{del.error()};
  del->bind(1, pools.now_ms - kPoolRetiredKeepMs);
  if (auto x = del->run(); !x) return Unexpected{x.error()};
  return static_cast<std::uint64_t>(pools.db.changes());
}

Result<db::PoolRows> pool_rows(const Pools& pools, const db::PoolQuery& q) {
  if (!part_ok(q.card) || !part_ok(q.card_hash) || !part_ok(q.variant) || q.card.find('@') != std::string::npos) {
    return Unexpected{Fault::Invalid};
  }
  db::PoolRows out;
  out.now_ms = pools.now_ms;
  out.card = q.card;
  out.card_hash = q.card_hash;
  out.variant = q.variant;
  const auto [lo, hi] = variant_range(q);
  auto lines = Stmt::prepare(pools.db,
                             "SELECT id, key, text FROM pool_line WHERE key >= ?1 AND key < ?2 AND retired = 0 "
                             "ORDER BY key, id DESC");
  if (!lines) return Unexpected{lines.error()};
  lines->bind(1, std::string_view(lo)).bind(2, std::string_view(hi));
  std::size_t run_start = 0;  // the first row of the current key's run in `out.lines`
  for (;;) {
    auto has = lines->step();
    if (!has) return Unexpected{has.error()};
    if (!*has) break;
    db::PoolLineRow row{lines->i64(0), lines->text(1), lines->text(2)};
    if (out.lines.empty() || out.lines.back().key != row.key) {
      std::reverse(out.lines.begin() + static_cast<std::ptrdiff_t>(run_start), out.lines.end());
      run_start = out.lines.size();
    }
    if (out.lines.size() - run_start < db::kPoolKeyLines) out.lines.push_back(std::move(row));
  }
  std::reverse(out.lines.begin() + static_cast<std::ptrdiff_t>(run_start), out.lines.end());
  auto keys = Stmt::prepare(pools.db,
                            "SELECT key, status, attempts, next_try_at, last_error FROM pool_key WHERE key >= ?1 AND "
                            "key < ?2 ORDER BY key");
  if (!keys) return Unexpected{keys.error()};
  keys->bind(1, std::string_view(lo)).bind(2, std::string_view(hi));
  for (;;) {
    auto has = keys->step();
    if (!has) return Unexpected{has.error()};
    if (!*has) break;
    db::PoolKeyState k;
    k.key = keys->text(0);
    k.status = keys->text(1);
    k.attempts = static_cast<std::uint32_t>(std::max<std::int64_t>(keys->i64(2), 0));
    k.next_try_at = keys->opt_i64(3);
    k.last_error = keys->opt_text(4);
    out.keys.push_back(std::move(k));
  }
  return out;
}

fs::path pools_pre_migration(const fs::path& live, std::uint32_t from, std::uint32_t to) {
  fs::path p = live;  // pools.sqlite → pools.pre-<from>-<to>.sqlite, as MEM §10's runner names it
  p.replace_extension(fs::path("pre-" + number_text(from) + "-" + number_text(to) + ".sqlite"));
  std::error_code ec;
  fs::remove(p, ec);
  return p;
}

}  // namespace en::store
