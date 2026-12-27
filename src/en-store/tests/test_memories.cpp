// Every memory a row of its own (playthrough.hpp's memories; proposal 0023 §5.1): what a journal version adds, what
// leaves the list and what is over, the taking in of the versions of an older file, a rollback, a change by hand, the
// room, and the vectors made while the store is idle. Invented rows and words throughout.
#include <doctest.h>

#include <string>
#include <vector>

#include "en/store/store.hpp"
#include "support.hpp"

using namespace en::store;
using namespace en::store::test;
namespace proto = en::proto;
namespace db = en::proto::db;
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

// One memory as the core writes it, its members in the order of their names.
std::string memory(int n, const std::string& text, double weight = 0.6, proto::Pt since = 100,
                   const std::string& about = "tarnished", const std::string& subjects = {}) {
  std::string w = std::to_string(weight).substr(0, 4);
  return "{\"about\":\"" + about + "\",\"id\":\"k" + std::to_string(n) + "\",\"since_pt\":" + std::to_string(since) +
         (subjects.empty() ? std::string() : ",\"subjects\":" + subjects) + ",\"text\":\"" + text +
         "\",\"updated_pt\":" + std::to_string(since) + ",\"weight\":" + w + "}";
}
std::string list(const std::vector<std::string>& of) {
  std::string out = "[";
  for (const std::string& m : of) out += (out.size() > 1 ? "," : "") + m;
  return out + "]";
}

struct Rig {
  TempDir dir;
  std::string model;                // of the search by meaning; empty: none
  std::vector<std::string> read;    // the words it was given
  StoreCfg config() {
    StoreCfg c;
    c.saves = dir.path() / "saves";
    c.wall = [] { return std::int64_t{1764201600}; };
    c.mono_ms = [] { return 0ull; };
    c.free_bytes = [](const fs::path&) -> std::optional<std::uint64_t> { return 10ull << 30; };
    c.meaning.model = [this] { return model; };
    c.meaning.vector = [this](std::string_view words) {
      read.emplace_back(words);
      return Meaning::Vector{model, std::string("\x01\x00\xff", 3) + std::string(words.substr(0, 1))};
    };
    return c;
  }
  StoreCore store{config()};
  std::uint64_t seq = 0;
  proto::EventId next = 0;

  proto::DbResult send(proto::DbRequest::Op op) {
    proto::DbRequest r;
    r.seq = ++seq;
    r.op = std::move(op);
    return store.handle(r);
  }
  void ok(proto::DbRequest::Op op) {
    const proto::DbResult r = send(std::move(op));
    if (const auto* f = std::get_if<db::Failed>(&r.result)) FAIL("failed: " << db::to_string(f->fault));
    REQUIRE_FALSE(std::holds_alternative<db::Tripped>(r.result));
  }
  void open_at(proto::Pt pt) {
    auto r = send(db::Open{the_key(), pt, 1});
    const auto* o = std::get_if<db::Opened>(&r.result);
    REQUIRE(o != nullptr);
    next = o->next_event_id;
  }
  proto::EventId happened(proto::Pt t) {
    db::Append a;
    a.event = event(next, "PlayerDied", t, {{"kale", proto::How::Direct}});
    ok(a);
    return next++;
  }
  db::CommitJournal journal(std::uint32_t version, proto::Pt t, const std::vector<std::string>& keepsakes) {
    db::CommitJournal j;
    j.version.persona = "kale";
    j.version.version = version;
    j.version.as_of_pt = t;
    j.version.upto_event_id = next - 1;
    j.version.summary = "They came by.";
    j.version.keepsakes = list(keepsakes);
    j.version.model_fp = j.version.prompt_hash = j.version.persona_hash = "-";
    return j;
  }
  std::vector<proto::MemoryRow> held() {
    const auto r = send(db::Bundle{1, "kale"});
    REQUIRE(std::holds_alternative<db::BundleResult>(r.result));
    return std::get<db::BundleResult>(r.result).memories;
  }
  std::string items() {
    std::string out;
    for (const proto::MemoryRow& m : held()) out += (out.empty() ? "" : " ") + m.item + ":" + std::to_string(m.version);
    return out;
  }
  std::string value(const std::string& sql) { return test::value(store.playthrough()->db, sql); }
};

}  // namespace

TEST_CASE("memories: each has a row a wording, and stays when it leaves the journal's list") {
  Rig rig;
  rig.open_at(kHour);
  rig.happened(kHour);
  rig.ok(rig.journal(1, kHour, {memory(1, "They were a baker."), memory(2, "They paid well.")}));
  CHECK(rig.items() == "k1:1 k2:1");
  CHECK(rig.held()[0].body == memory(1, "They were a baker."));
  // k1 worded anew, k2 as it was, k3 new; k4 found no room on the list.
  db::CommitJournal j =
      rig.journal(2, kHour + kMin, {memory(2, "They paid well."), memory(1, "They bake no more."), memory(3, "A joke.")});
  j.beyond = list({memory(4, "They like rain.", 0.3)});
  rig.ok(j);
  CHECK(rig.items() == "k1:2 k2:1 k3:2 k4:2");
  CHECK(rig.held()[0].body == memory(1, "They bake no more."));
  CHECK(rig.value("SELECT count(*) FROM memories") == "5");
  // k2 leaves the list for want of room, k3 no longer holds.
  j = rig.journal(3, kHour + 2 * kMin, {memory(1, "They bake no more.")});
  j.over = {"k3", "k9"};
  rig.ok(j);
  CHECK(rig.items() == "k1:2 k2:1 k4:2");
  CHECK(rig.value("SELECT group_concat(state || version, ' ') FROM memories WHERE item = 'k3'") == "held2 over3");
  // Back on the list by its number, it is held again.
  rig.ok(rig.journal(4, kHour + 3 * kMin, {memory(3, "A joke.")}));
  CHECK(rig.items() == "k1:2 k2:1 k3:4 k4:2");
  // Another's memories, and another journey's, are none of theirs.
  db::CommitJournal other = rig.journal(1, kHour + 4 * kMin, {memory(1, "Quiet folk.")});
  other.version.persona = "lantern_keeper";
  rig.ok(other);
  other.version.persona = "kale";
  other.version.journey = 2;
  rig.ok(other);
  CHECK(rig.items() == "k1:2 k2:1 k3:4 k4:2");
  CHECK(rig.held()[0].body == memory(1, "They bake no more."));
}

TEST_CASE("memories: what is no memory at all is left out, and the version is written all the same") {
  Rig rig;
  rig.open_at(kHour);
  rig.ok(rig.journal(1, kHour, {"{\"id\":\"k1\",\"text\":\"\"}", "{\"id\":\"x7\",\"text\":\"No number.\"}", "{}", "7",
                                "{\"text\":\"No id.\"}", memory(2, "The one.")}));
  CHECK(rig.items() == "k2:1");
}

TEST_CASE("memories: a rollback gives each the words it had then, and takes those made since") {
  Rig rig;
  rig.open_at(kHour);
  const auto begin = rig.happened(kHour + kMin);
  CHECK(begin > 0);
  rig.ok(rig.journal(1, kHour + kMin, {memory(1, "They were a baker."), memory(2, "A promise.")}));
  rig.happened(kHour + 30 * kMin);
  db::CommitJournal j = rig.journal(2, kHour + 30 * kMin, {memory(1, "They are a smith."), memory(3, "New.")});
  j.over = {"k2"};
  rig.ok(j);
  CHECK(rig.items() == "k1:2 k3:2");
  rig.ok(db::Close{});
  const auto r = rig.send(db::Open{the_key(), kHour + 2 * kMin, 1});  // 28 minutes back
  REQUIRE(std::holds_alternative<db::Opened>(r.result));
  if (std::get<db::Opened>(r.result).rollback.kind == db::Rollback::Kind::Choice) {
    CHECK(std::get<db::Opened>(r.result).rollback.summary.memories == 1);
    rig.ok(db::Resolve{db::Choice::Forget});
  }
  CHECK(rig.items() == "k1:1 k2:1");
  CHECK(rig.held()[0].body == memory(1, "They were a baker."));
  CHECK(rig.value("SELECT count(*) FROM memories") == "2");
}

TEST_CASE("memories: a file of before has every one its versions still hold, but those let go") {
  TempDir dir;
  auto file = Db::open(dir.path() / "old.sqlite", FileKind::Playthrough, true);
  REQUIRE(file);
  std::vector<Migration> five = playthrough_migrations();
  REQUIRE(five.size() >= 6);
  five.resize(5);
  REQUIRE(migrate(*file, five, {}));
  const auto version = [&](const std::string& who, int n, const std::vector<std::string>& of, int next) {
    auto s = Stmt::prepare(*file,
                           "INSERT INTO npc_journal (journey, persona, version, as_of_pt, from_event_id, "
                           "upto_event_id, summary, keepsakes, next_keepsake, disposition, model_fp, prompt_hash, "
                           "persona_hash, written_wall) VALUES (1, ?1, ?2, ?2, 0, ?2, '', ?3, ?4, 0, '-', '-', '-', 1)");
    REQUIRE(s);
    const std::string keepsakes = list(of);
    s->bind(1, std::string_view(who)).bind(2, std::int64_t{n}).bind(3, std::string_view(keepsakes));
    s->bind(4, std::int64_t{next});
    REQUIRE(s->run());
  };
  // Eight, a full list; the lightest makes room for a ninth, and is a memory still.
  std::vector<std::string> eight;
  for (int i = 1; i <= 8; ++i) eight.push_back(memory(i, "Number " + std::to_string(i) + "."));
  version("full", 1, eight, 9);
  std::vector<std::string> later(eight.begin() + 1, eight.end());
  later.push_back(memory(9, "Number 9.", 0.6, 200));
  later[1] = memory(3, "Number 3, told anew.");
  version("full", 2, later, 10);
  version("full", 3, later, 10);
  // Let go with room to spare: k2. And k3, the highest, whose number the next memory was given again.
  version("roomy", 1, {memory(1, "One."), memory(2, "Two."), memory(3, "Three.")}, 4);
  version("roomy", 2, {memory(1, "One.")}, 2);
  version("roomy", 3, {memory(1, "One."), memory(3, "Three, another.", 0.6, 300)}, 4);
  // Of others: two of one is the most, whatever room there is beside them.
  version("social", 1, {memory(1, "Of her.", 0.3, 100, "npc:her"), memory(2, "Of her, two.", 0.6, 100, "npc:her")}, 3);
  version("social", 2,
          {memory(2, "Of her, two.", 0.6, 100, "npc:her"), memory(3, "Of her, three.", 0.6, 200, "npc:her")}, 4);
  version("social", 3, {memory(3, "Of her, three.", 0.6, 200, "npc:her")}, 4);
  version("empty", 1, {}, 1);
  auto m = migrate(*file, playthrough_migrations(), dir.path() / "before.sqlite");
  REQUIRE(m);
  CHECK(m->backed_up);
  const auto held = [&](const std::string& who) {
    std::string out;
    const auto all = memories_of(*file, 1, who);
    REQUIRE(all);
    for (const proto::MemoryRow& r : *all) out += (out.empty() ? "" : " ") + r.item + ":" + std::to_string(r.version);
    return out;
  };
  CHECK(held("full") == "k1:1 k2:1 k3:2 k4:1 k5:1 k6:1 k7:1 k8:1 k9:2");
  CHECK(held("roomy") == "k1:1 k3:3");
  CHECK(held("social") == "k1:1 k3:2");
  CHECK(held("empty").empty());
  // The older of two with one number stands behind the newer, for a rollback to before it.
  CHECK(value(*file, "SELECT group_concat(state || version, ' ') FROM (SELECT * FROM memories WHERE persona = 'roomy' "
                     "AND item = 'k3' ORDER BY version)") == "held1 over2 held3");
  // And no number is given again: past all there were, at each version.
  CHECK(value(*file, "SELECT group_concat(next_keepsake, ' ') FROM (SELECT * FROM npc_journal WHERE persona = 'roomy' "
                     "ORDER BY version)") == "4 4 4");
  CHECK(value(*file, "SELECT group_concat(next_keepsake, ' ') FROM (SELECT * FROM npc_journal WHERE persona = 'full' "
                     "ORDER BY version)") == "9 10 10");
  CHECK(healthy(*file).value_or(false));
}

TEST_CASE("memories: the journal's list takes eight and, beside them, six of others; an older file's versions stay whole") {
  Rig rig;
  rig.open_at(kMin);
  rig.happened(kMin);
  std::vector<std::string> all;
  for (int i = 1; i <= 8; ++i) all.push_back(memory(i, "Number " + std::to_string(i) + "."));
  for (int i = 9; i <= 14; ++i) all.push_back(memory(i, "Of another.", 0.6, 100, "npc:p" + std::to_string(i / 2)));
  rig.ok(rig.journal(1, kMin, all));
  CHECK(rig.held().size() == 14);
  all.push_back(memory(15, "One too many."));
  CHECK(std::holds_alternative<db::Failed>(rig.send(rig.journal(2, 2 * kMin, all)).result));

  TempDir dir;
  auto file = Db::open(dir.path() / "old.sqlite", FileKind::Playthrough, true);
  REQUIRE(file);
  std::vector<Migration> five = playthrough_migrations();
  five.resize(5);
  REQUIRE(migrate(*file, five, {}));
  // Every column with a value of its own, and one row with all that may be missing missing.
  REQUIRE(exec(*file, "INSERT INTO npc_journal (journey, persona, version, as_of_pt, from_event_id, upto_event_id, "
                      "conv_id, summary, keepsakes, next_keepsake, disposition, told_name, told_name_verified, "
                      "told_name_heard, model_fp, prompt_hash, persona_hash, job_id, written_wall, feeling) VALUES "
                      "(2, 'kale', 3, 4, 5, 6, 7, 'eight', '[]', 9, 1, 'eleven', 12, 13, '14', '15', '16', 17, 18, "
                      "'nineteen'), (2, 'kale', 4, 4, 5, 6, NULL, '', '[]', 9, -1, NULL, 0, 0, '', '', '', NULL, 1, "
                      "NULL)"));
  const std::string rows =
      "SELECT group_concat(json_array(journey, persona, version, as_of_pt, from_event_id, upto_event_id, conv_id, "
      "summary, keepsakes, next_keepsake, disposition, told_name, told_name_verified, told_name_heard, model_fp, "
      "prompt_hash, persona_hash, job_id, written_wall, feeling)) FROM npc_journal";
  const std::string before = value(*file, rows);
  REQUIRE(before.find("nineteen") != std::string::npos);
  REQUIRE(migrate(*file, playthrough_migrations(), dir.path() / "before.sqlite"));
  CHECK(value(*file, rows) == before);
  CHECK(value(*file, "SELECT count(*) FROM sqlite_master WHERE type = 'index' AND name = 'journal_asof' AND "
                     "tbl_name = 'npc_journal'") == "1");
  CHECK(healthy(*file).value_or(false));
}

TEST_CASE("memories: one is worded anew or deleted by hand wherever it stands, its vector with it") {
  Rig rig;
  rig.open_at(kHour);
  rig.model = "m1";
  rig.ok(rig.journal(1, kHour, {memory(1, "They were a baker."), memory(2, "They paid well.")}));
  rig.ok(rig.journal(2, kHour + kMin, {memory(1, "They bake no more."), memory(3, "New.")}));
  while (rig.store.make_vector()) {}
  CHECK(rig.value("SELECT count(*) FROM memory_vectors") == "3");  // of the newest wordings alone
  // k2 left the journal's list: it stands in its row alone, and in the first version.
  rig.ok(db::ChangeMemory{1, "kale", "k2", "They paid \"badly\"."});
  REQUIRE(rig.held().size() == 3);
  CHECK(rig.held()[1].body == memory(2, "They paid \\\"badly\\\"."));
  CHECK(rig.held()[1].vec.empty());
  CHECK_FALSE(rig.held()[0].vec.empty());
  CHECK(rig.store.make_vector());  // the new words are read again
  CHECK(rig.read.back() == "They paid \"badly\".");
  rig.ok(db::ChangeMemory{1, "kale", "k1", "They fish."});
  CHECK(rig.value("SELECT group_concat(json_extract(body, '$.text'), ' ') FROM memories WHERE item = 'k1'") ==
        "They fish. They fish.");
  rig.ok(db::ChangeMemory{1, "kale", "k1", {}});
  rig.ok(db::ChangeMemory{1, "kale", "k2", {}});
  CHECK(rig.items() == "k3:2");
  CHECK(rig.value("SELECT count(*) FROM memories") == "1");
  CHECK(rig.value("SELECT count(*) FROM memory_vectors") == "1");
  const auto none = rig.send(db::ChangeMemory{1, "kale", "k2", {}});
  REQUIRE(std::holds_alternative<db::Failed>(none.result));
  CHECK(std::get<db::Failed>(none.result).fault == db::Fault::Invalid);
  // A change by hand is what the next version finds: nothing is written twice.
  rig.ok(rig.journal(3, kHour + 2 * kMin, {memory(3, "New.")}));
  CHECK(rig.items() == "k3:2");
}

// Proposal 0023 §5.5: a page lists every memory of one character, and a player may say how much one matters.
TEST_CASE("memories: a page reads all of one character's, the newest first, and their weight changes by hand") {
  Rig rig;
  rig.open_at(kHour);
  rig.ok(rig.journal(1, kHour, {memory(1, "The first.", 0.5, 100), memory(2, "The second.", 0.5, 300)}));
  rig.ok(rig.journal(2, kHour + kMin, {memory(3, "The third.", 0.5, 200)}));
  const auto kept = [&](const char* persona) {
    const auto r = rig.send(db::PageQuery{db::PageQuery::What::Kept, 1, 0, persona});
    REQUIRE(std::holds_alternative<db::PageRows>(r.result));
    return std::get<db::PageRows>(r.result);
  };
  const db::PageRows all = kept("kale");
  std::vector<std::string> items;
  for (const auto& m : all.kept) {
    items.push_back(m.item);
    CHECK(m.vec.empty());  // a page shows words alone
  }
  CHECK(items == std::vector<std::string>{"k2", "k3", "k1"});
  CHECK(kept("nobody").kept.empty());
  db::ChangeMemory weigh{1, "kale", "k1", {}};
  weigh.weight = 0.9;
  rig.ok(weigh);
  CHECK(rig.value("SELECT json_extract(body, '$.weight') FROM memories WHERE item = 'k1'") == "0.9");
  CHECK(rig.value("SELECT json_extract(body, '$.text') FROM memories WHERE item = 'k1'") == "The first.");
  CHECK(rig.value("SELECT json_extract(keepsakes, '$[0].weight') FROM npc_journal WHERE version = 1") == "0.9");
  // A weight is a memory's alone, and lies between nothing and one.
  for (const double no : {0.0, -0.1, 1.5}) {
    weigh.weight = no;
    CHECK(std::holds_alternative<db::Failed>(rig.send(weigh).result));
  }
  weigh.weight = 0.5;
  weigh.item = "summary";
  CHECK(std::holds_alternative<db::Failed>(rig.send(weigh).result));
}

TEST_CASE("memories: of two that had one number, a change by hand means the newer") {
  Rig rig;
  rig.open_at(kHour);
  rig.ok(rig.journal(1, kHour, {memory(1, "The older."), memory(2, "Beside it.")}));
  rig.ok(rig.journal(2, kHour + kMin, {memory(1, "The newer.", 0.6, 900)}));
  rig.ok(db::ChangeMemory{1, "kale", "k1", "Worded anew."});
  CHECK(rig.value("SELECT json_extract(keepsakes, '$[0].text') FROM npc_journal WHERE version = 1") == "The older.");
  CHECK(rig.value("SELECT json_extract(keepsakes, '$[0].text') FROM npc_journal WHERE version = 2") == "Worded anew.");
  CHECK(rig.value("SELECT group_concat(json_extract(body, '$.text'), '|') FROM (SELECT * FROM memories WHERE item = "
                  "'k1' ORDER BY version)") == "The older.|Worded anew.");
  rig.ok(db::ChangeMemory{1, "kale", "k1", {}});
  CHECK(rig.items() == "k2:1");  // the older doesn't come forward in its place
  CHECK(rig.value("SELECT json_extract(keepsakes, '$[0].text') FROM npc_journal WHERE version = 1") == "The older.");
}

TEST_CASE("memories: past the most that are kept, those over go first, then the lightest and oldest") {
  Rig rig;
  rig.open_at(kHour);
  std::vector<std::string> many;
  many.reserve(static_cast<std::size_t>(kMemoriesMax));
  for (int i = 1; i <= kMemoriesMax; ++i) {
    const double weight = i == 1 || i == 777 ? 0.9 : i % 100 == 0 ? 0.3 : 0.6;
    many.push_back(memory(i, "Number " + std::to_string(i) + ".", weight, 100 + i));
  }
  db::CommitJournal first = rig.journal(1, kHour, {});
  first.beyond = list(many);
  rig.ok(first);
  CHECK(rig.held().size() == static_cast<std::size_t>(kMemoriesMax));
  db::CommitJournal j = rig.journal(2, kHour + kMin, {memory(9001, "New.", 0.05), memory(9002, "New too.", 0.05)});
  j.over = {"k777"};
  rig.ok(j);
  CHECK(rig.held().size() == static_cast<std::size_t>(kMemoriesMax));
  CHECK(rig.value("SELECT count(DISTINCT item) FROM memories") == std::to_string(kMemoriesMax));
  // k777 was over, whatever it weighed, and k100 the lightest and oldest; the new ones stand on the list, however light.
  CHECK(rig.value("SELECT count(*) FROM memories WHERE item IN ('k777', 'k100')") == "0");
  CHECK(rig.value("SELECT count(*) FROM memories WHERE item IN ('k1', 'k200', 'k9001', 'k9002')") == "4");
}

TEST_CASE("memories: a vector is made of the text and its subjects, one at a time, and anew for another model") {
  Rig rig;
  rig.open_at(kHour);
  CHECK_FALSE(rig.store.make_vector());  // no model
  rig.ok(rig.journal(1, kHour, {memory(1, "They were a baker.", 0.6, 100, "tarnished", "[\"bread\",\"their trade\"]"),
                                memory(2, "They paid well.", 0.6, 100, "tarnished", "[]")}));
  CHECK_FALSE(rig.store.make_vector());
  rig.model = "m1";
  CHECK(rig.store.make_vector());
  CHECK(rig.read.size() == 1);
  CHECK(rig.store.make_vector());
  CHECK_FALSE(rig.store.make_vector());
  CHECK(rig.read == std::vector<std::string>{"They paid well.", "They were a baker. (bread; their trade)"});
  REQUIRE(rig.held().size() == 2);
  CHECK(rig.held()[0].model == "m1");
  CHECK(rig.held()[0].vec == std::string("\x01\x00\xffT", 4));  // its bytes as they were, the zero too
  // The same again after the file is closed: nothing left to do; another model reads them all.
  rig.ok(db::Close{});
  CHECK_FALSE(rig.store.make_vector());
  rig.open_at(kHour + kMin);
  CHECK_FALSE(rig.store.make_vector());
  rig.model = "m2";
  while (rig.store.make_vector()) {}
  CHECK(rig.read.size() == 4);
  CHECK(rig.held()[1].model == "m2");
  CHECK(rig.value("SELECT count(*) FROM memory_vectors") == "2");
}

TEST_CASE("memories: of one deleted by hand, neither the words nor the vector are left in the file") {
  Rig rig;
  rig.open_at(kHour);
  rig.model = "m1";
  std::vector<std::string> all;
  for (int i = 1; i <= 12; ++i) all.push_back(memory(i, i == 7 ? "Zither lessons." : "Some other words, much alike."));
  db::CommitJournal j = rig.journal(1, kHour, {all[0], all[1]});
  j.beyond = list(all);
  rig.ok(j);
  while (rig.store.make_vector()) {}
  const fs::path live = save_folder(rig.dir.path() / "saves", the_key().steamid64).live(the_key().slot, the_key().fp8);
  const auto left = [&](const std::string& what) {
    return (read_file(live) + read_file(live.string() + "-wal")).find(what) != std::string::npos;
  };
  const std::string vector("\x01\x00\xffZ", 4);
  CHECK(left("Zither"));
  CHECK(left(vector));
  rig.ok(db::ChangeMemory{1, "kale", "k7", {}});
  CHECK_FALSE(left("Zither"));
  CHECK_FALSE(left(vector));
  CHECK(rig.held().size() == 11);
}
