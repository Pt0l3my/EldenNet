// The store's core through its requests (store.hpp; MEM §3.8, §8.3, §9; O144): opening a file and its start backup,
// the timeline's check (Clean, a silent trim, the choice and its three answers), what the choice's summary holds, crash
// recovery, a trim's every table, forgetting, NG+, a newer file and a corrupt one. Invented rows and keys throughout.
#include <doctest.h>

#include <map>
#include <string>
#include <vector>

#include "en/store/store.hpp"
#include "support.hpp"

using namespace en::store;
using namespace en::store::test;
namespace proto = en::proto;
namespace db = en::proto::db;
using proto::How;
namespace fs = std::filesystem;

namespace {

constexpr proto::Pt kMin = 60000;
constexpr proto::Pt kHour = 60 * kMin;

proto::PlaythroughKey the_key() {
  proto::PlaythroughKey k;
  k.steamid64 = 76561190000000001ull;
  k.slot = 3;
  k.fp8 = "0a1b2c3d";
  k.name_hash = "hash-of-an-invented-name";
  k.archetype = 5;
  k.gift = 2;
  return k;
}

struct Rig {
  TempDir dir;
  std::int64_t now_wall = 1764201600;
  StoreCfg config() {
    StoreCfg c;
    c.saves = dir.path() / "saves";
    c.build = "test-build";
    c.wall = [this] { return now_wall; };
    c.mono_ms = [] { return 0ull; };
    c.free_bytes = [](const fs::path&) -> std::optional<std::uint64_t> { return 10ull << 30; };
    return c;
  }
  StoreCore store{config()};
  std::uint64_t seq = 0;
  proto::EventId next = 0;
  proto::RowId next_conv = 0;

  proto::DbResult send(proto::DbRequest::Op op) {
    proto::DbRequest r;
    r.seq = ++seq;
    r.op = std::move(op);
    proto::DbResult out = store.handle(r);
    CHECK(out.seq == r.seq);
    return out;
  }
  db::Opened open_at(proto::Pt pt, std::uint16_t journey = 1) {
    auto r = send(db::Open{the_key(), pt, journey});
    const auto* o = std::get_if<db::Opened>(&r.result);
    REQUIRE(o != nullptr);
    next = o->next_event_id;
    next_conv = o->next_conv_id;
    return *o;
  }
  void ok(proto::DbResult r) {
    if (const auto* f = std::get_if<db::Failed>(&r.result)) FAIL("failed: " << db::to_string(f->fault));
  }
  // An event of the journey at `t`, with an audience.
  proto::EventId put(std::string kind, proto::Pt t, std::vector<proto::AudienceRow> aud = {},
                     std::uint16_t journey = 1) {
    db::Append a;
    a.event = event(next, std::move(kind), t, std::move(aud), journey);
    const proto::EventId id = next++;
    ok(send(a));
    return id;
  }
  proto::RowId conversation(std::string persona, proto::Pt t) {
    proto::ConversationRow c;
    c.id = next_conv++;
    c.persona = std::move(persona);
    c.stage = "s";
    c.started_pt = t;
    c.persona_hash = "ph";
    c.kb_hash = "kh";
    ok(send(db::ConvOpen{c}));
    return c.id;
  }
  void end(proto::RowId conv, proto::Pt t) {
    proto::ConversationRow c;
    c.id = conv;
    c.ended_pt = t;
    c.end_reason = "closed";
    ok(send(db::ConvClose{c}));
  }
  proto::EventId line(proto::RowId conv, std::string kind, proto::Pt t, std::string text, std::string persona) {
    db::Append a;
    a.event = event(next, kind, t, {{persona, How::Direct}});
    a.event.conv_id = conv;
    a.event.text = std::move(text);
    a.event.subject = kind == "PlayerSaid" ? "player" : "persona:" + persona;
    a.event.object = kind == "PlayerSaid" ? "persona:" + persona : "player";
    const proto::EventId id = next++;
    ok(send(a));
    return id;
  }
  std::int64_t count(const std::string& table) const { return test::count(store.playthrough()->db, table); }
  std::string value(const std::string& sql) const { return test::value(store.playthrough()->db, sql); }
};

const db::Opened& opened_of(const proto::DbResult& r) {
  if (const auto* o = std::get_if<db::Opened>(&r.result)) return *o;
  return std::get<db::Resolved>(r.result).opened;
}

}  // namespace

TEST_CASE("store: a new file is made and opens clean; reopened, its start backup is taken") {
  Rig rig;
  const db::Opened first = rig.open_at(10 * kMin);
  CHECK(first.created);
  CHECK(first.rollback.kind == db::Rollback::Kind::Clean);
  CHECK(first.journey == 1);
  CHECK(first.next_event_id == 1);
  CHECK(first.next_conv_id == 1);
  CHECK_FALSE(first.low_disk);
  CHECK(rig.value("SELECT v FROM meta WHERE k = 'created_by'") == "test-build");
  CHECK(rig.value("SELECT v FROM meta WHERE k = 'name_hash'") == "hash-of-an-invented-name");
  CHECK(rig.value("SELECT count(*) FROM meta WHERE k LIKE '%steam%' OR v = '" +
                  std::to_string(the_key().steamid64) + "'") == "0");  // the account is the folder's name alone
  CHECK(rig.value("SELECT reason || ':' || start_pt FROM epochs") == "open:600000");
  rig.put("PlaceEntered", 11 * kMin);
  rig.ok(rig.send(db::Close{}));
  const db::Opened again = rig.open_at(12 * kMin);
  CHECK_FALSE(again.created);
  CHECK(again.rollback.kind == db::Rollback::Kind::Clean);
  CHECK(again.next_event_id == 2);
  const SaveFolder f = save_folder(rig.dir.path() / "saves", the_key().steamid64);
  CHECK(fs::exists(f.backups() / "pt-s3-0a1b2c3d.1.sqlite"));
  // Nothing open: every write and query is refused.
  rig.ok(rig.send(db::Close{}));
  const auto refused = rig.send(db::Bundle{1, "kale"});
  REQUIRE(std::holds_alternative<db::Failed>(refused.result));
  CHECK(std::get<db::Failed>(refused.result).fault == Fault::NotOpen);
}

TEST_CASE("store: the account's pick is kept in meta, by its reason's word alone (MEM 8.2)") {
  Rig rig;
  const auto pick = [&] { return rig.value("SELECT v FROM meta WHERE k = 'account_pick'"); };
  rig.ok(rig.send(db::Open{the_key(), kHour, 1, "newest"}));
  CHECK(pick() == "newest");
  rig.value("INSERT INTO meta VALUES ('steamid64', '76561190000000001')");  // as slices 1 to 4 wrote it
  rig.ok(rig.send(db::Close{}));
  rig.ok(rig.send(db::Open{the_key(), kHour, 1, "changed"}));  // each open records the session's
  CHECK(pick() == "changed");
  CHECK(rig.value("SELECT count(*) FROM meta WHERE k = 'steamid64'") == "0");  // a later open deletes it
  rig.ok(rig.send(db::Close{}));
  rig.ok(rig.send(db::Open{the_key(), kHour, 1}));  // none given: the last stays
  CHECK(pick() == "changed");
  CHECK(rig.value("SELECT count(*) FROM meta WHERE k LIKE 'account%'") == "1");
}

TEST_CASE("store: a gap of at most 5 min is trimmed silently at the save's play time; ids are never reused") {
  Rig rig;
  rig.open_at(kHour);
  rig.put("PlaceEntered", kHour + kMin);
  const proto::EventId late = rig.put("PersonaSeen", kHour + 4 * kMin, {{"kale", How::Direct}});
  rig.ok(rig.send(db::Close{}));
  const db::Opened o = rig.open_at(kHour + 2 * kMin);  // the file is 2 min ahead: a crash after the last autosave
  CHECK(o.rollback.kind == db::Rollback::Kind::Trimmed);
  CHECK(o.rollback.cut == kHour + 2 * kMin);
  CHECK(o.rollback.rows >= 1);
  CHECK(o.facts_stale);
  CHECK(rig.count("events") == 1);
  CHECK(o.next_event_id == late + 1);  // the counter stays: the trimmed id is never handed out again
}

TEST_CASE("store (O144): an hour's gap holding only unwitnessed events is trimmed silently") {
  Rig rig;
  rig.open_at(kHour);
  for (int i = 1; i <= 5; ++i) rig.put("PlaceEntered", kHour + i * 10 * kMin);  // no audience: no one remembers it
  rig.ok(rig.send(db::Close{}));
  const db::Opened o = rig.open_at(kHour);
  CHECK(o.rollback.kind == db::Rollback::Kind::Trimmed);
  CHECK(o.rollback.delta_ms == 50 * kMin);
  CHECK_FALSE(o.rollback.summary.matters());
  CHECK(rig.count("events") == 0);
}

TEST_CASE("store (O144): an hour's gap holding one witnessed event asks, with the summary for the panel") {
  Rig rig;
  rig.open_at(kHour);
  rig.put("PlaceEntered", kHour + 5 * kMin);
  db::Append hit;
  hit.event = event(rig.next++, "PersonaAttacked", kHour + 30 * kMin, {{"lantern_keeper", How::Witnessed}});
  hit.event.subject = "persona:kale";
  hit.event.place_id = 62001;
  rig.ok(rig.send(hit));
  rig.ok(rig.send(db::Close{}));
  const db::Opened o = rig.open_at(kHour);
  REQUIRE(o.rollback.kind == db::Rollback::Kind::Choice);
  const db::RollbackSummary& s = o.rollback.summary;
  CHECK(s.matters());
  CHECK(s.witnessed == 1);
  CHECK(s.turns + s.addressed + s.memories + s.stages + s.journeys == 0);
  CHECK(s.save_pt == kHour);
  CHECK(s.file_pt == kHour + 30 * kMin);
  CHECK(s.save_journey == 1);
  CHECK(s.file_journey == 1);
  REQUIRE(s.last.size() == 1);
  CHECK(s.last[0] == db::RollbackItem{db::RollbackItem::Kind::Witnessed, "kale", 62001, kHour + 30 * kMin});
  // While it waits, nothing is written or read but the answer.
  const auto w = rig.send(db::Append{event(rig.next, "PlaceEntered", kHour + kMin), {}});
  REQUIRE(std::holds_alternative<db::Failed>(w.result));
  CHECK(std::get<db::Failed>(w.result).fault == Fault::NotOpen);
  CHECK(rig.store.awaiting_choice());
  // Forget: the trim, then recovery.
  const auto r = rig.send(db::Resolve{db::Choice::Forget});
  const db::Opened& done = opened_of(r);
  CHECK(done.rollback.kind == db::Rollback::Kind::Trimmed);
  CHECK(rig.count("events") == 0);
  CHECK_FALSE(rig.store.awaiting_choice());
}

TEST_CASE("store: the summary counts each kind that matters, and names the stages a rollback undoes") {
  Rig rig;
  rig.open_at(kHour);
  const proto::RowId c = rig.conversation("kale", kHour + kMin);
  rig.line(c, "PlayerSaid", kHour + kMin + 1000, "Evening.", "kale");
  rig.line(c, "NpcSaid", kHour + kMin + 2000, "Evening.", "kale");
  db::Append unasked;  // a line addressed to the Tarnished outside a conversation
  unasked.event = event(rig.next++, "NpcSaid", kHour + 20 * kMin, {{"kale", How::Direct}});
  unasked.event.subject = "persona:kale";
  unasked.event.object = "player";
  unasked.event.text = "Over here.";
  rig.ok(rig.send(unasked));
  db::Append stage;
  stage.event = event(rig.next++, "StageChanged", kHour + 25 * kMin, {{"kale", How::Direct}});
  stage.event.subject = "persona:kale";
  stage.event.payload = "{\"from\":\"at_the_church\",\"to\":\"howl_told\"}";
  rig.ok(rig.send(stage));
  db::CommitJournal j;
  j.version.persona = "kale";
  j.version.version = 1;
  j.version.as_of_pt = kHour + 26 * kMin;
  j.version.upto_event_id = rig.next - 1;
  j.version.keepsakes = "[{\"id\":\"k1\",\"basis\":\"said\"},{\"id\":\"k2\",\"basis\":\"seen\"}]";
  j.version.model_fp = j.version.prompt_hash = j.version.persona_hash = "x";
  rig.ok(rig.send(j));
  rig.ok(rig.send(db::Close{}));
  const db::Opened o = rig.open_at(kHour);
  REQUIRE(o.rollback.kind == db::Rollback::Kind::Choice);
  const db::RollbackSummary& s = o.rollback.summary;
  CHECK(s.turns == 2);
  CHECK(s.addressed == 1);
  CHECK(s.stages == 1);
  CHECK(s.memories == 1);
  CHECK(s.claims == 1);
  CHECK(s.witnessed == 0);
  REQUIRE(s.stages_undone.size() == 1);
  CHECK(s.stages_undone[0] == db::StageUndone{"kale", "at_the_church", "howl_told", kHour + 25 * kMin});
  REQUIRE(s.last.size() == 5);
  CHECK(s.last[0].kind == db::RollbackItem::Kind::Memory);  // newest first
  CHECK(s.last[1].kind == db::RollbackItem::Kind::Stage);
  CHECK(s.last[2].kind == db::RollbackItem::Kind::Addressed);
  for (const auto& item : s.last) CHECK(item.who == "kale");
}

TEST_CASE("store: Keep keeps every row in a new epoch, and a later crash trim touches only that epoch") {
  Rig rig;
  rig.open_at(kHour);
  const proto::EventId seen = rig.put("PersonaSeen", kHour + 30 * kMin, {{"kale", How::Direct}});
  // The old timeline's journal version and its lived version, written from it, both timed after any later cut.
  db::CommitJournal j;
  j.version.persona = "kale";
  j.version.version = 1;
  j.version.as_of_pt = kHour + 30 * kMin;
  j.version.upto_event_id = seen;
  j.version.model_fp = j.version.prompt_hash = j.version.persona_hash = "x";
  rig.ok(rig.send(j));
  db::CommitLived l;
  l.version.persona = "kale";
  l.version.version = 1;
  l.version.journal_version = 1;
  l.version.as_of_pt = kHour + 30 * kMin;
  l.version.model_fp = l.version.prompt_hash = l.version.persona_hash = "x";
  rig.ok(rig.send(l));
  rig.ok(rig.send(db::Close{}));
  REQUIRE(rig.open_at(kHour).rollback.kind == db::Rollback::Kind::Choice);
  const db::Opened kept = opened_of(rig.send(db::Resolve{db::Choice::Keep}));
  CHECK(kept.rollback.kind == db::Rollback::Kind::Clean);
  CHECK(rig.count("events") == 1);
  CHECK(rig.value("SELECT group_concat(reason) FROM epochs") == "open,keep");
  // In the kept epoch: one event 2 min on, and the save loaded 1 min on: a silent trim of the new epoch alone.
  rig.next = kept.next_event_id;
  rig.put("PersonaSeen", kHour + 2 * kMin, {{"kale", How::Direct}});
  rig.ok(rig.send(db::Close{}));
  const db::Opened later = rig.open_at(kHour + kMin);
  CHECK(later.rollback.kind == db::Rollback::Kind::Trimmed);
  CHECK(rig.count("events") == 1);  // the kept "future" row of the old epoch stays
  CHECK(rig.value("SELECT t_play_ms FROM events") == number_text(kHour + 30 * kMin));
  // And the memory job's work from it: its journal and lived versions, and the watermark they set.
  CHECK(rig.count("npc_journal") == 1);
  CHECK(rig.count("npc_lived") == 1);
  CHECK(rig.value("SELECT watermark FROM memory_progress WHERE persona = 'kale'") == number_text(seen));
}

TEST_CASE("store: after Keep, a later crash trim keeps the old timeline's claim proofs, as long as their version") {
  Rig rig;
  rig.open_at(kHour);
  const proto::EventId seen = rig.put("PersonaSeen", kHour + 30 * kMin, {{"kale", How::Direct}});
  const proto::EventId seen2 = rig.put("PersonaSeen", kHour + 40 * kMin, {{"kale", How::Direct}});
  // The old timeline's journal version, which promotes a claim at its commit, a minute after its evidence (MEM §3.6
  // step 7): both timed after any later cut in the new epoch.
  const auto version = [](std::uint32_t n, proto::Pt as_of, proto::EventId from, proto::EventId upto,
                          std::vector<proto::FactRow> proofs) {
    db::CommitJournal c;
    c.version.persona = "kale";
    c.version.version = n;
    c.version.as_of_pt = as_of;
    c.version.from_event_id = from;
    c.version.upto_event_id = upto;
    c.version.model_fp = c.version.prompt_hash = c.version.persona_hash = "x";
    c.facts = std::move(proofs);
    return c;
  };
  const auto proof = [](std::string key, proto::Pt at) {
    return proto::FactRow{std::move(key), "1", std::nullopt, at};
  };
  rig.ok(rig.send(version(1, kHour + 30 * kMin, 0, seen, {proof("verified:slew:godrick", kHour + 31 * kMin)})));
  rig.ok(rig.send(db::Close{}));
  REQUIRE(rig.open_at(kHour).rollback.kind == db::Rollback::Kind::Choice);
  const db::Opened kept = opened_of(rig.send(db::Resolve{db::Choice::Keep}));
  REQUIRE(kept.rollback.kind == db::Rollback::Kind::Clean);
  // In the kept epoch: the old timeline's job left over, written from its evidence (v2), which promotes a claim with
  // the new epoch's flags; then an event 2 min on and a version written from it (v3), which holds the first claim
  // proved still and promotes another.
  rig.next = kept.next_event_id;
  rig.ok(rig.send(version(2, kHour + 40 * kMin, seen, seen2, {proof("verified:great_runes>=1", kHour + 2 * kMin)})));
  const proto::EventId again = rig.put("PersonaSeen", kHour + 2 * kMin, {{"kale", How::Direct}});
  rig.ok(rig.send(version(3, kHour + 2 * kMin, seen2, again,
                          {proof("verified:great_runes>=2", kHour + 3 * kMin),
                           proof("verified:slew:godrick", kHour + 3 * kMin)})));
  const std::string proofs = "SELECT group_concat(key || '@' || updated_pt, ' ') FROM (SELECT key, updated_pt FROM "
                             "npc_facts WHERE persona = 'kale' AND key GLOB 'verified:*' ORDER BY key)";
  // The first promotion stands: v3 does not take over v1's proof.
  CHECK(rig.value(proofs) == "verified:great_runes>=1@" + number_text(kHour + 2 * kMin) + " verified:great_runes>=2@" +
                                 number_text(kHour + 3 * kMin) + " verified:slew:godrick@" +
                                 number_text(kHour + 31 * kMin));
  rig.ok(rig.send(db::Close{}));
  // The save loaded 1 min on: a silent trim of the new epoch alone. v3 goes, and the proof it promoted with it; v1 and
  // v2 stay, their evidence the old timeline's. v1's proof stays, though timed after the cut; v2's was written in the
  // new epoch after the cut, and goes.
  const db::Opened later = rig.open_at(kHour + kMin);
  CHECK(later.rollback.kind == db::Rollback::Kind::Trimmed);
  CHECK(rig.value("SELECT group_concat(version) FROM (SELECT version FROM npc_journal WHERE persona = 'kale' ORDER BY "
                  "version)") == "1,2");
  CHECK(rig.value(proofs) == "verified:slew:godrick@" + number_text(kHour + 31 * kMin));
  // A refold of the facts the events give leaves it too.
  rig.ok(rig.send(db::PutFacts{1, {}}));
  CHECK(rig.value(proofs) == "verified:slew:godrick@" + number_text(kHour + 31 * kMin));
  // And when a trim takes v1 (a save from before the old timeline began, Forget), the proof goes with it.
  rig.ok(rig.send(db::Close{}));
  REQUIRE(rig.open_at(kHour - 10 * kMin).rollback.kind == db::Rollback::Kind::Choice);
  rig.ok(rig.send(db::Resolve{db::Choice::Forget}));
  CHECK(rig.count("npc_journal") == 0);
  CHECK(rig.value("SELECT count(*) FROM npc_facts WHERE key GLOB 'verified:*'") == "0");
}

TEST_CASE("store: This is a new character archives the old file, never deleting it, and starts a new one") {
  Rig rig;
  rig.open_at(kHour);
  rig.put("PersonaSeen", kHour + 30 * kMin, {{"kale", How::Direct}});
  rig.ok(rig.send(db::Close{}));
  REQUIRE(rig.open_at(10 * kMin).rollback.kind == db::Rollback::Kind::Choice);
  const db::Opened fresh = opened_of(rig.send(db::Resolve{db::Choice::NewCharacter}));
  CHECK(fresh.created);
  CHECK(rig.count("events") == 0);
  const SaveFolder f = save_folder(rig.dir.path() / "saves", the_key().steamid64);
  std::size_t archived = 0;
  for (const auto& e : fs::directory_iterator(f.archive())) archived += e.path().extension() == ".sqlite" ? 1 : 0;
  CHECK(archived == 1);
}

TEST_CASE("store: a crash leaves a conversation open: at the next open it ends as crashed, for its persona") {
  Rig rig;
  rig.open_at(kHour);
  const proto::RowId c = rig.conversation("kale", kHour + kMin);
  rig.line(c, "PlayerSaid", kHour + kMin + 1000, "Evening.", "kale");
  const proto::EventId reply = rig.line(c, "NpcSaid", kHour + kMin + 3000, "Evening to you.", "kale");
  proto::MemoryJob job;
  job.persona = "kale";
  job.state = proto::JobState::Running;
  job.created_pt = kHour;
  rig.ok(rig.send(db::UpsertJob{job}));
  rig.ok(rig.send(db::Close{}));  // the conversation was never closed: a hard kill
  const db::Opened o = rig.open_at(kHour + 2 * kMin);
  CHECK(o.rollback.kind == db::Rollback::Kind::Clean);
  REQUIRE(o.closed_conversations == std::vector<proto::RowId>{c});
  CHECK(rig.value("SELECT end_reason || ':' || ended_pt || ':' || player_lines || ':' || committed_lines "
                  "FROM conversations") == "crash:" + number_text(kHour + kMin + 3000) + ":1:2");
  CHECK(rig.value("SELECT json_extract(payload, '$.reason') FROM events WHERE kind = 'ConversationEnded'") == "crash");
  CHECK(rig.value("SELECT id FROM events WHERE kind = 'ConversationEnded'") == number_text(reply + 1));
  auto b = rig.send(db::Bundle{1, "kale"});
  REQUIRE(std::holds_alternative<db::BundleResult>(b.result));
  CHECK(std::get<db::BundleResult>(b.result).prev_conv == c);
  REQUIRE(o.open_jobs.size() == 1);
  CHECK(o.open_jobs[0].state == proto::JobState::Queued);  // a running job is queued again
  CHECK(o.facts_stale);
  CHECK(o.next_event_id == reply + 2);
}

TEST_CASE("store: a trim keeps a reply's pages shown before the cut, and ends a conversation across it") {
  Rig rig;
  rig.open_at(kHour);
  const proto::RowId c = rig.conversation("kale", kHour + 10 * 1000);
  rig.line(c, "PlayerSaid", kHour + 11 * 1000, "What do you sell?", "kale");
  const proto::EventId reply = rig.line(c, "NpcSaid", kHour + 12 * 1000, "Oil.", "kale");
  rig.ok(rig.send(db::AppendPage{reply, "Rope.", kHour + 15 * 1000}));
  rig.ok(rig.send(db::AppendPage{reply, "Bread.", kHour + 19 * 1000}));
  rig.conversation("kale", kHour + 60 * 1000);  // a later conversation, after the cut
  rig.ok(rig.send(db::Close{}));
  const db::Opened o = rig.open_at(kHour + 17 * 1000);  // between the second and third page
  REQUIRE(o.rollback.kind == db::Rollback::Kind::Trimmed);
  CHECK(rig.value("SELECT text FROM events WHERE id = " + number_text(reply)) == "Oil. Rope.");
  CHECK(rig.value("SELECT t_play_end_ms FROM events WHERE id = " + number_text(reply)) ==
        number_text(kHour + 15 * 1000));
  CHECK(rig.value("SELECT json_array_length(payload, '$.pages') FROM events WHERE id = " + number_text(reply)) == "2");
  CHECK(rig.count("conversations") == 1);
  CHECK(rig.value("SELECT end_reason || ':' || ended_pt || ':' || committed_lines FROM conversations") ==
        "trimmed:" + number_text(kHour + 15 * 1000) + ":2");
}

TEST_CASE("store: a trim takes journal and lived versions after the cut, lowers jobs, and the watermark follows") {
  Rig rig;
  rig.open_at(kHour);
  const proto::EventId a = rig.put("PersonaSeen", kHour + kMin, {{"kale", How::Direct}});
  const proto::EventId c = rig.put("PersonaSeen", kHour + 90 * 1000, {{"kale", How::Direct}});
  const proto::EventId b = rig.put("PersonaAttacked", kHour + 3 * kMin, {{"kale", How::Direct}});
  for (std::uint32_t v = 1; v <= 2; ++v) {
    db::CommitJournal j;
    j.version.persona = "kale";
    j.version.version = v;
    j.version.as_of_pt = v == 1 ? kHour + kMin : kHour + 3 * kMin;
    j.version.upto_event_id = v == 1 ? a : b;
    j.version.model_fp = j.version.prompt_hash = j.version.persona_hash = "x";
    rig.ok(rig.send(j));
  }
  db::CommitLived l;
  l.version.persona = "kale";
  l.version.version = 1;
  l.version.journal_version = 2;
  l.version.as_of_pt = kHour + 3 * kMin;
  l.version.model_fp = l.version.prompt_hash = l.version.persona_hash = "x";
  rig.ok(rig.send(l));
  proto::MemoryJob job;
  job.persona = "kale";
  job.from_event_id = a;
  job.upto_event_id = b;
  job.created_pt = kHour + 3 * kMin;
  rig.ok(rig.send(db::UpsertJob{job}));
  rig.ok(rig.send(db::Close{}));
  const db::Opened o = rig.open_at(kHour + 2 * kMin);
  REQUIRE(o.rollback.kind == db::Rollback::Kind::Trimmed);
  CHECK(rig.value("SELECT group_concat(version) FROM npc_journal") == "1");
  CHECK(rig.count("npc_lived") == 0);
  CHECK(rig.value("SELECT watermark FROM memory_progress WHERE persona = 'kale'") == number_text(a));
  REQUIRE(o.open_jobs.size() == 1);
  CHECK(o.open_jobs[0].upto_event_id == c);  // lowered to its last kept event after the watermark
  CHECK(o.open_jobs[0].created_pt == kHour + 2 * kMin);  // timed no later than the cut
}

TEST_CASE("store: a trim queues again a done job whose version went, and a conversation cut too short takes its job") {
  // MEM §9.6's T1, both ways: a conversation's job ran and wrote its version; a trim in the conversation's last reply
  // takes the version back. With a line of the Tarnished's and its answer still kept, the job is queued again, down to
  // the last kept line; cut below that (MEM §3.1), the job goes. Two jobs left with the same lines are one.
  for (const bool short_cut : {false, true}) {
    CAPTURE(short_cut);
    Rig rig;
    rig.open_at(kHour);
    const proto::RowId conv = rig.conversation("kale", kHour);
    rig.line(conv, "PlayerSaid", kHour + 1000, "Evening.", "kale");
    const proto::EventId r1 = rig.line(conv, "NpcSaid", kHour + 2000, "Evening.", "kale");
    rig.ok(rig.send(db::AppendPage{r1, "Mind the step.", kHour + 5000}));
    const proto::EventId p2 = rig.line(conv, "PlayerSaid", kHour + 8000, "What do you sell?", "kale");
    const proto::EventId r2 = rig.line(conv, "NpcSaid", kHour + 9000, "Rope.", "kale");
    rig.ok(rig.send(db::AppendPage{r2, "And oil.", kHour + 12000}));
    proto::ConversationRow end;
    end.id = conv;
    end.ended_pt = kHour + 15000;
    end.end_reason = "closed";
    end.player_lines = 2;
    end.committed_lines = 4;
    rig.ok(rig.send(db::ConvClose{end}));
    proto::MemoryJob job;
    job.persona = "kale";
    job.cause = proto::JobCause::Conversation;
    job.conv_id = conv;
    job.upto_event_id = r2;
    job.created_pt = kHour + 15000;
    auto saved = rig.send(db::UpsertJob{job});
    const proto::RowId id = std::get<db::JobSaved>(saved.result).id;
    proto::MemoryJob later = job;  // a second job over the same lines, queued, as a merge left behind would be
    later.created_pt = kHour + 16000;
    rig.ok(rig.send(db::UpsertJob{later}));
    db::CommitJournal j;
    j.version.persona = "kale";
    j.version.version = 1;
    j.version.as_of_pt = kHour + 15000;
    j.version.upto_event_id = r2;
    j.version.model_fp = j.version.prompt_hash = j.version.persona_hash = "x";
    j.job = id;
    rig.ok(rig.send(j));
    rig.ok(rig.send(db::Close{}));
    // Short: before the first reply (a line of the Tarnished's that nobody answered); else between the second's pages.
    const db::Opened o = rig.open_at(short_cut ? kHour + 1500 : kHour + 10000);
    REQUIRE(o.rollback.kind == db::Rollback::Kind::Trimmed);
    CHECK(rig.count("npc_journal") == 0);
    CHECK(rig.count("memory_progress") == 0);  // no version left: no watermark, as before the first commit
    if (short_cut) {
      CHECK(rig.count("memory_jobs") == 0);
      CHECK(o.open_jobs.empty());
    } else {
      REQUIRE(rig.count("memory_jobs") == 1);
      CHECK(rig.value("SELECT id || ':' || state || ':' || upto_event_id || ':' || attempts FROM memory_jobs") ==
            number_text(id) + ":queued:" + number_text(r2) + ":0");
      REQUIRE(o.open_jobs.size() == 1);
      CHECK(rig.value("SELECT committed_lines FROM conversations") == "4");
      (void)p2;
    }
  }
}

TEST_CASE("store (MEM §3.1, §3.7): a job made by a moment goes with it; one made before the cut keeps its evidence") {
  for (const bool before : {false, true}) {
    CAPTURE(before);
    Rig rig;
    rig.open_at(kHour);
    // The Lantern-Keeper overheard one line, then saw a blow, whose job reads both; the save is from between them, or
    // from after the blow and before one more.
    const proto::RowId c = rig.conversation("kale", kHour + kMin);
    db::Append said;
    said.event = event(rig.next++, "PlayerSaid", kHour + kMin + 1000,
                       {{"kale", How::Direct}, {"lantern_keeper", How::Overheard}});
    said.event.conv_id = c;
    said.event.text = "Evening.";
    said.event.subject = "player";
    rig.ok(rig.send(said));
    const auto blow = [&](proto::Pt pt) {
      db::Append a;
      a.event = event(rig.next++, "PersonaAttacked", pt, {{"kale", How::Direct}, {"lantern_keeper", How::Witnessed}});
      a.event.subject = "persona:kale";
      a.event.object = "player";
      const proto::EventId id = a.event.id;
      rig.ok(rig.send(a));
      return id;
    };
    const proto::EventId first = blow(kHour + 2 * kMin);
    proto::MemoryJob job;
    job.persona = "lantern_keeper";
    job.cause = proto::JobCause::Witness;
    job.upto_event_id = first;
    job.created_pt = kHour + 2 * kMin;
    const proto::RowId id = std::get<db::JobSaved>(rig.send(db::UpsertJob{job}).result).id;
    job.id = id;
    job.upto_event_id = blow(kHour + 3 * kMin);  // the open job reaches on
    rig.ok(rig.send(db::UpsertJob{job}));
    rig.ok(rig.send(db::Close{}));
    const db::Opened o = rig.open_at(before ? kHour + 2 * kMin + 1000 : kHour + kMin + 5000);
    REQUIRE(o.rollback.kind == db::Rollback::Kind::Trimmed);
    if (before) {
      REQUIRE(rig.count("memory_jobs") == 1);
      CHECK(rig.value("SELECT state || ':' || upto_event_id FROM memory_jobs") == "queued:" + number_text(first));
      CHECK(o.open_jobs.size() == 1);
    } else {
      CHECK(rig.count("memory_jobs") == 0);  // the line it overheard waits for its next job
      CHECK(o.open_jobs.empty());
    }
  }
}

TEST_CASE("store: forgetting one NPC keeps what another perceived; forgetting a journey keeps its epochs") {
  Rig rig;
  rig.open_at(kHour);
  const proto::RowId c = rig.conversation("kale", kHour + kMin);
  db::Append said;
  said.event =
      event(rig.next++, "PlayerSaid", kHour + kMin + 1000, {{"kale", How::Direct}, {"lantern_keeper", How::Overheard}});
  said.event.conv_id = c;
  said.event.text = "Evening.";
  said.event.subject = "player";
  rig.ok(rig.send(said));
  db::Append seen;
  seen.event = event(rig.next++, "PersonaSeen", kHour + kMin, {{"kale", How::Direct}});
  seen.event.subject = "persona:kale";
  rig.ok(rig.send(seen));
  db::Append fact;
  fact.event = event(rig.next++, "PersonaAttacked", kHour + 2 * kMin, {{"kale", How::Direct}});
  fact.event.subject = "persona:kale";
  fact.facts = {proto::PersonaFacts{"kale", {proto::FactRow{"times_attacked", "1", {}, kHour}}}};
  rig.ok(rig.send(fact));
  rig.ok(rig.send(db::Forget{1, "kale", kHour + 3 * kMin}));
  CHECK(rig.count("conversations") == 0);
  CHECK(rig.count("npc_facts") == 0);
  CHECK(rig.value("SELECT count(*) FROM event_audience WHERE persona = 'kale'") == "0");
  CHECK(rig.count("events") == 1);  // the line the Lantern-Keeper overheard: for it, it still happened
  CHECK(rig.value("SELECT persona FROM event_audience") == "lantern_keeper");
  CHECK(rig.value("SELECT persona || ':' || journey FROM forgotten") == "kale:1");
  const SaveFolder f = save_folder(rig.dir.path() / "saves", the_key().steamid64);
  CHECK(fs::exists(f.backups() / "pt-s3-0a1b2c3d.1.sqlite"));  // the undo
  rig.ok(rig.send(db::Forget{1, "", kHour + 4 * kMin}));
  CHECK(rig.count("events") == 0);
  CHECK(rig.count("epochs") == 1);
  CHECK(rig.value("SELECT count(*) FROM forgotten WHERE persona IS NULL") == "1");
}

// The owner, 2026-12-27: "all the separate memories for the NPC should be listed and each should be able to view, edit,
// delete" (O282).
TEST_CASE("store: one memory is taken away or worded anew by itself, in every version that holds it") {
  Rig rig;
  rig.open_at(kHour);
  const auto line = [&](proto::RowId c, const char* kind, proto::Pt pt, const char* text, const std::string& to) {
    db::Append a;
    a.event = event(rig.next++, kind, pt, {{to, How::Direct}});
    a.event.conv_id = c;
    a.event.text = text;
    rig.ok(rig.send(a));
    return a.event.id;
  };
  const proto::RowId c = rig.conversation("kale", kHour + kMin);
  line(c, "PlayerSaid", kHour + kMin, "I was a baker.", "kale");
  const proto::EventId taken_in = line(c, "NpcSaid", kHour + kMin + 1000, "Were you?", "kale");
  rig.end(c, kHour + kMin + 2000);
  const auto journal = [&](std::uint32_t version, const char* summary, const char* keepsakes) {
    db::CommitJournal j;
    j.version.persona = "kale";
    j.version.version = version;
    j.version.as_of_pt = kHour + version * kMin;
    j.version.upto_event_id = taken_in;
    j.version.summary = summary;
    j.version.keepsakes = keepsakes;
    j.version.feeling = "Glad.";
    j.version.told_name = "Wren";
    j.version.told_name_heard = true;
    j.version.model_fp = j.version.prompt_hash = j.version.persona_hash = "-";
    rig.ok(rig.send(j));
  };
  journal(1, "They came by.", R"([{"id":"k1","text":"They were a baker.","weight":0.6}])");
  journal(2, "They came twice.",
          R"([{"id":"k1","text":"They were a baker once.","weight":0.9,"check_key":"slew:x"},)"
          R"({"id":"k2","text":"They paid well — in runes.","weight":0.3}])");
  db::CommitLived l;
  l.version.persona = "kale";
  l.version.version = 1;
  l.version.journal_version = 2;
  l.version.towards = R"([{"id":"t1","who":"tarnished","text":"I like them."}])";
  l.version.aims = R"([{"id":"a2","text":"To sell more."}])";
  l.version.manner = R"({"id":"m","text":"Warmly."})";
  l.version.model_fp = l.version.prompt_hash = l.version.persona_hash = "-";
  rig.ok(rig.send(l));
  const auto card = [&] {
    const auto r = rig.send(db::PageQuery{db::PageQuery::What::Memories, 1});
    REQUIRE(std::holds_alternative<db::PageRows>(r.result));
    const auto& cards = std::get<db::PageRows>(r.result).cards;
    REQUIRE(cards.size() == 1);
    return cards.front();
  };
  REQUIRE(card().talk);
  CHECK(card().talk->conv == c);
  CHECK(card().talk->last == taken_in);
  CHECK(card().talk->said == "I was a baker.");
  CHECK(card().talk->lines == 2);
  REQUIRE(card().lived);
  const SaveFolder f = save_folder(rig.dir.path() / "saves", the_key().steamid64);
  CHECK_FALSE(fs::exists(f.backups() / "pt-s3-0a1b2c3d.2.sqlite"));

  // New words for a keepsake: in both versions, its other fields and its neighbour as they were; no check any more.
  rig.ok(rig.send(db::ChangeMemory{1, "kale", "k1", "They were a \"smith\"."}));
  CHECK(rig.value("SELECT keepsakes FROM npc_journal WHERE version = 1") ==
        R"([{"id":"k1","text":"They were a \"smith\".","weight":0.6}])");
  CHECK(rig.value("SELECT keepsakes FROM npc_journal WHERE version = 2") ==
        R"([{"id":"k1","text":"They were a \"smith\".","weight":0.9},)"
        R"({"id":"k2","text":"They paid well — in runes.","weight":0.3}])");
  // What the journal had taken in of the talk is told word for word no longer, or "a baker" would come back with it;
  // the player's record of the talk stays whole.
  CHECK_FALSE(card().talk);
  CHECK(rig.count("events") >= 2);
  const auto bundle = [&] {
    const auto r = rig.send(db::Bundle{1, "kale"});
    REQUIRE(std::holds_alternative<db::BundleResult>(r.result));
    return std::get<db::BundleResult>(r.result);
  };
  CHECK(bundle().prev_tail.empty());
  // One copy before the first change by hand, none before the next.
  CHECK(fs::exists(f.backups() / "pt-s3-0a1b2c3d.1.sqlite"));
  CHECK_FALSE(fs::exists(f.backups() / "pt-s3-0a1b2c3d.2.sqlite"));

  rig.ok(rig.send(db::ChangeMemory{1, "kale", "k1", {}}));
  CHECK(rig.value("SELECT keepsakes FROM npc_journal WHERE version = 1") == "[]");
  CHECK(rig.value("SELECT json_array_length(keepsakes) FROM npc_journal WHERE version = 2") == "1");
  // A summary worded anew is the newest one's; taken away, it goes from all.
  rig.ok(rig.send(db::ChangeMemory{1, "kale", "summary", "They come and go."}));
  CHECK(rig.value("SELECT group_concat(summary, '|') FROM npc_journal") == "They came by.|They come and go.");
  rig.ok(rig.send(db::ChangeMemory{1, "kale", "summary", {}}));
  CHECK(rig.value("SELECT group_concat(summary, '|') FROM npc_journal") == "|");
  rig.ok(rig.send(db::ChangeMemory{1, "kale", "name", "Robin"}));
  CHECK(rig.value("SELECT group_concat(told_name || told_name_heard, '|') FROM npc_journal") == "Robin0|Robin0");
  rig.ok(rig.send(db::ChangeMemory{1, "kale", "name", {}}));
  CHECK(rig.value("SELECT count(told_name) FROM npc_journal") == "0");
  rig.ok(rig.send(db::ChangeMemory{1, "kale", "feeling", {}}));
  CHECK(rig.value("SELECT count(feeling) FROM npc_journal") == "0");
  rig.ok(rig.send(db::ChangeMemory{1, "kale", "t1", "I mistrust them."}));
  CHECK(rig.value("SELECT json_extract(towards, '$[0].text') FROM npc_lived") == "I mistrust them.");
  rig.ok(rig.send(db::ChangeMemory{1, "kale", "a2", {}}));
  CHECK(rig.value("SELECT aims FROM npc_lived") == "[]");
  rig.ok(rig.send(db::ChangeMemory{1, "kale", "m", "Coldly."}));
  CHECK(rig.value("SELECT json_extract(manner, '$.text') FROM npc_lived") == "Coldly.");
  rig.ok(rig.send(db::ChangeMemory{1, "kale", "m", {}}));
  CHECK(rig.value("SELECT count(manner) FROM npc_lived") == "0");

  // Not there, never there, nobody's, or nothing said: refused, and nothing is changed; it never counts as a fault.
  const std::string before = rig.value("SELECT group_concat(keepsakes || summary) FROM npc_journal");
  for (const db::ChangeMemory& none : {
           db::ChangeMemory{1, "kale", "k1", {}}, db::ChangeMemory{1, "kale", "k9", "Words."},
           db::ChangeMemory{1, "kale", "summary", {}}, db::ChangeMemory{1, "kale", "feeling", "Words."},
           db::ChangeMemory{1, "kale", "name", "Robin"}, db::ChangeMemory{1, "kale", "self", "Words."},
           db::ChangeMemory{1, "kale", "k2", ""}, db::ChangeMemory{1, "kale", "", {}},
           db::ChangeMemory{1, "", "k2", {}}, db::ChangeMemory{2, "kale", "k2", {}},
           db::ChangeMemory{1, "blaidd", "k2", {}}, db::ChangeMemory{1, "kale", "talk", "Words."},
           db::ChangeMemory{1, "kale", "talk", {}}, db::ChangeMemory{1, "kale", "x", {}}}) {
    INFO(none.journey << " " << none.persona << " " << none.item);
    const auto r = rig.send(none);
    REQUIRE(std::holds_alternative<db::Failed>(r.result));
    CHECK(std::get<db::Failed>(r.result).fault == db::Fault::Invalid);
  }
  CHECK(rig.value("SELECT group_concat(keepsakes || summary) FROM npc_journal") == before);
  rig.ok(rig.send(db::ChangeMemory{1, "kale", "k2", {}}));  // the store goes on as if nothing had been asked
}

TEST_CASE("store: the last talk goes by itself, and the memory waiting to be written of it") {
  Rig rig;
  rig.open_at(kHour);
  const proto::RowId c = rig.conversation("kale", kHour + kMin);
  for (const char* kind : {"PlayerSaid", "NpcSaid"}) {
    db::Append a;
    a.event = event(rig.next++, kind, kHour + kMin, {{"kale", How::Direct}, {"lantern_keeper", How::Overheard}});
    a.event.conv_id = c;
    a.event.text = "Words.";
    rig.ok(rig.send(a));
  }
  rig.end(c, kHour + 2 * kMin);
  proto::MemoryJob job;
  job.persona = "kale";
  job.kind = proto::JobKind::Journal;
  job.cause = proto::JobCause::Conversation;
  job.state = proto::JobState::Queued;
  job.conv_id = c;
  job.upto_event_id = rig.next - 1;
  REQUIRE(std::holds_alternative<db::JobSaved>(rig.send(db::UpsertJob{job}).result));
  const auto talk = [&] {
    const auto r = rig.send(db::Bundle{1, "kale"});
    return std::get<db::BundleResult>(r.result).prev_tail.size();
  };
  CHECK(talk() == 2);
  rig.ok(rig.send(db::ChangeMemory{1, "kale", "talk", {}}));
  CHECK(talk() == 0);
  CHECK(rig.value("SELECT group_concat(state) FROM memory_jobs") == "done");
  // Who overheard it still did, and the transcript is the player's.
  CHECK(rig.value("SELECT count(*) FROM event_audience WHERE persona = 'lantern_keeper'") == "2");
  const auto page = rig.send(db::PageQuery{db::PageQuery::What::Transcript, 1, c});
  CHECK(std::get<db::PageRows>(page.result).lines.size() == 2);
}

// The memory of the newest talk may still be to be written as one is changed (WHY§2122): its lines are for that job
// alone from then on, and go with it.
TEST_CASE("store: after a change by hand no line said before it is told word for word, though its memory is still written") {
  Rig rig;
  rig.open_at(kHour);
  const auto said = [&](const char* text) {
    const proto::RowId c = rig.conversation("kale", kHour + kMin);
    for (const char* kind : {"PlayerSaid", "NpcSaid"}) {
      db::Append a;
      a.event = event(rig.next++, kind, kHour + kMin, {{"kale", How::Direct}});
      a.event.conv_id = c;
      a.event.text = text;
      rig.ok(rig.send(a));
    }
    rig.end(c, kHour + 2 * kMin);
    return c;
  };
  const auto journal = [&](std::uint32_t version) {
    db::CommitJournal j;
    j.version.persona = "kale";
    j.version.version = version;
    j.version.upto_event_id = rig.next - 1;
    j.version.summary = "They came by.";
    j.version.keepsakes = R"([{"id":"k1","text":"They were a baker.","weight":0.6}])";
    j.version.model_fp = j.version.prompt_hash = j.version.persona_hash = "-";
    return j;
  };
  const auto told = [&] {
    const auto r = rig.send(db::Bundle{1, "kale"});
    return std::get<db::BundleResult>(r.result).prev_tail.size();
  };
  said("Baker.");
  rig.ok(rig.send(journal(1)));
  said("Baker still.");
  CHECK(told() == 2);
  // How much one matters changes no words.
  rig.ok(rig.send(db::ChangeMemory{1, "kale", "k1", {}, 0.9}));
  CHECK(told() == 2);
  rig.ok(rig.send(db::ChangeMemory{1, "kale", "k1", "They were a fisher."}));
  CHECK(told() == 0);
  CHECK(rig.value("SELECT count(*) FROM event_audience") == "2");  // the second talk's, for its memory
  proto::MemoryJob job;
  job.persona = "kale";
  job.kind = proto::JobKind::Journal;
  job.cause = proto::JobCause::Conversation;
  job.state = proto::JobState::Queued;
  job.upto_event_id = rig.next - 1;
  const auto saved = rig.send(db::UpsertJob{job});
  REQUIRE(std::holds_alternative<db::JobSaved>(saved.result));
  const auto in = rig.send(db::JobInput{std::get<db::JobSaved>(saved.result).id});
  REQUIRE(std::holds_alternative<db::JobInputResult>(in.result));
  CHECK(std::get<db::JobInputResult>(in.result).evidence.size() == 2);
  // And the job is told up to where the player's hand has the last word, after a load as well: the file holds it.
  CHECK(std::get<db::JobInputResult>(in.result).untold == rig.next - 1);
  CHECK(std::get<db::JobInputResult>(in.result).watermark < rig.next - 1);
  rig.ok(rig.send(journal(2)));
  CHECK(rig.value("SELECT count(*) FROM event_audience") == "0");
  said("Well met.");  // what is said after it is told again
  CHECK(told() == 2);
}

// What a player takes away is gone from the file too, not only from what a query finds: neither in a page the change let
// go of nor in the log beside the file. The copies in backups are the undo, and keep it.
TEST_CASE("store: the words of a memory that was taken away or worded anew are not left in the file") {
  const std::string word = "marzipan";
  enum class Way { Gone, Anew, WithAll };
  struct Journal {
    std::size_t others, length;  // the other memories in it, and how long each is
  };
  for (const Journal& of : {Journal{1, 30}, Journal{4, 120}, Journal{7, 190}}) {
    for (const Way way : {Way::Gone, Way::Anew, Way::WithAll}) {
      CAPTURE(of.others);
      CAPTURE(static_cast<int>(way));
      Rig rig;
      rig.open_at(kHour);
      const fs::path live =
          save_folder(rig.dir.path() / "saves", the_key().steamid64).live(the_key().slot, the_key().fp8);
      const auto left = [&] {
        std::size_t n = 0;
        for (const char* end : {"", "-wal"}) {
          std::ifstream in(live.string() + end, std::ios::binary);
          const std::string all((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
          for (std::size_t at = all.find(word); at != std::string::npos; at = all.find(word, at + 1)) ++n;
        }
        return n;
      };
      for (std::uint32_t version = 1; version <= 3; ++version) {
        db::CommitJournal j;
        j.version.persona = "kale";
        j.version.version = version;
        j.version.as_of_pt = kHour + version * kMin;
        j.version.summary = std::string(of.length * 4, 's');
        j.version.keepsakes = R"([{"id":"k1","text":"They gave me )" + word + R"(."})";
        for (std::size_t i = 0; i < of.others; ++i) {
          j.version.keepsakes +=
              R"(,{"id":"k)" + std::to_string(i + 2) + R"(","text":")" + std::string(of.length, 'x') + "\"}";
        }
        j.version.keepsakes += "]";
        j.version.model_fp = j.version.prompt_hash = j.version.persona_hash = "-";
        rig.ok(rig.send(j));
      }
      REQUIRE(left() > 0);
      switch (way) {
        case Way::Gone: rig.ok(rig.send(db::ChangeMemory{1, "kale", "k1", {}})); break;
        case Way::Anew: rig.ok(rig.send(db::ChangeMemory{1, "kale", "k1", "They gave me something sweet."})); break;
        case Way::WithAll: rig.ok(rig.send(db::Forget{1, "kale", 2 * kHour})); break;
      }
      CHECK(rig.value("SELECT count(*) FROM npc_journal WHERE keepsakes LIKE '%" + word + "%'") == "0");
      CHECK(left() == 0);
      rig.ok(rig.send(db::Close{}));
      CHECK(left() == 0);
    }
  }
}

// A table made later is looked at here before it ships: whether a Forget empties it, or why it may stay.
TEST_CASE("store: a forget reaches every table that holds something of a persona, or of a journey") {
  Rig rig;
  rig.open_at(kHour);
  const auto with = [&](const std::string& column) {
    return rig.value("SELECT group_concat(n, ' ') FROM (SELECT DISTINCT m.name AS n FROM sqlite_master m JOIN "
                     "pragma_table_info(m.name) c WHERE m.type = 'table' AND c.name = '" + column + "' ORDER BY n)");
  };
  // `forgotten` is the act's own record, `epochs` the rollback's arithmetic: both stay.
  CHECK(with("persona") == "conversations event_audience forgotten memories memory_jobs memory_progress npc_facts "
                           "npc_intents npc_journal npc_lived");
  CHECK(with("journey") == "conversations decisions epochs event_audience events forgotten memories memory_jobs "
                           "memory_progress npc_facts npc_intents npc_journal npc_lived pictures sightings");
  const auto fill = [&](const std::string& who, const std::string& journey) {
    const std::string k = "(" + journey + ", '" + who + "', ";
    for (const std::string& sql : {
             "INSERT INTO npc_facts (journey, persona, key, value, updated_pt) VALUES " + k + "'met_count', '1', 1)",
             "INSERT INTO npc_journal (journey, persona, version, as_of_pt, from_event_id, upto_event_id, summary, "
             "keepsakes, next_keepsake, disposition, model_fp, prompt_hash, persona_hash, written_wall) VALUES " +
                 k + "1, 1, 0, 1, 'They met.', '[]', 1, 0, '-', '-', '-', 1)",
             "INSERT INTO npc_lived (journey, persona, version, journal_version, as_of_pt, towards, aims, learned, "
             "next_entry, model_fp, prompt_hash, persona_hash, written_wall) VALUES " +
                 k + "1, 1, 1, '[]', '[]', '[]', 1, '-', '-', '-', 1)",
             "INSERT INTO memory_progress (journey, persona, watermark, updated_pt) VALUES " + k + "1, 1)",
             "INSERT INTO memory_jobs (journey, persona, state, created_pt) VALUES " + k + "'queued', 1)",
             "INSERT INTO npc_intents (journey, persona, t_play_ms, raw) VALUES " + k + "1, 'x')",
             "INSERT INTO memories (journey, persona, item, version, state, body) VALUES " + k +
                 "'k1', 1, 'held', '{\"id\":\"k1\",\"text\":\"x\"}')",
             std::string("INSERT INTO memory_vectors SELECT max(id), 'm', x'00' FROM memories"),
             "INSERT INTO decisions (journey, subject, t_play_ms, task, options, backend) VALUES " + k +
                 "1, 'x', '[]', 'rules')",
         }) {
      INFO(sql);
      REQUIRE(exec(rig.store.playthrough()->db, sql).has_value());
    }
  };
  fill("kale", "1");
  fill("persona:kale", "1");  // the form a decision may name them by
  fill("lantern_keeper", "1");
  fill("kale", "2");
  const auto left = [&](const std::string& where) {
    std::string out;
    for (const char* t : {"npc_facts", "npc_journal", "npc_lived", "memory_progress", "memory_jobs", "npc_intents",
                          "memories"}) {
      out += rig.value(std::string("SELECT count(*) FROM ") + t + " WHERE " + where);
    }
    return out;
  };
  rig.ok(rig.send(db::Forget{1, "kale", kHour + kMin}));
  CHECK(left("persona = 'kale' AND journey = 1") == "0000000");
  CHECK(rig.count("memory_vectors") == 3);  // a memory's vector goes with it
  CHECK(left("persona = 'kale' AND journey = 2") == "1111111");
  CHECK(left("persona = 'lantern_keeper'") == "1111111");
  CHECK(rig.value("SELECT group_concat(subject || journey, ' ') FROM decisions") == "lantern_keeper1 kale2");
  rig.ok(rig.send(db::Forget{1, "", kHour + 2 * kMin}));
  CHECK(left("journey = 1") == "0000000");
  CHECK(rig.count("memory_vectors") == 1);
  CHECK(left("journey = 2") == "1111111");
  CHECK(rig.value("SELECT group_concat(subject || journey, ' ') FROM decisions") == "kale2");
}

TEST_CASE("store (P1): the journey's first frame and each persona's latest Forget come back at open") {
  Rig rig;
  const db::Opened first = rig.open_at(kMin / 2);
  CHECK_FALSE(first.first_frame);
  CHECK(first.forgotten.empty());
  rig.ok(rig.send(db::PutFirstFrame{1, proto::FirstFrame{kMin / 2, true}}));
  rig.ok(rig.send(db::PutFirstFrame{1, proto::FirstFrame{kMin * 3 / 2, false}}));  // the first one written stands
  CHECK(rig.value("SELECT v FROM meta WHERE k = 'first_frame.1'") == "30000 1");
  rig.ok(rig.send(db::Forget{1, "kale", kHour}));
  rig.ok(rig.send(db::Forget{1, "kale", kHour + kMin}));
  rig.ok(rig.send(db::Forget{1, "", kHour + 2 * kMin}));
  rig.ok(rig.send(db::Close{}));
  const db::Opened again = rig.open_at(kHour + 3 * kMin);
  REQUIRE(again.first_frame);
  CHECK(*again.first_frame == proto::FirstFrame{kMin / 2, true});
  CHECK(again.forgotten == std::vector<proto::ForgotRow>{{"", kHour + 2 * kMin}, {"kale", kHour + kMin}});
  rig.ok(rig.send(db::PutFirstFrame{1, proto::FirstFrame{kMin / 3, true}, true}));  // a JourneyChanged's replaces it
  CHECK(rig.value("SELECT v FROM meta WHERE k = 'first_frame.1'") == "20000 1");
  rig.ok(rig.send(db::Close{}));
  const db::Opened ng = rig.open_at(40 * kHour, 2);  // each journey has its own
  CHECK(ng.journey == 2);
  CHECK_FALSE(ng.first_frame);
  CHECK(ng.forgotten.empty());
}

TEST_CASE("store (P1): a cut before the first frame moves it back; a journey taken back whole takes its frame") {
  Rig rig;
  rig.open_at(kHour);
  rig.ok(rig.send(db::PutFirstFrame{1, proto::FirstFrame{kHour + kMin, false}}));
  rig.put("PlaceEntered", kHour + 3 * kMin);
  rig.ok(rig.send(db::Close{}));
  const db::Opened cut = rig.open_at(kHour + kMin / 2);  // a crash after the last autosave: trimmed at the save's time
  REQUIRE(cut.rollback.kind == db::Rollback::Kind::Trimmed);
  REQUIRE(cut.first_frame);
  CHECK(*cut.first_frame == proto::FirstFrame{kHour + kMin / 2, false});  // recorded again from the cut, as it was
  rig.ok(rig.send(db::Close{}));
  rig.open_at(40 * kHour, 2);
  rig.ok(rig.send(db::PutFirstFrame{2, proto::FirstFrame{40 * kHour, true}}));
  rig.put("PersonaSeen", 40 * kHour + kMin, {{"kale", How::Direct}}, 2);
  rig.ok(rig.send(db::Close{}));
  const db::Opened back = rig.open_at(41 * kHour, 1);
  REQUIRE(back.rollback.kind == db::Rollback::Kind::Choice);
  const db::Opened forgot = opened_of(rig.send(db::Resolve{db::Choice::Forget}));
  CHECK(forgot.journey == 1);
  REQUIRE(forgot.first_frame);
  CHECK(*forgot.first_frame == proto::FirstFrame{kHour + kMin / 2, false});
  CHECK(rig.value("SELECT count(*) FROM meta WHERE k = 'first_frame.2'") == "0");
}

TEST_CASE("store (O207): the regions stood in come back at open, each journey its own, and a cut takes back later ones") {
  Rig rig;
  const db::Opened first = rig.open_at(kHour);
  CHECK(first.reached.empty());
  rig.ok(rig.send(db::PutReached{1, "limgrave", kHour + kMin}));
  rig.ok(rig.send(db::PutReached{1, "limgrave", kHour + 9 * kMin}));  // the first one written stands
  rig.ok(rig.send(db::PutReached{1, "caelid", kHour + 5 * kMin}));
  rig.ok(rig.send(db::PutReached{1, "no such key!", kHour + 6 * kMin}));  // no slug: never written
  rig.put("PlaceEntered", kHour + 7 * kMin);
  CHECK(rig.value("SELECT v FROM meta WHERE k = 'reached.1.limgrave'") == std::to_string(kHour + kMin));
  CHECK(rig.value("SELECT count(*) FROM meta WHERE k GLOB 'reached.*'") == "2");
  rig.ok(rig.send(db::Close{}));
  const db::Opened again = rig.open_at(kHour + 8 * kMin);
  CHECK(again.reached == std::vector<std::string>{"caelid", "limgrave"});
  rig.ok(rig.send(db::Close{}));
  const db::Opened cut = rig.open_at(kHour + 3 * kMin);  // trimmed at the save's time: caelid came after it
  REQUIRE(cut.rollback.kind == db::Rollback::Kind::Trimmed);
  CHECK(cut.reached == std::vector<std::string>{"limgrave"});
  rig.ok(rig.send(db::Close{}));
  const db::Opened ng = rig.open_at(40 * kHour, 2);  // each journey has its own
  CHECK(ng.reached.empty());
  rig.ok(rig.send(db::PutReached{2, "limgrave", 40 * kHour + kMin}));
  rig.ok(rig.send(db::Close{}));
  const db::Opened back = rig.open_at(41 * kHour, 1);
  REQUIRE(back.rollback.kind == db::Rollback::Kind::Choice);
  const db::Opened forgot = opened_of(rig.send(db::Resolve{db::Choice::Forget}));
  CHECK(forgot.reached == std::vector<std::string>{"limgrave"});
  CHECK(rig.value("SELECT count(*) FROM meta WHERE k GLOB 'reached.2.*'") == "0");  // the journey taken back whole
}

TEST_CASE("store (O234): each journey's open texts of the encyclopedia come back at open, and a cut takes back later ones") {
  Rig rig;
  CHECK(rig.open_at(kHour).books.empty());
  rig.ok(rig.send(db::PutBook{1, {"lore.a.b#part~1"}, kHour + kMin}));
  rig.put("PlaceEntered", kHour + 2 * kMin);
  rig.ok(rig.send(db::Close{}));
  const db::Opened again = rig.open_at(kHour + 3 * kMin);
  CHECK(again.books == std::vector<proto::BookHeld>{{1, {"lore.a.b#part~1"}}});
  // The next list replaces it, each text keeping the time it was first open at; an id of any other form is not written.
  rig.ok(rig.send(db::PutBook{1, {"lore.a.b#part~1", "lore.a.c", "not an id", "person.x@x", "place.x#note"}, kHour + 5 * kMin}));
  rig.put("PlaceEntered", kHour + 6 * kMin);
  CHECK(rig.value("SELECT v FROM meta WHERE k = 'book.1.lore.a.b#part~1'") == std::to_string(kHour + kMin));
  CHECK(rig.value("SELECT v FROM meta WHERE k = 'book.1.person.x@x'") == std::to_string(kHour + 5 * kMin));
  rig.ok(rig.send(db::PutBook{1, {"lore.a.b#part~1", "person.x@x", "place.x#note"}, kHour + 7 * kMin}));
  rig.ok(rig.send(db::Close{}));
  const db::Opened ng = rig.open_at(40 * kHour, 2);  // an earlier journey still reads as it stood
  CHECK(ng.books == std::vector<proto::BookHeld>{{1, {"lore.a.b#part~1", "person.x@x", "place.x#note"}}});
  rig.ok(rig.send(db::PutBook{2, {"lore.a.c"}, 40 * kHour + kMin}));
  rig.ok(rig.send(db::Close{}));
  const db::Opened both = rig.open_at(40 * kHour + 2 * kMin, 2);
  REQUIRE(both.books.size() == 2);
  CHECK(both.books[1] == proto::BookHeld{2, {"lore.a.c"}});
  rig.ok(rig.send(db::Close{}));
  const db::Opened back = rig.open_at(41 * kHour, 1);
  REQUIRE(back.rollback.kind == db::Rollback::Kind::Choice);
  const db::Opened forgot = opened_of(rig.send(db::Resolve{db::Choice::Forget}));
  CHECK(forgot.books.size() == 1);
  rig.ok(rig.send(db::Close{}));
  const db::Opened cut = rig.open_at(kHour + 4 * kMin);  // what was open by then stays, and what came later goes
  REQUIRE(cut.rollback.kind == db::Rollback::Kind::Trimmed);
  CHECK(cut.books == std::vector<proto::BookHeld>{{1, {"lore.a.b#part~1"}}});
}

TEST_CASE("store (S15.1.c): whom the Tarnished met comes back at open, each journey its own; a cut and a forget clear it") {
  Rig rig;
  const auto met = [](std::uint32_t param, std::uint32_t entity, std::uint32_t name, std::uint32_t bar,
                      proto::Pt at) {
    return proto::SightingRow{param, entity, name, bar, at, bar != 0};
  };
  CHECK(rig.open_at(kHour).sightings.empty());
  rig.ok(rig.send(db::PutSighting{1, met(81100, 0, 701, 0, kHour + 2 * kMin)}));
  rig.ok(rig.send(db::PutSighting{1, met(81100, 0, 999, 0, kHour + 4 * kMin)}));  // the first one written stands
  rig.ok(rig.send(db::PutSighting{1, met(81100, 12, 701, 0, kHour + 5 * kMin)}));  // the same row at another place
  rig.ok(rig.send(db::PutSighting{1, met(0, 0, 0, 0, kHour + 5 * kMin)}));         // no one: never written
  rig.ok(rig.send(db::PutSighting{1, met(90000, 0, 0, 905000, kHour + kMin)}));    // a boss by its bar, unnamed
  rig.put("PlaceEntered", kHour + 7 * kMin);
  rig.ok(rig.send(db::Close{}));
  const std::vector<proto::SightingRow> all = {met(90000, 0, 0, 905000, kHour + kMin),
                                               met(81100, 0, 701, 0, kHour + 2 * kMin),
                                               met(81100, 12, 701, 0, kHour + 5 * kMin)};
  CHECK(rig.open_at(kHour + 8 * kMin).sightings == all);
  rig.ok(rig.send(db::Close{}));
  const db::Opened cut = rig.open_at(kHour + 3 * kMin);  // trimmed at the save's time: the last came after it
  REQUIRE(cut.rollback.kind == db::Rollback::Kind::Trimmed);
  CHECK(cut.sightings == std::vector<proto::SightingRow>{all[0], all[1]});
  rig.ok(rig.send(db::Close{}));
  CHECK(rig.open_at(40 * kHour, 2).sightings.empty());  // each journey has its own
  rig.ok(rig.send(db::PutSighting{2, met(81100, 0, 701, 0, 40 * kHour + kMin)}));
  rig.ok(rig.send(db::Close{}));
  REQUIRE(rig.open_at(41 * kHour, 1).rollback.kind == db::Rollback::Kind::Choice);
  const db::Opened back = opened_of(rig.send(db::Resolve{db::Choice::Forget}));
  CHECK(back.sightings == std::vector<proto::SightingRow>{all[0], all[1]});
  CHECK(rig.value("SELECT count(*) FROM sightings") == "2");  // the later journey taken back whole
  // A forget of one persona leaves them; a forget of the journey clears them.
  rig.ok(rig.send(db::Forget{1, "kale", 41 * kHour}));
  CHECK(rig.value("SELECT count(*) FROM sightings") == "2");
  rig.ok(rig.send(db::Forget{1, "", 41 * kHour}));
  CHECK(rig.value("SELECT count(*) FROM sightings") == "0");
}

TEST_CASE("store (S15.1.c): a journey keeps at most kMaxSightings people met") {
  Rig rig;
  rig.open_at(kHour);
  for (std::uint32_t i = 1; i <= proto::kMaxSightings + 3; ++i) {
    rig.ok(rig.send(db::PutSighting{1, proto::SightingRow{i, 0, i, 0, kHour + i, false}}));
  }
  CHECK(rig.value("SELECT count(*) FROM sightings") == std::to_string(proto::kMaxSightings));
  CHECK(rig.value("SELECT max(param) FROM sightings") == std::to_string(proto::kMaxSightings));
}

TEST_CASE("store: the chat box's history comes back at open: the journey's conversation lines, the newest 200") {
  // Proposal 0012 §3.3: oldest first, with each line's tod; an own line (no conversation) and other events left out.
  Rig rig;
  const db::Opened first = rig.open_at(kHour);
  CHECK(first.recent_lines.empty());
  const proto::RowId c = rig.conversation("kale", kHour + kMin);
  db::Append said;
  said.event = event(rig.next++, "PlayerSaid", kHour + kMin + 10, {{"kale", How::Direct}});
  said.event.conv_id = c;
  said.event.text = "Is the lamp yours?";
  said.event.subject = "player";
  said.event.object = "persona:kale";
  said.event.tod = "06:05";
  rig.ok(rig.send(said));
  rig.line(c, "NpcSaid", kHour + kMin + 20, "It keeps me as I keep it.", "kale");
  db::Append own;  // an own line: no conversation
  own.event = event(rig.next++, "NpcSaid", kHour + kMin + 30, {{"kale", How::Direct}});
  own.event.text = "A word, traveller.";
  own.event.subject = "persona:kale";
  rig.ok(rig.send(own));
  rig.put("PlaceEntered", kHour + kMin + 40);
  rig.ok(rig.send(db::Close{}));
  const db::Opened again = rig.open_at(kHour + 2 * kMin);
  REQUIRE(again.recent_lines.size() == 2);
  CHECK(again.recent_lines[0].kind == "PlayerSaid");
  CHECK(again.recent_lines[0].text == std::optional<std::string>{"Is the lamp yours?"});
  CHECK(again.recent_lines[0].tod == "06:05");
  CHECK(again.recent_lines[0].object == "persona:kale");
  CHECK(again.recent_lines[1].text == std::optional<std::string>{"It keeps me as I keep it."});
  CHECK(again.recent_lines[1].audience.empty());
  // The newest 200, oldest first.
  for (int i = 0; i < 210; ++i) rig.line(c, "NpcSaid", kHour + 3 * kMin + i, "Line " + std::to_string(i) + ".", "kale");
  const auto newest = events::recent_lines(rig.store.playthrough()->db, 1, 200);
  REQUIRE(newest.has_value());
  REQUIRE(newest->size() == 200);
  CHECK(newest->front().text == std::optional<std::string>{"Line 10."});
  CHECK(newest->back().text == std::optional<std::string>{"Line 209."});
  rig.ok(rig.send(db::Close{}));
  const db::Opened ng = rig.open_at(40 * kHour, 2);  // each journey has its own
  CHECK(ng.recent_lines.empty());
}

TEST_CASE("store: NG+ starts a journey's epoch; a save from the earlier journey asks, and Forget takes it back") {
  Rig rig;
  rig.open_at(kHour);
  rig.put("PersonaSeen", kHour + kMin, {{"kale", How::Direct}});
  rig.ok(rig.send(db::Close{}));
  const db::Opened ng = rig.open_at(40 * kHour, 2);  // a journey the file has not seen: its epoch
  CHECK(ng.journey == 2);
  CHECK(rig.value("SELECT group_concat(reason) FROM epochs") == "open,journey");
  rig.put("PlaceEntered", 40 * kHour + kMin, {}, 2);
  rig.ok(rig.send(db::Close{}));
  // A journey-1 save loaded later in play time: the file's later journey matters, so the player is asked.
  const db::Opened back = rig.open_at(41 * kHour, 1);
  REQUIRE(back.rollback.kind == db::Rollback::Kind::Choice);
  CHECK(back.rollback.lower_journey);
  CHECK(back.rollback.summary.journeys == 1);
  CHECK(back.rollback.cut == 40 * kHour - 1);  // cut at the later journey's start at the latest
  const db::Opened forgot = opened_of(rig.send(db::Resolve{db::Choice::Forget}));
  CHECK(forgot.journey == 1);
  CHECK(rig.value("SELECT group_concat(reason) FROM epochs") == "open");
  CHECK(rig.value("SELECT count(*) FROM events WHERE journey = 1") == "1");  // journey 1 is as it was
}

TEST_CASE(
    "store: a file newer than this build may read is refused, memory off; a corrupt one gives way to its backup") {
  Rig rig;
  rig.open_at(kHour);
  rig.put("PlaceEntered", kHour + kMin);
  rig.ok(rig.send(db::Close{}));
  rig.open_at(kHour + 2 * kMin);  // the start backup now holds the event
  rig.ok(rig.send(db::Close{}));
  const SaveFolder f = save_folder(rig.dir.path() / "saves", the_key().steamid64);
  const fs::path live = f.live(3, "0a1b2c3d");
  {
    auto d = Db::open(live, FileKind::Playthrough, false);
    REQUIRE(d);
    REQUIRE(set_user_version(*d, 99));
    REQUIRE(meta_set(*d, "schema_min_reader", "99"));
  }
  const auto newer = rig.send(db::Open{the_key(), kHour + 3 * kMin, 1});
  REQUIRE(std::holds_alternative<db::Failed>(newer.result));
  CHECK(std::get<db::Failed>(newer.result).fault == Fault::TooNew);
  CHECK_FALSE(rig.store.open());
  // Corrupt the live file: the next open sets it aside and restores the newest backup.
  test::write_file(live, std::string(8192, '\x5a'));
  fs::remove(fs::path(live).concat("-wal"));
  fs::remove(fs::path(live).concat("-shm"));
  const db::Opened restored = rig.open_at(kHour + 3 * kMin);
  CHECK(restored.restored_backup);
  CHECK_FALSE(restored.created);
  CHECK(rig.count("events") >= 1);
}

TEST_CASE("store: random cuts (seeded) leave no row past the cut, no orphaned audience, and the counter as it was") {
  for (std::uint64_t seed = 1; seed <= 12; ++seed) {
    CAPTURE(seed);
    Rig rig;
    rig.open_at(kHour);
    std::uint64_t z = seed * 0x9E3779B97F4A7C15ull;
    const auto next_rand = [&] {
      z ^= z >> 33;
      z *= 0xff51afd7ed558ccdull;
      z ^= z >> 33;
      return z;
    };
    proto::Pt t = kHour;
    for (int i = 0; i < 40; ++i) {
      t += static_cast<proto::Pt>(next_rand() % (2 * kMin));
      std::vector<proto::AudienceRow> aud;
      if (next_rand() % 2 == 0) aud.push_back({"kale", How::Witnessed});
      if (next_rand() % 3 == 0) aud.push_back({"boc", How::Direct});
      rig.put(next_rand() % 2 == 0 ? "PersonaSeen" : "PlaceEntered", t, aud);
    }
    const proto::EventId counter = rig.next;
    rig.ok(rig.send(db::Close{}));
    const proto::Pt cut = kHour + static_cast<proto::Pt>(next_rand() % static_cast<std::uint64_t>(t - kHour + 1));
    db::Opened o = rig.open_at(cut);
    if (o.rollback.kind == db::Rollback::Kind::Choice) o = opened_of(rig.send(db::Resolve{db::Choice::Forget}));
    CHECK(rig.value("SELECT count(*) FROM events WHERE t_play_ms > " + number_text(cut)) == "0");
    CHECK(rig.value("SELECT count(*) FROM event_audience a WHERE NOT EXISTS "
                    "(SELECT 1 FROM events e WHERE e.id = a.event_id)") == "0");
    CHECK(o.next_event_id == counter);
    CHECK(healthy(rig.store.playthrough()->db).value_or(false));
  }
}

TEST_CASE("store: the pages' reads: journeys, a journey's conversations, a transcript, memory cards, backups") {
  Rig rig;
  rig.open_at(kHour);
  const proto::RowId c1 = rig.conversation("kale", kHour + kMin);
  const proto::EventId said = rig.line(c1, "PlayerSaid", kHour + kMin + 1000, "Evening.", "kale");
  const proto::EventId reply = rig.line(c1, "NpcSaid", kHour + kMin + 3000, "Evening yourself.", "kale");
  db::Append fact;
  fact.event = event(rig.next++, "PersonaSeen", kHour + 2 * kMin, {{"lantern_keeper", How::Direct}});
  fact.event.subject = "persona:lantern_keeper";
  fact.facts = {proto::PersonaFacts{"lantern_keeper", {proto::FactRow{"met_count", "1", {}, kHour + 2 * kMin}}}};
  rig.ok(rig.send(fact));
  const proto::RowId c2 = rig.conversation("lantern_keeper", kHour + 3 * kMin);
  const auto page = [&](db::PageQuery q) {
    const proto::DbResult r = rig.send(q);
    const auto* rows = std::get_if<db::PageRows>(&r.result);
    REQUIRE(rows != nullptr);
    return *rows;
  };
  const db::PageRows journeys = page(db::PageQuery{db::PageQuery::What::Journeys});
  REQUIRE(journeys.journeys.size() == 1);
  CHECK(journeys.journeys[0].journey == 1);
  CHECK(journeys.journeys[0].current);
  CHECK(journeys.journeys[0].conversations == 2);
  CHECK(journeys.journeys[0].first_pt == kHour);
  CHECK(journeys.journeys[0].last_pt == kHour + 2 * kMin);
  const db::PageRows convs = page(db::PageQuery{db::PageQuery::What::Conversations, 1});
  REQUIRE(convs.conversations.size() == 2);
  CHECK(convs.conversations[0].id == c2);  // newest first
  CHECK(convs.conversations[1].persona == "kale");
  const db::PageRows t = page(db::PageQuery{db::PageQuery::What::Transcript, 1, c1});
  REQUIRE(t.lines.size() == 2);
  CHECK(t.lines[0].kind == "PlayerSaid");
  CHECK(t.lines[1].text == std::optional<std::string>("Evening yourself."));
  CHECK(t.lines[0].audience.empty());  // no audience row reaches a page
  CHECK(page(db::PageQuery{db::PageQuery::What::Transcript, 1, 999}).lines.empty());
  const db::PageRows cards = page(db::PageQuery{db::PageQuery::What::Memories, 1});
  REQUIRE(cards.cards.size() == 1);
  CHECK(cards.cards[0].persona == "lantern_keeper");
  REQUIRE(cards.cards[0].facts.size() == 1);
  CHECK(cards.cards[0].facts[0].key == "met_count");
  CHECK_FALSE(cards.cards[0].journal.has_value());
  CHECK(cards.cards[0].queued == 0);
  CHECK(page(db::PageQuery{db::PageQuery::What::Memories, 2}).cards.empty());  // another journey's: none
  // A journal's keepsakes cite talk lines: each cited line's conversation comes with the card, once, by event id; a
  // ref that names no event, another kind of ref and a ref of another kind of value are left out.
  db::CommitJournal j;
  j.version.persona = "kale";
  j.version.version = 1;
  j.version.as_of_pt = kHour + 5 * kMin;
  j.version.upto_event_id = rig.next - 1;
  j.version.keepsakes = "[{\"id\":\"k1\",\"refs\":[\"e:" + std::to_string(reply) + "\",\"e:" + std::to_string(said) +
                        "\"]},{\"id\":\"k2\",\"refs\":[\"e:" + std::to_string(reply) +
                        "\",\"e:999999\",\"u:lamp\",\"c:" + std::to_string(c1) + "\",7]},{\"id\":\"k3\"}]";
  j.version.model_fp = j.version.prompt_hash = j.version.persona_hash = "x";
  rig.ok(rig.send(j));
  const db::PageRows cited = page(db::PageQuery{db::PageQuery::What::Memories, 1});
  for (const db::MemoryCard& c : cited.cards) {
    if (c.persona != "kale") {
      CHECK(c.cites.empty());
      continue;
    }
    REQUIRE(c.journal.has_value());
    CHECK(c.cites == std::vector<std::pair<proto::EventId, proto::RowId>>{{said, c1}, {reply, c1}});
  }
  // The backups: the start backup of the second open, by count and time alone.
  rig.ok(rig.send(db::Close{}));
  rig.open_at(kHour + 10 * kMin);
  const db::PageRows backups = page(db::PageQuery{db::PageQuery::What::Backups});
  CHECK(backups.backups == 1);
  REQUIRE(backups.backup_walls.size() == 1);
  CHECK(backups.bytes >= 4096);  // the open file's own size, for System › Performance
  // Nothing open: refused.
  rig.ok(rig.send(db::Close{}));
  CHECK(std::holds_alternative<db::Failed>(rig.send(db::PageQuery{db::PageQuery::What::Journeys}).result));
}

TEST_CASE("store: the journey graph's moments and fights: the kinds it draws, perceived where they must be, oldest first") {
  Rig rig;
  rig.open_at(kHour);
  const auto put = [&](std::string kind, proto::Pt t, std::string subject, std::string payload, bool seen,
                       std::optional<std::string> text = std::nullopt) {
    db::Append a;
    a.event = event(rig.next, std::move(kind), t);
    a.event.subject = std::move(subject);
    a.event.text = std::move(text);
    a.event.payload = std::move(payload);
    a.event.seen = seen;
    const proto::EventId id = rig.next++;
    rig.ok(rig.send(a));
    return id;
  };
  const proto::EventId ended =
      put("ConversationEnded", kHour + 5 * kMin, "persona:kale", R"({"reason":"walked_away","committed":4})", false,
          "An invented text, never read by the graph.");
  // A native talk with a persona: a meeting, for the quest steps (S14.3.d).
  const proto::EventId native =
      put("NativeTalkEnded", kHour + 5 * kMin + 500, "persona:kale", R"({"held_ms":900,"stage":"base"})", false);
  const proto::EventId fell = put("PersonaDied", kHour + 6 * kMin, "persona:boc", R"({"by_player":false})", true);
  const proto::EventId beside = put("FoughtBeside", kHour + 7 * kMin, "persona:kale", R"({"boss":123})", false);
  // The fights, every start and end, perceived or not: the graph's foes, never its moments (S14.3.f).
  const proto::EventId start = put("BossFightStarted", kHour + 7 * kMin + 1, "", R"({"bars":[123]})", true);
  const proto::EventId won = put("BossFightEnded", kHour + 8 * kMin, "", R"({"bars":[123],"outcome":"Victory"})", true);
  const proto::EventId lost =
      put("BossFightEnded", kHour + 9 * kMin, "", R"({"bars":[456],"outcome":"Death"})", true, "An invented text.");
  const proto::EventId unseen =
      put("BossFightEnded", kHour + 9 * kMin + 1, "", R"({"bars":[789],"outcome":"Victory"})", false);
  put("PersonaDied", kHour + 10 * kMin, "persona:edgar", R"({"by_player":false})", false);         // not perceived
  put("PersonaSeen", kHour + 11 * kMin, "persona:kale", "{}", false);                     // no stage recorded
  put("NativeTalkEnded", kHour + 11 * kMin + 1, "npc:4711", R"({"held_ms":900})", false);  // no persona
  // For the quest steps (K72): each persona's first sighting at each stage, and every stage change of a persona.
  const proto::EventId sighted = put("PersonaSeen", kHour + 11 * kMin + 2, "persona:kale", R"({"stage":"mad"})", true);
  put("PersonaSeen", kHour + 11 * kMin + 3, "persona:kale", R"({"stage":"mad"})", true);  // not the first
  const proto::EventId other =
      put("PersonaSeen", kHour + 11 * kMin + 4, "persona:boc", R"({"stage":"mad"})", true);  // another persona's
  const proto::EventId later = put("PersonaSeen", kHour + 11 * kMin + 5, "persona:kale", R"({"stage":"cured"})", true);
  const proto::EventId moved =
      put("StageChanged", kHour + 11 * kMin + 6, "persona:kale", R"({"from":"mad","to":"cured"})", false);
  const proto::RowId c = rig.conversation("kale", kHour + 12 * kMin);
  rig.line(c, "NpcSaid", kHour + 12 * kMin + 1000, "An invented line.", "kale");                      // not drawn
  const auto graph = [&](std::uint16_t journey) {
    const proto::DbResult r = rig.send(db::PageQuery{db::PageQuery::What::Graph, journey});
    const auto* rows = std::get_if<db::PageRows>(&r.result);
    REQUIRE(rows != nullptr);
    return *rows;
  };
  const auto moments = [&](std::uint16_t journey) { return graph(journey).moments; };
  const std::vector<proto::StoredEvent> m = moments(1);
  std::vector<proto::EventId> ids;
  for (const proto::StoredEvent& e : m) ids.push_back(e.id);
  // Oldest first.
  CHECK(ids == std::vector<proto::EventId>{ended, native, fell, beside, sighted, other, later, moved});
  REQUIRE(m.size() == 8);
  const std::vector<proto::StoredEvent> fights = graph(1).fights;
  ids.clear();
  for (const proto::StoredEvent& e : fights) {
    ids.push_back(e.id);
    CHECK_FALSE(e.text.has_value());  // no chat or model text (PV4)
  }
  CHECK(ids == std::vector<proto::EventId>{start, won, lost, unseen});
  CHECK(fights[1].payload == R"({"bars":[123],"outcome":"Victory"})");
  CHECK_FALSE(fights[3].seen);
  CHECK(graph(2).fights.empty());
  const auto newest_fights = events::fights_of(rig.store.playthrough()->db, 1, 1);
  REQUIRE(newest_fights.has_value());
  REQUIRE(newest_fights->size() == 1);
  CHECK((*newest_fights)[0].id == unseen);
  CHECK(m[0].payload == R"({"reason":"walked_away","committed":4})");
  CHECK(m[1].payload == R"({"held_ms":900,"stage":"base"})");
  CHECK(m[2].subject == "persona:boc");
  for (const proto::StoredEvent& e : m) {
    CHECK_FALSE(e.text.has_value());  // no chat or model text (PV4)
    CHECK(e.audience.empty());
  }
  CHECK(moments(2).empty());  // another journey's: none
  // The newest n, oldest first.
  const auto newest = events::moments_of(rig.store.playthrough()->db, 1, 2);
  REQUIRE(newest.has_value());
  REQUIRE(newest->size() == 2);
  CHECK((*newest)[0].id == later);
  CHECK((*newest)[1].id == moved);
}

TEST_CASE("store: History › Events reads what the Tarnished perceived alone, newest first, with who else knew") {
  Rig rig;
  rig.open_at(kHour);
  const auto put = [&](std::string kind, proto::Pt pt, std::string subject, std::string payload, bool seen,
                       std::vector<proto::AudienceRow> who = {}, std::uint16_t journey = 1) {
    db::Append a;
    a.event = event(rig.next, std::move(kind), pt, std::move(who), journey);
    a.event.subject = std::move(subject);
    a.event.payload = std::move(payload);
    a.event.conf = 0.8f;
    a.event.seen = seen;
    const proto::EventId id = rig.next++;
    rig.ok(rig.send(a));
    return id;
  };
  const proto::EventId rest = put("GraceRested", kHour + kMin, "player", R"({"grace":null})", true);
  put("PersonaDied", kHour + 2 * kMin, "persona:edgar", R"({"by_player":false})", false,
      {{"kale", proto::How::Witnessed}});                                                              // not perceived
  put("StageChanged", kHour + 3 * kMin, "persona:kale", R"({"from":"base","to":"mad"})", true);         // never told
  put("FlagChanged", kHour + 3 * kMin, "", R"({"alias":"a","value":true,"verified":true})", true);      // plumbing
  put("PlaceEntered", kHour + 3 * kMin, "player", R"({"place_id":1,"prev":null})", true);               // no name yet
  const proto::EventId died = put("PlayerDied", kHour + 4 * kMin, "player", R"({"killer":null,"in_boss":false})", true,
                                  {{"kale", proto::How::Witnessed}, {"boc", proto::How::Overheard}});
  const proto::EventId same = put("GraceRested", kHour + 4 * kMin, "player", R"({"grace":null})", true);  // one time
  const auto seen = [&](std::uint16_t journey) {
    const proto::DbResult r = rig.send(db::PageQuery{db::PageQuery::What::Seen, journey});
    const auto* rows = std::get_if<db::PageRows>(&r.result);
    REQUIRE(rows != nullptr);
    return rows->seen;
  };
  const std::vector<proto::StoredEvent> all = seen(1);
  std::vector<proto::EventId> ids;
  for (const proto::StoredEvent& e : all) {
    ids.push_back(e.id);
    CHECK(e.seen);
    CHECK_FALSE(e.text.has_value());  // no chat or model text (PV4)
  }
  CHECK(ids == std::vector<proto::EventId>{same, died, rest});  // newest first, the later of one time before
  REQUIRE(all.size() == 3);
  CHECK(all[0].audience.empty());
  CHECK(all[1].audience ==
        std::vector<proto::AudienceRow>{{"boc", proto::How::Overheard}, {"kale", proto::How::Witnessed}});
  CHECK(all[1].conf == doctest::Approx(0.8));
  CHECK(seen(2).empty());  // another journey's: none
  const auto newest = events::perceived(rig.store.playthrough()->db, 1, 1);
  REQUIRE(newest.has_value());
  REQUIRE(newest->size() == 1);
  CHECK((*newest)[0].id == same);
}

TEST_CASE("store: the journey's pictures: one a moment of the journey, counted, read with its moments, gone with it") {
  // S14.3.e, WHY§1129: GraceUI keeps the files; the store keeps which moments have one, and their size.
  Rig rig;
  rig.open_at(kHour);
  const auto put = [&](std::string kind, proto::Pt t, std::string subject, std::string payload) {
    db::Append a;
    a.event = event(rig.next, std::move(kind), t);
    a.event.subject = std::move(subject);
    a.event.payload = std::move(payload);
    a.event.seen = true;
    const proto::EventId id = rig.next++;
    rig.ok(rig.send(a));
    return id;
  };
  const proto::EventId beside = put("FoughtBeside", kHour + 7 * kMin, "persona:kale", R"({"boss":123})");
  const proto::EventId won = put("BossFightEnded", kHour + 8 * kMin, "", R"({"bars":[123],"outcome":"Victory"})");
  rig.ok(rig.send(db::PutPicture{1, beside, 512, 288}));
  rig.ok(rig.send(db::PutPicture{1, won, 512, 320}));
  rig.ok(rig.send(db::PutPicture{1, won, 512, 288}));            // taken again: its size replaced
  rig.ok(rig.send(db::PutPicture{2, beside, 512, 288}));         // not that journey's event: never written
  rig.ok(rig.send(db::PutPicture{1, won + 50, 512, 288}));       // no such event
  rig.ok(rig.send(db::PutPicture{1, beside, 0, 288}));           // no size: never written (the first one stays)
  rig.ok(rig.send(db::PutPicture{1, beside, 513, 288}));         // past GraceUI's 512
  const auto page = [&](db::PageQuery q) {
    const proto::DbResult r = rig.send(q);
    const auto* rows = std::get_if<db::PageRows>(&r.result);
    REQUIRE(rows != nullptr);
    return *rows;
  };
  CHECK(page(db::PageQuery{db::PageQuery::What::Graph, 1}).pictured == std::vector<proto::EventId>{beside, won});
  CHECK(page(db::PageQuery{db::PageQuery::What::Graph, 2}).pictured.empty());
  const db::PageRows journeys = page(db::PageQuery{db::PageQuery::What::Journeys});
  REQUIRE(journeys.journeys.size() == 1);
  CHECK(journeys.journeys[0].pictures == 2);
  {  // the statement finished before the forget's backup and write
    auto size = Stmt::prepare(rig.store.playthrough()->db, "SELECT width, height FROM pictures WHERE event_id = ?1");
    REQUIRE(size.has_value());
    size->bind(1, won);
    REQUIRE(size->step().value_or(false));
    CHECK(size->i64(0) == 512);
    CHECK(size->i64(1) == 288);
  }
  // The journey forgotten: its events go, and their pictures with them.
  rig.ok(rig.send(db::Forget{1, "", kHour + 20 * kMin}));
  CHECK(page(db::PageQuery{db::PageQuery::What::Journeys}).journeys[0].pictures == 0);
  CHECK(page(db::PageQuery{db::PageQuery::What::Graph, 1}).pictured.empty());
}

TEST_CASE("store: a decision call's row: whole ones written, keys as an array, never a text; gone with its journey") {
  // ARCH §11.8, MEM §8.7: the task, its subject, the option keys, the pick, its probability, who decided, the latency
  // and the prompt's hash.
  Rig rig;
  rig.open_at(kHour);
  const auto decision = [](std::uint16_t journey, std::vector<std::string> options, std::string chosen,
                           std::string backend) {
    db::PutDecision d;
    d.journey = journey;
    d.pt = kHour + kMin;
    d.task = "addressee";
    d.options = std::move(options);
    d.chosen = std::move(chosen);
    d.backend = std::move(backend);
    d.latency_ms = 640;
    d.prompt_hash = "00ff00ff00ff00ff";
    return d;
  };
  db::PutDecision model = decision(1, {"A", "B", "C"}, "B", "chat");
  model.confidence = 0.82;
  rig.ok(rig.send(model));
  rig.ok(rig.send(decision(1, {"A", "B"}, "A", "rules")));
  db::PutDecision subject = decision(2, {"yes", "no"}, "no", "chat");
  subject.subject = "kale";
  rig.ok(rig.send(subject));
  rig.ok(rig.send(decision(1, {}, "A", "chat")));                         // no options: never written
  rig.ok(rig.send(decision(1, {"A", "B"}, "C", "chat")));                 // a pick the call did not offer
  rig.ok(rig.send(decision(1, {"A", "B"}, "A", "oracle")));               // a backend the store does not know
  rig.ok(rig.send(decision(1, {"A", "B\"], [\"C"}, "A", "chat")));        // a key that is no word
  rig.ok(rig.send(decision(1, std::vector<std::string>(13, "A"), "A", "chat")));  // past the 12 options
  db::PutDecision texty = decision(1, {"A", "B"}, "A", "chat");
  texty.subject = "the Tarnished's line";  // a text, never written
  rig.ok(rig.send(texty));
  struct Row {
    std::int64_t journey, pt;
    std::string task;
    std::optional<std::string> subject;
    std::string options, chosen;
    std::optional<double> confidence;
    std::string backend;
    std::int64_t latency;
    std::optional<std::string> hash;
  };
  const auto rows = [&] {
    std::vector<Row> out;
    auto s = Stmt::prepare(rig.store.playthrough()->db,
                           "SELECT journey, t_play_ms, task, subject, options, chosen, confidence, backend, "
                           "latency_ms, prompt_hash FROM decisions ORDER BY id");
    REQUIRE(s.has_value());
    while (s->step().value_or(false)) {
      out.push_back(Row{s->i64(0), s->i64(1), s->text(2), s->opt_text(3), s->text(4), s->text(5),
                        s->null(6) ? std::nullopt : std::optional<double>(s->f64(6)), s->text(7), s->i64(8),
                        s->opt_text(9)});
    }
    return out;
  };
  {
    const std::vector<Row> r = rows();
    REQUIRE(r.size() == 3);
    CHECK(r[0].journey == 1);
    CHECK(r[0].pt == kHour + kMin);
    CHECK(r[0].task == "addressee");
    CHECK_FALSE(r[0].subject.has_value());
    CHECK(r[0].options == R"(["A","B","C"])");
    CHECK(r[0].chosen == "B");
    REQUIRE(r[0].confidence.has_value());
    CHECK(*r[0].confidence == doctest::Approx(0.82));
    CHECK(r[0].backend == "chat");
    CHECK(r[0].latency == 640);
    CHECK(r[0].hash == std::optional<std::string>("00ff00ff00ff00ff"));
    CHECK(r[1].backend == "rules");
    CHECK_FALSE(r[1].confidence.has_value());
    CHECK(r[2].journey == 2);
    CHECK(r[2].subject == std::optional<std::string>("kale"));
    CHECK(r[2].options == R"(["yes","no"])");
  }
  // The journey forgotten: its rows go; another journey's stay.
  rig.ok(rig.send(db::Forget{1, "", kHour + 20 * kMin}));
  const std::vector<Row> left = rows();
  REQUIRE(left.size() == 1);
  CHECK(left[0].journey == 2);
}

// MEM §9.6's oracle, at the store: a file trimmed at a cut holds exactly what a replay of the same requests up to the
// cut holds, row for row, in `events` (every column) and `event_audience`, by both paths: the silent trim (a gap of at
// most 5 min) and Forget after the choice (an older save); and in `conversations`, every one started before the cut,
// the one across it ended `trimmed`. Seeded, with conversations, lines and witnessed events among the invented rows.
namespace {

struct Request {
  enum class What { Event, Conversation, Line } what = What::Event;
  proto::Pt t = 0;
  std::string kind;
  std::vector<proto::AudienceRow> audience;
};

std::vector<Request> invented_stream(std::uint64_t seed) {
  std::uint64_t z = seed * 0x9E3779B97F4A7C15ull + 7;
  const auto next_rand = [&] {
    z ^= z >> 33;
    z *= 0xff51afd7ed558ccdull;
    z ^= z >> 33;
    return z;
  };
  std::vector<Request> out;
  proto::Pt t = kHour;
  bool talking = false;
  for (int i = 0; i < 60; ++i) {
    t += static_cast<proto::Pt>(1000 + next_rand() % (90 * 1000));
    const std::uint64_t r = next_rand() % 10;
    if (!talking && r < 2) {
      out.push_back(Request{Request::What::Conversation, t, {}, {}});
      talking = true;
    } else if (talking && r < 6) {
      out.push_back(Request{Request::What::Line, t, next_rand() % 2 == 0 ? "PlayerSaid" : "NpcSaid", {}});
    } else {
      if (talking && r == 9) talking = false;  // the next lines go to a new conversation
      std::vector<proto::AudienceRow> aud;
      if (next_rand() % 2 == 0) aud.push_back({"kale", How::Witnessed});
      if (next_rand() % 3 == 0) aud.push_back({"boc", How::Direct});
      out.push_back(Request{Request::What::Event, t, next_rand() % 2 == 0 ? "PersonaSeen" : "PlaceEntered", aud});
    }
  }
  return out;
}

void play(Rig& rig, const std::vector<Request>& stream, std::optional<proto::Pt> upto) {
  std::optional<proto::RowId> conv;
  for (const Request& r : stream) {
    if (upto && r.t >= *upto) break;
    switch (r.what) {
      case Request::What::Conversation: conv = rig.conversation("kale", r.t); break;
      case Request::What::Line: rig.line(*conv, r.kind, r.t, "An invented line.", "kale"); break;
      case Request::What::Event: rig.put(r.kind, r.t, r.audience); break;
    }
  }
}

std::vector<std::string> rows(const Rig& rig, const std::string& sql) {
  auto s = Stmt::prepare(rig.store.playthrough()->db, sql);
  REQUIRE(s.has_value());
  std::vector<std::string> out;
  for (;;) {
    auto r = s->step();
    REQUIRE(r.has_value());
    if (!*r) break;
    std::string line;
    for (int i = 0; i < s->columns(); ++i) line += (s->null(i) ? std::string("∅") : s->text(i)) + "|";
    out.push_back(line);
  }
  return out;
}

}  // namespace

TEST_CASE("store: the trim oracle (MEM 9.6): a trimmed file equals a replay up to the cut, by both paths") {
  for (std::uint64_t seed = 1; seed <= 8; ++seed) {
    CAPTURE(seed);
    const std::vector<Request> stream = invented_stream(seed);
    const proto::Pt end = stream.back().t;
    for (const bool silent : {true, false}) {
      CAPTURE(silent);
      // The cut: within 5 min of the newest event for the silent path, else well before it (the choice, then Forget).
      const proto::Pt cut = silent ? end - 2 * kMin : kHour + (end - kHour) / 2;
      Rig full;
      full.open_at(kHour);
      play(full, stream, std::nullopt);
      full.ok(full.send(db::Close{}));
      db::Opened o = full.open_at(cut);
      if (!silent) {
        REQUIRE(o.rollback.kind == db::Rollback::Kind::Choice);
        o = opened_of(full.send(db::Resolve{db::Choice::Forget}));
      } else {
        CHECK(o.rollback.kind == db::Rollback::Kind::Trimmed);
      }
      Rig replay;
      replay.open_at(kHour);
      play(replay, stream, cut);
      const std::string events = "SELECT id, journey, t_play_ms, t_play_end_ms, kind, subject, object, conv_id, "
                                 "text, payload FROM events ORDER BY id";
      CHECK(rows(full, events) == rows(replay, events));
      const std::string audience = "SELECT event_id, persona, journey, how FROM event_audience ORDER BY event_id, "
                                   "persona";
      CHECK(rows(full, audience) == rows(replay, audience));
      const std::string started = "SELECT id, persona, started_pt FROM conversations ORDER BY id";
      CHECK(rows(full, started) == rows(replay, started));
      // The conversation open at the cut in the replay is the one the trim ended.
      const auto open = rows(replay, "SELECT id FROM conversations WHERE ended_pt IS NULL");
      for (const std::string& id : open) {
        CHECK(rows(full, "SELECT end_reason FROM conversations WHERE id = " + id.substr(0, id.size() - 1)) ==
              std::vector<std::string>{"trimmed|"});
      }
      CHECK(o.next_event_id == full.next);  // the counter is never taken back
    }
  }
}

TEST_CASE("store: Fell is a stored death the Tarnished perceived, in the journey; never an unseen one or a trimmed one") {
  Rig rig;
  rig.open_at(kHour);
  const auto page = [&](std::uint16_t journey) {
    const proto::DbResult r = rig.send(db::PageQuery{db::PageQuery::What::Memories, journey});
    const auto* rows = std::get_if<db::PageRows>(&r.result);
    REQUIRE(rows != nullptr);
    std::map<std::string, db::MemoryCard> by;
    for (const db::MemoryCard& c : rows->cards) by[c.persona] = c;
    return by;
  };
  // Two met personas (invented), each with a fact, so each has a card.
  for (const char* who : {"alder", "wren"}) {
    db::Append met;
    met.event = event(rig.next, "PersonaSeen", kHour + kMin, {{who, How::Direct}});
    met.event.subject = std::string("persona:") + who;
    met.facts = {proto::PersonaFacts{who, {proto::FactRow{"met_count", "1", rig.next, kHour + kMin}}}};
    ++rig.next;
    rig.ok(rig.send(met));
  }
  const auto died = [&](const char* who, bool seen, proto::Pt t) {
    db::Append a;
    a.event = event(rig.next++, "PersonaDied", t);
    a.event.subject = std::string("persona:") + who;
    a.event.seen = seen;
    rig.ok(rig.send(a));
  };
  died("wren", false, kHour + 2 * kMin);  // died where the Tarnished did not perceive it
  auto cards = page(1);
  REQUIRE(cards.size() == 2);
  CHECK_FALSE(cards["alder"].fell);
  CHECK_FALSE(cards["wren"].fell);  // never from a flag alone: "Alive when last met"
  died("alder", true, kHour + 3 * kMin);
  CHECK(rig.value("SELECT seen FROM events WHERE subject = 'persona:alder' AND kind = 'PersonaDied'") == "1");
  CHECK(rig.value("SELECT seen FROM events WHERE subject = 'persona:wren' AND kind = 'PersonaDied'") == "0");
  cards = page(1);
  CHECK(cards["alder"].fell);
  CHECK_FALSE(cards["wren"].fell);
  // The fold's read gives `seen` back as it was stored.
  const proto::DbResult all = rig.send(db::EventsForFold{1});
  const auto* fold = std::get_if<db::FoldEvents>(&all.result);
  REQUIRE(fold != nullptr);
  REQUIRE(fold->events.size() == 4);
  CHECK(fold->events[3].seen);
  CHECK_FALSE(fold->events[2].seen);
  // A cleared fact (an empty value) is deleted, not stored empty.
  db::Append away;
  away.event = event(rig.next, "PersonaAway", kHour + 3 * kMin + 1);
  away.event.subject = "persona:wren";
  away.facts = {proto::PersonaFacts{"wren", {proto::FactRow{"away_pt", "180001", rig.next, kHour + 3 * kMin + 1}}}};
  ++rig.next;
  rig.ok(rig.send(away));
  CHECK(rig.value("SELECT count(*) FROM npc_facts WHERE persona = 'wren' AND key = 'away_pt'") == "1");
  db::Append back;
  back.event = event(rig.next, "PersonaSeen", kHour + 3 * kMin + 2, {{"wren", How::Direct}});
  back.event.subject = "persona:wren";
  back.facts = {proto::PersonaFacts{"wren", {proto::FactRow{"away_pt", "", rig.next, kHour + 3 * kMin + 2}}}};
  ++rig.next;
  rig.ok(rig.send(back));
  CHECK(rig.value("SELECT count(*) FROM npc_facts WHERE persona = 'wren' AND key = 'away_pt'") == "0");
  // A rollback to before the death takes it with the trim, and Fell with it.
  rig.ok(rig.send(db::Close{}));
  const db::Opened o = rig.open_at(kHour + 2 * kMin + 30000);
  CHECK(o.rollback.kind == db::Rollback::Kind::Trimmed);
  CHECK(page(1)["alder"].fell == false);
}
