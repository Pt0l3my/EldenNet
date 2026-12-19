// The bark pools' file (pools.hpp; NPC §9.5; MEM §8.1, §8.4, §8.5): opened at its first request with its own pragmas,
// application id and migrations, needing no playthrough; a batch kept for its key and deduped by norm; a card variant's
// live lines, at most 16 a key; retirement by card hash, kept 30 days; and a breaker of its own, so a fault in either
// file never turns the other off. Every card, line and fingerprint here is invented.
#include <doctest.h>

#include <chrono>
#include <thread>

#include "en/store/loop.hpp"
#include "support.hpp"

using namespace en::store;
using namespace en::store::test;
namespace proto = en::proto;
namespace db = en::proto::db;
namespace fs = std::filesystem;

namespace {

constexpr std::int64_t kWall = 1764201600;
constexpr std::int64_t kDayS = 24 * 60 * 60;

struct PoolRig {
  TempDir dir;
  std::int64_t now_wall = kWall;
  std::uint64_t now_mono = 0;
  bool with_pools = true;
  StoreCfg config() {
    StoreCfg c = store_config(dir.path() / "saves", [this] { return now_mono; });
    c.wall = [this] { return now_wall; };
    if (with_pools) c.pools = dir.path() / "pools.sqlite";
    return c;
  }
  std::optional<StoreCore> store;
  std::uint64_t seq = db::kPoolSeq;

  StoreCore& core() {
    if (!store) store.emplace(config());
    return *store;
  }
  proto::DbResult send(proto::DbRequest::Op op) {
    proto::DbRequest r;
    r.seq = ++seq;
    r.op = std::move(op);
    proto::DbResult out = core().handle(r);
    CHECK(out.seq == r.seq);
    return out;
  }
  void ok(const proto::DbResult& r) {
    if (const auto* f = std::get_if<db::Failed>(&r.result)) FAIL("failed: " << db::to_string(f->fault));
    if (const auto* o = std::get_if<db::PoolsOff>(&r.result)) FAIL("pools off: " << db::to_string(o->cause));
  }
  db::PoolRows query(std::string card, std::string hash, std::string variant) {
    auto r = send(db::PoolQuery{std::move(card), std::move(hash), std::move(variant)});
    const auto* rows = std::get_if<db::PoolRows>(&r.result);
    REQUIRE(rows != nullptr);
    return *rows;
  }
  // A second connection to the pools file, for the tests' own reads and harm.
  Db raw() {
    auto d = Db::open(dir.path() / "pools.sqlite", FileKind::Pools, false);
    REQUIRE(d.has_value());
    return std::move(*d);
  }
};

db::PoolPut put(std::string card, std::string hash, std::string variant, std::string trigger, std::string ctx,
                std::vector<std::string> texts) {
  db::PoolPut p{std::move(card), std::move(hash), std::move(variant), std::move(trigger), std::move(ctx), {}, "fp-01"};
  for (std::string& t : texts) {
    std::string norm;
    for (const char c : t) {
      if (c >= 'A' && c <= 'Z') {
        norm += static_cast<char>(c - 'A' + 'a');
      } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == ' ') {
        norm += c;
      }
    }
    p.lines.push_back(db::PoolLine{std::move(t), std::move(norm)});
  }
  return p;
}

std::vector<std::string> texts_of(const db::PoolRows& rows) {
  std::vector<std::string> out;
  for (const db::PoolLineRow& l : rows.lines) out.push_back(l.text);
  return out;
}

std::vector<std::string> numbered(int from, int to) {
  std::vector<std::string> out;
  for (int i = from; i <= to; ++i) out.push_back("Line number " + std::to_string(i) + ".");
  return out;
}

}  // namespace

TEST_CASE("pools: the file opens at its first request, with its own pragmas, id and migrations, and no playthrough") {
  PoolRig rig;
  CHECK_FALSE(rig.core().pools_open());
  CHECK_FALSE(fs::exists(rig.dir.path() / "pools.sqlite"));
  rig.ok(rig.send(put("ashen_guard", "1a2b3c4d", "warden", "engaged", "vs:tarnished", {"Hold them here!"})));
  CHECK(rig.core().pools_open());
  CHECK_FALSE(rig.core().open());  // no playthrough was ever opened
  const Db& d = rig.core().pools()->db;
  CHECK(value(d, "PRAGMA journal_mode") == "wal");
  CHECK(value(d, "PRAGMA cache_size") == "-2048");
  CHECK(value(d, "PRAGMA secure_delete") == "0");               // OFF
  CHECK(value(d, "PRAGMA application_id") == "1162760268");     // 0x454E504C
  CHECK(value(d, "PRAGMA user_version") == std::to_string(top_of(pools_migrations())));
  CHECK(value(d, "SELECT v FROM meta WHERE k = 'app'") == "eldennet.pools");
  CHECK(value(d, "SELECT v FROM meta WHERE k = 'created_by'") == "test-build");
  CHECK(value(d, "SELECT v FROM meta WHERE k = 'last_opened_by'") == "test-build");
  CHECK(value(d, "SELECT v FROM meta WHERE k = 'schema_min_reader'") == "1");
  // A playthrough file is not a pools file, and the reverse.
  auto pt = make_playthrough(rig.dir.path() / "pt.sqlite");
  REQUIRE(pt.db.is_open());
  pt.db.close();
  auto wrong = Db::open(rig.dir.path() / "pt.sqlite", FileKind::Pools, false);
  REQUIRE_FALSE(wrong.has_value());
  CHECK(wrong.error() == Fault::NotADb);
  auto wrong2 = Db::open(rig.dir.path() / "pools.sqlite", FileKind::Playthrough, false);
  REQUIRE_FALSE(wrong2.has_value());
  CHECK(wrong2.error() == Fault::NotADb);
}

TEST_CASE("pools: the shipped migrations are numbered, clean of transaction control, and make the design's tables") {
  const auto set = pools_migrations();
  REQUIRE(set.size() == pools_sql().size());
  for (std::size_t i = 0; i < set.size(); ++i) {
    CHECK(set[i].n == i + 1);
    CHECK_MESSAGE(migration_lint(set[i].sql).empty(), set[i].name);
  }
  TempDir dir;
  auto d = Db::open(dir.path() / "p.sqlite", FileKind::Pools, true);
  REQUIRE(d.has_value());
  REQUIRE(migrate(*d, set, {}, kPoolsApp));
  for (const char* t : {"meta", "pool_line", "pool_key"}) {
    CHECK_MESSAGE(value(*d, std::string("SELECT count(*) FROM sqlite_master WHERE type = 'table' AND name = '") + t +
                                "'") == "1",
                  t);
  }
  CHECK(value(*d, "SELECT count(*) FROM sqlite_master WHERE type = 'index' AND name = 'pool_line_key'") == "1");
  CHECK(value(*d, "SELECT v FROM meta WHERE k = 'app'") == "eldennet.pools");
}

TEST_CASE("pools: a batch is kept for its key, a norm the key holds is skipped, and the key is marked ok") {
  PoolRig rig;
  rig.ok(rig.send(put("ashen_guard", "1a2b3c4d", "warden", "engaged", "vs:tarnished",
                      {"Hold them here!", "Shields up, all of you.", "No one passes."})));
  // The same words in another case and with other marks are one norm; one new line.
  rig.ok(rig.send(put("ashen_guard", "1a2b3c4d", "warden", "engaged", "vs:tarnished",
                      {"no one passes", "Close the gap!"})));
  // The same line under another key is its own row.
  rig.ok(rig.send(put("ashen_guard", "1a2b3c4d", "warden", "engaged", "vs:other", {"No one passes."})));
  const Db& d = rig.core().pools()->db;
  CHECK(count(d, "pool_line") == 5);
  const std::string key = "ashen_guard@1a2b3c4d/warden/engaged/vs:tarnished";
  CHECK(value(d, "SELECT count(*) FROM pool_line WHERE key = '" + key + "'") == "4");
  CHECK(value(d, "SELECT status FROM pool_key WHERE key = '" + key + "'") == "ok");
  CHECK(value(d, "SELECT attempts FROM pool_key WHERE key = '" + key + "'") == "2");
  CHECK(value(d, "SELECT model_fp FROM pool_line WHERE key = '" + key + "' LIMIT 1") == "fp-01");
  CHECK(value(d, "SELECT created_at FROM pool_line LIMIT 1") == std::to_string(kWall * 1000));  // unix ms
  CHECK(value(d, "SELECT trigger || '|' || ctx FROM pool_line WHERE text = 'Close the gap!'") ==
        "engaged|vs:tarnished");
}

TEST_CASE("pools: a card variant's query answers its live lines, the newest 16 a key oldest first, and its keys") {
  PoolRig rig;
  rig.ok(rig.send(put("ashen_guard", "1a2b3c4d", "warden", "engaged", "vs:tarnished", numbered(1, 16))));
  rig.ok(rig.send(put("ashen_guard", "1a2b3c4d", "warden", "engaged", "vs:tarnished", numbered(17, 20))));
  rig.ok(rig.send(put("ashen_guard", "1a2b3c4d", "warden", "idle", "plains:-:-", {"Quiet out here."})));
  // Neighbours that must not answer: a variant whose name begins with this one's, another variant, another hash,
  // another card.
  rig.ok(rig.send(put("ashen_guard", "1a2b3c4d", "wardenry", "engaged", "vs:tarnished", {"Not this one."})));
  rig.ok(rig.send(put("ashen_guard", "1a2b3c4d", "archer", "engaged", "vs:tarnished", {"Nor this."})));
  rig.ok(rig.send(put("ashen_guard", "9f9f9f9f", "warden", "engaged", "vs:tarnished", {"Nor this one."})));
  rig.ok(rig.send(put("ashen_guardian", "1a2b3c4d", "warden", "engaged", "vs:tarnished", {"Nor here."})));
  rig.ok(rig.send(db::PoolKeyState{"ashen_guard@1a2b3c4d/warden/low_hp/vs:tarnished", "failed", 2,
                                   kWall * 1000 + 3600000, std::string("timeout"), std::nullopt}));
  const db::PoolRows rows = rig.query("ashen_guard", "1a2b3c4d", "warden");
  CHECK(rows.card == "ashen_guard");
  CHECK(rows.variant == "warden");
  // By key ("engaged" before "idle"): the newest 16 of the engaged key, oldest first, then the idle key's one.
  std::vector<std::string> want = numbered(5, 20);
  want.push_back("Quiet out here.");
  CHECK(texts_of(rows) == want);
  for (const db::PoolLineRow& l : rows.lines) CHECK(l.id > 0);
  REQUIRE(rows.keys.size() == 3);
  CHECK(rows.keys[0].key == "ashen_guard@1a2b3c4d/warden/engaged/vs:tarnished");
  CHECK(rows.keys[0].status == "ok");
  CHECK(rows.keys[1].key == "ashen_guard@1a2b3c4d/warden/idle/plains:-:-");
  CHECK(rows.keys[2].key == "ashen_guard@1a2b3c4d/warden/low_hp/vs:tarnished");
  CHECK(rows.keys[2].status == "failed");
  CHECK(rows.keys[2].attempts == 2);
  CHECK(rows.keys[2].next_try_at == kWall * 1000 + 3600000);
  CHECK(rows.keys[2].last_error == "timeout");
  // A variant with nothing: empty, not a fault.
  const db::PoolRows none = rig.query("ashen_guard", "1a2b3c4d", "sentry");
  CHECK(none.lines.empty());
  CHECK(none.keys.empty());
}

TEST_CASE("pools: a key's state is written over the last") {
  PoolRig rig;
  const std::string key = "ashen_guard@1a2b3c4d/warden/low_hp/vs:tarnished";
  rig.ok(rig.send(db::PoolKeyState{key, "pending", 1, std::nullopt, std::nullopt, std::nullopt}));
  rig.ok(rig.send(db::PoolKeyState{key, "failed", 2, kWall * 1000 + 3600000, std::string("refused"), std::nullopt}));
  const Db& d = rig.core().pools()->db;
  CHECK(count(d, "pool_key") == 1);
  CHECK(value(d, "SELECT status || '|' || attempts || '|' || next_try_at || '|' || last_error FROM pool_key") ==
        "failed|2|" + std::to_string(kWall * 1000 + 3600000) + "|refused");
  // A wait instead of a time: the store's time plus it, and a query says that time.
  rig.now_wall = kWall + 10;
  rig.ok(rig.send(db::PoolKeyState{key, "failed", 2, std::nullopt, std::string("refused"), 3600000}));
  CHECK(value(d, "SELECT next_try_at FROM pool_key") == std::to_string((kWall + 10) * 1000 + 3600000));
  CHECK(rig.query("ashen_guard", "1a2b3c4d", "warden").now_ms == (kWall + 10) * 1000);
  // A batch that lands afterwards marks it ok and clears the backoff.
  rig.ok(rig.send(put("ashen_guard", "1a2b3c4d", "warden", "low_hp", "vs:tarnished", {"Not yet!"})));
  CHECK(value(d, "SELECT status || '|' || attempts FROM pool_key") == "ok|3");
  CHECK(value(d, "SELECT count(*) FROM pool_key WHERE next_try_at IS NULL AND last_error IS NULL") == "1");
}

TEST_CASE("pools: a changed card hash retires the card's other lines and drops their keys; a month on, they go") {
  PoolRig rig;
  rig.ok(rig.send(put("ashen_guard", "1a2b3c4d", "warden", "engaged", "vs:tarnished", {"Hold them here!"})));
  rig.ok(rig.send(put("ashen_guard", "1a2b3c4d", "archer", "engaged", "vs:tarnished", {"Loose!"})));
  rig.ok(rig.send(put("ashen_guardian", "1a2b3c4d", "warden", "engaged", "vs:tarnished", {"Another card's."})));
  rig.ok(rig.send(put("ashen_guard", "5e6f7a8b", "warden", "engaged", "vs:tarnished", {"The new hash's."})));
  rig.now_wall = kWall + 60;
  rig.ok(rig.send(db::PoolRetire{"ashen_guard", "5e6f7a8b"}));
  const Db& d = rig.core().pools()->db;
  CHECK(count(d, "pool_line") == 4);  // kept for audit
  CHECK(value(d, "SELECT count(*) FROM pool_line WHERE retired <> 0") == "2");
  CHECK(value(d, "SELECT DISTINCT retired FROM pool_line WHERE retired <> 0") == std::to_string((kWall + 60) * 1000));
  CHECK(value(d, "SELECT count(*) FROM pool_line WHERE retired = 0 AND card = 'ashen_guardian'") == "1");
  CHECK(rig.query("ashen_guard", "1a2b3c4d", "warden").lines.empty());  // never served
  CHECK(texts_of(rig.query("ashen_guard", "5e6f7a8b", "warden")) == std::vector<std::string>{"The new hash's."});
  // The old hash's keys are dropped; the new hash's and the other card's stay.
  CHECK(count(d, "pool_key") == 2);
  CHECK(value(d, "SELECT count(*) FROM pool_key WHERE key LIKE 'ashen_guard@1a2b3c4d/%'") == "0");
  // Retiring again changes nothing.
  rig.ok(rig.send(db::PoolRetire{"ashen_guard", "5e6f7a8b"}));
  CHECK(value(d, "SELECT count(*) FROM pool_line WHERE retired <> 0") == "2");
  // 29 days on, the next session's open keeps them; 31 days on, it purges them.
  rig.store.reset();
  rig.now_wall = kWall + 60 + 29 * kDayS;
  rig.ok(rig.send(db::PoolQuery{"ashen_guard", "5e6f7a8b", "warden"}));
  CHECK(count(rig.core().pools()->db, "pool_line") == 4);
  rig.store.reset();
  rig.now_wall = kWall + 60 + 31 * kDayS;
  rig.ok(rig.send(db::PoolQuery{"ashen_guard", "5e6f7a8b", "warden"}));
  CHECK(count(rig.core().pools()->db, "pool_line") == 2);
  CHECK(value(rig.core().pools()->db, "SELECT count(*) FROM pool_line WHERE retired <> 0") == "0");
}

TEST_CASE("pools: requests the store refuses, and no pools file configured") {
  PoolRig rig;
  const auto invalid = [&](proto::DbRequest::Op op) {
    auto r = rig.send(std::move(op));
    const auto* f = std::get_if<db::Failed>(&r.result);
    REQUIRE(f != nullptr);
    CHECK(f->fault == Fault::Invalid);
  };
  invalid(put("", "1a2b3c4d", "warden", "engaged", "vs:tarnished", {"A line."}));
  invalid(put("ashen_guard", "1a2b3c4d", "war/den", "engaged", "vs:tarnished", {"A line."}));
  invalid(put("ashen@guard", "1a2b3c4d", "warden", "engaged", "vs:tarnished", {"A line."}));
  invalid(put("ashen_guard", "1a2b3c4d", "warden", "engaged", "", {"A line."}));
  invalid(put("ashen_guard", "1a2b3c4d", "warden", "engaged", "vs:tarnished", {""}));
  invalid(put("ashen_guard", "1a2b3c4d", "warden", "engaged", "vs:tarnished", numbered(1, 17)));  // more than 16
  invalid(db::PoolKeyState{"ashen_guard@1a2b3c4d/warden/engaged/vs:tarnished", "done", 1, std::nullopt, std::nullopt,
                           std::nullopt});
  invalid(db::PoolKeyState{"", "ok", 1, std::nullopt, std::nullopt, std::nullopt});
  invalid(db::PoolRetire{"ashen_guard", ""});
  invalid(db::PoolQuery{"ashen_guard", "1a2b3c4d", ""});
  // Refusals are no failed transactions: the pools stay on.
  CHECK_FALSE(rig.core().pools_off().has_value());
  CHECK(count(rig.core().pools()->db, "pool_line") == 0);

  PoolRig none;
  none.with_pools = false;
  auto r = none.send(db::PoolQuery{"ashen_guard", "1a2b3c4d", "warden"});
  const auto* f = std::get_if<db::Failed>(&r.result);
  REQUIRE(f != nullptr);
  CHECK(f->fault == Fault::NotOpen);
  CHECK_FALSE(none.core().pools_off().has_value());
}

TEST_CASE("pools: a corrupt pools file is set aside and a new one started, since its lines can be made again") {
  PoolRig rig;
  write_file(rig.dir.path() / "pools.sqlite", std::string(8192, 'q'));
  rig.ok(rig.send(put("ashen_guard", "1a2b3c4d", "warden", "engaged", "vs:tarnished", {"Hold them here!"})));
  CHECK(count(rig.core().pools()->db, "pool_line") == 1);
  int aside = 0;
  for (const auto& e : fs::directory_iterator(rig.dir.path())) {
    if (e.path().filename().string().rfind("pools.sqlite.corrupt-", 0) == 0) ++aside;
  }
  CHECK(aside == 1);
}

TEST_CASE("pools: a fault in the pools file trips its own breaker, never the playthrough's, and the reverse") {
  SUBCASE("the pools trip; memory stays on") {
    PoolRig rig;
    proto::DbRequest open;
    open.seq = 1;
    open.op = db::Open{invented_key(), 60000, 1};
    const proto::DbResult opened = rig.core().handle(open);
    const auto* o = std::get_if<db::Opened>(&opened.result);
    REQUIRE(o != nullptr);
    rig.ok(rig.send(put("ashen_guard", "1a2b3c4d", "warden", "engaged", "vs:tarnished", {"Hold them here!"})));
    {
      Db harm = rig.raw();
      REQUIRE(exec(harm, "DROP TABLE pool_line"));
    }
    for (int i = 0; i < 2; ++i) {
      auto r = rig.send(put("ashen_guard", "1a2b3c4d", "warden", "engaged", "vs:tarnished", {"Again!"}));
      CHECK(std::holds_alternative<db::Failed>(r.result));
    }
    auto third = rig.send(put("ashen_guard", "1a2b3c4d", "warden", "engaged", "vs:tarnished", {"Again!"}));
    const auto* off = std::get_if<db::PoolsOff>(&third.result);
    REQUIRE(off != nullptr);
    CHECK(rig.core().pools_off() == off->cause);
    CHECK_FALSE(rig.core().pools_open());
    // Every later pools request answers the same, and never Tripped.
    auto later = rig.send(db::PoolQuery{"ashen_guard", "1a2b3c4d", "warden"});
    CHECK(std::holds_alternative<db::PoolsOff>(later.result));
    // The playthrough is untouched: open, and its writes go on.
    CHECK(rig.core().open());
    proto::DbRequest append;
    append.seq = 2;
    db::Append a;
    a.event = event(o->next_event_id, "RegionEntered", 61000);
    append.op = a;
    CHECK(std::holds_alternative<db::Done>(rig.core().handle(append).result));
    CHECK_FALSE(rig.core().tripped_for(invented_key()).has_value());
  }
  SUBCASE("the playthrough trips; the pools stay on") {
    PoolRig rig;
    proto::DbRequest open;
    open.seq = 1;
    open.op = db::Open{invented_key(), 60000, 1};
    const proto::DbResult opened = rig.core().handle(open);
    const auto* o = std::get_if<db::Opened>(&opened.result);
    REQUIRE(o != nullptr);
    rig.ok(rig.send(put("ashen_guard", "1a2b3c4d", "warden", "engaged", "vs:tarnished", {"Hold them here!"})));
    {
      const Playthrough* pt = rig.core().playthrough();
      REQUIRE(pt != nullptr);
      auto harm = Db::open(pt->folder.live(pt->key.slot, pt->key.fp8), FileKind::Playthrough, false);
      REQUIRE(harm.has_value());
      REQUIRE(exec(*harm, "DROP TABLE events"));
    }
    bool tripped = false;
    for (int i = 0; i < 3 && !tripped; ++i) {
      proto::DbRequest append;
      append.seq = 2 + static_cast<std::uint64_t>(i);
      db::Append a;
      a.event = event(o->next_event_id + i, "RegionEntered", 61000 + i);
      append.op = a;
      tripped = std::holds_alternative<db::Tripped>(rig.core().handle(append).result);
    }
    REQUIRE(tripped);
    CHECK_FALSE(rig.core().open());
    rig.ok(rig.send(put("ashen_guard", "1a2b3c4d", "warden", "engaged", "vs:tarnished", {"Still here."})));
    CHECK(texts_of(rig.query("ashen_guard", "1a2b3c4d", "warden")).size() == 2);
    CHECK_FALSE(rig.core().pools_off().has_value());
  }
}

TEST_CASE("pools: on T9, a pools write alone is followed by a passive checkpoint") {
  TempDir dir;
  StoreCfg cfg = store_config(dir.path() / "saves");
  cfg.pools = dir.path() / "pools.sqlite";
  auto h = Store::spawn(std::move(cfg), {});
  proto::DbRequest r;
  r.seq = db::kPoolSeq + 1;
  r.op = put("ashen_guard", "1a2b3c4d", "warden", "engaged", "vs:tarnished", {"Hold them here!"});
  REQUIRE(h->send(std::move(r)).has_value());
  proto::DbResult res;
  const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(10);
  bool got = false;
  while (!got && std::chrono::steady_clock::now() < until) {
    got = h->poll(res);
    if (!got) std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  REQUIRE(got);
  CHECK(res.seq == db::kPoolSeq + 1);
  CHECK(std::holds_alternative<db::Done>(res.result));
  while (h->checkpoints() == 0 && std::chrono::steady_clock::now() < until) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  CHECK(h->checkpoints() == 1);
}
