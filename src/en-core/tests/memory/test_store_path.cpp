// The store in the core (store_path.hpp; ARCH §9; MEM §1.5, §8.6, §9.1): the core on a simulated clock against
// en-store's StoreCore on a temporary folder, each step's requests answered in order as T9 would. The world waits for
// the open; ids come from the file; speech goes out in its step and other writes within 250 ms; a lock at open is
// retried and then leaves memory off; the rollback choice holds named chat and the writes until the player answers;
// memory off opens nothing. All data is invented.
#include <doctest.h>

#include <atomic>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "../identity/names_rig.hpp"
#include "../identity/who_rig.hpp"
#include "../snapshots.hpp"
#include "../test_files.hpp"
#include "en/core/choice.hpp"
#include "en/core/core.hpp"
#include "en/core/facts.hpp"
#include "en/core/stubs.hpp"
#include "en/store/db.hpp"
#include "en/store/files.hpp"
#include "en/store/store.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;
using nlohmann::json;
namespace db = proto::db;
namespace fs = std::filesystem;

namespace {

constexpr std::uint64_t kAccount = 76561190000000003ull;  // invented

class TempDir {
 public:
  TempDir() {
    static std::atomic<unsigned> n{0};
    path_ = fs::temp_directory_path() /
            ("en-core-store-" + std::to_string(std::random_device{}()) + "-" + std::to_string(n.fetch_add(1)));
    fs::create_directories(path_);
  }
  ~TempDir() {
    std::error_code ec;
    fs::remove_all(path_, ec);
  }
  [[nodiscard]] const fs::path& path() const { return path_; }

 private:
  fs::path path_;
};

proto::WorldSnapshot with_keeper(proto::WorldSnapshot s) {
  s.player->handle = proto::ChrHandle{1};
  s.player->hp = proto::Meter{400, 400};
  s.ui.hud = proto::HudState::Default;
  s.ui.subtitles_on = true;
  proto::Chr c;
  c.handle = proto::ChrHandle{0x500};
  c.param = 81100;
  c.dist_m = 2.0f;
  c.bearing_deg = 3.0f;
  c.hp = proto::Meter{100, 100};
  (void)s.chars.try_push_back(c);
  return s;
}

// `numbers`: the store makes numbers for the search by meaning, of a net of one number.
store::StoreCfg config(const fs::path& saves, bool pools = false, bool numbers = false) {
  store::StoreCfg c;
  if (numbers) {
    c.meaning.model = [] { return std::string("net"); };
    c.meaning.vector = [](std::string_view) { return store::Meaning::Vector{"net", "\x01"}; };
  }
  c.saves = saves;
  if (pools) c.pools = saves / "pools.sqlite";
  c.build = "test-build";
  c.wall = [] { return std::int64_t{1764201600}; };
  c.mono_ms = [] { return std::uint64_t{0}; };
  c.free_bytes = [](const fs::path&) -> std::optional<std::uint64_t> { return 10ull << 30; };
  c.busy_timeout_ms = 20;
  return c;
}

// A session: the core, the stubs' speech, and the store answering every request in order. `play` is the save's play
// time at the first snapshot.
struct Session {
  explicit Session(const fs::path& saves, proto::Pt play = 600000, bool attach = true, bool pools = false,
                   bool numbers = false)
      : store(config(saves, pools, numbers)), play0(play) {
    REQUIRE(core.load_content(content_with_overrides(), Realm::Eval).empty());
    if (attach) (void)feed(CoreInput{CoreInput::Account{kAccount, "newest"}});
  }
  stubs::StubSpeech speech;
  Core core{speech.parts()};
  store::StoreCore store;
  bool answering = true;  // the store answers at once; off, requests wait in `pending`
  std::vector<proto::DbRequest> pending;
  std::vector<proto::DbRequest> sent;  // every request, in order
  std::vector<std::vector<proto::DbRequest>> per_step;
  std::vector<proto::Toast> toasts;
  std::vector<Outputs::Forgot> forgot;  // how each Forget ended
  Mono t = 0;
  proto::Pt play0;
  Outputs last;

  Outputs feed(CoreInput in) {
    Outputs o = core.step(std::move(in), t);
    per_step.push_back(o.db);
    for (const proto::Toast& x : o.ui.toasts) {
      if (std::none_of(toasts.begin(), toasts.end(), [&](const proto::Toast& y) { return y.id == x.id; })) {
        toasts.push_back(x);
      }
    }
    for (const proto::LlmRequest& r : o.requests) {
      if (r.id >= kMemoryRequests) memory_id = r.id;
      if (r.id >= kOwnLineRequests && r.id < kMemoryRequests) own_id = r.id;
    }
    forgot.insert(forgot.end(), o.forgot.begin(), o.forgot.end());
    for (proto::DbRequest& r : o.db) {
      sent.push_back(r);
      pending.push_back(r);
    }
    if (answering) answer();
    last = o;
    return o;
  }
  void answer() {
    while (!pending.empty()) {
      std::vector<proto::DbRequest> now = std::move(pending);
      pending.clear();
      for (const proto::DbRequest& r : now) (void)feed_result(store.handle(r));
    }
  }
  Outputs feed_result(proto::DbResult r) { return feed(CoreInput{std::move(r)}); }
  std::string region;  // where the two stand, as the core's own key; empty: no place read
  proto::WorldSnapshot snap() const {
    proto::WorldSnapshot w = with_keeper(test::world(t, static_cast<std::uint64_t>(play0 + static_cast<proto::Pt>(t))));
    if (alone) w.chars.clear();
    if (row && !w.chars.empty()) w.chars[0].param = *row;
    w.player->ng_lvl = ng;
    if (!region.empty()) {
      proto::Place place;
      place.region = proto::RegionKey::from(region).value();
      w.place = place;
    }
    w.clock = clock;
    if (gear) w.player->gear = *gear;
    if (!fallen.empty()) {
      proto::FlagFrame f;
      f.watch_version = core.watch_list().version;
      f.valid.set();
      const Catalogue& cat = core.knowledge().catalogue();
      const auto x = std::find_if(cat.flags.begin(), cat.flags.end(), [&](const CatalogueFlag& c) { return c.alias == fallen; });
      const auto& ids = core.watch_list().ids;
      REQUIRE(x != cat.flags.end());
      if (const auto at = std::find(ids.begin(), ids.end(), x->id); at != ids.end()) f.bits.set(at - ids.begin());
      w.flags = f;
    }
    return w;
  }
  bool alone = false;               // the Lantern-Keeper isn't there yet
  std::optional<decltype(proto::Chr::param)> row;  // of another who stands there in the Lantern-Keeper's place
  std::optional<proto::Gear> gear;  // the Tarnished's, in every snapshot
  std::string fallen;               // the one flag set in every snapshot, by its alias; empty: none read
  Game game;                        // answers for the names, where a test gives the tables
  std::optional<proto::Clock> clock;  // the game's, in every snapshot
  std::uint8_t ng = 0;  // the game's count of journeys done
  void world(int snapshots) {
    for (int i = 0; i < snapshots; ++i) {
      t += 250;
      proto::WorldSnapshot w = snap();
      w.new_text = game.next.new_text;
      w.new_params = game.next.new_params;
      game.next = proto::WorldSnapshot{};
      const Outputs o = feed(in(w));
      if (!game.texts.empty()) game.take(o.game);
      if (o.ui.page && o.ui.page->kind == proto::PageKind::Speech) {
        t += 10;
        (void)feed(CoreInput{proto::UiEvent{proto::UiEvent::PageShown{o.ui.page->id, t}}});
      }
    }
  }
  void boot() {
    (void)feed(in(data_ready()));
    (void)feed(CoreInput{proto::NetHealth{true}});
    (void)feed(in(playthrough_ready()));
  }
  // The talk key, a line, and its reply shown.
  void talk(const std::string& line, const std::string& reply) {
    (void)feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
    const Outputs o = feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{line}}});
    REQUIRE(o.requests.size() == 1);
    proto::LlmEvent d;
    d.kind = proto::EventKind::Delta;
    d.id = o.requests[0].id;
    d.text = reply;
    (void)feed(CoreInput{d});
    proto::LlmEvent e;
    e.kind = proto::EventKind::Ended;
    e.id = d.id;
    e.chat = proto::ChatResult{};
    (void)feed(CoreInput{e});
    world(20);
  }
  void leave() {
    t += 250;
    (void)feed(in(test::title(t)));
  }
  // A talk long enough to be remembered, ended by travel, and ten calm seconds: the memory call asked, by its id.
  proto::RequestId memory_asked() {
    talk("Is the lamp yours?", "Hm. It keeps me as I keep it.");
    talk("And who lit it?", "Nobody asked me that before.");
    t += 250;
    (void)feed(in(loading(t)));
    for (int i = 0; i < 100 && !memory_id; ++i) world(1);
    REQUIRE(memory_id.has_value());
    REQUIRE(core.memory_busy());
    return *memory_id;
  }
  void memory_reply(proto::RequestId id, const json& feeling = nullptr, int delta = 0) {
    proto::LlmEvent e;
    e.kind = proto::EventKind::Ended;
    e.id = id;
    e.chat = proto::ChatResult{};
    e.chat->text = json{{"summary", "The Tarnished asked after the lamp."},
                        {"keep", json::array()},
                        {"keepsakes", json::array()},
                        {"told_name", nullptr},
                        {"disposition_delta", delta},
                        {"feeling", feeling}}
                       .dump();
    (void)feed(CoreInput{e});
  }
  [[nodiscard]] std::ptrdiff_t commits() const {
    return std::count_if(sent.begin(), sent.end(), [](const proto::DbRequest& r) {
      return std::holds_alternative<db::CommitJournal>(r.op);
    });
  }
  std::optional<proto::RequestId> memory_id;  // the newest memory call's
  std::optional<proto::RequestId> own_id;     // the newest call's for a line of their own
  [[nodiscard]] bool toasted(std::string_view text) const {
    return std::any_of(toasts.begin(), toasts.end(), [&](const proto::Toast& x) { return x.text == text; });
  }
};

fs::path live_of(const fs::path& saves, const proto::PlaythroughKey& k) {
  return store::save_folder(saves, k.steamid64).live(k.slot, k.fp8);
}

proto::PlaythroughKey the_key() { return playthrough_key(kAccount, 3, "Vessel", 5, 2); }

std::string one(const store::Db& d, const std::string& sql) {
  auto s = store::Stmt::prepare(d, sql);
  if (!s) return "<error>";
  auto r = s->step();
  if (!r || !*r || s->null(0)) return "";
  return s->text(0);
}

}  // namespace

TEST_CASE("store path: the key is MEM §8.3's: the name hashed, never kept; a gift unread is 0xFF") {
  const proto::PlaythroughKey k = the_key();
  CHECK(k.fp8.size() == 8);
  CHECK(k.name_hash.size() == 64);
  CHECK(k.name_hash.find("Vessel") == std::string::npos);
  CHECK(playthrough_key(kAccount, 3, "Vessel", 5, 2) == k);  // stable
  CHECK(playthrough_key(kAccount, 4, "Vessel", 5, 2).fp8 != k.fp8);
  CHECK(playthrough_key(kAccount, 3, "Vessel", 5, 0xFF).fp8 != k.fp8);
  CHECK(playthrough_key(kAccount, 3, "Vessel", 5, 0xFF).name_hash == k.name_hash);
  CHECK(playthrough_key(kAccount + 1, 3, "Vessel", 5, 2).fp8 != k.fp8);
}

TEST_CASE("store path: the world waits for Opened; speech goes out in its step; the file holds the conversation") {
  TempDir dir;
  Session s(dir.path() / "saves");
  s.answering = false;
  s.boot();
  s.world(4);
  CHECK(s.core.state().phase == Phase::Playthrough);  // Open sent, no answer yet
  REQUIRE(!s.sent.empty());
  CHECK(std::holds_alternative<db::Open>(s.sent.front().op));
  CHECK(std::get<db::Open>(s.sent.front().op).key == the_key());
  CHECK(std::get<db::Open>(s.sent.front().op).account_pick == "newest");  // MEM §8.2's reason, for the file's meta
  s.answering = true;
  s.answer();
  CHECK(s.core.state().phase == Phase::InWorld);
  CHECK(s.core.store().mode() == StorePath::Mode::Open);
  s.world(30);
  REQUIRE(s.core.state().gate_open);
  s.talk("Is the lamp yours?", "Hm. It keeps me as I keep it.");
  // The Tarnished's line went out in the step that committed it.
  bool same_step = false;
  for (const auto& step : s.per_step) {
    for (const proto::DbRequest& r : step) {
      if (const auto* a = std::get_if<db::Append>(&r.op); a != nullptr && a->event.kind == "PlayerSaid") {
        same_step = true;
        CHECK(a->event.text == "Is the lamp yours?");
        CHECK(a->event.conv_id.has_value());
      }
    }
  }
  CHECK(same_step);
  s.t += 250;
  (void)s.feed(in(loading(s.t)));  // travel ends the conversation
  s.world(4);
  // The meeting is folded live, in RAM and into the facts written with it (below).
  REQUIRE(s.core.store().facts().count("lantern_keeper") == 1);
  CHECK(fact_number(s.core.store().facts().at("lantern_keeper"), fact::kMetCount) == std::optional<std::int64_t>(1));
  s.leave();
  CHECK(s.core.store().mode() == StorePath::Mode::Off);
  auto d = store::Db::open(live_of(dir.path() / "saves", the_key()), store::FileKind::Playthrough, false);
  REQUIRE(d.has_value());
  CHECK(one(*d, "SELECT count(*) FROM conversations") == "1");
  CHECK(one(*d, "SELECT persona || ':' || end_reason FROM conversations") == "lantern_keeper:travel");
  CHECK(one(*d, "SELECT text FROM events WHERE kind = 'PlayerSaid'") == "Is the lamp yours?");
  CHECK(one(*d, "SELECT text FROM events WHERE kind = 'NpcSaid'") == "Hm. It keeps me as I keep it.");
  CHECK(one(*d, "SELECT json_array_length(payload, '$.pages') FROM events WHERE kind = 'NpcSaid'") == "2");
  // Nothing of the talk or of the place was a subject key, so the reply stores none.
  CHECK(one(*d, "SELECT json_extract(payload, '$.keys') FROM events WHERE kind = 'NpcSaid'") == "");
  // The end carries the core's own word, its counts and the stage. The persona perceived it directly, so its meeting
  // is folded (the audience rows are en-store's own to read: MEM §1.3's grep).
  CHECK(one(*d, "SELECT json_extract(payload, '$.reason') FROM events WHERE kind = 'ConversationEnded'") == "travel");
  CHECK(one(*d, "SELECT json_extract(payload, '$.stage') FROM events WHERE kind = 'ConversationEnded'") != "");
  CHECK(one(*d, "SELECT value FROM npc_facts WHERE persona = 'lantern_keeper' AND key = 'met_count'") == "1");
  // The loading screen that ended it hides the player: it is dated as they last stood, never at play time 0, which
  // would tell the persona that a long while has passed (journal.cpp).
  CHECK(one(*d, "SELECT ended_pt > started_pt FROM conversations") == "1");
  CHECK(one(*d, "SELECT value = (SELECT ended_pt FROM conversations) FROM npc_facts WHERE persona = 'lantern_keeper' "
                "AND key = 'last_met_pt'") == "1");
  // The keeper's one knowledge line was chosen for block 7 (proposal 0006 §5), and the conversation's row says so by
  // the unit's id and certainty, never by its text: the memory job reads the text from the content. (This core runs
  // on stub templates; the shipped block 7 is in the prompt goldens.)
  CHECK(one(*d, "SELECT count(*) FROM conversations, json_each(conversations.shown_context) AS c "
                "WHERE json_extract(c.value, '$.unit') = 'crossroads' AND json_extract(c.value, '$.certainty') = 'fact'") ==
        "1");
  CHECK(one(*d, "SELECT instr(shown_context, 'Four roads') FROM conversations") == "0");
}

TEST_CASE("store path: a turn's keys reach its reply's NpcSaid through the core (O202; proposal 0010 §2.3)") {
  TempDir dir;
  Session s(dir.path() / "saves");
  s.region = "limgrave";
  s.boot();
  s.world(30);
  REQUIRE(s.core.state().gate_open);
  s.talk("Is the lamp yours?", "Hm. It keeps me as I keep it.");
  s.t += 250;
  (void)s.feed(in(loading(s.t)));
  s.world(4);
  s.leave();
  auto d = store::Db::open(live_of(dir.path() / "saves", the_key()), store::FileKind::Playthrough, false);
  REQUIRE(d.has_value());
  // What the talk is about (O283), not the turn's whole situation: the region the two stand in is no part of it.
  CHECK(one(*d, "SELECT json_extract(payload, '$.keys') FROM events WHERE kind = 'NpcSaid'") == "");
}

TEST_CASE("store path: a reply keeps the subjects its talk touched, never where the two stand or who is by (O283)") {
  TempDir dir;
  Session s(dir.path() / "saves");
  REQUIRE(s.core.load_content(pilot_content(), Realm::Eval).empty());
  s.region = "limgrave";
  s.row = 81200;  // Kalé, who has a library to speak from
  s.boot();
  s.world(30);
  s.talk("What of Godrick?", "I keep out of his way.");
  s.t += 250;
  (void)s.feed(in(loading(s.t)));
  s.world(4);
  s.leave();
  auto d = store::Db::open(live_of(dir.path() / "saves", the_key()), store::FileKind::Playthrough, false);
  REQUIRE(d.has_value());
  const std::string kept = one(*d, "SELECT json_extract(payload, '$.keys') FROM events WHERE kind = 'NpcSaid'");
  CAPTURE(kept);
  CHECK(kept.find("\"npc:godrick\"") != std::string::npos);
  CHECK(kept.find("\"region:limgrave\"") == std::string::npos);
  CHECK(kept.find("\"npc:kale\"") == std::string::npos);
}

TEST_CASE("store path: the next session's chat box opens on the file's lines, above its own (proposal 0012 §3.3)") {
  using Who = proto::HistoryLine::Who;
  TempDir dir;
  {
    Session s(dir.path() / "saves");
    s.clock = proto::Clock{6, 5};
    s.boot();
    s.world(30);
    REQUIRE(s.core.state().gate_open);
    s.talk("Is the lamp yours?", "Hm. It keeps me as I keep it.");
    const std::vector<proto::HistoryLine>& now = s.last.ui.chat.history;
    REQUIRE(now.size() == 2);
    CHECK_FALSE(now[0].earlier);
    s.leave();
  }
  Session s(dir.path() / "saves", 700000);
  s.boot();
  s.world(30);
  REQUIRE(s.core.state().gate_open);
  (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
  const std::vector<proto::HistoryLine>& h = s.last.ui.chat.history;
  REQUIRE(h.size() == 2);
  CHECK(h[0].who == Who::Tarnished);
  CHECK(h[0].text == "Is the lamp yours?");
  CHECK(h[0].to == std::optional<Who>{Who::Npc});
  CHECK(h[0].listener == "Lantern-Keeper");
  CHECK(h[0].time == std::optional<proto::Clock>{proto::Clock{6, 5}});
  CHECK(h[0].earlier);
  CHECK(h[1].who == Who::Npc);
  CHECK(h[1].speaker == "Lantern-Keeper");
  CHECK(h[1].text == "Hm. It keeps me as I keep it.");
  CHECK(h[1].to == std::optional<Who>{Who::Tarnished});
  CHECK(h[1].earlier);
}

TEST_CASE("store path: a talk cut short by the title, with no loading screen between, has its end in the file") {
  TempDir dir;
  Session s(dir.path() / "saves");
  s.boot();
  s.world(30);
  s.talk("Is the lamp yours?", "Hm. It keeps me as I keep it.");
  s.leave();
  REQUIRE(s.core.state().phase == Phase::Title);
  CHECK(s.core.store().mode() == StorePath::Mode::Off);
  CHECK(std::count_if(s.sent.begin(), s.sent.end(),
                      [](const proto::DbRequest& r) { return std::holds_alternative<db::Close>(r.op); }) == 1);
  auto d = store::Db::open(live_of(dir.path() / "saves", the_key()), store::FileKind::Playthrough, false);
  REQUIRE(d.has_value());
  CHECK(one(*d, "SELECT persona || ':' || end_reason FROM conversations") == "lantern_keeper:dormant");
  CHECK(one(*d, "SELECT ended_pt > started_pt FROM conversations") == "1");
  CHECK(one(*d, "SELECT count(*) FROM events WHERE kind = 'ConversationEnded'") == "1");
  CHECK(one(*d, "SELECT json_array_length(shown_context) FROM conversations") == "1");
}

TEST_CASE("store path: the chat box opened and closed without a word leaves the last talk what it was") {
  for (const bool memory : {true, false}) {
    CAPTURE(memory);
    TempDir dir;
    Session s(dir.path() / "saves");
    Behaviour b = s.core.behaviour();
    b.features.memory = memory;
    (void)s.core.set_behaviour(b);
    s.boot();
    s.world(30);
    const auto open = [&] {
      (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
      s.world(4);
    };
    const auto shut = [&] {
      (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Close{proto::CloseReason::Escape, "", {}}}});
      s.world(8);
    };
    s.talk("Is the lamp yours?", "Hm. It keeps me as I keep it.");
    shut();
    open();
    shut();
    open();
    REQUIRE(s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"And who lit it?"}}}).requests.size() == 1);
    REQUIRE(s.speech.prompt.earlier.size() == 2);
    CHECK(s.speech.prompt.earlier[0].text == "Is the lamp yours?");
    CHECK(s.speech.prompt.earlier[1].text == "Hm. It keeps me as I keep it.");
    const std::vector<std::string>& facts = s.speech.prompt.facts;
    CHECK(std::find(facts.begin(), facts.end(), "You have never spoken with this Tarnished.") == facts.end());
  }
}

TEST_CASE("store path: a talk the title cuts short keeps the stage they were at, and what was known in it") {
  TempDir dir;
  std::vector<ContentFile> files = content_with_overrides();
  for (ContentFile& f : files) {
    if (f.path == "personas/lantern_keeper.toml") {
      f.text += "\n[[stages]]\nid = \"later\"\nwhen = \"flag('boss.godrick')\"\nroad = \"The castle's lord has fallen.\"\n"
                "at = \"limgrave\"\nstate = \"awake\"\nwhere = \"beside the lamp\"\nmood = \"calm\"\n"
                "gist = \"You have heard the castle is quiet.\"\n";
    }
  }
  for (const bool loads : {true, false}) {  // a loading screen between, as the game shows, or none read
    CAPTURE(loads);
    const fs::path saves = dir.path() / (loads ? "a" : "b");
    Session s(saves);
    REQUIRE(s.core.load_content(files, Realm::Eval).empty());
    s.fallen = "boss.godrick";
    s.boot();
    s.world(30);
    s.talk("Is the lamp yours?", "Hm. It keeps me as I keep it.");
    if (loads) {
      s.t += 250;
      (void)s.feed(in(loading(s.t)));
    }
    s.leave();
    REQUIRE(s.core.state().phase == Phase::Title);
    auto d = store::Db::open(live_of(saves, the_key()), store::FileKind::Playthrough, false);
    REQUIRE(d.has_value());
    const std::string end = "SELECT payload ->> '$.stage' FROM events WHERE kind = 'ConversationEnded'";
    CHECK(one(*d, end) == "later");
    CHECK(one(*d, "SELECT json_array_length(payload, '$.known') > 0 FROM events WHERE kind = 'ConversationEnded'") == "1");
    const auto keeper = s.core.directory().find("lantern_keeper");
    REQUIRE(keeper.has_value());
    CHECK(s.core.known_view().personas[*keeper].stage == 0);  // and the next character's story starts unread
  }
}

TEST_CASE("store path: at the next meeting they remember the Tarnished in other armour, with another weapon") {
  TempDir dir;
  const auto start = [](Session& s, std::uint32_t chest, std::uint32_t weapon) {
    s.gear.emplace();
    s.gear->chest = chest;
    s.gear->right_weapon = weapon;
    s.game.texts = {{11, 9000100, "Reed-cutter"}, {11, 9100000, "Eel Spear"}, {12, 510100, "Ferryman's Coat"},
                    {12, 520100, "Weir Mail"}};
    NameTables tables{{7}, std::uint8_t{1}};
    tables.items[static_cast<std::size_t>(proto::ItemKind::Weapon)] = {11};
    tables.items[static_cast<std::size_t>(proto::ItemKind::Armour)] = {12};
    s.core.set_name_tables(tables);
    s.boot();
    s.world(30);
    REQUIRE(s.core.state().gate_open);
    // The box opens, and what is remembered is read, a second before the first line is typed.
    (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
    s.world(4);
  };
  {
    Session s(dir.path() / "saves");
    start(s, 510100, 9000100);
    s.talk("Is the lamp yours?", "Hm. It keeps me as I keep it.");
    CHECK(s.speech.prompt.scene.before.empty());  // a first meeting
    s.leave();
  }
  {
    Session s(dir.path() / "saves", 700000);
    start(s, 520100, 9000103);  // other armour; the same weapon, three levels up
    s.talk("Is it still burning?", "It is.");
    CHECK(s.speech.prompt.scene.before == "in other armour");
    s.leave();
  }
  Session s(dir.path() / "saves", 800000);
  start(s, 520100, 9100000);
  s.talk("And now?", "Still.");
  CHECK(s.speech.prompt.scene.tarnished.find("in Weir Mail, carrying Eel Spear") != std::string::npos);
  CHECK(s.speech.prompt.scene.before == "carrying another weapon");
}

TEST_CASE("store path: what a talk left it feeling is kept with the journal, and is there at the next meeting") {
  TempDir dir;
  const std::string felt = "I am uneasy, for nobody had asked me that before.";
  {
    Session s(dir.path() / "saves");
    s.boot();
    s.world(30);
    s.memory_reply(s.memory_asked(), felt);
    s.world(4);
    CHECK(s.commits() == 1);
    s.leave();
  }
  auto d = store::Db::open(live_of(dir.path() / "saves", the_key()), store::FileKind::Playthrough, false);
  REQUIRE(d.has_value());
  CHECK(one(*d, "SELECT feeling FROM npc_journal") == felt);
  Session s(dir.path() / "saves", 700000);
  s.boot();
  s.world(30);
  (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
  s.world(4);
  const MemoryBundle* b = s.core.store().bundle("lantern_keeper");
  REQUIRE(b != nullptr);
  REQUIRE(b->journal.has_value());
  CHECK(b->journal->feeling == felt);
}

TEST_CASE("store path: what they were asked and answered on is not brought up again in a later talk, unless asked") {
  // The keeper's file with one invented unit on a thing the encyclopedia has a record of.
  std::vector<ContentFile> files = content_with_overrides();
  bool added = false;
  for (ContentFile& f : files) {
    if (f.path != "knowledge/npcs/lantern_keeper.toml") continue;
    f.text += "\n[[segment]]\nid = \"roofs\"\nwhen = [\"true\"]\ncertainty = \"fact\"\n"
              "topics = [\"churches\", \"roofs\"]\ntext = \"An invented line of roofs that let the rain in.\"\n";
    added = true;
  }
  REQUIRE(added);
  TempDir dir;
  proto::Pt play = 600000;
  // One session: a talk of `lines`, and what block 8 said at its last line of what was talked through before.
  const auto session = [&](const std::vector<std::string>& lines) {
    Session s(dir.path() / "saves", play);
    play += 100000;
    const auto refused = s.core.load_content(files, Realm::Eval);
    REQUIRE_MESSAGE(refused.empty(), describe(refused.front()));
    s.boot();
    s.world(30);
    REQUIRE(s.core.state().gate_open);
    (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
    s.world(4);
    for (const std::string& line : lines) s.talk(line, "So they say.");
    const std::vector<std::string> out = s.speech.prompt.settled;
    s.leave();
    return out;
  };
  using Titles = std::vector<std::string>;
  CHECK(session({"I slept in one of the churches.", "A cold night."}).empty());  // named, and nothing asked of it
  CHECK(session({"Who built the churches?", "A cold night."}).empty());          // of this talk: it stands above
  CHECK(session({"Good evening."}) == Titles{"Churches"});
  CHECK(session({"Who built the churches, then?", "And after?"}).empty());  // asked again: open for this talk
  CHECK(session({"Good evening."}) == Titles{"Churches"});                  // through a talk that never came to it
}

TEST_CASE("store path: a knowledge line the talk touches is chosen from the Tarnished's line, and recorded as shown") {
  // The keeper's file with one invented topic unit more (proposal 0006 §5; MEM §5.4).
  std::vector<ContentFile> files = content_with_overrides();
  bool added = false;
  for (ContentFile& f : files) {
    if (f.path != "knowledge/npcs/lantern_keeper.toml") continue;
    f.text += "\n[[segment]]\nid = \"moths\"\nwhen = [\"true\"]\ncertainty = \"rumour\"\ntopics = [\"moth\", \"wick\"]\n"
              "text = \"An invented line of moths at the wick.\"\n";
    added = true;
  }
  REQUIRE(added);
  const auto shown_after = [&](const std::string& line) {
    TempDir dir;
    Session s(dir.path() / "saves");
    REQUIRE(s.core.load_content(files, Realm::Eval).empty());
    s.boot();
    s.world(30);
    REQUIRE(s.core.state().gate_open);
    s.talk(line, "Hm.");
    s.t += 250;
    (void)s.feed(in(loading(s.t)));
    s.world(4);
    s.leave();
    auto d = store::Db::open(live_of(dir.path() / "saves", the_key()), store::FileKind::Playthrough, false);
    REQUIRE(d.has_value());
    return one(*d, "SELECT group_concat(json_extract(c.value, '$.unit') || ':' || json_extract(c.value, '$.certainty'), ' ') "
                   "FROM conversations, json_each(conversations.shown_context) AS c "
                   "WHERE json_extract(c.value, '$.unit') IS NOT NULL");
  };
  CHECK(shown_after("A cold night.") == "crossroads:fact");
  CHECK(shown_after("Do the moths trouble your lamp?") == "crossroads:fact moths:rumour");
}

TEST_CASE("store path: a memory term reads the facts as they stood when the conversation opened (proposal 0008)") {
  // The keeper's file with one invented unit it tells only one it has spoken with before.
  std::vector<ContentFile> files = content_with_overrides();
  bool added = false;
  for (ContentFile& f : files) {
    if (f.path != "knowledge/npcs/lantern_keeper.toml") continue;
    f.text += "\n[[segment]]\nid = \"moths\"\nwhen = [\"met >= 1\"]\ncertainty = \"rumour\"\ntopics = [\"moth\", \"wick\"]\n"
              "text = \"An invented line of moths at the wick.\"\n";
    added = true;
  }
  REQUIRE(added);
  TempDir dir;
  Session s(dir.path() / "saves");
  REQUIRE(s.core.load_content(files, Realm::Eval).empty());
  s.boot();
  s.world(30);
  REQUIRE(s.core.state().gate_open);
  // A first talk: nothing is remembered, and the unit stays shut though its topic is named.
  s.talk("Do the moths trouble your lamp?", "Hm.");
  s.t += 250;
  (void)s.feed(in(loading(s.t)));  // a loading screen ends the conversation
  s.world(4);
  // A later talk, past the ten minutes that would make the two one occasion: they have spoken once before.
  s.world(11 * 60 * 4);
  s.talk("And the moths, still?", "Hm.");
  s.t += 250;
  (void)s.feed(in(loading(s.t)));
  s.world(4);
  s.leave();
  auto d = store::Db::open(live_of(dir.path() / "saves", the_key()), store::FileKind::Playthrough, false);
  REQUIRE(d.has_value());
  const auto shown = [&](const char* which) {
    return one(*d, std::string("SELECT group_concat(json_extract(c.value, '$.unit'), ' ') FROM conversations, "
                               "json_each(conversations.shown_context) AS c WHERE json_extract(c.value, '$.unit') IS NOT NULL "
                               "AND conversations.id = (SELECT ") + which + "(id) FROM conversations)");
  };
  REQUIRE(one(*d, "SELECT count(*) FROM conversations") == "2");
  CHECK(shown("min") == "crossroads");
  CHECK(shown("max") == "crossroads moths");
}

TEST_CASE("store path: a reply's pages end where their text does, counted as SQLite counts it (code points)") {
  // The trim cuts a reply across the cut at its last kept page's end with SQLite's substr() (MEM §9.6's T1), so each
  // end, the first page's included, is the text's length in code points to that page: an accent counts once.
  TempDir dir;
  Session s(dir.path() / "saves");
  s.boot();
  s.world(30);
  REQUIRE(s.core.state().gate_open);
  s.talk("Is the lamp yours?", "Hé. It keeps me as I keep it.");
  s.leave();
  auto d = store::Db::open(live_of(dir.path() / "saves", the_key()), store::FileKind::Playthrough, false);
  REQUIRE(d.has_value());
  const std::string said = " FROM events WHERE kind = 'NpcSaid'";
  REQUIRE(one(*d, "SELECT json_array_length(payload, '$.pages')" + said) == "2");
  CHECK(one(*d, "SELECT json_extract(payload, '$.pages[0].end')" + said) == "3");
  CHECK(one(*d, "SELECT substr(text, 1, json_extract(payload, '$.pages[0].end'))" + said) == "Hé.");
  CHECK(one(*d, "SELECT json_extract(payload, '$.pages[1].end') = length(text)" + said) == "1");
}

TEST_CASE("store path: other writes are coalesced and go out within 250 ms; speech takes the queue with it") {
  StorePath p;
  p.attach(kAccount);
  p.open(the_key(), 600000, 1, 0);
  std::vector<proto::DbRequest> out;
  p.pump(0, out);
  (void)p.on_result(proto::DbResult{out[0].seq, db::Opened{}});
  out.clear();
  p.pump(0, out);
  (void)p.on_result(proto::DbResult{out[0].seq, db::FoldEvents{1, {}}});
  REQUIRE(p.mode() == StorePath::Mode::Open);
  auto pack = load_content(content_with_overrides());
  REQUIRE(pack.has_value());
  Predicates predicates;
  const Directory cast = Directory::build(std::move(*pack), Realm::Eval, predicates);
  augur::Event place;
  place.kind = augur::PlaceEntered{6100, std::nullopt};
  place.event_class = augur::Class::P;
  place.t_play_ms = 610000;
  out.clear();
  p.write({place}, cast, nullptr, 100);
  p.pump(100, out);
  CHECK(out.empty());  // 100 ms after the last flush: held
  p.pump(249, out);
  CHECK(out.empty());
  p.pump(250, out);
  REQUIRE(out.size() == 1);  // at 250 ms it goes
  CHECK(std::get<db::Append>(out[0].op).event.payload == R"({"place_id":6100,"prev":null})");
  // A later place, then speech in the same step: both go at once, in order.
  out.clear();
  p.write({place}, cast, nullptr, 300);
  Commit started;
  started.kind = Commit::Kind::Started;
  started.conv = 1;
  started.persona = "lantern_keeper";
  p.commit(started, nullptr, cast, nullptr, 611000);
  p.pump(300, out);
  REQUIRE(out.size() == 3);
  CHECK(std::holds_alternative<db::Append>(out[0].op));
  CHECK(std::holds_alternative<db::ConvOpen>(out[1].op));
  CHECK(std::get<db::ConvOpen>(out[1].op).row.id == 1);
  CHECK(std::holds_alternative<db::Bundle>(out[2].op));  // MEM §4.1: the persona's bundle, for the first turn
}

TEST_CASE("store path: a decision call's row goes for the open journey: its wire format for the model, rules for the rules") {
  // ARCH §11.8; db::PutDecision. Nothing is sent before the file is open.
  StorePath p;
  proto::DecisionPick pick;
  pick.key = "B";
  pick.by = proto::DecidedBy::Model;
  pick.probabilities = {{"A", 0.1}, {"B", 0.9}};
  pick.latency = std::chrono::milliseconds(640);
  pick.prompt_hash = "00ff00ff00ff00ff";
  pick.task = "player_addressee";
  pick.option_keys = {"A", "B"};
  CHECK_FALSE(p.decision(pick, 610000));
  p.attach(kAccount);
  p.open(the_key(), 600000, 1, 0);
  std::vector<proto::DbRequest> out;
  p.pump(0, out);
  (void)p.on_result(proto::DbResult{out[0].seq, db::Opened{}});
  out.clear();
  p.pump(0, out);
  (void)p.on_result(proto::DbResult{out[0].seq, db::FoldEvents{1, {}}});
  REQUIRE(p.mode() == StorePath::Mode::Open);
  out.clear();
  CHECK(p.decision(pick, 610000));
  proto::DecisionPick rules = pick;
  rules.by = proto::DecidedBy::Rules;
  rules.key = "A";
  rules.probabilities.clear();
  CHECK(p.decision(rules, 611000));
  proto::DecisionPick typed = pick;  // ARCH §11.8: System One's typed question answered it
  typed.via = proto::DecisionVia::SystemOne;
  CHECK(p.decision(typed, 612000));
  proto::DecisionPick typed_ruled = rules;  // the rules' pick says rules, whatever went first
  typed_ruled.via = proto::DecisionVia::SystemOne;
  CHECK(p.decision(typed_ruled, 613000));
  p.pump(250, out);
  REQUIRE(out.size() == 4);
  const auto& model = std::get<db::PutDecision>(out[0].op);
  CHECK(model.journey == 1);
  CHECK(model.pt == 610000);
  CHECK(model.task == "player_addressee");
  CHECK_FALSE(model.subject.has_value());
  CHECK(model.options == std::vector<std::string>{"A", "B"});
  CHECK(model.chosen == "B");
  REQUIRE(model.confidence.has_value());
  CHECK(*model.confidence == doctest::Approx(0.9));
  CHECK(model.backend == "chat");
  CHECK(model.latency_ms == 640);
  CHECK(model.prompt_hash == "00ff00ff00ff00ff");
  const auto& ruled = std::get<db::PutDecision>(out[1].op);
  CHECK(ruled.backend == "rules");
  CHECK(ruled.chosen == "A");
  CHECK_FALSE(ruled.confidence.has_value());
  CHECK(std::get<db::PutDecision>(out[2].op).backend == "system_one");
  CHECK(std::get<db::PutDecision>(out[3].op).backend == "rules");
  CHECK_FALSE(out[0].speech());
}

TEST_CASE("store path: a reply's NpcSaid carries its turn's keys (O202; MEM §2.3), and none when the turn had none") {
  StorePath p;
  p.attach(kAccount);
  p.open(the_key(), 600000, 1, 0);
  std::vector<proto::DbRequest> out;
  p.pump(0, out);
  (void)p.on_result(proto::DbResult{out[0].seq, db::Opened{}});
  out.clear();
  p.pump(0, out);
  (void)p.on_result(proto::DbResult{out[0].seq, db::FoldEvents{1, {}}});
  REQUIRE(p.mode() == StorePath::Mode::Open);
  auto pack = load_content(content_with_overrides());
  REQUIRE(pack.has_value());
  Predicates predicates;
  const Directory cast = Directory::build(std::move(*pack), Realm::Eval, predicates);
  const auto keeper = cast.find("lantern_keeper");
  REQUIRE(keeper.has_value());
  const augur::ActorRef partner{augur::ActorRef::Kind::Persona, proto::ChrHandle{}, static_cast<std::uint32_t>(*keeper),
                                0};
  std::string tod;  // the last Append's
  const auto said = [&](std::vector<std::string> keys, proto::ReplyId reply,
                        std::optional<proto::Clock> clock = std::nullopt) {
    Commit c;
    c.kind = Commit::Kind::NpcSaid;
    c.conv = 1;
    c.reply = reply;
    c.persona = "lantern_keeper";
    c.text = "Hm.";
    c.keys = std::move(keys);
    augur::NpcSaid e;
    e.speaker = partner;
    e.to = augur::ActorRef::player();
    e.text = std::make_shared<const std::string>(c.text);
    e.conv = 1;
    e.pages = 1;
    augur::Event ev;
    ev.kind = std::move(e);
    ev.event_class = augur::Class::P;
    ev.subject = partner;
    ev.object = augur::ActorRef::player();
    ev.t_play_ms = 611000;
    out.clear();
    p.commit(c, &ev, cast, nullptr, 611000, clock);
    p.pump(300, out);
    for (const proto::DbRequest& r : out) {
      if (const auto* a = std::get_if<db::Append>(&r.op)) {
        tod = a->event.tod;
        return json::parse(a->event.payload);
      }
    }
    return json();
  };
  const json with = said({"q:lamp", "npc:wren"}, 1);
  REQUIRE(with.is_object());
  CHECK(with["keys"] == json::array({"q:lamp", "npc:wren"}));
  const json without = said({}, 2);
  REQUIRE(without.is_object());
  CHECK_FALSE(without.contains("keys"));
  CHECK(tod.empty());  // no clock read: no tod
  // Proposal 0012 §3.2: the line's game time, as the chat box's history shows it.
  (void)said({}, 3, proto::Clock{6, 5});
  CHECK(tod == "06:05");
}

TEST_CASE("store path: the open's lines reach the core once the timeline is settled, never with a choice waiting") {
  // Proposal 0012 §3.3: the chat box's history from the file.
  db::Opened o;
  proto::StoredEvent line;
  line.kind = "PlayerSaid";
  line.text = "Is the lamp yours?";
  o.recent_lines = {line};
  {
    StorePath p;
    p.attach(kAccount);
    p.open(the_key(), 600000, 1, 0);
    std::vector<proto::DbRequest> out;
    p.pump(0, out);
    const StorePath::Effect e = p.on_result(proto::DbResult{out[0].seq, o});
    REQUIRE(e.recent_lines.has_value());
    REQUIRE(e.recent_lines->size() == 1);
    CHECK((*e.recent_lines)[0].text == std::optional<std::string>{"Is the lamp yours?"});
  }
  {
    StorePath p;
    p.attach(kAccount);
    p.open(the_key(), 600000, 1, 0);
    std::vector<proto::DbRequest> out;
    p.pump(0, out);
    db::Opened asks = o;
    asks.rollback.kind = db::Rollback::Kind::Choice;
    const StorePath::Effect e = p.on_result(proto::DbResult{out[0].seq, asks});
    CHECK(p.mode() == StorePath::Mode::Choice);
    CHECK_FALSE(e.recent_lines.has_value());
  }
}

TEST_CASE("store path: a line's tod is HH:MM on the game's clock, and only that reads back") {
  CHECK(tod_text(proto::Clock{0, 0}) == "00:00");
  CHECK(tod_text(proto::Clock{23, 59}) == "23:59");
  CHECK(tod_clock("06:05") == std::optional<proto::Clock>{proto::Clock{6, 5}});
  CHECK(tod_clock("23:59") == std::optional<proto::Clock>{proto::Clock{23, 59}});
  for (const char* bad : {"", "6:05", "24:00", "12:60", "12-30", "ab:cd", "12:300"}) {
    CHECK_FALSE(tod_clock(bad).has_value());
  }
}

TEST_CASE("store path: a lock at open is retried three times, then the world goes on with memory off and a toast") {
  TempDir dir;
  const fs::path saves = dir.path() / "saves";
  {
    Session first(saves);
    first.boot();
    first.world(10);
    first.leave();
  }
  auto other = store::Db::open(live_of(saves, the_key()), store::FileKind::Playthrough, false);
  REQUIRE(other.has_value());
  REQUIRE(store::exec(*other, "BEGIN IMMEDIATE").has_value());
  Session s(saves);
  s.boot();
  s.world(2);
  CHECK(s.core.state().phase == Phase::Playthrough);  // the first Busy: a retry 1 s later
  s.world(20);
  CHECK(s.core.state().phase == Phase::InWorld);
  CHECK(s.core.store().mode() == StorePath::Mode::Down);
  std::size_t opens = 0;
  for (const proto::DbRequest& r : s.sent) opens += std::holds_alternative<db::Open>(r.op) ? 1 : 0;
  CHECK(opens == 1 + StorePath::kBusyRetries);
  CHECK(memory_off_text(db::Fault::Busy, false) ==
        "Memory is off until you load your character again: its file is in use by another program.");
  CHECK(s.toasted(memory_off_text(db::Fault::Busy, false)));
  // The pages say it for as long as it is so; the next load finds the file free and opens it.
  auto told = s.core.memory_troubles();
  REQUIRE(told.size() == 1);
  CHECK(told[0].off);
  CHECK(told[0].words == memory_off_text(db::Fault::Busy, false));
  CHECK(told[0].fix == "Conversations still work, but nothing said is kept. Close the program that holds the file, then "
                       "load your character again.");
  REQUIRE(store::exec(*other, "ROLLBACK").has_value());
  s.leave();
  CHECK(s.core.memory_troubles().empty());
  s.boot();
  s.world(20);
  CHECK(s.core.store().mode() == StorePath::Mode::Open);
  CHECK(s.core.memory_troubles().empty());
}

TEST_CASE("store path: a damaged file's backup, or a new file where there is none, is told, and stands on the pages") {
  TempDir dir;
  const fs::path saves = dir.path() / "saves";
  for (int i = 0; i < 2; ++i) {  // the second open takes a backup of what the first left
    Session s(saves);
    s.boot();
    s.world(40);
    REQUIRE(s.core.store().mode() == StorePath::Mode::Open);
    s.leave();
  }
  const auto told = [&](std::string_view words) {
    { std::ofstream(live_of(saves, the_key()), std::ios::binary | std::ios::trunc) << std::string(8192, '\x7f'); }
    Session s(saves);
    s.boot();
    s.world(40);
    CHECK(s.core.store().mode() == StorePath::Mode::Open);
    CHECK(s.toasted(std::string(words)));
    const auto now = s.core.memory_troubles();
    REQUIRE(now.size() == 1);
    CHECK(now[0].words == words);
    CHECK_FALSE(now[0].off);
    CHECK(now[0].fix.find("The damaged file is kept") != std::string::npos);
    s.leave();
  };
  told(kBackupRestored);
  fs::remove_all(live_of(saves, the_key()).parent_path() / "backups");
  told(kMemoryAnew);
}

TEST_CASE("store path: the choice holds named chat with a toast and the writes; Forget trims, then lifts them") {
  TempDir dir;
  const fs::path saves = dir.path() / "saves";
  {
    Session first(saves, 2 * 3600000);  // two hours in
    first.boot();
    first.world(40);
    first.talk("Is the lamp yours?", "It keeps me as I keep it.");
    first.leave();
  }
  Session s(saves, 600000);  // an older save: ten minutes in
  s.boot();
  s.world(40);
  CHECK(s.core.state().phase == Phase::InWorld);  // the world goes on (barks would run)
  REQUIRE(s.core.store().mode() == StorePath::Mode::Choice);
  REQUIRE(s.core.store().choice().has_value());
  CHECK(s.core.store().choice()->turns >= 2);
  CHECK(s.core.store().choice()->save_pt < s.core.store().choice()->file_pt);
  const Outputs o = s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
  CHECK(o.ui.chat.view != proto::BoxView::Open);
  s.world(1);
  CHECK(s.toasted(kChoicePending));
  s.t += 250;
  (void)s.feed(in(loading(s.t)));  // a P event of this session, held
  s.world(4);
  CHECK(s.core.store().held() >= 1);
  (void)s.feed(CoreInput{CoreInput::MemoryChoice{db::Choice::Forget}});
  CHECK(s.core.store().mode() == StorePath::Mode::Open);
  CHECK(s.core.store().held() == 0);
  s.leave();
  auto d = store::Db::open(live_of(saves, the_key()), store::FileKind::Playthrough, false);
  REQUIRE(d.has_value());
  CHECK(one(*d, "SELECT count(*) FROM conversations") == "0");  // the future is forgotten
  CHECK(one(*d, "SELECT count(*) FROM events WHERE t_play_ms >= 3600000") == "0");
  CHECK(one(*d, "SELECT count(*) FROM events WHERE t_play_ms < 3600000") != "0");  // this session's, lifted
}

TEST_CASE("store path: memory off opens nothing, and the world follows at once") {
  TempDir dir;
  Session s(dir.path() / "saves");
  Behaviour b = s.core.behaviour();
  b.features.memory = false;
  REQUIRE_FALSE(s.core.set_behaviour(b).has_value());
  s.boot();
  s.world(4);
  CHECK(s.core.state().phase == Phase::InWorld);
  CHECK(s.sent.empty());
  CHECK(s.core.store().mode() == StorePath::Mode::Off);
  Session none(dir.path() / "other", 600000, false);  // no account: the same
  none.boot();
  none.world(4);
  CHECK(none.core.state().phase == Phase::InWorld);
  CHECK(none.sent.empty());
}

TEST_CASE("store path: They remember you, off in a session closes the file, and on opens it at the next load") {
  TempDir dir;
  Session s(dir.path() / "saves");
  s.boot();
  s.world(12);
  REQUIRE(s.core.store().mode() == StorePath::Mode::Open);
  Behaviour b = s.core.behaviour();
  b.features.memory = false;
  REQUIRE_FALSE(s.core.set_behaviour(b).has_value());
  s.world(2);
  CHECK(s.core.store().mode() == StorePath::Mode::Off);
  CHECK(std::holds_alternative<db::Close>(s.sent.back().op));  // what was queued went out before it
  const std::size_t n = s.sent.size();
  s.world(12);
  CHECK(s.sent.size() == n);  // nothing more is written
  CHECK(s.core.state().phase == Phase::InWorld);
  CHECK(s.core.memory_troubles().empty());  // by the player's own setting: no trouble
  b.features.memory = true;
  REQUIRE_FALSE(s.core.set_behaviour(b).has_value());
  s.world(4);
  CHECK(s.core.store().mode() == StorePath::Mode::Off);  // a file is opened where a playthrough starts
  CHECK(s.sent.size() == n);
  REQUIRE(s.core.memory_troubles().size() == 1);
  CHECK(s.core.memory_troubles()[0].words == kMemoryNextLoad);
  CHECK(s.core.memory_troubles()[0].off);
  s.leave();
  s.boot();
  s.world(4);
  CHECK(s.core.store().mode() == StorePath::Mode::Open);
}

TEST_CASE("store path: a tripped store leaves memory off for the session, with one toast naming the cause") {
  TempDir dir;
  Session s(dir.path() / "saves");
  s.boot();
  s.world(40);
  REQUIRE(s.core.store().mode() == StorePath::Mode::Open);
  (void)s.feed_result(proto::DbResult{999, db::Tripped{db::Fault::Full}});
  CHECK(s.core.store().mode() == StorePath::Mode::Down);
  s.world(2);
  CHECK(s.toasted(memory_off_text(db::Fault::Full, true)));
  REQUIRE(s.core.memory_troubles().size() == 1);
  CHECK(s.core.memory_troubles()[0].fix == "Conversations still work, but nothing said is kept. Free some space on the "
                                           "disk, then start the game again.");
  const std::size_t n = s.sent.size();
  s.t += 250;
  (void)s.feed(in(loading(s.t)));
  s.world(4);
  CHECK(s.sent.size() == n);  // nothing more is written this session
}

TEST_CASE("store path: StageChanged carries the stages' ids; JourneyChanged starts the next journey's facts") {
  TempDir dir;
  StorePath p;
  p.attach(kAccount);
  p.open(the_key(), 600000, 1, 0);
  std::vector<proto::DbRequest> out;
  p.pump(0, out);
  REQUIRE(out.size() == 1);
  db::Opened opened;
  opened.next_event_id = 41;
  (void)p.on_result(proto::DbResult{out[0].seq, opened});
  out.clear();
  p.pump(1, out);
  REQUIRE(out.size() == 1);
  REQUIRE(std::holds_alternative<db::EventsForFold>(out[0].op));
  (void)p.on_result(proto::DbResult{out[0].seq, db::FoldEvents{1, {}}});
  REQUIRE(p.mode() == StorePath::Mode::Open);
  auto pack = load_content(content_with_overrides());
  REQUIRE(pack.has_value());
  Predicates predicates;
  const Directory cast = Directory::build(std::move(*pack), Realm::Eval, predicates);
  const auto keeper = cast.find("lantern_keeper");
  REQUIRE(keeper.has_value());
  augur::Event ev;
  ev.kind = augur::StageChanged{augur::PersonaId{static_cast<std::uint32_t>(*keeper)}, 0, 0};
  ev.event_class = augur::Class::P;
  ev.t_play_ms = 700000;
  ev.subject = augur::ActorRef{augur::ActorRef::Kind::Persona, {}, static_cast<std::uint32_t>(*keeper), 0};
  augur::Event ng;
  ng.kind = augur::JourneyChanged{1};
  ng.event_class = augur::Class::P;
  ng.journey = 1;
  ng.t_play_ms = 800000;
  p.write({ev, ng}, cast, nullptr, 2);
  out.clear();
  p.pump(300, out);
  REQUIRE(out.size() == 2);
  const auto& stage = std::get<db::Append>(out[0].op).event;
  CHECK(stage.id == 41);
  CHECK(stage.kind == "StageChanged");
  const std::string base = cast.persona(*keeper).stages.front().id;
  CHECK(stage.payload == R"({"from":")" + base + R"(","to":")" + base + R"("})");
  CHECK(stage.subject == "persona:lantern_keeper");
  const auto& journey = std::get<db::Append>(out[1].op).event;
  CHECK(journey.id == 42);
  CHECK(journey.journey == 2);
  CHECK(p.journey() == 2);
  CHECK(p.facts().empty());
}

TEST_CASE("store path: a death, a sighting and a native talk of a persona record its stage then (S14.3.d; K72)") {
  TempDir dir;
  StorePath p;
  p.attach(kAccount);
  p.open(the_key(), 600000, 1, 0);
  std::vector<proto::DbRequest> out;
  p.pump(0, out);
  REQUIRE(out.size() == 1);
  db::Opened opened;
  opened.next_event_id = 41;
  (void)p.on_result(proto::DbResult{out[0].seq, opened});
  out.clear();
  p.pump(1, out);
  REQUIRE(out.size() == 1);
  (void)p.on_result(proto::DbResult{out[0].seq, db::FoldEvents{1, {}}});
  REQUIRE(p.mode() == StorePath::Mode::Open);
  auto pack = load_content(content_with_overrides());
  REQUIRE(pack.has_value());
  Predicates predicates;
  const Directory cast = Directory::build(std::move(*pack), Realm::Eval, predicates);
  const auto keeper = cast.find("lantern_keeper");  // the built-in pack's personas have one stage each
  REQUIRE(keeper.has_value());
  const auto k = static_cast<std::uint32_t>(*keeper);
  const std::vector<PersonaStage>& stages = cast.persona(*keeper).stages;
  REQUIRE_FALSE(stages.empty());
  KnowledgeView known;
  known.personas.resize(cast.size());
  known.personas[*keeper].stage = stages.size() - 1;  // its current stage, as the knowledge view gives it
  const auto of = [&](augur::EventKind kind, std::int64_t t) {
    augur::Event ev;
    ev.kind = std::move(kind);
    ev.event_class = augur::Class::P;
    ev.t_play_ms = t;
    ev.subject = augur::ActorRef{augur::ActorRef::Kind::Persona, {}, k, 0};
    return ev;
  };
  augur::NativeTalkEnded talk;
  talk.persona = augur::PersonaId{k};
  p.write({of(augur::PersonaDied{augur::PersonaId{k}, true}, 700000), of(augur::PersonaSeen{augur::PersonaId{k}}, 700001),
           of(talk, 700002)},
          cast, &known, 1);
  out.clear();
  p.pump(300, out);
  REQUIRE(out.size() == 3);
  for (const proto::DbRequest& r : out) {
    const auto& e = std::get<db::Append>(r.op).event;
    CAPTURE(e.kind);
    const nlohmann::json j = nlohmann::json::parse(e.payload);
    CHECK(j["stage"] == stages.back().id);
  }
  CHECK(nlohmann::json::parse(std::get<db::Append>(out[0].op).event.payload)["by_player"] == true);
}

TEST_CASE("store path (P1): the first frame noted before the open goes out once open; the file's own stands") {
  // Opens the file on journey 1 with `opened`, then answers the refold: the path is open. `before` runs between the
  // open and its answer, as the core's first flag frame does: an open (the core's start of a playthrough) forgets a
  // frame noted before it, as the core forgets its own then.
  const auto open = [](StorePath& p, db::Opened opened, const auto& before) {
    p.attach(kAccount);
    p.open(the_key(), 600000, 1, 0);
    std::vector<proto::DbRequest> out;
    p.pump(0, out);
    REQUIRE(out.size() == 1);
    before();
    (void)p.on_result(proto::DbResult{out[0].seq, opened});
    out.clear();
    p.pump(1, out);
    REQUIRE(out.size() == 1);
    (void)p.on_result(proto::DbResult{out[0].seq, db::FoldEvents{1, {}}});
    REQUIRE(p.mode() == StorePath::Mode::Open);
  };
  std::vector<proto::DbRequest> out;
  {
    StorePath p;
    p.note_first_frame(1, proto::FirstFrame{5000, true}, false);  // before the open: the open forgets it
    // The first flag frame came while the file was opening.
    open(p, db::Opened{}, [&] { p.note_first_frame(1, proto::FirstFrame{20000, true}, false); });
    p.pump(300, out);
    REQUIRE(out.size() == 1);
    const auto* put = std::get_if<db::PutFirstFrame>(&out[0].op);
    REQUIRE(put != nullptr);
    CHECK(put->journey == 1);
    CHECK(put->frame == proto::FirstFrame{20000, true});
    CHECK_FALSE(put->replace);
    REQUIRE(p.first_frame());
    CHECK(*p.first_frame() == proto::FirstFrame{20000, true});
    p.note_first_frame(1, proto::FirstFrame{900000, false}, false);  // a later load's: the journey has one
    out.clear();
    p.pump(600, out);
    CHECK(out.empty());
    CHECK(p.first_frame()->pt == 20000);
  }
  {
    StorePath p;
    db::Opened opened;
    opened.first_frame = proto::FirstFrame{20000, true};
    opened.forgotten = {{"", 650000}, {"kale", 700000}};
    open(p, opened, [&] { p.note_first_frame(1, proto::FirstFrame{900000, false}, false); });
    out.clear();
    p.pump(300, out);
    CHECK(out.empty());  // the file's own stands
    CHECK(p.first_frame()->pt == 20000);
    CHECK(p.forgot_at("kale") == 700000);
    CHECK(p.forgot_at("lantern_keeper") == 650000);  // the whole journey's Forget counts for every persona
    CHECK(p.forget(1, "lantern_keeper", 720000));
    CHECK(p.forgot_at("lantern_keeper") == 720000);
    CHECK(p.forgot_at("kale") == 700000);
    // NG+: the JourneyChanged's frame replaces, on the next journey, once its event goes out.
    augur::Event ng;
    ng.kind = augur::JourneyChanged{1};
    ng.event_class = augur::Class::P;
    ng.journey = 1;
    ng.t_play_ms = 800000;
    p.note_first_frame(2, proto::FirstFrame{800000, true}, true);
    auto pack = load_content(content_with_overrides());
    REQUIRE(pack.has_value());
    Predicates predicates;
    const Directory cast = Directory::build(std::move(*pack), Realm::Eval, predicates);
    p.write({ng}, cast, nullptr, 700);
    out.clear();
    p.pump(1000, out);
    REQUIRE(out.size() == 3);  // the Forget, the JourneyChanged, then its frame
    CHECK(std::holds_alternative<db::Forget>(out[0].op));
    CHECK(std::get<db::Append>(out[1].op).event.journey == 2);
    const auto* put = std::get_if<db::PutFirstFrame>(&out[2].op);
    REQUIRE(put != nullptr);
    CHECK(put->journey == 2);
    CHECK(put->replace);
    CHECK(p.first_frame()->pt == 800000);
    CHECK_FALSE(p.forgot_at("kale"));  // the journey's own
  }
}

TEST_CASE("store path: the shell's spill ring: behind toasts as it turns on; a full ring holds the reply's pages") {
  TempDir dir;
  Session s(dir.path() / "saves");
  s.boot();
  s.world(30);
  REQUIRE(s.core.store().mode() == StorePath::Mode::Open);
  (void)s.feed(CoreInput{CoreInput::StoreBacklog{true, false}});
  (void)s.feed(CoreInput{CoreInput::StoreBacklog{true, false}});  // no change: no second toast
  s.world(1);
  const auto behind = [](const proto::Toast& x) { return x.text == kMemoryBehind; };
  CHECK(std::count_if(s.toasts.begin(), s.toasts.end(), behind) == 1);
  // The ring full: the reply's page waits, never shown or committed, until the ring drains.
  (void)s.feed(CoreInput{CoreInput::StoreBacklog{true, true}});
  const auto said = [&] {
    return std::count_if(s.sent.begin(), s.sent.end(), [](const proto::DbRequest& r) {
      const auto* a = std::get_if<db::Append>(&r.op);
      return a != nullptr && a->event.kind == "NpcSaid";
    });
  };
  s.talk("Is the lamp yours?", "Hm. It keeps me as I keep it.");
  CHECK(said() == 0);
  (void)s.feed(CoreInput{CoreInput::StoreBacklog{false, false}});
  s.world(20);
  CHECK(said() == 1);
}

TEST_CASE("store path: no account found: memory off for the session, one toast at the first playthrough") {
  TempDir dir;
  Session s(dir.path() / "saves", 600000, false);
  (void)s.feed(CoreInput{CoreInput::Account{0}});
  CHECK_FALSE(s.toasted(kNoAccount));  // nothing before a playthrough
  s.boot();
  s.world(4);
  CHECK(s.core.state().phase == Phase::InWorld);
  CHECK(s.sent.empty());
  CHECK(s.toasted(kNoAccount));
  REQUIRE(s.core.memory_troubles().size() == 1);
  CHECK(s.core.memory_troubles()[0].words == kNoAccount);
  CHECK(s.core.memory_troubles()[0].off);
  s.t += 250;
  (void)s.feed(in(loading(s.t)));
  s.world(4);
  const auto none = [](const proto::Toast& x) { return x.text == kNoAccount; };
  CHECK(std::count_if(s.toasts.begin(), s.toasts.end(), none) == 1);
}

TEST_CASE("store path (O207): a region stood in is kept for the journey, held while the file opens, written once") {
  StorePath p;
  p.note_reached(1, "stormhill", 1000);  // before the open: the open forgets it
  p.attach(kAccount);
  p.open(the_key(), 600000, 1, 0);
  CHECK(p.reached().empty());
  std::vector<proto::DbRequest> out;
  p.pump(0, out);
  REQUIRE(out.size() == 1);
  p.note_reached(1, "limgrave", 610000);  // while the file opens: kept, and held
  p.note_reached(1, "limgrave", 620000);
  p.note_reached(1, "caelid", 630000);
  CHECK(p.reached() == std::vector<std::string>{"caelid", "limgrave"});
  db::Opened opened;
  opened.reached = {"caelid", "liurnia"};
  (void)p.on_result(proto::DbResult{out[0].seq, opened});
  CHECK(p.reached() == std::vector<std::string>{"caelid", "limgrave", "liurnia"});
  out.clear();
  p.pump(1, out);
  REQUIRE(out.size() == 1);  // the refold; nothing is written before the file is open
  p.note_reached(1, "weeping_peninsula", 640000);  // during the refold: held too
  (void)p.on_result(proto::DbResult{out[0].seq, db::FoldEvents{1, {}}});
  REQUIRE(p.mode() == StorePath::Mode::Open);
  out.clear();
  p.pump(300, out);  // after the coalescing wait
  std::vector<std::pair<std::string, proto::Pt>> put;
  for (const proto::DbRequest& r : out) {
    if (const auto* w = std::get_if<db::PutReached>(&r.op)) {
      CHECK(w->journey == 1);
      put.emplace_back(w->region, w->pt);
    }
  }
  // The file's own caelid stands; limgrave's first time is kept.
  CHECK(put == std::vector<std::pair<std::string, proto::Pt>>{{"limgrave", 610000}, {"weeping_peninsula", 640000}});
  p.note_reached(1, "liurnia", 700000);  // the file has it
  p.note_reached(1, "altus", 710000);
  out.clear();
  p.pump(600, out);
  REQUIRE(out.size() == 1);
  CHECK(std::get<db::PutReached>(out[0].op).region == "altus");
  p.note_reached(2, "limgrave", 900000);  // a later journey starts empty, and waits for the file to reach it
  CHECK(p.reached() == std::vector<std::string>{"limgrave"});
  out.clear();
  p.pump(900, out);
  CHECK(out.empty());
  p.close();
  CHECK(p.reached().empty());
}

TEST_CASE("store path: what waits for the file is bounded (ARCH §10.2): the oldest that is no speech gives way first") {
  StorePath p;
  p.attach(kAccount);
  p.open(the_key(), 600000, 1, 0);
  const Directory cast;
  augur::Event death;
  death.event_class = augur::Class::P;
  death.kind = augur::PlayerDied{};
  p.write({death, death}, cast, nullptr, 0);
  REQUIRE(p.held() == 2);
  const auto page = [&](std::uint32_t i) {
    Commit c;
    c.kind = Commit::Kind::NpcPage;
    c.conv = c.reply = i;
    c.text = "Page.";
    p.commit(c, nullptr, cast, nullptr, 600000 + i);
  };
  for (std::uint32_t i = 1; i <= StorePath::kHeldCap; ++i) page(i);
  CHECK(p.held() == StorePath::kHeldCap);
  CHECK(p.dropped() == 2);  // the two deaths, before any line
  for (std::uint32_t i = 0; i < 5; ++i) page(10000 + i);
  CHECK(p.held() == StorePath::kHeldCap);
  CHECK(p.dropped() == 7);
}

TEST_CASE("store path (O234): the encyclopedia's open texts are written when they change, and each journey keeps its own") {
  StorePath p;
  p.attach(kAccount);
  p.note_book(1, {"a"}, 1000);  // no file: nothing is kept
  CHECK(p.book_open(1).empty());
  p.open(the_key(), 600000, 2, 0);
  std::vector<proto::DbRequest> out;
  p.pump(0, out);
  REQUIRE(out.size() == 1);
  p.note_book(2, {"x"}, 610000);  // while the file opens: the newest is held
  p.note_book(2, {"x", "y"}, 620000);
  CHECK(p.book_open(2).empty());
  db::Opened opened;
  opened.journey = 2;
  opened.books = {{1, {"a", "b"}}, {2, {"x"}}};
  (void)p.on_result(proto::DbResult{out[0].seq, opened});
  out.clear();
  p.pump(1, out);
  REQUIRE(out.size() == 1);  // the refold
  (void)p.on_result(proto::DbResult{out[0].seq, db::FoldEvents{2, {}}});
  REQUIRE(p.mode() == StorePath::Mode::Open);
  const auto written = [&](std::uint64_t now) {
    out.clear();
    p.pump(now, out);
    std::vector<db::PutBook> puts;
    for (const proto::DbRequest& r : out) {
      if (const auto* w = std::get_if<db::PutBook>(&r.op)) puts.push_back(*w);
    }
    return puts;
  };
  const auto kept = [&](std::uint16_t j) {
    const auto s = p.book_open(j);
    return std::vector<std::string>(s.begin(), s.end());
  };
  std::vector<db::PutBook> puts = written(300);
  REQUIRE(puts.size() == 1);
  CHECK(puts[0].journey == 2);
  CHECK(puts[0].open == std::vector<std::string>{"x", "y"});
  CHECK(kept(1) == std::vector<std::string>{"a", "b"});  // an earlier journey reads as it stood
  CHECK(kept(2) == std::vector<std::string>{"x", "y"});
  const std::uint64_t rev = p.book_rev();
  p.note_book(2, {"x", "y"}, 700000);  // the same list: neither written nor a change
  CHECK(written(600).empty());
  CHECK(p.book_rev() == rev);
  p.note_book(1, {"z"}, 700000);  // never another journey's than the open one
  CHECK(kept(1) == std::vector<std::string>{"a", "b"});
  // A line of the library goes with its time; what a record itself tells stays, since it has happened.
  p.note_book(2, {"lore.a.b", "person.x#gone", "person.x@x", "x", "y"}, 710000);
  CHECK(p.book_rev() > rev);
  CHECK(written(900).size() == 1);
  p.note_book(2, {"lore.a.c"}, 720000);
  puts = written(1200);
  REQUIRE(puts.size() == 1);
  CHECK(puts[0].open == std::vector<std::string>{"lore.a.c", "person.x#gone", "person.x@x", "x", "y"});
  CHECK(kept(2) == puts[0].open);
  p.close();
  CHECK(p.book_open(1).empty());
}

TEST_CASE("store path (S15.1.c): whom the Tarnished meets is kept for the journey, held while the file opens, written once") {
  const auto met = [](std::uint32_t param, std::uint32_t bar, proto::Pt at) {
    return proto::SightingRow{param, 0, param == 0 ? 0 : param + 1, bar, at, bar != 0};
  };
  StorePath p;
  p.note_sighting(1, met(9, 0, 1000));  // before the open: the open forgets it
  p.attach(kAccount);
  p.open(the_key(), 600000, 1, 0);
  CHECK(p.sightings().empty());
  std::vector<proto::DbRequest> out;
  p.pump(0, out);
  REQUIRE(out.size() == 1);
  p.note_sighting(1, met(5, 0, 610000));  // while the file opens: kept, and held
  p.note_sighting(1, met(5, 0, 620000));
  p.note_sighting(1, met(7, 0, 630000));
  p.note_sighting(1, met(0, 0, 630000));  // no one
  CHECK(p.sightings() == std::vector<proto::SightingRow>{met(5, 0, 610000), met(7, 0, 630000)});
  db::Opened opened;
  opened.sightings = {met(3, 0, 1000), met(7, 0, 2000)};
  (void)p.on_result(proto::DbResult{out[0].seq, opened});
  // The file's own stand, the first met first; the one met while it opened comes after them.
  CHECK(p.sightings() == std::vector<proto::SightingRow>{met(3, 0, 1000), met(7, 0, 2000), met(5, 0, 610000)});
  out.clear();
  p.pump(1, out);
  REQUIRE(out.size() == 1);  // the refold; nothing is written before the file is open
  (void)p.on_result(proto::DbResult{out[0].seq, db::FoldEvents{1, {}}});
  REQUIRE(p.mode() == StorePath::Mode::Open);
  p.note_sighting(1, met(7, 905000, 700000));  // the same row behind a bar is another meeting
  p.note_sighting(1, met(3, 0, 710000));       // the file has it
  out.clear();
  p.pump(900, out);
  std::vector<proto::SightingRow> put;
  for (const proto::DbRequest& r : out) {
    if (const auto* w = std::get_if<db::PutSighting>(&r.op)) {
      CHECK(w->journey == 1);
      put.push_back(w->seen);
    }
  }
  CHECK(put == std::vector<proto::SightingRow>{met(5, 0, 610000), met(7, 905000, 700000)});
  p.note_sighting(2, met(3, 0, 900000));  // a later journey starts empty, and waits for the file to reach it
  CHECK(p.sightings() == std::vector<proto::SightingRow>{met(3, 0, 900000)});
  out.clear();
  p.pump(1200, out);
  CHECK(out.empty());
  p.close();
  CHECK(p.sightings().empty());
}

TEST_CASE("store path: the choice's panel: up when calm, asked again after a close, answered by the player alone") {
  TempDir dir;
  const fs::path saves = dir.path() / "saves";
  {
    Session first(saves, 2 * 3600000);
    first.boot();
    first.world(40);
    first.talk("Is the lamp yours?", "It keeps me as I keep it.");
    first.leave();
  }
  Session s(saves, 600000);
  s.boot();
  s.world(40);
  REQUIRE(s.core.store().mode() == StorePath::Mode::Choice);
  REQUIRE(s.last.ui.choice.has_value());
  const proto::ChoicePanel panel = *s.last.ui.choice;
  CHECK(panel.answers == std::vector<std::string>{std::string(kChoiceForget), std::string(kChoiceKeep),
                                                  std::string(kChoiceNew)});
  REQUIRE(panel.bullets.size() >= 3);
  CHECK(panel.bullets[0].tone == proto::ChoiceTone::Save);
  CHECK(panel.bullets[0].text == "This save: journey 1, 10 min of play.");
  CHECK(panel.bullets[1].tone == proto::ChoiceTone::Memory);
  CHECK(panel.lead.find("1 h 50 min older") != std::string::npos);
  // A conversation with the test persona, by its name as the content gives it; no chat text anywhere in it.
  bool named = false;
  for (const proto::ChoiceBullet& b : panel.bullets) {
    CHECK(b.text.find("lamp") == std::string::npos);
    if (b.tone == proto::ChoiceTone::Undone && b.text.rfind("A conversation with ", 0) == 0) {
      named = b.text.find("someone") == std::string::npos;
    }
  }
  CHECK(named);
  // Closed without an answer: down, and not asked again for 10 s.
  (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::ChoiceClosed{panel.id, proto::CloseReason::InputLost, {}}}});
  CHECK_FALSE(s.last.ui.choice.has_value());
  s.world(20);  // 5 s
  CHECK_FALSE(s.last.ui.choice.has_value());
  s.world(24);  // past 10 s
  REQUIRE(s.last.ui.choice.has_value());
  CHECK(s.last.ui.choice->id != panel.id);
  // An answer for an older panel is no answer.
  (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Choose{panel.id, proto::ChoiceAnswer::Keep}}});
  CHECK(s.core.store().mode() == StorePath::Mode::Choice);
  (void)s.feed(
      CoreInput{proto::UiEvent{proto::UiEvent::Choose{s.last.ui.choice->id, proto::ChoiceAnswer::Forget}}});
  s.world(4);
  CHECK(s.core.store().mode() == StorePath::Mode::Open);
  CHECK_FALSE(s.last.ui.choice.has_value());
}

TEST_CASE("store path: the choice's words: play time, the gap, who, and the counts") {
  CHECK(play_time_words(0) == "0 min");
  CHECK(play_time_words(42 * 60000 + 59000) == "42 min");
  CHECK(play_time_words(12 * 3600000 + 5 * 60000) == "12 h 05");
  db::RollbackSummary sum;
  sum.save_pt = 600000;
  sum.file_pt = 600000 + 2 * 3600000 + 14 * 60000;
  sum.turns = 1;
  sum.memories = 2;
  sum.last = {db::RollbackItem{db::RollbackItem::Kind::Addressed, "", std::nullopt, 900000},
              db::RollbackItem{db::RollbackItem::Kind::Witnessed, "stranger", std::nullopt, 800000}};
  sum.stages_undone = {db::StageUndone{"lantern_keeper", "s0", "s1", 700000}};
  const proto::ChoicePanel c = choice_panel(sum, 7, [](std::string_view p) -> std::optional<std::string> {
    if (p == "lantern_keeper") return std::string("Oswin the Lamplighter");
    return std::nullopt;
  });
  CHECK(c.id == 7);
  CHECK(c.lead.rfind("This save is 2 h 14 min older", 0) == 0);
  std::vector<std::string> texts;
  for (const proto::ChoiceBullet& b : c.bullets) texts.push_back(b.text);
  CHECK(std::find(texts.begin(), texts.end(), "Someone spoke to you, after 15 min of play.") != texts.end());
  CHECK(std::find(texts.begin(), texts.end(), "Someone you know saw something happen, after 13 min of play.") !=
        texts.end());
  CHECK(std::find(texts.begin(), texts.end(),
                  "Oswin the Lamplighter's story would go back to where it stood before 11 min of play.") != texts.end());
  CHECK(std::find(texts.begin(), texts.end(), "After this save, in all: 1 line of conversation and 2 memories.") !=
        texts.end());
  db::RollbackSummary earlier;
  earlier.save_journey = 1;
  earlier.file_journey = 2;
  CHECK(choice_panel(earlier, 1, {}).lead.rfind("This save is from an earlier journey", 0) == 0);
}

// A talk stays open for two minutes after its last line; until 2026-12-28 a Forget was refused for as long (WHY§2122).
TEST_CASE("store path: Forget through the core: a talk open with them ends first, then the persona's rows go") {
  TempDir dir;
  Session s(dir.path() / "saves");
  s.boot();
  s.world(30);
  REQUIRE(s.core.store().mode() == StorePath::Mode::Open);
  s.talk("Is the lamp yours?", "Hm. It keeps me as I keep it.");
  using End = Outputs::Forgot::End;
  CHECK_FALSE(s.core.can_forget(2));  // never another journey than the open one
  (void)s.feed(CoreInput{CoreInput::Forget{2, "lantern_keeper", 6}});
  REQUIRE(s.forgot.size() == 1);
  CHECK(s.forgot[0].ask == 6);
  CHECK(s.forgot[0].end == End::Refused);
  CHECK(s.core.forgets() == 0);
  REQUIRE(s.core.can_forget(1));
  std::string whom;
  bool open = false;
  SUBCASE("the talk over") {
    s.t += 250;
    (void)s.feed(in(loading(s.t)));  // travel ends it
    s.world(4);
  }
  SUBCASE("the talk open") { open = true; }
  REQUIRE((s.core.conversation().state() != proto::ConvState::Closed) == open);
  REQUIRE(s.core.store().facts().count("lantern_keeper") == 1);
  // The page is answered once the store has done it, never before.
  s.answering = false;
  (void)s.feed(CoreInput{CoreInput::Forget{1, "lantern_keeper", 7}});
  CHECK(s.core.conversation().state() == proto::ConvState::Closed);
  CHECK(s.last.ended == (open ? std::optional(EndReason::Closed) : std::nullopt));
  CHECK(s.core.forgets() == 1);
  CHECK(s.core.store().facts().count("lantern_keeper") == 0);
  CHECK(s.forgot.size() == 1);
  s.answering = true;
  s.world(1);
  REQUIRE(s.forgot.size() == 2);
  CHECK(s.forgot[1].ask == 7);
  CHECK(s.forgot[1].persona == "lantern_keeper");
  CHECK(s.forgot[1].end == End::Done);
  CHECK(s.core.forgets() == 1);
  const bool sent = std::any_of(s.sent.begin(), s.sent.end(), [](const proto::DbRequest& r) {
    const auto* f = std::get_if<db::Forget>(&r.op);
    return f != nullptr && f->persona == "lantern_keeper" && f->journey == 1;
  });
  CHECK(sent);
  s.leave();
  auto d = store::Db::open(live_of(dir.path() / "saves", the_key()), store::FileKind::Playthrough, false);
  REQUIRE(d.has_value());
  CHECK(one(*d, "SELECT count(*) FROM conversations") == "0");
  CHECK(one(*d, "SELECT count(*) FROM forgotten") == "1");
}

TEST_CASE("store path: a Forget while the character's memory is being written stops the call, and nothing comes back") {
  TempDir dir;
  Session s(dir.path() / "saves");
  s.boot();
  s.world(30);
  REQUIRE(s.core.store().mode() == StorePath::Mode::Open);
  const proto::RequestId asked = s.memory_asked();
  std::string whom;
  SUBCASE("this character") { whom = "lantern_keeper"; }
  SUBCASE("the whole journey") {}
  REQUIRE(s.core.can_forget(1));
  const Outputs o = s.feed(CoreInput{CoreInput::Forget{1, whom}});
  CHECK_FALSE(s.core.memory_busy());
  CHECK(std::count(o.cancels.begin(), o.cancels.end(), asked) == 1);
  s.memory_reply(asked);  // on its way already as the cancel went
  s.world(80);
  CHECK(s.commits() == 0);
  // Nor does the chat box show what was said, as it opens again.
  (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
  CHECK(s.last.ui.chat.view != proto::BoxView::Closed);
  CHECK(s.last.ui.chat.history.empty());
  s.leave();
  auto d = store::Db::open(live_of(dir.path() / "saves", the_key()), store::FileKind::Playthrough, false);
  REQUIRE(d.has_value());
  CHECK(one(*d, "SELECT count(*) FROM forgotten") == "1");
  CHECK(one(*d, "SELECT count(*) FROM npc_journal") == "0");
  CHECK(one(*d, "SELECT count(*) FROM memory_jobs") == "0");
  CHECK(one(*d, "SELECT count(*) FROM memory_progress") == "0");
}

// The owner, 2026-12-27: "all the separate memories for the NPC should be listed and each should be able to view, edit,
// delete" (O282).
TEST_CASE("store path: one memory worded anew or taken away through the core: the next prompt has it so") {
  using End = Outputs::Forgot::End;
  TempDir dir;
  Session s(dir.path() / "saves");
  s.boot();
  s.world(30);
  s.memory_reply(s.memory_asked(), json("I liked the asking."));
  s.world(4);
  REQUIRE(s.commits() == 1);
  s.world(1);
  const auto held = [&s] { return s.core.store().bundle("lantern_keeper"); };
  REQUIRE(held() != nullptr);
  REQUIRE_FALSE(held()->prev_tail.empty());
  std::uint64_t ask = 0;
  const auto change = [&](const std::string& item, std::optional<std::string> text) {
    const std::size_t before = s.forgot.size();
    (void)s.feed(CoreInput{CoreInput::ChangeMemory{1, "lantern_keeper", item, std::move(text), ++ask}});
    REQUIRE(s.forgot.size() == before + 1);
    CHECK(s.forgot.back().ask == ask);
    CHECK(s.forgot.back().item == item);
    CHECK(s.forgot.back().persona == "lantern_keeper");
    return s.forgot.back().end;
  };
  // Kept as one plain line; the talk's own lines, which would say the old again, are told word for word no longer.
  CHECK(change("summary", " They asked\n**who**  lit it. ") == End::Done);
  s.world(1);
  REQUIRE(held() != nullptr);
  REQUIRE(held()->journal);
  CHECK(held()->journal->summary == "They asked who lit it.");
  CHECK(held()->prev_tail.empty());
  CHECK(change("feeling", {}) == End::Done);
  s.world(1);
  CHECK(held()->journal->feeling.empty());
  CHECK(s.core.memory_changes() == 2);
  CHECK(s.core.forgets() == 0);  // nobody was made to forget: the calls' record stays
  // Nothing of that name, words of nothing or too many, or a talk worded anew: no request is even sent.
  const std::size_t sent = s.sent.size();
  for (const auto& [item, text] : std::vector<std::pair<std::string, std::optional<std::string>>>{
           {"self", {}}, {"", {}}, {"k", {}}, {"k1x", {}}, {"summary", " * \n"}, {"summary", std::string(901, 'a')},
           {"k1", std::string(201, 'a')}, {"name", std::string(33, 'a')}, {"talk", "Words."}}) {
    CHECK(change(item, text) == End::Refused);
  }
  CHECK(s.sent.size() == sent);
  CHECK(change("k1", {}) == End::Gone);  // it could be one, and they have none
  CHECK(s.core.store().mode() == StorePath::Mode::Open);
  // A talk open with them ends for it, as with a Forget: its lines hold the old words, and so would its next prompt.
  s.talk("Who lit it, then?", "I did.");
  REQUIRE(s.core.conversation().state() != proto::ConvState::Closed);
  CHECK(change("summary", "They asked who lit the lamp.") == End::Done);
  CHECK(s.core.conversation().state() == proto::ConvState::Closed);
  CHECK(s.last.ended == EndReason::Closed);
  s.world(1);
  REQUIRE(held() != nullptr);
  CHECK(held()->journal->summary == "They asked who lit the lamp.");
  CHECK(held()->prev_tail.empty());  // nor what that talk said
  // What is wrong with a change is said at once, and ends nothing.
  s.talk("And the wick?", "Cut it short.");
  CHECK(change("summary", " * \n") == End::Refused);
  CHECK(s.core.conversation().state() != proto::ConvState::Closed);
}

// The owner, 2026-12-28: "clicking on the Ok button didn't work for the first few tries" (Matters; WHY§2122).
TEST_CASE("store path: how much a memory matters is changed in the middle of a talk, which goes on") {
  using End = Outputs::Forgot::End;
  TempDir dir;
  Session s(dir.path() / "saves");
  s.boot();
  s.world(30);
  s.memory_reply(s.memory_asked(), json("I liked the asking."));
  s.world(5);
  REQUIRE(s.commits() == 1);
  s.talk("Who lit it, then?", "I did.");
  REQUIRE(s.core.conversation().state() != proto::ConvState::Closed);
  CoreInput::ChangeMemory c{1, "lantern_keeper", "k1", {}, 5};
  c.weight = 0.9;
  (void)s.feed(CoreInput{c});
  REQUIRE(s.forgot.size() == 1);
  CHECK((s.forgot[0].end == End::Done || s.forgot[0].end == End::Gone));  // by whether the answer above kept a memory
  CHECK(s.core.conversation().state() != proto::ConvState::Closed);
  s.talk("And with what?", "With a spill.");
}

namespace {

// The memory call's answer, with one memory in it.
proto::LlmEvent lamp_kept(proto::RequestId id, const char* text = "They asked who lit the lamp.") {
  proto::LlmEvent e;
  e.kind = proto::EventKind::Ended;
  e.id = id;
  e.chat = proto::ChatResult{};
  e.chat->text = json{{"summary", "The Tarnished asked after the lamp."}, {"keep", json::array()}, {"over", json::array()},
                      {"keepsakes", json::array({json{{"id", nullptr}, {"text", text},
                                                      {"basis", "said"}, {"weight", 0.5}, {"about", "tarnished"},
                                                      {"emotion", "calm"}, {"subjects", json::array({"the lamp"})},
                                                      {"tags", json::array()}, {"refs", json::array({"L1"})},
                                                      {"check_key", nullptr}}})},
                      {"told_name", nullptr}, {"disposition_delta", 0}, {"feeling", nullptr}}
                     .dump();
  return e;
}

}  // namespace

// A memory set right just after a talk that said the old (WHY§2122): the talk's own memory, written later, leaves it.
TEST_CASE("store path: a memory changed by hand before the last talk's is written stays as it was put") {
  using End = Outputs::Forgot::End;
  TempDir dir;
  Session s(dir.path() / "saves");
  s.boot();
  s.world(30);
  (void)s.feed(CoreInput{lamp_kept(s.memory_asked(), "They were a baker once.")});
  s.world(4);
  REQUIRE(s.commits() == 1);
  s.memory_id.reset();
  s.talk("What was my trade?", "You were a baker.");
  s.talk("Was I any good?", "You never said.");
  REQUIRE(s.core.conversation().state() != proto::ConvState::Closed);
  std::optional<std::string> text;
  SUBCASE("worded anew") { text = "They were a fisher once."; }
  SUBCASE("taken away") {}
  (void)s.feed(CoreInput{CoreInput::ChangeMemory{1, "lantern_keeper", "k1", text, 1}});
  REQUIRE(s.forgot.back().end == End::Done);
  CHECK(s.core.conversation().state() == proto::ConvState::Closed);
  s.world(1);
  const auto texts = [&s] {
    std::vector<std::string> out;
    for (const Memory& m : s.core.store().bundle("lantern_keeper")->memories) out.push_back(m.k.text);
    return out;
  };
  const std::vector<std::string> now = text ? std::vector{*text} : std::vector<std::string>{};
  REQUIRE(s.core.store().bundle("lantern_keeper") != nullptr);
  CHECK(texts() == now);
  CHECK(s.core.store().bundle("lantern_keeper")->prev_tail.empty());
  // The talk is remembered all the same; its answer would write the old again.
  for (int i = 0; i < 100 && !s.memory_id; ++i) s.world(1);
  REQUIRE(s.memory_id.has_value());
  (void)s.feed(CoreInput{lamp_kept(*s.memory_id, "They were a baker.")});
  s.world(4);
  REQUIRE(s.commits() == 2);
  REQUIRE(s.core.store().bundle("lantern_keeper") != nullptr);
  CHECK(texts() == now);
  CHECK(s.core.store().bundle("lantern_keeper")->prev_tail.empty());
  // In a talk after it, it may be said again: that is their newer word.
  s.memory_id.reset();
  (void)s.feed(CoreInput{lamp_kept(s.memory_asked(), "They were a baker.")});
  s.world(4);
  REQUIRE(s.commits() == 3);
  REQUIRE(s.core.store().bundle("lantern_keeper") != nullptr);
  CHECK(texts().back() == "They were a baker.");
}

TEST_CASE("store path: a new memory's numbers, made after the core read it, are there without a new meeting") {
  TempDir dir;
  Session s(dir.path() / "saves", 600000, true, false, true);
  MeaningSearch net;
  net.model = "net";
  net.line = [](std::string_view) { return std::vector<float>{1.0f}; };
  net.like = [](std::span<const float>, std::string_view) { return 0.0f; };
  s.core.set_meaning(net);
  s.boot();
  s.world(30);
  (void)s.feed(CoreInput{lamp_kept(s.memory_asked())});
  const auto held = [&s] { return s.core.store().bundle("lantern_keeper"); };
  const auto reads = [&s] {
    return std::count_if(s.sent.begin(), s.sent.end(),
                         [](const proto::DbRequest& r) { return std::holds_alternative<db::Bundle>(r.op); });
  };
  s.world(1);
  REQUIRE(s.commits() == 1);
  REQUIRE(held() != nullptr);
  REQUIRE(held()->memories.size() == 1);
  CHECK(held()->memories[0].model.empty());
  // As T9 does, once nothing else is asked of it.
  while (s.store.make_vector()) {}
  s.world(6);
  REQUIRE(held() != nullptr);
  CHECK(held()->memories[0].model == "net");
  // With its numbers there it is read no more; and a store that makes none is not asked for ever.
  auto before = reads();
  s.world(60);
  CHECK(reads() == before);
  // Worded anew it has none again: here nobody makes them.
  (void)s.feed(CoreInput{CoreInput::ChangeMemory{1, "lantern_keeper", "k1", "They asked who lit it.", 1}});
  s.world(1);
  REQUIRE(held() != nullptr);
  CHECK(held()->memories[0].model.empty());
  before = reads();
  s.world(2000);
  CHECK(reads() - before == StorePath::kNumbersAsked);
}

TEST_CASE("store path: what is only said to somebody is no part of what brings a memory back") {
  TempDir dir;
  Session s(dir.path() / "saves", 600000, true, false, true);
  std::vector<std::string> asked;
  MeaningSearch net;
  net.model = "net";
  net.line = [&asked](std::string_view line) {
    asked.emplace_back(line);
    return std::vector<float>{1.0f};
  };
  net.like = [](std::span<const float>, std::string_view) { return 0.0f; };
  s.core.set_meaning(net);
  s.boot();
  s.world(30);
  (void)s.feed(CoreInput{lamp_kept(s.memory_asked())});
  s.world(1);
  REQUIRE(s.commits() == 1);
  while (s.store.make_vector()) {
  }  // a line is made into numbers only where a memory has them
  s.world(30);
  asked.clear();
  s.talk("Good to see you again. Who lit the lamp, friend?", "Not I.");
  REQUIRE_FALSE(asked.empty());
  CHECK(asked.front() == "Who lit the lamp?");
}

TEST_CASE("store path: what was asked for before a memory was written does not stand for what is there after it") {
  TempDir dir;
  Session s(dir.path() / "saves");
  s.boot();
  s.world(30);
  (void)s.feed(CoreInput{lamp_kept(s.memory_asked())});
  s.world(4);
  REQUIRE(s.commits() == 1);
  s.memory_id.reset();
  const proto::RequestId second = s.memory_asked();
  // The numbers of the first memory are waited for, so its bundle is asked for once more; it is on its way as the
  // second memory is written.
  MeaningSearch net;
  net.model = "net";
  s.core.set_meaning(net);
  s.answering = false;
  s.world(6);
  REQUIRE(std::ranges::any_of(s.pending, [](const auto& r) { return std::holds_alternative<db::Bundle>(r.op); }));
  (void)s.feed(CoreInput{lamp_kept(second, "They lost a ring in the harbour.")});
  s.answering = true;
  s.answer();
  s.world(1);
  REQUIRE(s.commits() == 2);
  REQUIRE(s.core.store().bundle("lantern_keeper") != nullptr);
  CHECK(s.core.store().bundle("lantern_keeper")->memories.size() == 2);
}

TEST_CASE("store path: an answer cut short is asked for again with the words that make it shorter") {
  TempDir dir;
  Session s(dir.path() / "saves");
  s.boot();
  s.world(30);
  const proto::RequestId first = s.memory_asked();
  // As the client ends it: an error, with the text that came.
  proto::LlmEvent e;
  e.kind = proto::EventKind::Ended;
  e.id = first;
  e.chat = proto::ChatResult{};
  e.chat->error = proto::ErrorClass::Truncated;
  e.chat->text = R"({"summary": "The Tarnished asked after)";
  (void)s.feed(CoreInput{e});
  std::string asked;
  for (int i = 0; i < 100 && asked.empty(); ++i) {
    s.world(1);
    for (const proto::LlmRequest& r : s.last.requests) {
      const auto* c = std::get_if<proto::ChatRequest>(&r.body);
      if (r.id >= kMemoryRequests && r.id != first && c != nullptr) asked = c->messages.back().joined();
    }
  }
  CHECK(asked.find(std::string(retry_reminder(JobFailure::Truncated))) != std::string::npos);
  CHECK(failure_of(proto::ErrorClass::Empty) == JobFailure::Empty);
  CHECK(failure_of(proto::ErrorClass::RateLimited) == JobFailure::Provider);
}

TEST_CASE("store path: another search model: the memories held are asked for again, with its numbers") {
  TempDir dir;
  Session s(dir.path() / "saves", 600000, true, false, true);
  s.boot();
  s.world(30);
  (void)s.feed(CoreInput{lamp_kept(s.memory_asked())});
  s.world(1);
  REQUIRE(s.commits() == 1);
  const auto held = [&s] { return s.core.store().bundle("lantern_keeper"); };
  const auto reads = [&s] {
    return std::count_if(s.sent.begin(), s.sent.end(),
                         [](const proto::DbRequest& r) { return std::holds_alternative<db::Bundle>(r.op); });
  };
  REQUIRE(held() != nullptr);
  REQUIRE_FALSE(held()->memories.empty());
  CHECK(held()->memories[0].model.empty());
  while (s.store.make_vector()) {}
  // No model yet, so nothing is asked for; once there is one, the numbers made meanwhile come.
  auto before = reads();
  s.world(30);
  CHECK(reads() == before);
  MeaningSearch net;
  net.model = "net";
  s.core.set_meaning(net);
  s.world(6);
  REQUIRE(held() != nullptr);
  CHECK(held()->memories[0].model == "net");
  before = reads();
  s.world(60);
  CHECK(reads() == before);
  // Another one that the store never makes numbers of: asked for as often as for the first, and no more.
  net.model = "another";
  s.core.set_meaning(net);
  s.world(2000);
  CHECK(reads() - before == StorePath::kNumbersAsked);
  s.core.set_meaning(net);  // the same again
  s.world(60);
  CHECK(reads() - before == StorePath::kNumbersAsked);
}

TEST_CASE("store path: a memory changed while the next is being written: that one is asked for again") {
  TempDir dir;
  Session s(dir.path() / "saves");
  s.boot();
  s.world(30);
  s.memory_reply(s.memory_asked());
  s.world(4);
  REQUIRE(s.commits() == 1);
  const proto::RequestId first = *s.memory_id;
  s.memory_id.reset();
  const proto::RequestId asked = s.memory_asked();
  REQUIRE(asked != first);
  s.memory_id.reset();
  const Outputs o = s.feed(CoreInput{CoreInput::ChangeMemory{1, "lantern_keeper", "summary", {}, 5}});
  CHECK(std::count(o.cancels.begin(), o.cancels.end(), asked) == 1);
  REQUIRE(s.forgot.size() == 1);
  CHECK(s.forgot[0].end == Outputs::Forgot::End::Done);
  s.memory_reply(asked);  // on its way as the cancel went: it told of the memory taken away
  CHECK(s.commits() == 1);
  for (int i = 0; i < 100 && !s.memory_id; ++i) s.world(1);
  REQUIRE(s.memory_id);
  CHECK(*s.memory_id != asked);
  s.memory_reply(*s.memory_id);
  s.world(2);
  CHECK(s.commits() == 2);
}

// The owner, 2026-12-27: one line told to the trader, "I was a baker before I came here.", was never made a memory, so
// his page had the talk alone, word for word, with no Edit (WHY§2102).
TEST_CASE("store path: a single line that was answered becomes a memory, seconds after the talk") {
  TempDir dir;
  Session s(dir.path() / "saves");
  s.boot();
  s.world(30);
  s.talk("I was a baker before I came here.", "A baker, eh? It's a cleaner trade.");
  (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Close{proto::CloseReason::Escape, "", {}}}});
  for (int quarters = 0; quarters < 40 && !s.memory_id; ++quarters) s.world(1);  // ten seconds at most
  REQUIRE(s.memory_id);
  s.memory_reply(*s.memory_id);
  s.world(2);
  CHECK(s.commits() == 1);
  // A talk of nothing but a greeting leaves none, and asks no model.
  s.memory_id.reset();
  s.talk("ah, hello friend", "Evening.");
  (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Close{proto::CloseReason::Escape, "", {}}}});
  s.world(80);
  CHECK_FALSE(s.memory_id);
}

TEST_CASE("store path: the last talk taken away before its memory is written: nothing is written of it") {
  TempDir dir;
  Session s(dir.path() / "saves");
  s.boot();
  s.world(30);
  const proto::RequestId asked = s.memory_asked();
  const fs::path backups = store::save_folder(dir.path() / "saves", the_key().steamid64).backups();
  SUBCASE("done") {
    (void)s.feed(CoreInput{CoreInput::ChangeMemory{1, "lantern_keeper", "talk", {}, 5}});
    REQUIRE(s.forgot.size() == 1);
    CHECK(s.forgot[0].end == Outputs::Forgot::End::Done);
    s.memory_reply(asked);
    s.world(80);
    CHECK(s.commits() == 0);
    CHECK_FALSE(s.core.memory_busy());
    REQUIRE(s.core.store().bundle("lantern_keeper") != nullptr);
    CHECK(s.core.store().bundle("lantern_keeper")->prev_tail.empty());
    s.leave();
    auto d = store::Db::open(live_of(dir.path() / "saves", the_key()), store::FileKind::Playthrough, false);
    REQUIRE(d.has_value());
    CHECK(one(*d, "SELECT group_concat(state) FROM memory_jobs") == "done");
    CHECK(one(*d, "SELECT count(*) FROM events WHERE kind = 'NpcSaid'") == "2");  // the player's record of it
  }
  SUBCASE("the store could not, having no room for its copy: it is written after all") {
    fs::remove_all(backups);
    { std::ofstream(backups) << "x"; }
    s.memory_id.reset();
    (void)s.feed(CoreInput{CoreInput::ChangeMemory{1, "lantern_keeper", "talk", {}, 5}});
    REQUIRE(s.forgot.size() == 1);
    CHECK(s.forgot[0].end == Outputs::Forgot::End::Failed);
    for (int i = 0; i < 100 && !s.memory_id; ++i) s.world(1);
    REQUIRE(s.memory_id);
    s.memory_reply(*s.memory_id);
    s.world(2);
    CHECK(s.commits() == 1);
  }
}

TEST_CASE("store path: a memory taken away while a line of their own is being written: that line isn't said") {
  TempDir dir;
  {
    Session s(dir.path() / "saves");
    s.boot();
    s.world(30);
    s.memory_reply(s.memory_asked());
    s.world(4);
    REQUIRE(s.commits() == 1);
    s.leave();
  }
  Session s(dir.path() / "saves", 3600000);  // the greeting of the next evening, made with what they remember
  s.alone = true;
  s.core.set_game_build("2.7.2.0-ww");
  s.boot();
  s.world(30);
  s.alone = false;
  for (int i = 0; i < 40 && !s.own_id; ++i) s.world(1);
  REQUIRE(s.own_id);
  REQUIRE(s.core.can_forget(1));
  const proto::RequestId asked = *s.own_id;
  Outputs o;
  SUBCASE("this memory") { o = s.feed(CoreInput{CoreInput::ChangeMemory{1, "lantern_keeper", "summary", {}, 5}}); }
  SUBCASE("worded anew") { o = s.feed(CoreInput{CoreInput::ChangeMemory{1, "lantern_keeper", "summary", "New.", 5}}); }
  REQUIRE(s.forgot.size() == 1);
  CHECK(s.forgot[0].end == Outputs::Forgot::End::Done);
  CHECK(std::count(o.cancels.begin(), o.cancels.end(), asked) == 1);
  proto::LlmEvent d;  // on its way as the cancel went
  d.kind = proto::EventKind::Delta;
  d.id = asked;
  d.text = "You asked after the lamp.";
  (void)s.feed(CoreInput{d});
  proto::LlmEvent e;
  e.kind = proto::EventKind::Ended;
  e.id = asked;
  e.chat = proto::ChatResult{};
  (void)s.feed(CoreInput{e});
  bool shown = false;
  for (int i = 0; i < 8; ++i) {
    s.world(1);
    shown = shown || (s.last.ui.page && s.last.ui.page->text == d.text);
  }
  CHECK_FALSE(shown);
}

TEST_CASE("store path: the last talk taken away: nor is it told from what this session holds of it") {
  TempDir dir;
  Session s(dir.path() / "saves");
  s.boot();
  s.world(30);
  s.talk("Is the lamp yours?", "Hm. It keeps me as I keep it.");
  (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Close{proto::CloseReason::Escape, "", {}}}});
  s.world(8);
  REQUIRE(s.core.can_forget(1));
  const auto asked = [&s] {
    (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
    return s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"And who lit it?"}}}).requests.size();
  };
  SUBCASE("a new one begun once the store has answered") {
    (void)s.feed(CoreInput{CoreInput::ChangeMemory{1, "lantern_keeper", "talk", {}, 5}});
    REQUIRE(s.forgot.size() == 1);
    REQUIRE(s.forgot[0].end == Outputs::Forgot::End::Done);
    s.world(2);
    REQUIRE(asked() == 1);
    CHECK(s.speech.prompt.earlier.empty());
  }
  SUBCASE("a new one begun before it has, the first change's copy being written") {
    s.answering = false;
    (void)s.feed(CoreInput{CoreInput::ChangeMemory{1, "lantern_keeper", "talk", {}, 5}});
    s.world(2);
    REQUIRE(asked() == 1);
    CHECK(s.speech.prompt.earlier.empty());
  }
}

// ---- An exception inside a part of the core (ARCH R8; core.hpp's Part) ----

TEST_CASE("a fault in a conversation closes it, its call cancelled and its lines kept; the second ends them all") {
  TempDir dir;
  Session s(dir.path() / "saves");
  s.boot();
  s.world(30);
  s.talk("Is the lamp yours?", "Hm. It keeps me as I keep it.");
  const Outputs asked = s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"And who lit it?"}}});
  REQUIRE(asked.requests.size() == 1);
  Outputs o = s.feed(CoreInput{CoreInput::Break{Part::Conversation}});
  REQUIRE(o.faults.size() == 1);
  CHECK(o.faults[0].part == Part::Conversation);
  CHECK_FALSE(o.faults[0].off);
  CHECK(o.faults[0].word == "logic_error");  // the class alone, never its words
  CHECK(std::count(o.cancels.begin(), o.cancels.end(), asked.requests[0].id) == 1);
  CHECK(o.ui.chat.view == proto::BoxView::Closed);  // so the game has its input back at once
  CHECK(s.core.conversation().state() == proto::ConvState::Closed);
  s.world(2);
  CHECK(s.toasted(kBoxFault));
  CHECK(s.core.part_troubles().empty());
  CHECK(s.core.state().level == Level::L4);
  // The next conversation is as any other, with the first one's lines above it.
  s.world(20);
  s.talk("Are you still there?", "I am. I was, and I am.");
  CHECK(s.core.conversation().state() != proto::ConvState::Closed);
  CHECK(s.last.ui.chat.history.size() >= 3);

  // The second: none for the rest of the session, said at once, on the pages too, and at the talk key.
  o = s.feed(CoreInput{CoreInput::Break{Part::Conversation}});
  REQUIRE(o.faults.size() == 1);
  CHECK(o.faults[0].off);
  s.world(2);
  CHECK(s.toasted(kTalkOff));
  REQUIRE(s.core.part_troubles().size() == 1);
  CHECK(s.core.part_troubles()[0].words == kTalkOff);
  CHECK(s.core.off(Part::Conversation));
  CHECK(s.core.state().level == Level::L3);
  s.world(40);
  s.toasts.clear();
  (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
  CHECK(s.last.ui.chat.view == proto::BoxView::Closed);
  s.world(2);
  CHECK(s.toasted(kTalkOff));  // the key says why it opens nothing
  CHECK(s.core.conversation().state() == proto::ConvState::Closed);
  // And one more, in what is left of its step: it is run no more, and the core goes on.
  o = s.feed(CoreInput{CoreInput::Break{Part::Conversation}});
  CHECK(o.faults.size() == 1);
  for (int i = 0; i < 8; ++i) {
    s.world(1);
    CHECK(s.last.faults.empty());
  }
  CHECK(s.core.state().phase == Phase::InWorld);
  s.leave();
  auto d = store::Db::open(live_of(dir.path() / "saves", the_key()), store::FileKind::Playthrough, false);
  REQUIRE(d.has_value());
  CHECK(one(*d, "SELECT count(*) FROM conversations WHERE ended_pt IS NULL") == "0");
}

TEST_CASE("a fault as a memory is written puts it off to the next start; the second ends them for the session") {
  TempDir dir;
  Session s(dir.path() / "saves");
  s.boot();
  s.world(30);
  proto::RequestId asked = s.memory_asked();
  Outputs o = s.feed(CoreInput{CoreInput::Break{Part::Memories}});
  REQUIRE(o.faults.size() == 1);
  CHECK(o.faults[0].part == Part::Memories);
  CHECK_FALSE(o.faults[0].off);
  CHECK(std::count(o.cancels.begin(), o.cancels.end(), asked) == 1);
  CHECK_FALSE(s.core.memory_busy());
  s.memory_reply(asked);  // on its way already: nobody's
  s.world(4);
  CHECK(s.commits() == 0);
  CHECK_FALSE(s.toasted(kMemoriesOff));  // nothing of the player's ended: the log has it
  // The conversations go on, and the next talk's memory is asked as before.
  s.memory_id.reset();
  asked = s.memory_asked();
  o = s.feed(CoreInput{CoreInput::Break{Part::Memories}});
  REQUIRE(o.faults.size() == 1);
  CHECK(o.faults[0].off);
  s.world(2);
  CHECK(s.toasted(kMemoriesOff));
  REQUIRE(s.core.part_troubles().size() == 1);
  CHECK(s.core.part_troubles()[0].words == kMemoriesOff);
  s.memory_id.reset();
  s.talk("And now?", "Now the lamp burns.");
  s.t += 250;
  (void)s.feed(in(loading(s.t)));
  s.world(100);
  CHECK_FALSE(s.memory_id.has_value());
  CHECK(s.core.conversation().state() == proto::ConvState::Closed);
  s.leave();
  auto d = store::Db::open(live_of(dir.path() / "saves", the_key()), store::FileKind::Playthrough, false);
  REQUIRE(d.has_value());
  CHECK(one(*d, "SELECT count(*) FROM memory_jobs WHERE last_error = 'internal'") != "0");
  CHECK(one(*d, "SELECT count(*) FROM npc_journal") == "0");
}

TEST_CASE("store path: a Forget the store cannot do changes nothing, and says so") {
  TempDir dir;
  Session s(dir.path() / "saves");
  s.boot();
  s.world(30);
  REQUIRE(s.core.store().mode() == StorePath::Mode::Open);
  const proto::RequestId asked = s.memory_asked();
  const auto facts = s.core.store().facts();
  const auto sightings = std::vector<proto::SightingRow>(s.core.store().sightings().begin(),
                                                         s.core.store().sightings().end());
  REQUIRE(facts.count("lantern_keeper") == 1);
  // No room for the backup taken first: a file stands where its folder would.
  const fs::path backups = store::save_folder(dir.path() / "saves", the_key().steamid64).backups();
  fs::remove_all(backups);
  { std::ofstream(backups) << "x"; }
  std::string whom;
  SUBCASE("a character") { whom = "lantern_keeper"; }
  SUBCASE("the whole journey") {}
  (void)s.feed(CoreInput{CoreInput::Forget{1, whom, 3}});
  REQUIRE(s.forgot.size() == 1);
  CHECK(s.forgot[0].ask == 3);
  CHECK(s.forgot[0].end == Outputs::Forgot::End::Failed);
  CHECK(s.core.forgets() == 2);  // the pages read it all again
  CHECK(s.core.store().mode() == StorePath::Mode::Open);
  CHECK(s.core.store().facts() == facts);
  CHECK(std::vector<proto::SightingRow>(s.core.store().sightings().begin(), s.core.store().sightings().end()) ==
        sightings);
  // The memory that was being written is asked for again, and written.
  s.memory_reply(asked);  // the call let go: its answer is nobody's
  for (int i = 0; i < 100 && *s.memory_id == asked; ++i) s.world(1);  // at once, where it is calm still
  REQUIRE(*s.memory_id != asked);
  CHECK(s.core.memory_busy());
  s.memory_reply(*s.memory_id);
  s.world(2);
  CHECK(s.commits() == 1);
  s.leave();
  auto d = store::Db::open(live_of(dir.path() / "saves", the_key()), store::FileKind::Playthrough, false);
  REQUIRE(d.has_value());
  CHECK(one(*d, "SELECT count(*) FROM forgotten") == "0");
  CHECK(one(*d, "SELECT count(*) FROM conversations") != "0");
  CHECK(one(*d, "SELECT count(*) FROM npc_journal") == "1");
}

TEST_CASE("store path: the game's own lines told in a talk aren't told again after a start, until forgotten (0017)") {
  const std::vector<GameLine> ahead = {{41, "The ford at Harrow is drowned."},
                                       {42, "Take the reeds, and go by day."},
                                       {43, "Osric keeps the ferry's bell."}};
  // The lines that the talk's one reply was given to tell, as its call's note says.
  const auto given = [&ahead](Session& s, const std::string& reply) {
    s.world(30);
    (void)s.feed(CoreInput{CoreInput::GameLines{proto::ChrHandle{0x500}, ahead}});
    (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
    const Outputs o = s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"Which way is safe?"}}});
    REQUIRE(o.requests.size() == 1);
    REQUIRE(!o.calls.empty());
    proto::LlmEvent d;
    d.kind = proto::EventKind::Delta;
    d.id = o.requests[0].id;
    d.text = reply;
    (void)s.feed(CoreInput{d});
    proto::LlmEvent e;
    e.kind = proto::EventKind::Ended;
    e.id = d.id;
    e.chat = proto::ChatResult{};
    (void)s.feed(CoreInput{e});
    s.world(20);
    s.leave();
    return o.calls.front().text;
  };
  TempDir dir;
  const std::string all = "The ford at Harrow is drowned. Take the reeds, and go by day. Osric keeps the ferry's bell.";
  {
    Session s(dir.path() / "saves");
    s.boot();
    CHECK(given(s, "The ford at Harrow is drowned, so take the reeds, and by day. ") == all);
  }
  // The file holds two marks, and neither a line's number nor its words.
  {
    auto d = store::Db::open(live_of(dir.path() / "saves", the_key()), store::FileKind::Playthrough, false);
    REQUIRE(d.has_value());
    const std::string shown = one(*d, "SELECT shown_context FROM conversations");
    const std::vector<std::uint32_t> marks = told_marks(shown);
    REQUIRE(marks.size() == 2);
    CHECK(marks[0] != 41);
    CHECK(marks[0] != marks[1]);
    CHECK(shown.find("Harrow") == std::string::npos);
  }
  SUBCASE("a new start: the rest alone, and then nothing") {
    {
      Session s(dir.path() / "saves", 700000);
      s.boot();
      CHECK(given(s, "Hm. It keeps me as I keep it. ") == "Osric keeps the ferry's bell.");  // and this one wasn't told
    }
    {
      Session s(dir.path() / "saves", 800000);
      s.boot();
      CHECK(given(s, "Osric keeps the bell of the ferry. ") == "Osric keeps the ferry's bell.");
    }
    Session s(dir.path() / "saves", 900000);
    s.boot();
    CHECK(given(s, "Hm. It keeps me as I keep it. ").empty());
  }
  SUBCASE("forgotten: all of it again") {
    Session s(dir.path() / "saves", 700000);
    s.boot();
    s.world(30);
    (void)s.feed(CoreInput{CoreInput::Forget{1, "lantern_keeper", 3}});
    REQUIRE(s.forgot.size() == 1);
    REQUIRE(s.forgot[0].end == Outputs::Forgot::End::Done);
    CHECK(given(s, "Hm. It keeps me as I keep it. ") == all);
  }
}

TEST_CASE("store path: a Forget of one character leaves another's memory being written alone") {
  TempDir dir;
  Session s(dir.path() / "saves");
  s.boot();
  s.world(30);
  const proto::RequestId asked = s.memory_asked();
  const Outputs o = s.feed(CoreInput{CoreInput::Forget{1, "ferry_warden"}});
  CHECK(s.core.memory_busy());
  CHECK(o.cancels.empty());
  s.memory_reply(asked);
  s.world(2);
  CHECK(s.commits() == 1);
}

TEST_CASE("store path: a lived record that waits to be asked for once more gives way to a talk's own memory") {
  TempDir dir;
  Session s(dir.path() / "saves");
  s.boot();
  s.world(30);
  const proto::RequestId first = s.memory_asked();
  s.memory_reply(first, nullptr, 1);  // the feeling moved: a lived record is due (MEM §13.2)
  s.memory_id.reset();
  for (int i = 0; i < 200 && !s.memory_id; ++i) s.world(1);  // 30 s of calm
  REQUIRE(s.memory_id.has_value());
  const auto fails = [&] {
    proto::LlmEvent e;
    e.kind = proto::EventKind::Ended;
    e.id = *s.memory_id;
    e.chat = proto::ChatResult{};
    e.chat->text = R"({"place": "harbour"})";
    s.memory_id.reset();
    (void)s.feed(CoreInput{e});
  };
  fails();
  for (int i = 0; i < 30 && !s.memory_id; ++i) s.world(1);  // again at +5 s
  REQUIRE(s.memory_id.has_value());
  fails();  // and once more in 30 s
  const Mono failed = s.t;
  s.talk("Do the lamps burn all night?", "They burn as long as I do.");
  (void)s.feed(CoreInput{proto::UiEvent{proto::UiEvent::Close{proto::CloseReason::Escape, "", {}}}});
  for (int i = 0; i < 200 && !s.memory_id; ++i) s.world(1);
  REQUIRE(s.memory_id.has_value());
  CHECK(s.t < failed + 25000);  // before the record's own time, which is 30 s after its second failure
  const std::ptrdiff_t commits = s.commits();
  const proto::RequestId talk = *std::exchange(s.memory_id, std::nullopt);
  s.memory_reply(talk);
  CHECK(s.commits() == commits + 1);  // it was the talk's memory
  // The record is due still, and comes as soon as nothing else waits.
  for (int i = 0; i < 200 && !s.memory_id; ++i) s.world(1);
  CHECK(s.memory_id.has_value());
}

TEST_CASE("store path: a new journey begun while a memory waits or is being written takes nothing along (MEM §9.4)") {
  TempDir dir;
  Session s(dir.path() / "saves");
  s.boot();
  s.world(30);
  std::optional<proto::RequestId> asked;
  bool waiting = false;
  SUBCASE("being written") { asked = s.memory_asked(); }
  SUBCASE("waiting") {
    s.talk("Is the lamp yours?", "Hm. It keeps me as I keep it.");
    s.talk("And who lit it?", "Nobody asked me that before.");
    s.t += 250;
    (void)s.feed(in(loading(s.t)));
    waiting = true;
  }
  s.ng = 1;
  s.t += 250;
  (void)s.feed(in(loading(s.t)));
  s.world(8);
  REQUIRE(s.core.store().journey() == 2);
  CHECK_FALSE(s.core.memory_busy());
  if (asked) s.memory_reply(*asked);
  s.world(120);
  if (waiting) CHECK_FALSE(s.memory_id.has_value());  // the last journey's talk is never written into this one
  CHECK(s.commits() == 0);
  s.leave();
  auto d = store::Db::open(live_of(dir.path() / "saves", the_key()), store::FileKind::Playthrough, false);
  REQUIRE(d.has_value());
  CHECK(one(*d, "SELECT count(*) FROM npc_journal") == "0");
  CHECK(one(*d, "SELECT count(*) FROM npc_journal WHERE journey = 2") == "0");
}

TEST_CASE("store path: a picture GraceUI took for a moment is recorded with it; none for another journey") {
  TempDir dir;
  Session s(dir.path() / "saves");
  s.boot();
  s.world(30);
  REQUIRE(s.core.store().mode() == StorePath::Mode::Open);
  s.talk("Is the lamp yours?", "Hm. It keeps me as I keep it.");
  s.t += 250;
  (void)s.feed(in(loading(s.t)));  // travel ends the talk: its ConversationEnded is written
  s.world(4);
  proto::EventId ended = 0;
  for (const proto::DbRequest& r : s.sent) {
    if (const auto* a = std::get_if<db::Append>(&r.op); a != nullptr && a->event.kind == "ConversationEnded") {
      ended = a->event.id;
    }
  }
  REQUIRE(ended > 0);
  const auto pictures = [&] {
    return std::count_if(s.sent.begin(), s.sent.end(),
                         [](const proto::DbRequest& r) { return std::holds_alternative<db::PutPicture>(r.op); });
  };
  (void)s.feed(CoreInput{CoreInput::Picture{2, ended, 512, 288}});  // never another journey than the open one
  CHECK(pictures() == 0);
  (void)s.feed(CoreInput{CoreInput::Picture{1, ended, 512, 288}});
  REQUIRE(pictures() == 1);
  for (const proto::DbRequest& r : s.sent) {
    if (const auto* p = std::get_if<db::PutPicture>(&r.op)) {
      CHECK(p->journey == 1);
      CHECK(p->event == ended);
      CHECK(p->width == 512);
      CHECK(p->height == 288);
    }
  }
  s.leave();
  auto d = store::Db::open(live_of(dir.path() / "saves", the_key()), store::FileKind::Playthrough, false);
  REQUIRE(d.has_value());
  CHECK(one(*d, "SELECT count(*) FROM pictures") == "1");
  CHECK(one(*d, "SELECT event_id FROM pictures") == std::to_string(ended));
}

TEST_CASE("store path: a portrait is due once a journey, at its stages and in a calm moment with the camera read (O243)") {
  std::vector<ContentFile> files = content_with_overrides();
  const auto portrait_at = [&](const char* stage) {
    std::vector<ContentFile> out = files;
    for (ContentFile& f : out) {
      if (f.path == "personas/lantern_keeper.toml") {
        f.text += "\n[portrait]\nstages = [\"" + std::string(stage) + "\"]\nlow_m = 0.5\n";
      }
    }
    return out;
  };
  const std::vector<ContentFile> with = portrait_at("default");
  proto::CameraView camera;
  camera.view = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 2, 3, 4, 1};
  camera.fov_rad = 0.9f;
  const auto seen = [&](Session& s) {
    s.t += 250;
    proto::WorldSnapshot w = s.snap();
    w.chars[0].pos = {3.0f, 1.0f, -7.5f};
    w.player->pos = {1.0f, 1.0f, 1.0f};
    w.camera = camera;
    (void)s.feed(in(std::move(w)));
  };
  TempDir dir;
  const fs::path saves = dir.path() / "saves";
  {
    Session s(saves);
    REQUIRE(s.core.load_content(with, Realm::Eval).empty());
    CHECK_FALSE(s.core.portrait_due());  // outside a world
    s.boot();
    s.world(30);
    REQUIRE(s.core.store().mode() == StorePath::Mode::Open);
    CHECK_FALSE(s.core.portrait_due());  // no camera read
    seen(s);
    const std::optional<Core::PortraitDue> due = s.core.portrait_due();
    REQUIRE(due);
    CHECK(due->persona == "lantern_keeper");
    CHECK(due->journey == 1);
    CHECK(due->at.feet == std::array<float, 3>{3.0f, 1.0f, -7.5f});
    CHECK(due->at.camera == camera);
    CHECK(due->player == std::array<float, 3>{1.0f, 1.0f, 1.0f});
    CHECK(due->low_m == doctest::Approx(0.5f));
    CHECK(due->high_m == doctest::Approx(2.1f));
    // Not at a stage the character is not at, and not without the table.
    REQUIRE(s.core.load_content(files, Realm::Eval).empty());
    CHECK_FALSE(s.core.portrait_due());
    REQUIRE(s.core.load_content(with, Realm::Eval).empty());
    seen(s);
    CHECK(s.core.portrait_due());
    // Taken: noted with the journey, for another journey never.
    (void)s.feed(CoreInput{CoreInput::PortraitTaken{2, "lantern_keeper"}});
    CHECK(s.core.portrait_due());
    (void)s.feed(CoreInput{CoreInput::PortraitTaken{1, "lantern_keeper"}});
    CHECK_FALSE(s.core.portrait_due());
    s.leave();
  }
  {
    auto d = store::Db::open(live_of(saves, the_key()), store::FileKind::Playthrough, false);
    REQUIRE(d.has_value());
    CHECK(one(*d, "SELECT count(*) FROM meta WHERE k = 'reached.1.pic_lantern_keeper'") == "1");
  }
  Session again(saves, 700000);  // another day: the journey holds it
  REQUIRE(again.core.load_content(with, Realm::Eval).empty());
  again.boot();
  again.world(30);
  REQUIRE(again.core.store().mode() == StorePath::Mode::Open);
  seen(again);
  CHECK(again.core.framing("lantern_keeper"));
  CHECK_FALSE(again.core.portrait_due());
}

TEST_CASE("store path: a talk between two NPCs makes a job for both, at its first answer, one an NPC in ten minutes") {
  StorePath p;
  p.attach(kAccount);
  p.open(the_key(), 600000, 1, 0);
  std::vector<proto::DbRequest> out;
  Mono at = 0;
  std::int64_t row = 0;
  std::vector<proto::MemoryJob> saved;  // each job sent, in order
  bool answer = true;                   // the store answers a job's save
  std::vector<std::uint64_t> waiting;   // the saves it has not answered
  const auto pump = [&] {
    for (int i = 0; i < 4; ++i) {  // what an answer lets go goes out next
      at += 300;
      out.clear();
      p.pump(at, out);
      for (const proto::DbRequest& r : out) {
        if (const auto* j = std::get_if<db::UpsertJob>(&r.op)) {
          saved.push_back(j->job);
          if (answer) {
            (void)p.on_result(proto::DbResult{r.seq, db::JobSaved{j->job.id != 0 ? j->job.id : ++row}});
          } else {
            waiting.push_back(r.seq);
          }
        }
      }
    }
  };
  p.pump(0, out);
  (void)p.on_result(proto::DbResult{out[0].seq, db::Opened{}});
  out.clear();
  p.pump(0, out);
  (void)p.on_result(proto::DbResult{out[0].seq, db::FoldEvents{1, {}}});
  REQUIRE(p.mode() == StorePath::Mode::Open);
  auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  Predicates predicates;
  const Directory cast = Directory::build(std::move(*pack), Realm::Eval, predicates);
  REQUIRE(cast.size() >= 3);
  const auto ref = [](std::uint32_t i) {
    return augur::ActorRef{augur::ActorRef::Kind::Persona, proto::ChrHandle{}, i, 0};
  };
  const auto says = [&](std::uint32_t from, std::uint32_t to, proto::Pt pt) {
    Commit c;
    c.kind = Commit::Kind::NpcSaid;
    c.persona = cast.persona(from).id;
    c.text = "Hm.";
    augur::NpcSaid e;
    e.speaker = ref(from);
    e.to = ref(to);
    e.text = std::make_shared<const std::string>(c.text);
    augur::Event ev;
    ev.kind = std::move(e);
    ev.event_class = augur::Class::P;
    ev.subject = ref(from);
    ev.object = ref(to);
    ev.t_play_ms = static_cast<PlayMs>(pt);
    p.commit(c, &ev, cast, nullptr, pt, std::nullopt);
    pump();
  };
  const std::string a = cast.persona(0).id, b = cast.persona(1).id, third = cast.persona(2).id;
  says(0, 1, 610000);
  CHECK(saved.empty());  // a line nobody has answered
  says(1, 0, 650000);
  CHECK(saved.empty());  // 40 s later: a talk of its own, not an answer
  says(0, 1, 655000);
  REQUIRE(saved.size() == 2);
  CHECK((std::set<std::string>{saved[0].persona, saved[1].persona}) == std::set<std::string>{a, b});
  CHECK(saved[0].cause == proto::JobCause::Exchange);
  CHECK(saved[0].state == proto::JobState::Queued);
  CHECK(saved[0].id == 0);
  // The next line of it: the same two jobs, up to that line.
  const proto::EventId first = saved[0].upto_event_id.value();
  saved.clear();
  says(1, 0, 660000);
  REQUIRE(saved.size() == 2);
  CHECK(saved[0].id != 0);
  CHECK(saved[0].upto_event_id.value() > first);
  // One running is left alone: the line waits for the next job.
  REQUIRE(p.runnable().size() == 2);
  proto::MemoryJob run = p.runnable().front();
  const std::string running = run.persona;
  run.state = proto::JobState::Running;
  p.save_job(run);
  pump();
  saved.clear();
  says(0, 1, 665000);
  REQUIRE(saved.size() == 1);
  CHECK(saved[0].persona != running);
  // Both done: within ten minutes of play a new talk makes none; after them it does, and one with another NPC too.
  const auto finish = [&](const std::string& who) {
    db::CommitJournal done;
    done.version.persona = who;
    p.commit_journal(done);
    pump();
  };
  finish(a);
  finish(b);
  saved.clear();
  says(0, 2, 700000);
  says(2, 0, 705000);
  REQUIRE(saved.size() == 1);  // the third's first; the one who had a job a minute ago waits
  CHECK(saved[0].persona == third);
  saved.clear();
  says(0, 1, 1300000);
  says(1, 0, 1305000);
  CHECK(saved.size() == 2);
  finish(a);
  finish(b);
  finish(third);
  // One put off after its tries is not tried again for a line: it only reaches further.
  says(0, 1, 2000000);
  says(1, 0, 2005000);
  proto::MemoryJob off = p.runnable().front();
  off.state = proto::JobState::Deferred;
  off.attempts = 3;
  p.save_job(off);
  pump();
  saved.clear();
  says(0, 1, 2010000);
  const auto again = std::find_if(saved.begin(), saved.end(), [&](const auto& j) { return j.persona == off.persona; });
  REQUIRE(again != saved.end());
  CHECK(again->state == proto::JobState::Deferred);
  CHECK(again->attempts == 3);
  finish(a);
  finish(b);
  // A line that comes while a job's first save is on its way goes in once the save is answered: never a second job.
  answer = false;
  saved.clear();
  says(0, 1, 2700000);
  says(1, 0, 2705000);
  REQUIRE(saved.size() == 2);
  says(0, 1, 2710000);
  CHECK(saved.size() == 2);
  const proto::EventId before = saved[0].upto_event_id.value();
  answer = true;
  saved.clear();
  for (const std::uint64_t seq : waiting) (void)p.on_result(proto::DbResult{seq, db::JobSaved{++row}});
  pump();
  REQUIRE(saved.size() == 2);
  CHECK(saved[0].id != 0);
  CHECK(saved[0].upto_event_id.value() == before + 1);
}

TEST_CASE("store path: one who only witnessed a deed, a death or a talk has a job of its own (MEM §3.1)") {
  StorePath p;
  p.attach(kAccount);
  p.open(the_key(), 600000, 1, 0);
  std::vector<proto::DbRequest> out;
  Mono at = 0;
  std::int64_t row = 0;
  std::vector<proto::MemoryJob> saved;
  const auto pump = [&] {
    for (int i = 0; i < 4; ++i) {
      at += 300;
      out.clear();
      p.pump(at, out);
      for (const proto::DbRequest& r : out) {
        if (const auto* j = std::get_if<db::UpsertJob>(&r.op)) {
          saved.push_back(j->job);
          (void)p.on_result(proto::DbResult{r.seq, db::JobSaved{j->job.id != 0 ? j->job.id : ++row}});
        }
      }
    }
  };
  p.pump(0, out);
  (void)p.on_result(proto::DbResult{out[0].seq, db::Opened{}});
  out.clear();
  p.pump(0, out);
  (void)p.on_result(proto::DbResult{out[0].seq, db::FoldEvents{1, {}}});
  REQUIRE(p.mode() == StorePath::Mode::Open);
  auto pack = load_content(builtin_content());
  REQUIRE(pack.has_value());
  Predicates predicates;
  const Directory cast = Directory::build(std::move(*pack), Realm::Eval, predicates);
  REQUIRE(cast.size() >= 3);
  const auto ref = [](std::uint32_t i) {
    return augur::ActorRef{augur::ActorRef::Kind::Persona, proto::ChrHandle{}, i, 0};
  };
  const auto id = [&](std::uint32_t i) { return cast.persona(i).id; };
  const auto named = [&](const std::string& who) {
    return std::count_if(saved.begin(), saved.end(), [&](const proto::MemoryJob& j) { return j.persona == who; });
  };
  // An event about persona 0, which 1 saw and which happened to 0 itself.
  const auto seen = [&](augur::EventKind kind, std::int64_t t) {
    augur::Event ev;
    ev.kind = std::move(kind);
    ev.event_class = augur::Class::P;
    ev.t_play_ms = t;
    ev.subject = ref(0);
    ev.audience = {augur::AudienceEntry{augur::PersonaId{0}, augur::How::Direct},
                   augur::AudienceEntry{augur::PersonaId{1}, augur::How::Witnessed}};
    p.write({ev}, cast, nullptr, at);
    pump();
  };
  seen(augur::PersonaSeen{augur::PersonaId{0}}, 610000);
  CHECK(saved.empty());
  seen(augur::PersonaAttacked{augur::PersonaId{0}}, 620000);
  REQUIRE(saved.size() == 1);  // the one struck keeps it for its next job
  CHECK(saved[0].persona == id(1));
  CHECK(saved[0].cause == proto::JobCause::Witness);
  CHECK(saved[0].state == proto::JobState::Queued);
  // The death that follows goes into the same job.
  const proto::EventId first = saved[0].upto_event_id.value();
  seen(augur::PersonaDied{augur::PersonaId{0}, true}, 625000);
  REQUIRE(saved.size() == 2);
  CHECK(saved[1].id != 0);
  CHECK(saved[1].upto_event_id.value() == first + 1);
  // Once it has run, no second one within ten minutes of play.
  const auto finish = [&](const std::string& who) {
    db::CommitJournal done;
    done.version.persona = who;
    p.commit_journal(done);
    pump();
    saved.clear();
  };
  finish(id(1));
  // Save for a death: it has its job whatever was made lately, and one of its own after the job that runs.
  seen(augur::PersonaAttacked{augur::PersonaId{0}}, 640000);
  CHECK(saved.empty());
  seen(augur::PersonaDied{augur::PersonaId{0}, true}, 641000);
  REQUIRE(saved.size() == 1);
  CHECK(saved[0].cause == proto::JobCause::Witness);
  proto::MemoryJob runs = saved[0];
  runs.state = proto::JobState::Running;
  p.save_job(runs);
  pump();
  saved.clear();
  seen(augur::PersonaDied{augur::PersonaId{0}, true}, 642000);
  CHECK(saved.empty());  // the one that runs is let end
  {
    db::CommitJournal done;
    done.version.persona = id(1);
    p.commit_journal(done);
    pump();
  }
  REQUIRE(named(id(1)) == 2);  // the one that ran, done, then the next
  CHECK(saved[0].state == proto::JobState::Done);
  CHECK(saved[1].state == proto::JobState::Queued);
  CHECK(saved[1].upto_event_id.value() == runs.upto_event_id.value() + 1);
  finish(id(1));
  augur::BossFightEnded won, left;
  won.outcome = augur::BossOutcome::Victory;
  left.outcome = augur::BossOutcome::Left;
  seen(won, 700000);
  CHECK(saved.empty());
  seen(left, 1230000);
  CHECK(saved.empty());  // nobody was brought down
  seen(won, 1242000);
  CHECK(named(id(1)) == 1);
  finish(id(1));
  // A talk of the Tarnished's with persona 0: one line overheard is too little, two make a job as it ends.
  const auto talk = [&](proto::ConvId conv, int lines, proto::Pt pt) {
    Commit c;
    c.conv = conv;
    c.persona = id(0);
    c.kind = Commit::Kind::Started;
    p.commit(c, nullptr, cast, nullptr, pt, std::nullopt);
    for (int i = 0; i < lines; ++i) {
      c.kind = Commit::Kind::PlayerSaid;
      c.text = "Hm.";
      augur::PlayerSaid e;
      e.text = std::make_shared<const std::string>(c.text);
      augur::Event ev;
      ev.kind = std::move(e);
      ev.event_class = augur::Class::P;
      ev.subject = augur::ActorRef{augur::ActorRef::Kind::Player, proto::ChrHandle{}, 0, 0};
      ev.object = ref(0);
      ev.t_play_ms = static_cast<PlayMs>(pt + 1000 * (i + 1));
      ev.audience = {augur::AudienceEntry{augur::PersonaId{0}, augur::How::Direct},
                     augur::AudienceEntry{augur::PersonaId{2}, augur::How::Overheard}};
      p.commit(c, &ev, cast, nullptr, pt + 1000 * (i + 1), std::nullopt);
    }
    pump();
    CHECK(saved.empty());  // the talk goes on
    c.kind = Commit::Kind::Ended;
    c.player_lines = static_cast<std::uint32_t>(lines);
    c.committed = static_cast<std::uint32_t>(lines);
    augur::Event ev;
    ev.kind = augur::ConversationEnded{};
    ev.event_class = augur::Class::P;
    ev.subject = ref(0);
    ev.t_play_ms = static_cast<PlayMs>(pt + 10000);
    ev.audience = {augur::AudienceEntry{augur::PersonaId{0}, augur::How::Direct}};
    p.commit(c, &ev, cast, nullptr, pt + 10000, std::nullopt);
    pump();
  };
  talk(1, 1, 2000000);
  CHECK(saved.empty());
  talk(2, 2, 2100000);
  REQUIRE(saved.size() == 2);  // the one spoken with has a job of its own beside it
  const auto of = [&](int persona) {
    return std::ranges::count_if(saved, [&](const auto& j) {
      return j.persona == id(persona) &&
             j.cause == (persona == 0 ? proto::JobCause::Conversation : proto::JobCause::Witness);
    });
  };
  CHECK(of(0) == 1);
  CHECK(of(2) == 1);
}

TEST_CASE("store path: the Combat lines table names one who fights only once spoken with on this journey") {
  // The Lantern-Keeper with a line for each moment of a fight.
  std::vector<ContentFile> files = content_with_overrides();
  std::string text(shipped_text("personas/lantern_keeper.toml"));
  const std::size_t seed = text.find("[seed]");
  REQUIRE(seed != std::string::npos);
  std::string lines;
  for (const std::string_view key : kPersonaCombatKeys) {
    lines.append(key).append(" = [\"The lamp holds.\", \"Mind the lamp.\", \"Not by my lamp.\"]\n");
  }
  text.insert(text.find('\n', seed) + 1, lines);
  files.push_back(over("personas/lantern_keeper.toml", text));
  TempDir dir;
  Session s(dir.path(), 600000, false, true);
  (void)s.feed(CoreInput{CoreInput::Account{kAccount, "newest", true}});
  const auto errors = s.core.load_content(files, Realm::Eval);
  for (const ContentError& e : errors) MESSAGE(describe(e));
  REQUIRE(errors.empty());
  const auto rows = [&s] {
    std::vector<std::string> named;
    for (const proto::PoolCardRow& r : s.core.pools_view().cards) {
      if (r.label == "Lantern-Keeper") named.push_back(r.met ? "met" : "not met");
    }
    return named;
  };
  CHECK(rows().empty());  // nobody met: no row, and no word that there will be one
  s.boot();
  s.world(40);
  REQUIRE(s.core.pools().attached());
  CHECK(rows().empty());  // seen beside the road, and never spoken with
  s.talk("Is the lamp yours?", "Hm. It keeps me as I keep it.");
  s.t += 250;
  (void)s.feed(in(loading(s.t)));  // the talk's end
  s.world(4);
  CHECK(rows() == std::vector<std::string>{"met"});
  const std::size_t kinds = static_cast<std::size_t>(
      std::count_if(s.core.identity().cards().cards.begin(), s.core.identity().cards().cards.end(),
                    [](const Card& c) { return c.may_speak(); }));
  CHECK(s.core.pools_view().cards.size() == kinds + 1);
}

TEST_CASE("store path (0014): off game a saved character is read as in the game, and nothing is ever written") {
  TempDir dir;
  const std::string fp8 = the_key().fp8;
  constexpr std::uint8_t slot = 3;
  {
    Session s(dir.path());
    s.boot();
    s.world(30);
    s.talk("Is your work heavy?", "Heavy enough.");
    s.world(4);
    REQUIRE(s.core.store().mode() == StorePath::Mode::Open);
    REQUIRE_FALSE(s.core.store().facts().empty());
  }
  Session s(dir.path(), 0, false);
  (void)s.feed(CoreInput{CoreInput::OffGame{}});
  CHECK(s.core.state().off_game);
  (void)s.feed(CoreInput{CoreInput::Browse{slot, fp8}});  // before the account: there is nowhere to look
  CHECK(s.sent.empty());
  (void)s.feed(CoreInput{CoreInput::Account{kAccount, "newest", true}});
  s.answering = false;
  (void)s.feed(CoreInput{CoreInput::Browse{slot, fp8}});
  REQUIRE(s.sent.size() == 1);
  CHECK(std::holds_alternative<db::Browse>(s.sent[0].op));
  CHECK(s.core.store().mode() == StorePath::Mode::Opening);
  s.answer();
  s.answer();
  REQUIRE(s.sent.size() == 2);
  CHECK(std::holds_alternative<db::EventsForFold>(s.sent[1].op));
  CHECK(s.core.store().mode() == StorePath::Mode::Open);
  CHECK(s.core.store().reading());
  CHECK(s.core.store().read_at() > 600000);
  CHECK(s.core.store().journey() == 1);
  CHECK_FALSE(s.core.store().facts().empty());
  CHECK(s.store.reading());

  // Whatever comes in: no request to a model, no word, no write, no command to the game, no gate.
  s.answering = true;
  const std::size_t before = s.sent.size();
  const auto nothing = [&](const Outputs& o) {
    CHECK(o.requests.empty());
    CHECK(o.game.empty());
    CHECK(o.events.empty());
    CHECK(o.commits.empty());
    CHECK(o.barks.empty());
    CHECK(o.ui.toasts.empty());
    CHECK_FALSE(o.ui.page.has_value());
    CHECK_FALSE(o.ai_allowed);
    CHECK_FALSE(o.state.gate_open);
    CHECK(o.state.phase == Phase::Gate);
    CHECK(o.state.off_game);
  };
  nothing(s.feed(in(data_ready())));
  nothing(s.feed(in(playthrough_ready())));
  nothing(s.feed(CoreInput{proto::NetHealth{true}}));
  CHECK(s.core.net().dialogue);
  for (int i = 0; i < 40; ++i) {
    s.t += 250;
    nothing(s.feed(in(s.snap())));
  }
  nothing(s.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}}));
  nothing(s.feed(CoreInput{CoreInput::Prebake{}}));
  nothing(s.feed(CoreInput{CoreInput::Forget{1, ""}}));
  nothing(s.feed(CoreInput{CoreInput::MemoryChoice{db::Choice::Forget}}));
  nothing(s.feed(CoreInput{CoreInput::Picture{1, 1, 10, 10}}));
  nothing(s.feed(CoreInput{CoreInput::PortraitTaken{1, "lantern_keeper"}}));
  nothing(s.feed(CoreInput{BootBanner{BannerReason::UnknownBuild, "x"}}));
  nothing(s.feed(CoreInput{CoreInput::Pause{true}}));
  CHECK(s.core.state().ai_paused);
  for (int i = 0; i < 600; ++i) {
    s.t += 1000;
    nothing(s.feed(CoreInput{CoreInput::Tick{}}));
  }
  CHECK(s.sent.size() == before);
  CHECK_FALSE(s.core.can_forget(1));
  CHECK(s.core.forgets() == 0);

  // Another character: the first is closed. One that is not there leaves no file open, and says why.
  (void)s.feed(CoreInput{CoreInput::Browse{static_cast<std::uint8_t>(slot + 1), fp8}});
  REQUIRE(s.sent.size() == before + 2);
  CHECK(std::holds_alternative<db::Close>(s.sent[before].op));
  CHECK(std::holds_alternative<db::Browse>(s.sent[before + 1].op));
  CHECK(s.core.store().mode() == StorePath::Mode::Down);
  CHECK(s.core.store().facts().empty());
  (void)s.feed(CoreInput{CoreInput::Browse{slot, fp8}});
  CHECK(s.core.store().mode() == StorePath::Mode::Open);
}

TEST_CASE("store path (0014): a core that has heard of a game never goes off game, and takes no character to look at") {
  TempDir dir;
  Session s(dir.path());
  s.boot();
  s.world(30);
  const std::size_t before = s.sent.size();
  (void)s.feed(CoreInput{CoreInput::OffGame{}});
  CHECK_FALSE(s.core.state().off_game);
  (void)s.feed(CoreInput{CoreInput::Browse{0, "0a1b2c3d"}});
  CHECK(s.core.store().mode() == StorePath::Mode::Open);
  CHECK_FALSE(s.core.store().reading());
  for (std::size_t i = before; i < s.sent.size(); ++i) CHECK_FALSE(std::holds_alternative<db::Browse>(s.sent[i].op));
}
