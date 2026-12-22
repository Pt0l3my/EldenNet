// The bark scheduler in the core (core.hpp, barks.hpp; v0.4 slice 2): from a snapshot to Augur's Engaged to a BarkView
// in the model, BarkShown back and a K NpcSaid with its audience; held where the checks record holds nothing (the
// shipped cards, the game's realm); no line within 3 s of a conversation's end (NPC 9.6's conversation_end); nothing
// after a loading screen; a persona's own greeting, live, from its call to its stored NpcSaid, answered by rule 0, and
// on the core's own speech its answer's Recall line or interjections alone (v0.4 slice 4). Invented characters, the
// stubs' speech unless said, the eval's realm for the ci: records.
#include <doctest.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <random>
#include <string>
#include <vector>

#include "../identity/who_rig.hpp"
#include "../snapshots.hpp"
#include "en/core/stubs.hpp"
#include "en/store/store.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

constexpr std::uint64_t kSoldier = 0x700;
constexpr std::uint64_t kOther = 0x710;

proto::Chr soldier(std::uint64_t h, std::array<float, 3> pos, std::uint32_t hp) {
  proto::Chr c;
  c.handle = proto::ChrHandle{h};
  c.param = 43110100;  // the castle soldiers' range, verified by a ci: record in these tests
  c.team = kHostile;
  c.pos = pos;
  c.dist_m = std::sqrt(pos[0] * pos[0] + pos[1] * pos[1] + pos[2] * pos[2]);
  c.hp = proto::Meter{hp, 500};
  c.on_screen = true;
  c.kind = 5;
  return c;
}

// The castle soldiers verified (ci:) and recorded `scripted = "none"`, as S7's camps would.
std::vector<ContentFile> camp_content() {
  const std::string path = "archetypes/godrick_soldier.toml";
  std::string card = with_replaced(shipped_text(path), "verified = false, evidence = []",
                                   "verified = true, evidence = [\"ci: a fixture's range\"]");
  card = with_replaced(card, "scripted = \"unknown\"", "scripted = \"none\"");
  std::vector<ContentFile> files = content_with_overrides();
  files.push_back(over(path, card));
  return files;
}

struct Field {
  // The stubs' speech, or the core's own (`real`: the content's templates and lexicon, as in game).
  explicit Field(bool real = false) : core(real ? Core() : Core(speech.parts())) {}

  stubs::StubSpeech speech;
  Core core;
  Mono t = 0;
  std::vector<augur::Event> events;
  std::vector<BarkNote> notes;
  std::vector<proto::BarkView> views;
  std::vector<proto::GameCommand::SetTracked> tracked;  // every SetTracked the core sent, in order
  std::vector<std::uint32_t> to_ack;
  std::vector<proto::Chr> chars;
  std::vector<proto::LlmRequest> requests;  // every request the core sent, in order
  std::optional<proto::PageView> page;      // the lower third after the last step
  bool ack = true;
  bool keeper = false;  // the Lantern-Keeper at 2 m
  store::StoreCore* store = nullptr;  // set: every store request is answered in order, as T9 would
  std::vector<proto::DbRequest> db;   // every store request the core sent, in order
  std::vector<CallNote> calls;        // every note for the calls' record, in order
  std::vector<proto::RequestId> cancels;  // every request the core cancelled, in order

  Outputs feed(CoreInput in) {
    Outputs o = core.step(std::move(in), t);
    for (const proto::DbRequest& r : o.db) db.push_back(r);
    if (store != nullptr) {
      for (const proto::DbRequest& r : o.db) (void)feed(CoreInput{store->handle(r)});
    }
    events.insert(events.end(), o.events.begin(), o.events.end());
    for (const BarkNote& n : o.barks) {
      notes.push_back(n);
      if (n.what == BarkNote::What::Admitted && ack) to_ack.push_back(n.id);
    }
    views = o.ui.barks;
    for (const proto::LlmRequest& r : o.requests) requests.push_back(r);
    calls.insert(calls.end(), o.calls.begin(), o.calls.end());
    cancels.insert(cancels.end(), o.cancels.begin(), o.cancels.end());
    page = o.ui.page;
    for (const proto::GameCommand& c : o.game) {
      if (const auto* t = std::get_if<proto::GameCommand::SetTracked>(&c.payload)) tracked.push_back(*t);
    }
    return o;
  }
  void start(const std::vector<ContentFile>& content, Realm realm = Realm::Eval) {
    const auto errors = core.load_content(content, realm);
    for (const ContentError& e : errors) MESSAGE(describe(e));
    REQUIRE(errors.empty());
    core.set_game_build("2.7.2.0-ww");
    (void)feed(in(data_ready()));
    (void)feed(CoreInput{proto::NetHealth{true}});
    (void)feed(in(playthrough_ready()));
    snaps(24);  // past the gate's 5 s hold: no longer dormant
    REQUIRE(core.state().phase == Phase::InWorld);
    REQUIRE_FALSE(core.state().dormant);
  }
  void snaps(int n) {
    for (int i = 0; i < n; ++i) {
      t += 250;
      for (const std::uint32_t v : to_ack) (void)feed(CoreInput{proto::UiEvent{proto::UiEvent::BarkShown{v, t}}});
      to_ack.clear();
      proto::WorldSnapshot s = test::world(t);
      s.player->handle = proto::ChrHandle{1};
      s.player->hp = proto::Meter{400, 400};
      s.ui.hud = proto::HudState::Default;
      s.ui.subtitles_on = true;
      if (keeper) {
        proto::Chr k = soldier(0x500, {2, 0, 0}, 100);
        k.param = 81100;
        k.team = kFriendly;
        (void)s.chars.try_push_back(k);
      }
      for (const proto::Chr& c : chars) (void)s.chars.try_push_back(c);
      (void)feed(in(s));
    }
  }
  // The Tarnished strikes: the character's HP drops, last hit by the Tarnished.
  void strike(std::uint64_t h, std::uint32_t dmg) {
    for (proto::Chr& c : chars) {
      if (c.handle.raw == h) {
        c.hp.cur -= dmg;
        c.last_hit_by = proto::ChrHandle{1};
      }
    }
  }
  [[nodiscard]] std::size_t count(BarkNote::What w) const {
    return static_cast<std::size_t>(
        std::count_if(notes.begin(), notes.end(), [&](const BarkNote& n) { return n.what == w; }));
  }
};

}  // namespace

TEST_CASE("core barks: a struck soldier's engaged line, in the model, shown, and heard as a K NpcSaid") {
  Field f;
  f.start(camp_content());
  CHECK(f.core.triggers().rows().size() >= 9);
  f.chars.push_back(soldier(kSoldier, {6, 0, 0}, 500));
  f.snaps(2);
  f.strike(kSoldier, 40);
  f.snaps(1);
  REQUIRE(f.count(BarkNote::What::Admitted) == 1);
  CHECK(f.notes[0].trigger == "engaged");
  CHECK(f.notes[0].kind_key == "card:godrick_soldier");
  REQUIRE(f.views.size() == 1);
  CHECK(f.views[0].speaker == proto::ChrHandle{kSoldier});
  CHECK(f.views[0].name == "Castle soldier");  // the card's label_fallback, for the feed and the chevron
  CHECK(f.views[0].surface == proto::BarkSurface::Label);
  // Its speaker's head asked of the render feed, once.
  REQUIRE_FALSE(f.tracked.empty());
  REQUIRE(f.tracked.back().handles.size() == 1);
  CHECK(f.tracked.back().handles[0] == proto::ChrHandle{kSoldier});
  const std::size_t sent = f.tracked.size();
  f.snaps(1);
  CHECK(f.tracked.size() == sent);
  CHECK(f.count(BarkNote::What::Shown) == 1);
  // Its row on Tools › Event monitor, numbered as the pages number journeys: another number's is never shown.
  const std::vector<proto::LineFate> fates = f.core.fates();
  REQUIRE_FALSE(fates.empty());
  for (const proto::LineFate& x : fates) CHECK(x.journey == f.core.store().journey());
  CHECK(std::any_of(fates.begin(), fates.end(),
                    [](const proto::LineFate& x) { return x.result == proto::LineFate::Result::Played; }));
  const auto said = std::find_if(f.events.begin(), f.events.end(),
                                 [](const augur::Event& e) { return std::holds_alternative<augur::NpcSaid>(e.kind); });
  REQUIRE(said != f.events.end());
  CHECK(std::get<augur::NpcSaid>(said->kind).motive == augur::Motive::Engaged);
  CHECK(said->event_class == augur::Class::K);
  CHECK(said->audience.empty());  // a card never enters an audience, and no persona is near
  CHECK(said->subject->kind == augur::ActorRef::Kind::Card);
  // The feed's 4 s over, the line goes, and so does its head.
  f.snaps(17);
  CHECK(f.views.empty());
  REQUIRE(f.tracked.size() == sent + 1);
  CHECK(f.tracked.back().handles.size() == 0);
  // A loading screen lets every line go, and the next world starts clean.
  f.t += 250;
  (void)f.feed(in(loading(f.t)));
  CHECK(f.views.empty());
}

TEST_CASE("core barks: floating labels off: the feed's line alone, and no head asked of the render feed") {
  Field f;
  f.start(camp_content());
  Behaviour b = f.core.behaviour();
  b.features.labels = false;
  REQUIRE_FALSE(f.core.set_behaviour(b).has_value());
  f.chars.push_back(soldier(kSoldier, {6, 0, 0}, 500));
  f.snaps(2);
  f.strike(kSoldier, 40);
  f.snaps(1);
  REQUIRE(f.views.size() == 1);
  CHECK(f.views[0].surface == proto::BarkSurface::Feed);
  CHECK(std::none_of(f.tracked.begin(), f.tracked.end(),
                     [](const proto::GameCommand::SetTracked& t) { return t.handles.size() != 0; }));
}

TEST_CASE("core barks: unknown means held: the shipped card, and the game's realm, say nothing") {
  {
    Field f;
    f.start(verified_godrick());  // verified, but its card not recorded `scripted = "none"`
    f.chars.push_back(soldier(kSoldier, {6, 0, 0}, 500));
    f.snaps(2);
    f.strike(kSoldier, 40);
    f.snaps(4);
    CHECK(f.notes.empty());
  }
  {
    Field f;
    f.start(camp_content(), Realm::Game);  // a ci: record never holds in the game's realm: the fallback card
    f.chars.push_back(soldier(kSoldier, {6, 0, 0}, 500));
    f.snaps(2);
    f.strike(kSoldier, 40);
    f.snaps(4);
    CHECK(f.notes.empty());
  }
}

TEST_CASE("core barks: no line within 3 s of a conversation's end (NPC 9.6's conversation_end)") {
  Field f;
  f.keeper = true;
  f.start(camp_content());
  f.chars.push_back(soldier(kSoldier, {20, 0, 0}, 500));  // 18 m from the Lantern-Keeper: past the 15 m rule
  f.chars.push_back(soldier(kOther, {20, 4, 0}, 500));
  f.snaps(2);
  (void)f.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
  REQUIRE(f.core.conversation().state() != proto::ConvState::Closed);
  (void)f.feed(CoreInput{proto::UiEvent{proto::UiEvent::Close{proto::CloseReason::Escape, "", ""}}});
  f.snaps(1);
  REQUIRE(f.core.conversation().state() == proto::ConvState::Closed);
  const Mono ended = f.t;
  f.strike(kSoldier, 40);
  f.snaps(1);
  CHECK(f.notes.empty());  // the quiet: its Engaged comes within 3 s
  f.snaps(12);
  CHECK(f.notes.empty());  // and the engagement does not start again
  // After the quiet, the other soldier's engagement speaks.
  REQUIRE(f.t >= ended + 3000);
  f.strike(kOther, 40);
  f.snaps(1);
  REQUIRE(f.count(BarkNote::What::Admitted) == 1);
  CHECK(f.notes[0].speaker == proto::ChrHandle{kOther});
}

namespace {

// The camp's content, with S8's sleep signal for the castle soldiers verified (ci:): their calm lines may play.
std::vector<ContentFile> awake_content() {
  std::vector<ContentFile> files = camp_content();
  const std::string path = "checks/2.7.2.0-ww.toml";
  files.push_back(over(path, with_replaced(shipped_text(path), "sleep = {}",
                                           "sleep = { \"card:godrick_soldier\" = { verified = true, "
                                           "evidence = [\"ci: a fixture's sleep signal\"] } }")));
  return files;
}

proto::Chr idler(std::array<float, 3> pos) {
  proto::Chr c = soldier(kSoldier, pos, 500);
  c.team = kFriendly;
  c.asleep = false;
  return c;
}

}  // namespace

TEST_CASE("core barks: an idle remark, behind S8's calm gate; the talk key takes it down with the new epoch") {
  {
    Field f;
    f.start(camp_content());  // S8 not verified: no calm line (O44)
    f.chars.push_back(idler({12, 0, 0}));
    f.snaps(130);
    CHECK(f.notes.empty());
  }
  Field f;
  f.keeper = true;
  f.start(awake_content());
  f.chars.push_back(idler({18, 0, 0}));  // 16 m from the Lantern-Keeper: past the 15 m rule before S3
  for (int i = 0; i < 130 && f.count(BarkNote::What::Shown) == 0; ++i) f.snaps(1);
  REQUIRE(f.count(BarkNote::What::Shown) == 1);
  CHECK(f.notes[0].trigger == "idle");
  CHECK(f.notes[0].cls == LineClass::Ambient);
  const auto& seeds = f.core.identity().cards().find("godrick_soldier")->seed.at("idle");
  CHECK(std::find(seeds.begin(), seeds.end(), f.notes[0].text) != seeds.end());
  REQUIRE(f.views.size() == 1);
  (void)f.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
  REQUIRE(f.core.conversation().state() != proto::ConvState::Closed);
  CHECK(f.views.empty());
  CHECK(f.notes.back().why == "epoch");
}

TEST_CASE("core barks: a soldier's own quiet line: its tick, one bark_live call, the answer shown and heard") {
  Field f;
  f.start(awake_content());
  f.chars.push_back(idler({12, 0, 0}));
  const auto calls = [&] {
    std::vector<proto::LlmRequest> out;
    for (const proto::LlmRequest& r : f.requests) {
      if (const auto* c = std::get_if<proto::ChatRequest>(&r.body); c != nullptr && c->slot == proto::kBarkLive) {
        out.push_back(r);
      }
    }
    return out;
  };
  for (int i = 0; i < 1000 && calls().empty(); ++i) f.snaps(1);  // two periods of autonomy at most
  REQUIRE(calls().size() == 1);
  const proto::LlmRequest call = calls()[0];
  CHECK(call.id >= kLiveLineRequests);
  CHECK(call.id < kPoolRequests);
  const auto& chat = std::get<proto::ChatRequest>(call.body);
  CHECK(chat.purpose == proto::Purpose::OwnInitiative);
  // Its row on AI › Requests: the core's note, with the card's label as its speaker.
  CHECK(std::find_if(f.calls.begin(), f.calls.end(), [&](const CallNote& n) {
          return n.request == call.id && n.speaker == "Castle soldier" && n.slot == proto::kBarkLive;
        }) != f.calls.end());
  proto::LlmEvent e;
  e.kind = proto::EventKind::Ended;
  e.id = call.id;
  proto::ChatResult r;
  r.text = "These boots let the water in.";
  r.model = "invented-model";
  e.chat = r;
  (void)f.feed(CoreInput{e});
  f.snaps(2);
  const auto shown = std::find_if(f.notes.begin(), f.notes.end(), [&](const BarkNote& n) {
    return n.what == BarkNote::What::Shown && n.text == "These boots let the water in.";
  });
  REQUIRE(shown != f.notes.end());
  CHECK(shown->trigger == "autonomy");
  CHECK(shown->live);
  CHECK(shown->speaker == proto::ChrHandle{kSoldier});
  const auto said = std::find_if(f.events.rbegin(), f.events.rend(),
                                 [](const augur::Event& ev) { return std::holds_alternative<augur::NpcSaid>(ev.kind); });
  REQUIRE(said != f.events.rend());
  CHECK(std::get<augur::NpcSaid>(said->kind).motive == augur::Motive::Autonomy);
  CHECK(said->event_class == augur::Class::K);
  // A loading screen forgets a call under way: a late answer is nobody's.
  for (int i = 0; i < 1000 && calls().size() < 2; ++i) f.snaps(1);
  REQUIRE(calls().size() == 2);
  f.t += 250;
  (void)f.feed(in(loading(f.t)));
  e.id = calls()[1].id;
  (void)f.feed(CoreInput{e});
  const auto late = std::count_if(f.notes.begin(), f.notes.end(), [](const BarkNote& n) {
    return n.what == BarkNote::What::Shown && n.live;
  });
  CHECK(late == 1);
}

namespace {

namespace fs = std::filesystem;

class TempDir {
 public:
  TempDir() {
    static std::atomic<unsigned> n{0};
    path_ = fs::temp_directory_path() /
            ("en-core-pools-" + std::to_string(std::random_device{}()) + "-" + std::to_string(n.fetch_add(1)));
    fs::create_directories(path_);
  }
  ~TempDir() {
    std::error_code ec;
    fs::remove_all(path_, ec);
  }
  TempDir(const TempDir&) = delete;
  TempDir& operator=(const TempDir&) = delete;
  [[nodiscard]] const fs::path& path() const { return path_; }

 private:
  fs::path path_;
};

store::StoreCfg pools_config(const fs::path& dir) {
  store::StoreCfg c;
  c.saves = dir / "saves";
  c.pools = dir / "pools.sqlite";
  c.build = "test-build";
  c.wall = [] { return std::int64_t{1764201600}; };
  c.mono_ms = [] { return std::uint64_t{0}; };
  c.free_bytes = [](const fs::path&) -> std::optional<std::uint64_t> { return 10ull << 30; };
  return c;
}

proto::db::PoolPut idle_lines(const Card& c, const std::string& hash, const std::string& variant,
                              std::vector<std::string> texts) {
  proto::db::PoolPut put;
  put.card = c.id;
  put.card_hash = hash;
  put.variant = variant;
  put.trigger = "idle";
  put.ctx = "-:-:-";  // the fallback's last step: any region, time and weather
  for (std::string& t : texts) {
    std::string norm;
    for (const char ch : t) {
      if (std::isalnum(static_cast<unsigned char>(ch)) != 0) norm += static_cast<char>(std::tolower(ch));
    }
    put.lines.push_back(proto::db::PoolLine{std::move(t), std::move(norm)});
  }
  put.model_fp = "test-model";
  return put;
}

}  // namespace

TEST_CASE("core barks: the pools file: older hashes retired at load, a variant read when seen, an idle line from it") {
  TempDir dir;
  store::StoreCore st(pools_config(dir.path()));
  Field f;
  f.store = &st;
  f.keeper = true;
  // A line of an older hash of the card, as an earlier version of the content left it.
  std::uint64_t seq = proto::db::kPoolSeq + 1000;
  const auto run = [&](proto::DbRequest::Op op) { return st.handle(proto::DbRequest{seq++, std::move(op)}); };
  {
    Card old;
    old.id = "godrick_soldier";
    REQUIRE(std::holds_alternative<proto::db::Done>(
        run(idle_lines(old, "00000000", "veteran", {"An invented line of the older card."})).result));
  }
  (void)f.feed(CoreInput{CoreInput::Account{0, "none", true}});  // no account: memory off; the pools file is global
  CHECK(f.core.pools().attached());
  f.start(awake_content());
  const Card& c = *f.core.identity().cards().find("godrick_soldier");
  REQUIRE(c.hash != "00000000");
  // The load retired every card's other hashes, once: the kinds', and those of the profiles who fight.
  const auto retires = std::count_if(f.db.begin(), f.db.end(), [](const proto::DbRequest& r) {
    return std::holds_alternative<proto::db::PoolRetire>(r.op);
  });
  CHECK(retires == static_cast<std::ptrdiff_t>(f.core.identity().cards().cards.size() +
                                                 f.core.identity().persona_cards().size()));
  CHECK(std::all_of(f.db.begin(), f.db.end(), [](const proto::DbRequest& r) { return r.seq >= proto::db::kPoolSeq; }));
  {
    const proto::DbResult q = run(proto::db::PoolQuery{c.id, "00000000", "veteran"});
    REQUIRE(std::holds_alternative<proto::db::PoolRows>(q.result));
    CHECK(std::get<proto::db::PoolRows>(q.result).lines.empty());
  }
  CHECK(f.core.pools().asked() == 0);  // no card in the world yet
  // The card's lines now, for every variant; then a soldier at ease, whose variant is read once.
  const std::vector<std::string> mine = {"An invented idle line.", "Another invented idle line."};
  for (const CardVariant& v : c.variants) {
    REQUIRE(std::holds_alternative<proto::db::Done>(run(idle_lines(c, c.hash, v.id, mine)).result));
  }
  f.chars.push_back(idler({18, 0, 0}));
  for (int i = 0; i < 130 && f.count(BarkNote::What::Shown) == 0; ++i) f.snaps(1);
  CHECK(f.core.pools().asked() == 1);
  CHECK(f.core.pools().answered() == 1);
  CHECK_FALSE(f.core.pools().off());
  CHECK(f.core.pools().cache().size() == mine.size());
  REQUIRE(f.count(BarkNote::What::Shown) == 1);
  CHECK(f.notes[0].trigger == "idle");
  CHECK(std::find(mine.begin(), mine.end(), f.notes[0].text) != mine.end());
  CHECK_FALSE(f.notes[0].seed);
  const auto queries = std::count_if(f.db.begin(), f.db.end(), [](const proto::DbRequest& r) {
    return std::holds_alternative<proto::db::PoolQuery>(r.op);
  });
  CHECK(queries == 1);
}

TEST_CASE("core barks: without the shell's word, or with the pools file missing, the seeds serve and nothing waits") {
  {
    Field f;
    f.keeper = true;
    f.start(awake_content());
    f.chars.push_back(idler({18, 0, 0}));
    for (int i = 0; i < 130 && f.count(BarkNote::What::Shown) == 0; ++i) f.snaps(1);
    CHECK(f.db.empty());
    REQUIRE(f.count(BarkNote::What::Shown) == 1);
    CHECK(f.notes[0].seed);
  }
  TempDir dir;
  store::StoreCfg cfg = pools_config(dir.path());
  cfg.pools.clear();  // T9 has no pools path: every pools request answers NotOpen
  store::StoreCore st(std::move(cfg));
  Field f;
  f.store = &st;
  f.keeper = true;
  (void)f.feed(CoreInput{CoreInput::Account{0, "none", true}});
  f.start(awake_content());
  CHECK(f.core.pools().off() == proto::db::Fault::NotOpen);
  const std::size_t sent = f.db.size();
  f.chars.push_back(idler({18, 0, 0}));
  for (int i = 0; i < 130 && f.count(BarkNote::What::Shown) == 0; ++i) f.snaps(1);
  CHECK(f.db.size() == sent);
  REQUIRE(f.count(BarkNote::What::Shown) == 1);
  CHECK(f.notes[0].seed);
}

TEST_CASE("core own lines: the Lantern-Keeper greets: a live call, a page at CameNear, a P NpcSaid, no conversation") {
  Field f;
  std::vector<ContentFile> files = content_with_overrides();
  files.push_back(over("checks/2.7.2.0-ww.toml",
                       with_replaced(shipped_text("checks/2.7.2.0-ww.toml"),
                                     "observer = { verified = false, evidence = [] }",
                                     "observer = { verified = true, evidence = [\"ci: a fixture's own\"] }")));
  f.start(files);
  REQUIRE(f.core.state().level >= Level::L3);
  f.keeper = true;  // at 2 m: inside the prepare ring at once
  f.snaps(1);
  REQUIRE(f.requests.size() == 1);
  const proto::RequestId id = f.requests[0].id;
  CHECK(id >= kOwnLineRequests);
  CHECK(id < kMemoryRequests);
  CHECK(std::get<proto::ChatRequest>(f.requests[0].body).slot == proto::kDialogue);
  // Own-initiative dialogue, with the input epoch it was made at: the client refuses it otherwise.
  CHECK(std::get<proto::ChatRequest>(f.requests[0].body).purpose == proto::Purpose::OwnInitiative);
  CHECK(f.requests[0].epoch.has_value());
  proto::LlmEvent d;
  d.kind = proto::EventKind::Delta;
  d.id = id;
  d.text = "Rest a while by the lamp.";
  (void)f.feed(CoreInput{d});
  proto::LlmEvent e;
  e.kind = proto::EventKind::Ended;
  e.id = id;
  e.chat = proto::ChatResult{};
  (void)f.feed(CoreInput{e});
  CHECK_FALSE(f.page);
  f.snaps(6);  // CameNear: within talk_m for 1 s
  REQUIRE(f.page);
  CHECK(f.page->id.conv == 0);
  CHECK(f.page->text == "Rest a while by the lamp.");
  const auto said = [&] {
    return std::count_if(f.events.begin(), f.events.end(),
                         [](const augur::Event& ev) { return std::holds_alternative<augur::NpcSaid>(ev.kind); });
  };
  CHECK(said() == 0);
  (void)f.feed(CoreInput{proto::UiEvent{proto::UiEvent::PageShown{f.page->id, f.t}}});
  REQUIRE(said() == 1);
  const auto ev = std::find_if(f.events.begin(), f.events.end(),
                               [](const augur::Event& x) { return std::holds_alternative<augur::NpcSaid>(x.kind); });
  const auto& npc = std::get<augur::NpcSaid>(ev->kind);
  CHECK(ev->event_class == augur::Class::P);
  CHECK(npc.motive == augur::Motive::GreetPlayer);
  CHECK_FALSE(npc.conv);
  REQUIRE(npc.to);
  CHECK(npc.to->kind == augur::ActorRef::Kind::Player);
  CHECK(*npc.text == "Rest a while by the lamp.");
  CHECK(npc.speaker.kind == augur::ActorRef::Kind::Persona);
  // The next approach waits for greet_player's 600 s, which this session's record keeps across a load.
  f.keeper = false;
  f.snaps(4);
  f.keeper = true;
  f.snaps(4);
  CHECK(f.requests.size() == 1);
}

TEST_CASE("core own lines: the Tarnished answers the Lantern-Keeper's greeting within 10 s: opened_by = Npc(line)") {
  Field f;
  std::vector<ContentFile> files = content_with_overrides();
  files.push_back(over("checks/2.7.2.0-ww.toml",
                       with_replaced(shipped_text("checks/2.7.2.0-ww.toml"),
                                     "observer = { verified = false, evidence = [] }",
                                     "observer = { verified = true, evidence = [\"ci: a fixture's own\"] }")));
  f.start(files);
  f.keeper = true;
  f.snaps(1);
  REQUIRE(f.requests.size() == 1);
  proto::LlmEvent d;
  d.kind = proto::EventKind::Delta;
  d.id = f.requests[0].id;
  d.text = "Rest a while by the lamp.";
  (void)f.feed(CoreInput{d});
  proto::LlmEvent e;
  e.kind = proto::EventKind::Ended;
  e.id = d.id;
  e.chat = proto::ChatResult{};
  (void)f.feed(CoreInput{e});
  f.snaps(6);
  REQUIRE(f.page);
  const std::uint32_t line = f.page->id.reply;
  (void)f.feed(CoreInput{proto::UiEvent{proto::UiEvent::PageShown{f.page->id, f.t}}});
  f.snaps(8);  // the observer's 3 s since the keeper came near; still within the line's 10 s
  (void)f.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
  REQUIRE(f.core.conversation().state() != proto::ConvState::Closed);
  const auto started = std::find_if(f.events.begin(), f.events.end(), [](const augur::Event& x) {
    return std::holds_alternative<augur::ConversationStarted>(x.kind);
  });
  REQUIRE(started != f.events.end());
  const auto& opener = std::get<augur::ConversationStarted>(started->kind).opened_by;
  CHECK(opener.kind == augur::Opener::Kind::Npc);
  CHECK(opener.line == line);
  // The line is the conversation's first NPC turn in block 6, before the Tarnished's first line.
  const std::size_t sent = f.requests.size();
  (void)f.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"What of the oil?"}}});
  REQUIRE(f.requests.size() == sent + 1);
  const std::vector<Turn>& history = f.speech.prompt.history;
  REQUIRE(history.size() == 1);
  CHECK(history[0].who == Turn::Who::Persona);
  CHECK(history[0].text == "Rest a while by the lamp.");
}

TEST_CASE("core own lines on the core's own speech: a Recall line is dropped; interjections alone give the seed") {
  struct Case {
    const char* answer;
    const char* shown;
  };
  for (const Case& c : {Case{"Recall: the lamp, the road.\nRest a while by the lamp.", "Rest a while by the lamp."},
                        Case{"Hm.", "Hm. Another traveller."}, Case{"Recall: the lamp, the road.", nullptr}}) {
    CAPTURE(c.answer);
    Field f(true);
    std::vector<ContentFile> files = content_with_overrides();
    files.push_back(over("checks/2.7.2.0-ww.toml",
                         with_replaced(shipped_text("checks/2.7.2.0-ww.toml"),
                                       "observer = { verified = false, evidence = [] }",
                                       "observer = { verified = true, evidence = [\"ci: a fixture's own\"] }")));
    f.start(files);
    f.keeper = true;
    f.snaps(1);
    REQUIRE(f.requests.size() == 1);
    proto::LlmEvent d;
    d.kind = proto::EventKind::Delta;
    d.id = f.requests[0].id;
    d.text = c.answer;
    (void)f.feed(CoreInput{d});
    proto::LlmEvent e;
    e.kind = proto::EventKind::Ended;
    e.id = d.id;
    e.chat = proto::ChatResult{};
    (void)f.feed(CoreInput{e});
    f.snaps(6);  // CameNear
    REQUIRE(f.page);
    // The model's line without its Recall line; with nothing else, or interjections alone (WHY§809), the first seed:
    // an own line is never regenerated or deflected (NPC §7.8).
    CHECK(f.page->text == (c.shown != nullptr ? std::string(c.shown) : std::string("Hm. Another traveller.")));
  }
}

TEST_CASE("core barks: the pools' job after 60 s of calm: the bark_pool call, its lines into the file and the cache") {
  TempDir dir;
  store::StoreCore st(pools_config(dir.path()));
  Field f;
  f.store = &st;
  f.keeper = true;  // the Lantern-Keeper at 2 m, for the conversation at the end
  (void)f.feed(CoreInput{CoreInput::Account{0, "none", true}});
  f.start(awake_content());
  const Mono t0 = f.t;
  f.chars.push_back(idler({18, 0, 0}));
  const auto calls = [&] {
    std::vector<proto::LlmRequest> out;
    for (const proto::LlmRequest& r : f.requests) {
      if (r.id >= kPoolRequests) out.push_back(r);
    }
    return out;
  };
  while (f.t < t0 + 50000) f.snaps(1);
  CHECK(f.core.pools().answered() == 1);
  CHECK(calls().empty());  // not 60 s of calm yet
  const Card& c = *f.core.identity().cards().find("godrick_soldier");
  // The Prepared lines card (part d2): waiting for a minute of calm; every card that may speak listed, the one met
  // with no moment ready yet, the others not met.
  const auto card_row = [&](const proto::PoolsView& v) {
    const auto it = std::find_if(v.cards.begin(), v.cards.end(),
                                 [&](const proto::PoolCardRow& row) { return row.label == c.label_fallback; });
    REQUIRE(it != v.cards.end());
    return *it;
  };
  proto::PoolsView view = f.core.pools_view();
  CHECK(view.state == proto::PoolState::Calming);
  CHECK(view.max_jobs == 60);
  CHECK(view.jobs == 0);
  CHECK(view.cards.size() == static_cast<std::size_t>(std::count_if(
                                 f.core.identity().cards().cards.begin(), f.core.identity().cards().cards.end(),
                                 [](const Card& k) { return k.may_speak(); })));
  CHECK(card_row(view).met);
  CHECK(card_row(view).moments == 0);
  CHECK(std::count_if(view.cards.begin(), view.cards.end(), [](const proto::PoolCardRow& row) { return row.met; }) ==
        1);
  while (calls().empty() && f.t < t0 + 62000) f.snaps(1);
  REQUIRE(calls().size() == 1);
  const proto::LlmRequest call = calls()[0];
  CHECK(std::get<proto::ChatRequest>(call.body).slot == "bark_pool");
  view = f.core.pools_view();
  CHECK(view.state == proto::PoolState::Preparing);
  CHECK(view.preparing == c.label_fallback);
  CHECK(view.jobs == 1);
  const std::string key = f.core.pools().running();
  CHECK(key.starts_with("godrick_soldier@" + c.hash + "/"));
  CHECK(key.ends_with("/player_fell/vs:tarnished"));
  // Its row on AI › Requests (part d): the core's note, the card's label as its speaker.
  const auto noted = [&](CallNote::What what, proto::RequestId id) {
    return std::count_if(f.calls.begin(), f.calls.end(),
                         [&](const CallNote& n) { return n.what == what && n.request == id; });
  };
  CHECK(noted(CallNote::What::Batch, call.id) == 1);
  CHECK(std::find_if(f.calls.begin(), f.calls.end(), [&](const CallNote& n) {
          return n.what == CallNote::What::Batch && n.speaker == c.label_fallback && n.slot == "bark_pool";
        }) != f.calls.end());
  // The reply: nine invented lines, every one fit for the card; into the file, and the variant read again.
  const std::vector<std::string> lines = {
      "Hold the line, steady now.", "Down it goes, keep your guard.", "Stay sharp, more may come.",
      "Close ranks, shields up.",   "Do not break formation.",        "Watch the flank, eyes open.",
      "Steady, hold your ground.",  "Keep your blades ready.",        "Form up on me."};
  proto::LlmEvent e;
  e.kind = proto::EventKind::Ended;
  e.id = call.id;
  proto::ChatResult r;
  r.text = nlohmann::json{{"lines", lines}}.dump();
  r.model = "invented-model";
  e.chat = r;
  (void)f.feed(CoreInput{e});
  CHECK(f.core.pools().filled() == 1);
  CHECK(noted(CallNote::What::Filled, call.id) == 1);
  CHECK(f.core.pools().cache().lines(key).size() == lines.size());
  const std::optional<PoolKey> parsed = PoolKey::parse(key);
  REQUIRE(parsed);
  const proto::DbResult q =
      st.handle(proto::DbRequest{proto::db::kPoolSeq + 5000, proto::db::PoolQuery{c.id, c.hash, parsed->variant}});
  REQUIRE(std::holds_alternative<proto::db::PoolRows>(q.result));
  CHECK(std::get<proto::db::PoolRows>(q.result).lines.size() == lines.size());
  CHECK(card_row(f.core.pools_view()).moments == 1);
  CHECK(card_row(f.core.pools_view()).lines == lines.size());
  CHECK(f.core.pools_view().filled == 1);
  // Still calm: the next key's call at the next step.
  f.snaps(1);
  REQUIRE(calls().size() == 2);
  CHECK(f.core.pools().running().ends_with("/ally_fell/vs:tarnished"));
  // A conversation on a cloud model leaves the batch be; on a local one (NPC §9.5) the batch gives way, and none
  // starts while it is open.
  (void)f.feed(CoreInput{proto::NetHealth{true, false, 0, true}});
  f.snaps(1);
  CHECK(f.cancels.empty());  // no conversation yet
  (void)f.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
  REQUIRE(f.core.conversation().state() != proto::ConvState::Closed);
  f.snaps(1);
  REQUIRE(f.cancels.size() == 1);
  CHECK(f.cancels[0] == calls()[1].id);
  CHECK(f.core.pools().running().empty());
  CHECK(f.core.pools_view().state == proto::PoolState::Talk);
  for (int i = 0; i < 70; ++i) f.snaps(1);
  CHECK(calls().size() == 2);  // the conversation is still open: nothing new
}

TEST_CASE("core barks: Prepare lines now: every variant read, its batches at rest without the minute's hold") {
  TempDir dir;
  store::StoreCore st(pools_config(dir.path()));
  Field f;
  f.store = &st;
  (void)f.feed(CoreInput{CoreInput::Account{0, "none", true}});
  f.start(awake_content());
  const auto calls = [&] {
    return std::count_if(f.requests.begin(), f.requests.end(),
                         [](const proto::LlmRequest& r) { return r.id >= kPoolRequests; });
  };
  f.snaps(2);
  CHECK(f.core.pools_view().state == proto::PoolState::Ready);  // no card met yet: nothing wanted
  // Under Pause AI the core refuses it, as the space does.
  (void)f.feed(CoreInput{CoreInput::Pause{true}});
  (void)f.feed(CoreInput{CoreInput::Prebake{}});
  CHECK_FALSE(f.core.pools().prebaking());
  CHECK(f.core.pools_view().state == proto::PoolState::Paused);
  (void)f.feed(CoreInput{CoreInput::Pause{false}});
  (void)f.feed(CoreInput{CoreInput::Prebake{}});
  CHECK(f.core.pools().prebaking());
  std::size_t speaking = 0;
  for (const Card& c : f.core.identity().cards().cards) {
    if (c.may_speak()) speaking += c.variants.size();
  }
  CHECK(f.core.pools().asked() == speaking);
  // Calm, but far short of a minute: the store reads the variants, and the first batch starts at once.
  const Mono t0 = f.t;
  while (calls() == 0 && f.t < t0 + 5000) f.snaps(1);
  CHECK(calls() == 1);
  CHECK(f.t < t0 + 5000);
  CHECK(f.core.pools().prebake_jobs() == 1);
  CHECK(f.core.pools().jobs() == 0);
  proto::PoolsView view = f.core.pools_view();
  CHECK(view.state == proto::PoolState::Preparing);
  CHECK(view.prebake);
  CHECK(std::all_of(view.cards.begin(), view.cards.end(), [](const proto::PoolCardRow& r) { return r.met; }));
}
