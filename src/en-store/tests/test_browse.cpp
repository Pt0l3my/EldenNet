// The saved characters with the game closed (browse.cpp; proposal 0014 §6): their list, a file opened for reading
// alone, every writing request refused, and no byte of any file changed by either. Invented rows and keys throughout.
#include <doctest.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "en/store/files.hpp"
#include "en/store/store.hpp"
#include "support.hpp"

using namespace en::store;
using namespace en::store::test;
namespace proto = en::proto;
namespace db = en::proto::db;
using proto::How;
using State = db::SavedCharacter::State;
namespace fs = std::filesystem;

namespace {

constexpr proto::Pt kMin = 60000;
constexpr proto::Pt kHour = 60 * kMin;

proto::PlaythroughKey key_of(std::uint8_t slot, std::string fp8) {
  proto::PlaythroughKey k = invented_key();
  k.slot = slot;
  k.fp8 = std::move(fp8);
  k.name_hash += number_text(slot);
  return k;
}

struct Saves {
  TempDir dir;
  StoreCfg cfg = store_config(dir.path() / "saves");
  SaveFolder folder = save_folder(dir.path() / "saves", invented_key().steamid64);

  // A character's file as the game leaves it: a conversation with one persona, a fact about another, a person met and
  // a place stood in, closed.
  void play(const proto::PlaythroughKey& key, proto::Pt from, std::uint16_t journey = 1) {
    StoreCore store{cfg};
    const auto send = [&](proto::DbRequest::Op op) {
      proto::DbRequest r;
      r.seq = 1;
      r.op = std::move(op);
      proto::DbResult out = store.handle(r);
      if (const auto* f = std::get_if<db::Failed>(&out.result)) FAIL("failed: " << db::to_string(f->fault));
      return out;
    };
    const proto::DbResult r = send(db::Open{key, from, journey});
    const auto* o = std::get_if<db::Opened>(&r.result);
    REQUIRE(o != nullptr);
    CHECK_FALSE(o->reading);
    proto::EventId next = o->next_event_id;
    proto::ConversationRow c;
    c.id = o->next_conv_id;
    c.persona = "kale";
    c.stage = "s";
    c.started_pt = from + kMin;
    c.persona_hash = "ph";
    c.kb_hash = "kh";
    send(db::ConvOpen{c});
    for (const auto& [kind, text] : {std::pair{"PlayerSaid", "Evening."}, std::pair{"NpcSaid", "Evening yourself."}}) {
      db::Append a;
      a.event = event(next, kind, from + kMin + 1000 * next, {{"kale", How::Direct}}, journey);
      a.event.conv_id = c.id;
      a.event.text = text;
      a.event.subject = std::string(kind) == "PlayerSaid" ? "player" : "persona:kale";
      a.event.object = std::string(kind) == "PlayerSaid" ? "persona:kale" : "player";
      ++next;
      send(a);
    }
    db::Append seen;
    seen.event = event(next++, "PersonaSeen", from + 2 * kMin, {{"lantern_keeper", How::Direct}}, journey);
    seen.event.subject = "persona:lantern_keeper";
    seen.facts = {proto::PersonaFacts{"lantern_keeper", {proto::FactRow{"met_count", "1", {}, from + 2 * kMin}}}};
    send(seen);
    send(db::Close{});
  }
};

struct Looker {
  explicit Looker(const StoreCfg& cfg) : store(cfg) {}
  StoreCore store;
  std::uint64_t seq = 0;
  proto::DbResult send(proto::DbRequest::Op op) {
    proto::DbRequest r;
    r.seq = ++seq;
    r.op = std::move(op);
    proto::DbResult out = store.handle(r);
    CHECK(out.seq == r.seq);
    return out;
  }
  std::vector<db::SavedCharacter> list() {
    const proto::DbResult r = send(db::Characters{invented_key().steamid64});
    const auto* l = std::get_if<db::CharacterList>(&r.result);
    REQUIRE(l != nullptr);
    return l->rows;
  }
  db::Browse look(const proto::PlaythroughKey& k) { return db::Browse{k.steamid64, k.slot, k.fp8}; }
  std::optional<Fault> fault(proto::DbRequest::Op op) {
    const proto::DbResult r = send(std::move(op));
    const auto* f = std::get_if<db::Failed>(&r.result);
    return f != nullptr ? std::optional(f->fault) : std::nullopt;
  }
};

// Every file under a folder, by its path and its bytes. A log's index (-shm) is SQLite's scratch, which a reader of a
// file in WAL mode makes and removes; an empty log beside a file holds nothing: neither is the player's.
std::map<std::string, std::string> bytes_under(const fs::path& dir) {
  std::map<std::string, std::string> out;
  for (const fs::directory_entry& e : fs::recursive_directory_iterator(dir)) {
    if (!e.is_regular_file()) continue;
    const std::string name = fs::relative(e.path(), dir).generic_string();
    std::ifstream in(e.path(), std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (name.ends_with("-shm") || (name.ends_with("-wal") && text.empty())) continue;
    out.emplace(name, std::move(text));
  }
  return out;
}

void set_time(const fs::path& p, int hours_ago) {
  fs::last_write_time(p, fs::file_time_type::clock::now() - std::chrono::hours(hours_ago));
}

}  // namespace

TEST_CASE("browse: the account's characters are listed, the last played first, with what each file says of itself") {
  Saves s;
  Looker none{s.cfg};
  CHECK(none.list().empty());  // no folder yet, and none is made
  CHECK_FALSE(fs::exists(s.dir.path() / "saves"));

  s.play(key_of(0, "0a1b2c3d"), kHour);
  s.play(key_of(4, "11112222"), 30 * kHour, 2);
  s.play(key_of(7, "33334444"), 5 * kHour);
  s.play(key_of(8, "55556666"), 6 * kHour);
  set_time(s.folder.live(0, "0a1b2c3d"), 9);
  set_time(s.folder.live(4, "11112222"), 2);
  set_time(s.folder.live(7, "33334444"), 30);
  set_time(s.folder.live(8, "55556666"), 40);
  // A newer EldenNet's file, an older one's, and one that is no database.
  {
    auto d = Db::open(s.folder.live(7, "33334444"), FileKind::Playthrough, false);
    REQUIRE(d);
    REQUIRE(set_user_version(*d, 99));
    REQUIRE(meta_set(*d, "schema_min_reader", "99"));
    auto e = Db::open(s.folder.live(8, "55556666"), FileKind::Playthrough, false);
    REQUIRE(e);
    REQUIRE(set_user_version(*e, top_of(playthrough_migrations()) - 1));
  }
  test::write_file(s.folder.live(9, "77778888"), std::string(8192, '\x5a'));
  set_time(s.folder.live(7, "33334444"), 30);
  set_time(s.folder.live(8, "55556666"), 40);
  set_time(s.folder.live(9, "77778888"), 50);
  // Names that are no live file of ours.
  for (const char* other :
       {"pt-s1-0a1b2c3d.sqlite.corrupt-20251127T000000Z", "pt-s01-0a1b2c3d.sqlite", "pt-s300-aa.sqlite",
        "pt-s1-NOTHEX.sqlite", "pt-s1-.sqlite", "notes.sqlite", "pt-s1-0a1b2c3d.sqlite-journal"}) {
    test::write_file(s.folder.dir / other, "x");
  }

  Looker l{s.cfg};
  const auto rows = l.list();
  REQUIRE(rows.size() == 5);
  CHECK(rows[0].slot == 4);
  CHECK(rows[0].fp8 == "11112222");
  CHECK(rows[0].state == State::Ready);
  CHECK(rows[0].journey == 2);
  CHECK(rows[0].play_ms == 30 * kHour + 2 * kMin);
  CHECK(rows[1].slot == 0);
  CHECK(rows[1].state == State::Ready);
  CHECK(rows[1].journey == 1);
  CHECK(rows[1].play_ms == kHour + 2 * kMin);
  CHECK(rows[0].last_played - rows[1].last_played >= 7 * 3600 - 2);
  CHECK(rows[0].last_played - rows[1].last_played <= 7 * 3600 + 2);
  CHECK(rows[2].slot == 7);
  CHECK(rows[2].state == State::Newer);
  CHECK(rows[3].slot == 8);
  CHECK(rows[3].state == State::Older);
  CHECK(rows[4].slot == 9);
  CHECK(rows[4].state == State::Damaged);
  CHECK_FALSE(l.store.open());
  // Only a Ready one opens; a slot and a fingerprint of no file, and a name that reaches elsewhere, never do.
  const std::uint64_t id = invented_key().steamid64;
  CHECK(l.fault(db::Browse{id, 7, "33334444"}) == Fault::TooNew);
  CHECK(l.fault(db::Browse{id, 8, "55556666"}) == Fault::Invalid);
  CHECK(l.fault(db::Browse{id, 9, "77778888"}) == Fault::NotADb);
  CHECK(l.fault(db::Browse{id, 0, "11112222"}) == Fault::Invalid);
  CHECK(l.fault(db::Browse{id, 0, "../../0a1b2c3d"}) == Fault::Invalid);
  CHECK(l.fault(db::Browse{id + 1, 0, "0a1b2c3d"}) == Fault::Invalid);
  CHECK_FALSE(l.store.open());
  CHECK_FALSE(l.fault(db::Browse{id, 0, "0a1b2c3d"}).has_value());
  CHECK(l.store.reading());
  CHECK(l.list().size() == 5);  // the list can be asked for again while a file is open
  CHECK(l.store.reading());
}

TEST_CASE("browse: a character's file opens for reading: its pages answer, and every request that writes is refused") {
  Saves s;
  const proto::PlaythroughKey k = key_of(2, "0a1b2c3d");
  s.play(k, 3 * kHour);
  Looker l{s.cfg};
  const proto::DbResult r = l.send(l.look(k));
  const auto* o = std::get_if<db::Opened>(&r.result);
  REQUIRE(o != nullptr);
  CHECK(o->reading);
  CHECK(o->read_at == 3 * kHour + 2 * kMin);
  CHECK(o->journey == 1);
  CHECK(o->recent_lines.size() == 2);
  CHECK(o->closed_conversations.empty());
  CHECK_FALSE(o->created);
  CHECK_FALSE(o->migrated);

  const auto page = [&](db::PageQuery q) {
    const proto::DbResult p = l.send(q);
    const auto* rows = std::get_if<db::PageRows>(&p.result);
    REQUIRE(rows != nullptr);
    return *rows;
  };
  const db::PageRows convs = page(db::PageQuery{db::PageQuery::What::Conversations, 1});
  REQUIRE(convs.conversations.size() == 1);
  CHECK(convs.conversations[0].persona == "kale");
  // The game stopped with it open: only its next open says it crashed. Looking says what the file says.
  CHECK_FALSE(convs.conversations[0].ended_pt.has_value());
  CHECK(page(db::PageQuery{db::PageQuery::What::Transcript, 1, convs.conversations[0].id}).lines.size() == 2);
  CHECK(page(db::PageQuery{db::PageQuery::What::Memories, 1}).cards.size() >= 1);
  CHECK(page(db::PageQuery{db::PageQuery::What::Journeys}).journeys.size() == 1);
  CHECK(page(db::PageQuery{db::PageQuery::What::Backups}).backups == 0);
  CHECK(std::holds_alternative<db::BundleResult>(l.send(db::Bundle{1, "kale"}).result));

  db::Append a;
  a.event = event(o->next_event_id, "PlaceEntered", 4 * kHour);
  CHECK(l.fault(a) == Fault::Reading);
  CHECK(l.store.append_all({a}).error() == Fault::Reading);
  CHECK(l.fault(db::AppendPage{}) == Fault::Reading);
  CHECK(l.fault(db::ConvOpen{}) == Fault::Reading);
  CHECK(l.fault(db::ConvClose{}) == Fault::Reading);
  CHECK(l.fault(db::UpsertJob{}) == Fault::Reading);
  CHECK(l.fault(db::CommitJournal{}) == Fault::Reading);
  CHECK(l.fault(db::CommitLived{}) == Fault::Reading);
  CHECK(l.fault(db::PutFacts{}) == Fault::Reading);
  CHECK(l.fault(db::PutFirstFrame{}) == Fault::Reading);
  CHECK(l.fault(db::PutReached{}) == Fault::Reading);
  CHECK(l.fault(db::PutSighting{}) == Fault::Reading);
  CHECK(l.fault(db::PutPicture{}) == Fault::Reading);
  CHECK(l.fault(db::PutDecision{}) == Fault::Reading);
  CHECK(l.fault(db::Forget{}) == Fault::Reading);
  CHECK(l.fault(db::ChangeMemory{1, "kale", "k1", {}}) == Fault::Reading);
  CHECK(l.fault(db::Resolve{}) == Fault::Reading);
  CHECK_FALSE(l.fault(db::Checkpoint{}).has_value());  // the housekeeping's, which does nothing here
  CHECK(l.store.reading());
  CHECK_FALSE(l.store.tripped_for(k).has_value());
  // SQL itself is refused by the connection, whoever asked for it.
  CHECK_FALSE(exec(l.store.playthrough()->db, "DELETE FROM events"));
  CHECK_FALSE(exec(l.store.playthrough()->db, "CREATE TABLE more (a)"));
  CHECK_FALSE(l.fault(db::Close{}).has_value());
  CHECK_FALSE(l.store.open());
  CHECK(l.fault(db::PageQuery{db::PageQuery::What::Journeys}) == Fault::NotOpen);
}

TEST_CASE("browse: to be looked at is not to be played: the order and the times stay as they were") {
  Saves s;
  const proto::PlaythroughKey first = key_of(0, "0a1b2c3d"), second = key_of(4, "11112222");
  s.play(first, kHour);
  s.play(second, 2 * kHour);
  set_time(s.folder.live(first.slot, first.fp8), 9);
  set_time(s.folder.live(second.slot, second.fp8), 30);
  std::vector<std::int64_t> times;
  for (int look = 0; look < 3; ++look) {
    Looker l{s.cfg};
    const auto rows = l.list();
    REQUIRE(rows.size() == 2);
    CHECK(rows[0].slot == first.slot);
    CHECK_FALSE(l.fault(l.look(second)).has_value());  // the older one is opened, each time
    if (look == 0) times = {rows[0].last_played, rows[1].last_played};
    CHECK(std::abs(rows[0].last_played - times[0]) <= 1);  // by two clocks, read one after the other
    CHECK(std::abs(rows[1].last_played - times[1]) <= 1);
  }
  // A log that holds something is what was played last.
  const fs::path log = fs::path(s.folder.live(second.slot, second.fp8)).concat("-wal");
  test::write_file(log, "x");
  CHECK(live_files(s.folder).size() == 2);
  for (const LiveFile& f : live_files(s.folder)) {
    if (f.slot == second.slot) CHECK(f.changed - times[1] >= 29 * 3600);
  }
}
TEST_CASE("browse: listing and looking change no byte of any file, a log left by a crash among them") {
  Saves s;
  const proto::PlaythroughKey k = key_of(2, "0a1b2c3d"), other = key_of(5, "99990000");
  s.play(k, 3 * kHour);
  s.play(other, kHour);
  // The game stopped with rows still in the log: a copy of the file and its log, taken while they were open.
  proto::EventId placed = 0;
  {
    StoreCore store{s.cfg};
    proto::DbRequest r;
    r.op = db::Open{k, 3 * kHour + 5 * kMin, 1};
    const proto::DbResult opened = store.handle(r);
    const auto* o = std::get_if<db::Opened>(&opened.result);
    REQUIRE(o != nullptr);
    db::Append a;
    placed = o->next_event_id;
    a.event = event(placed, "PlaceEntered", 3 * kHour + 6 * kMin);
    r.op = a;
    REQUIRE(std::holds_alternative<db::Done>(store.handle(r).result));
    const fs::path live = s.folder.live(k.slot, k.fp8);
    const fs::path aside = s.dir.path() / "aside";
    fs::create_directories(aside);
    fs::copy_file(live, aside / "db");
    fs::copy_file(fs::path(live).concat("-wal"), aside / "wal");
  }
  const fs::path live = s.folder.live(k.slot, k.fp8);
  // Removed first, never overwritten: MinGW's library takes any two files for one, and refuses.
  for (const char* end : {"", "-wal", "-shm"}) fs::remove(fs::path(live).concat(end));
  fs::copy_file(s.dir.path() / "aside" / "db", live);
  fs::copy_file(s.dir.path() / "aside" / "wal", fs::path(live).concat("-wal"));

  const auto before = bytes_under(s.dir.path());
  REQUIRE(before.size() >= 3);
  std::map<std::string, fs::file_time_type> times;
  for (const auto& [name, _] : before) times[name] = fs::last_write_time(s.dir.path() / name);
  {
    Looker l{s.cfg};
    const auto rows = l.list();
    REQUIRE(rows.size() == 2);
    const auto mine = std::ranges::find(rows, k.slot, &db::SavedCharacter::slot);
    REQUIRE(mine != rows.end());
    CHECK(mine->play_ms == 3 * kHour + 6 * kMin);  // the row still in the log counts
    const proto::DbResult r = l.send(l.look(k));
    REQUIRE(std::holds_alternative<db::Opened>(r.result));
    CHECK(std::get<db::Opened>(r.result).read_at == 3 * kHour + 6 * kMin);
    l.send(db::PageQuery{db::PageQuery::What::Memories, 1});
    l.send(db::PageQuery{db::PageQuery::What::Seen, 1});
    l.send(db::PageQuery{db::PageQuery::What::Graph, 1});
    l.send(db::Checkpoint{});
    REQUIRE(std::holds_alternative<db::Opened>(l.send(l.look(other)).result));  // another, with no Close between
    l.list();
  }
  CHECK(bytes_under(s.dir.path()) == before);
  for (const auto& [name, t] : times) {
    CAPTURE(name);
    const bool same = fs::last_write_time(s.dir.path() / name) == t;  // a file time, printed, brings the time-zone
    CHECK(same);                                                      // database and Advapi32 in on MSVC (files.cpp)
  }
  // The game's next open goes on as if nobody had looked: its rows, its start backup, its next id.
  StoreCore store{s.cfg};
  proto::DbRequest r;
  r.op = db::Open{k, 3 * kHour + 7 * kMin, 1};
  const proto::DbResult again = store.handle(r);
  const auto* o = std::get_if<db::Opened>(&again.result);
  REQUIRE(o != nullptr);
  CHECK(o->rollback.kind == db::Rollback::Kind::Clean);
  CHECK_FALSE(o->restored_backup);
  CHECK(o->next_event_id == placed + 1);
}

TEST_CASE("browse: a fault met while looking trips nothing and sets no file aside") {
  Saves s;
  const proto::PlaythroughKey k = key_of(2, "0a1b2c3d");
  s.play(k, 3 * kHour);
  const fs::path live = s.folder.live(k.slot, k.fp8);
  // Garbage past the first pages: the header and the schema read, the tables do not.
  {
    std::fstream f(live, std::ios::binary | std::ios::in | std::ios::out);
    f.seekp(0, std::ios::end);
    const std::streamoff size = f.tellp();
    REQUIRE(size > 40960);
    f.seekp(8192);
    f << std::string(static_cast<std::size_t>(size - 8192), '\x5a');
  }
  const auto before = bytes_under(s.dir.path());
  Looker l{s.cfg};
  const auto rows = l.list();
  REQUIRE(rows.size() == 1);
  CHECK(rows[0].state == State::Damaged);
  CHECK(l.fault(l.look(k)).has_value());
  CHECK_FALSE(l.store.open());
  CHECK_FALSE(l.store.tripped_for(k).has_value());
  CHECK(bytes_under(s.dir.path()) == before);
}
