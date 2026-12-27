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
  std::vector<ContentFile> files = content_with_overrides();
  files.push_back(over("archetypes/godrick_soldier.toml", castle_card("none")));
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
  proto::UiModel last;  // the whole model after the last step
  std::vector<proto::GameCommand::SetTracked> tracked;  // every SetTracked the core sent, in order
  std::vector<std::uint32_t> to_ack;
  std::vector<proto::Chr> chars;
  std::vector<proto::LlmRequest> requests;  // every request the core sent, in order
  std::optional<proto::PageView> page;      // the lower third after the last step
  bool ack = true;
  bool keeper = false;  // the Lantern-Keeper at 2 m
  std::int64_t late = 0;  // how much older than its step each snapshot is; below 0: read after the step's time was
  std::optional<proto::ChrHandle> speaks;  // whom the game's own talk record names
  std::optional<proto::ChrHandle> locked;  // the Tarnished's lock-on
  std::optional<float> lens;               // the game's camera at this angle, 9 m off
  std::optional<std::vector<std::string>> flags;  // the steps the game has set, the others clear; none: unread
  std::vector<bool> filmed;                // each scene's beginning and end, as the core told them
  std::vector<std::pair<std::uint32_t, bool>> called;  // each row called to a fight, and gone again, as the core told
  std::vector<std::uint32_t> spoke;        // each row recorded as silent that the game's record named, as the core told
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
    last = o.ui;
    for (const proto::LlmRequest& r : o.requests) requests.push_back(r);
    calls.insert(calls.end(), o.calls.begin(), o.calls.end());
    cancels.insert(cancels.end(), o.cancels.begin(), o.cancels.end());
    page = o.ui.page;
    if (o.filmed) filmed.push_back(*o.filmed);
    if (o.spoke) spoke.push_back(*o.spoke);
    for (const CalledNote& n : o.called) called.emplace_back(n.row, n.here);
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
  // Fighters say their written lines at once, with no model asked (`features.fight_lines` off).
  void written() {
    Behaviour b = core.behaviour();
    b.features.fight_lines = false;
    REQUIRE_FALSE(core.set_behaviour(b).has_value());
  }
  void snaps(int n) {
    for (int i = 0; i < n; ++i) {
      t += 250;
      for (const std::uint32_t v : to_ack) (void)feed(CoreInput{proto::UiEvent{proto::UiEvent::BarkShown{v, t}}});
      to_ack.clear();
      proto::WorldSnapshot s = test::world(t);
      s.mono_ms = static_cast<Mono>(static_cast<std::int64_t>(t) - late);
      s.player->handle = proto::ChrHandle{1};
      s.player->hp = proto::Meter{400, 400};
      s.player->locked_on = locked;
      s.ui.hud = proto::HudState::Default;
      s.ui.subtitles_on = true;
      s.ui.talk_speaker = speaks;
      if (lens) {
        s.camera.emplace();
        s.camera->view = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 9, 1};
        s.camera->fov_rad = *lens;
        s.camera->aspect = 16.0f / 9.0f;
      }
      if (flags) {
        const WatchList& watch = core.watch_list();
        proto::FlagFrame frame;
        frame.watch_version = watch.version;
        frame.valid.set();
        for (std::size_t b = 0; b < watch.flags.size(); ++b) {
          const std::string& alias = core.knowledge().catalogue().flags[watch.flags[b]].alias;
          frame.bits[b] = std::count(flags->begin(), flags->end(), alias) != 0;
        }
        s.flags = frame;
      }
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

TEST_CASE("core: a fight is over once the last foe has fallen, or is gone from the world, as when it was let go") {
  Field f;
  f.start(camp_content());
  const auto fight = [&f] {
    f.chars.assign(1, soldier(kSoldier, {6, 0, 0}, 500));
    f.snaps(2);
    f.strike(kSoldier, 40);
    f.snaps(2);
    REQUIRE(f.core.conversation().danger());
  };
  SUBCASE("felled, and lying there") {
    fight();
    f.strike(kSoldier, 460);
    f.chars[0].dead = true;
    f.snaps(8);
    CHECK_FALSE(f.core.conversation().danger());
  }
  SUBCASE("gone without a word") {
    fight();
    f.chars.clear();
    f.snaps(80);
    CHECK_FALSE(f.core.conversation().danger());
  }
  SUBCASE("a friend by then") {
    fight();
    f.chars[0].team = kFriendly;
    f.snaps(8);
    CHECK_FALSE(f.core.conversation().danger());
  }
}

TEST_CASE("core: a soldier of team 48 is a foe, and his side gone for seconds makes no second fight and no second call") {
  constexpr std::uint8_t kNoSide = 0;  // what the live team reads while the game has taken a soldier's side away
  Field f;
  f.start(builtin_content(), Realm::Game);
  // A castle soldier as shipped, 6 m off, struck by the Tarnished.
  const auto fight = [&f](std::uint8_t team) {
    proto::Chr c = soldier(kSoldier, {6, 0, 0}, 500);
    c.param = 43112010;
    c.model = 4311;
    c.team = team;
    f.chars.assign(1, c);
    f.snaps(2);
    f.strike(kSoldier, 40);
    f.snaps(4);
  };
  const auto fights = [&f] {
    return std::count_if(f.events.begin(), f.events.end(),
                         [](const augur::Event& e) { return std::holds_alternative<augur::Engaged>(e.kind); });
  };
  const auto calls = [&f] {
    return std::count_if(f.notes.begin(), f.notes.end(), [](const BarkNote& n) {
      return n.what == BarkNote::What::Admitted && n.trigger == "engaged";
    });
  };
  SUBCASE("48: he speaks, and no talk may open") {
    fight(48);
    CHECK(f.core.conversation().danger());
    CHECK(fights() == 1);
    CHECK(calls() == 1);
  }
  SUBCASE("no side since he came: no fight") {
    fight(kNoSide);
    CHECK_FALSE(f.core.conversation().danger());
    CHECK(fights() == 0);
    CHECK(f.notes.empty());
  }
  SUBCASE("a side gone for some seconds: the same fight goes on") {
    fight(48);
    f.chars[0].team = kNoSide;
    for (int i = 0; i < 14; ++i) {
      CAPTURE(i);
      f.snaps(1);
      CHECK(f.core.conversation().danger());
    }
    f.chars[0].team = 48;
    f.snaps(8);
    CHECK(f.core.conversation().danger());
    CHECK(fights() == 1);
    CHECK(calls() == 1);
  }
  SUBCASE("a side gone for good: over after 10 s") {
    fight(48);
    f.chars[0].team = kNoSide;
    f.snaps(60);
    CHECK_FALSE(f.core.conversation().danger());
    CHECK(fights() == 1);
  }
}

TEST_CASE("core: a character never drawn since they came near is not there, until they are drawn") {
  Field f;
  f.start(camp_content());
  f.chars = {soldier(kSoldier, {6, 0, 0}, 500), soldier(kOther, {3, 0, 0}, 500)};
  f.chars[1].on_screen = false;
  const auto near = [&](std::uint64_t h) {
    const auto all = f.core.augur().world().trackers();
    return std::any_of(all.begin(), all.end(), [&](const augur::Tracker& tr) { return tr.present && tr.handle.raw == h; });
  };
  f.snaps(4);
  CHECK(near(kSoldier));
  CHECK_FALSE(near(kOther));
  f.chars[1].on_screen = true;
  f.snaps(1);
  CHECK(near(kOther));
  f.chars[1].on_screen = false;  // turned away from
  f.snaps(4);
  CHECK(near(kOther));
}

TEST_CASE("core barks: a struck soldier's engaged line, in the model, shown, and heard as a K NpcSaid") {
  Field f;
  f.start(camp_content());
  f.written();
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

TEST_CASE("core barks: a fault in what is said unasked: the line goes, the next come as before; twice, none do (R8)") {
  Field f;
  f.keeper = true;
  f.start(camp_content());
  f.written();
  f.chars.push_back(soldier(kSoldier, {6, 0, 0}, 500));
  f.chars.push_back(soldier(kOther, {6, 4, 0}, 500));
  f.snaps(2);
  f.strike(kSoldier, 40);
  f.snaps(1);
  REQUIRE(f.views.size() == 1);
  Outputs o = f.feed(CoreInput{CoreInput::Break{Part::Remarks}});
  REQUIRE(o.faults.size() == 1);
  CHECK(o.faults[0].part == Part::Remarks);
  CHECK_FALSE(o.faults[0].off);
  CHECK(f.views.empty());
  CHECK(f.last.toasts.empty());
  f.snaps(1);
  CHECK(f.core.part_troubles().empty());
  f.chars.clear();
  f.snaps(400);  // that fight is over, and the pace between two lines
  f.chars.push_back(soldier(kOther, {6, 0, 0}, 500));
  f.snaps(2);
  f.strike(kOther, 40);
  f.snaps(1);
  REQUIRE_FALSE(f.views.empty());
  CHECK(f.views.back().speaker == proto::ChrHandle{kOther});

  o = f.feed(CoreInput{CoreInput::Break{Part::Remarks}});
  REQUIRE(o.faults.size() == 1);
  CHECK(o.faults[0].off);
  CHECK(f.views.empty());
  const std::size_t said = f.count(BarkNote::What::Admitted);
  f.snaps(1);
  REQUIRE_FALSE(f.last.toasts.empty());
  CHECK(f.last.toasts[0].text == kRemarksOff);
  REQUIRE(f.core.part_troubles().size() == 1);
  CHECK(f.core.part_troubles()[0].words == kRemarksOff);
  f.chars.clear();
  f.snaps(400);
  f.chars.push_back(soldier(0x720, {6, 0, 0}, 500));
  f.snaps(2);
  f.strike(0x720, 40);
  f.snaps(20);
  CHECK(f.count(BarkNote::What::Admitted) == said);
  // And the Lantern-Keeper is spoken with all the same.
  f.chars.clear();
  f.snaps(60);
  (void)f.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
  CHECK(f.core.conversation().state() != proto::ConvState::Closed);
}

TEST_CASE("core barks: a fault in the pools' job: the seeds serve, and nobody is told but the card and the log (R8)") {
  Field f;
  f.start(camp_content());
  for (const bool off : {false, true}) {
    const Outputs o = f.feed(CoreInput{CoreInput::Break{Part::Lines}});
    REQUIRE(o.faults.size() == 1);
    CHECK(o.faults[0].part == Part::Lines);
    CHECK(o.faults[0].off == off);
    f.snaps(1);
    CHECK((f.core.pools_view().state == proto::PoolState::Unavailable) == off);
  }
  CHECK(f.last.toasts.empty());
  CHECK(f.core.part_troubles().empty());
  CHECK(f.core.state().level == Level::L4);
  f.chars.push_back(soldier(kSoldier, {6, 0, 0}, 500));
  f.snaps(2);
  f.strike(kSoldier, 40);
  f.snaps(1);
  CHECK(f.count(BarkNote::What::Admitted) == 1);
}

TEST_CASE("core barks: one recorded as silent whom the game's record names: held from then on, and told once") {
  Field f;
  f.start(camp_content());
  f.chars.push_back(soldier(kSoldier, {6, 0, 0}, 500));
  f.speaks = proto::ChrHandle{kSoldier};
  f.snaps(8);
  f.speaks.reset();
  f.snaps(20);  // 5 s: whatever the game said is long over
  CHECK(f.spoke == std::vector<std::uint32_t>{43110100});
  f.strike(kSoldier, 40);
  f.snaps(8);
  CHECK(f.count(BarkNote::What::Shown) == 0);
  // Every body of the same row is held with it, and the record's second word of it says nothing new.
  f.chars.push_back(soldier(kOther, {5, 0, 0}, 500));
  f.speaks = proto::ChrHandle{kOther};
  f.snaps(4);
  f.speaks.reset();
  f.snaps(20);
  f.strike(kOther, 40);
  f.snaps(8);
  CHECK(f.count(BarkNote::What::Shown) == 0);
  CHECK(f.spoke.size() == 1);
}

TEST_CASE("core barks: a struck soldier's line is asked of the model as it happens, one line for one soldier (O262)") {
  Field f;
  f.start(camp_content());
  f.chars.push_back(soldier(kSoldier, {6, 0, 0}, 500));
  f.chars.push_back(soldier(kOther, {7, 0, 0}, 500));
  f.snaps(2);
  const auto asked = [&] {
    std::vector<proto::LlmRequest> out;
    for (const proto::LlmRequest& r : f.requests) {
      const auto* c = std::get_if<proto::ChatRequest>(&r.body);
      if (c != nullptr && c->slot == proto::kBarkFight) out.push_back(r);
    }
    return out;
  };
  f.strike(kSoldier, 40);
  f.snaps(1);
  REQUIRE(asked().size() == 1);
  const proto::LlmRequest r = asked()[0];
  CHECK(f.views.empty());  // its answer first
  proto::LlmEvent e;
  e.id = r.id;
  e.kind = proto::EventKind::Ended;
  proto::ChatResult said;
  said.text = "Hold the line there!";
  e.chat = said;
  (void)f.feed(CoreInput{e});
  f.snaps(1);
  REQUIRE(f.views.size() == 1);
  CHECK(f.views[0].speaker == proto::ChrHandle{kSoldier});
  CHECK(f.views[0].text == "Hold the line there!");
  CHECK(asked().size() == 1);
}

TEST_CASE("core barks: a soldier who hasn't noticed anybody has no side yet, and so no peace that a blow could break") {
  std::vector<ContentFile> content = camp_content();
  for (ContentFile& p : content) {
    if (p.path == "prompts/pool/02_task.j2") p.text += "\nStruck first: <{{ struck_first }}>";
  }
  // What his call is told when he stood on `before` until the Tarnished struck him, and is a foe with that very look.
  const auto told = [&](std::uint8_t before) {
    Field f(true);
    f.start(content);
    f.chars.push_back(soldier(kSoldier, {6, 0, 0}, 500));
    f.chars[0].team = before;
    f.snaps(8);
    f.strike(kSoldier, 40);
    f.chars[0].team = 48;
    f.snaps(4);
    for (const proto::LlmRequest& r : f.requests) {
      const auto* c = std::get_if<proto::ChatRequest>(&r.body);
      if (c == nullptr || c->slot != proto::kBarkFight) continue;
      for (const proto::Message& m : c->messages) {
        const std::string text = m.joined();
        const std::size_t at = text.find("Struck first: ");
        if (at != std::string::npos) return text.substr(at, text.find('>', at) + 1 - at);
      }
    }
    return std::string("no call");
  };
  CHECK(told(0) == "Struck first: <>");             // seen in play of some: 0 until he notices, then 48
  CHECK(told(kFriendly) == "Struck first: <now>");  // one who stood in peace
  CHECK(told(48) == "Struck first: <>");
}

TEST_CASE("core barks: what was said in the fight before the title is no echo in the next one") {
  constexpr const char* kLine = "Hold the line there!";
  Field f;
  f.start(camp_content());
  // Two soldiers come, and one is struck; the model answers with the line: what is then shown.
  const auto fight = [&] {
    f.requests.clear();
    f.chars.push_back(soldier(kSoldier, {6, 0, 0}, 500));
    f.chars.push_back(soldier(kOther, {7, 0, 0}, 500));
    f.snaps(2);
    f.strike(kSoldier, 40);
    f.snaps(1);
    for (const proto::LlmRequest& r : std::exchange(f.requests, {})) {
      const auto* c = std::get_if<proto::ChatRequest>(&r.body);
      if (c == nullptr || c->slot != proto::kBarkFight) continue;
      proto::LlmEvent e;
      e.id = r.id;
      e.kind = proto::EventKind::Ended;
      proto::ChatResult said;
      said.text = kLine;
      e.chat = said;
      (void)f.feed(CoreInput{e});
    }
    f.snaps(1);
    if (f.views.empty()) return std::string();
    const std::string text = f.views[0].text;
    (void)f.feed(CoreInput{proto::UiEvent{proto::UiEvent::BarkShown{f.views[0].id, f.t}}});
    return text;
  };
  REQUIRE(fight() == kLine);
  f.chars.clear();
  for (int i = 0; i < 8; ++i) (void)f.feed(in(title(f.t += 250)));
  REQUIRE(f.views.empty());
  (void)f.feed(in(playthrough_ready()));
  f.snaps(24);
  CHECK(fight() == kLine);  // said within the minute, but in another fight
}

TEST_CASE("core barks: one called to a fight is told for the log once, and once when gone for two seconds") {
  Field f;
  f.start(camp_content());
  f.chars.push_back(soldier(kSoldier, {6, 0, 0}, 500));
  f.chars.push_back(soldier(kOther, {5, 0, 0}, 500));
  f.snaps(4);
  CHECK(f.called.empty());
  const std::uint32_t row = f.chars[1].param;
  f.chars[1].called = true;
  f.snaps(8);
  CHECK(f.called == std::vector<std::pair<std::uint32_t, bool>>{{row, true}});
  // Left out of a reading or two: not gone.
  f.chars[1].called = false;
  f.snaps(4);
  f.chars[1].called = true;
  f.snaps(8);
  CHECK(f.called.size() == 1);
  f.chars.pop_back();
  f.snaps(7);
  CHECK(f.called.size() == 1);
  f.snaps(2);
  CHECK(f.called == std::vector<std::pair<std::uint32_t, bool>>{{row, true}, {row, false}});
}

TEST_CASE("core barks: a filmed scene of the game's: the line that is up goes, and none comes until it is over") {
  Field f;
  f.start(camp_content());
  f.written();
  f.lens = 0.84f;
  f.chars.push_back(soldier(kSoldier, {6, 0, 0}, 500));
  f.snaps(2);
  f.strike(kSoldier, 40);
  f.snaps(2);
  REQUIRE(f.count(BarkNote::What::Shown) == 1);
  REQUIRE(f.views.size() == 1);
  f.lens = 0.35f;
  f.snaps(2);  // 0.25 s: not yet
  CHECK(f.views.size() == 1);
  f.snaps(1);
  CHECK(f.views.empty());
  CHECK(f.filmed == std::vector<bool>{true});
  // Another soldier is struck while it lasts: the engaged line that would come is held.
  f.chars.push_back(soldier(kOther, {5, 0, 0}, 500));
  f.snaps(2);
  f.strike(kOther, 40);
  f.snaps(20);
  CHECK(f.count(BarkNote::What::Shown) == 1);
  f.lens = 0.84f;
  f.snaps(6);
  CHECK(f.filmed == std::vector<bool>{true, false});
  // A loading screen in a scene ends it.
  f.lens = 0.35f;
  f.snaps(4);
  f.t += 250;
  (void)f.feed(in(loading(f.t)));
  CHECK(f.filmed == std::vector<bool>{true, false, true, false});
}

TEST_CASE("core barks: floating labels off: the feed's line alone, and no head asked of the render feed") {
  Field f;
  f.start(camp_content());
  Behaviour b = f.core.behaviour();
  b.features.labels = false;
  b.features.fight_lines = false;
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

TEST_CASE("core barks: a castle soldier as shipped speaks as one on a row the rounds met, and as a stranger else") {
  for (const std::uint32_t row : {43112010u, 43119999u}) {
    CAPTURE(row);
    Field f;
    f.start(builtin_content(), Realm::Game);
    proto::Chr c = soldier(kSoldier, {6, 0, 0}, 500);
    c.param = row;
    c.model = 4311;
    f.chars.push_back(c);
    f.snaps(2);
    f.strike(kSoldier, 40);
    f.snaps(4);
    REQUIRE_FALSE(f.notes.empty());
    CHECK(f.notes[0].kind_key == (row == 43119999u ? "card:nameless_soldier" : "card:godrick_soldier"));
  }
}

TEST_CASE("core barks: someone the game gives a voice, and we don't know, is held as a foe, and holds those around") {
  // The first row is on types.toml's list of people with a talk of their own (O250), the second is nobody's.
  for (const std::uint32_t row : {500000010u, 500999990u}) {
    CAPTURE(row);
    Field f;
    f.start(builtin_content(), Realm::Game);
    proto::Chr c = soldier(kSoldier, {6, 0, 0}, 500);
    c.param = row;
    c.model = 0;
    f.chars.push_back(c);
    f.snaps(2);
    f.strike(kSoldier, 40);
    f.snaps(4);
    CHECK(f.notes.empty() == (row == 500000010u));
  }
}

TEST_CASE("core barks: unknown means held: a card not yet recorded, and a ci: record in the game's realm, say nothing") {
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
    std::vector<ContentFile> files = camp_content();
    std::string stranger = shipped_text("archetypes/nameless_soldier.toml");
    const std::size_t at = stranger.find("scripted = \"none\"");
    REQUIRE(at != std::string::npos);
    files.push_back(over("archetypes/nameless_soldier.toml", stranger.replace(at, 17, "scripted = \"unknown\"")));
    f.start(files, Realm::Game);  // a ci: record never holds in the game's realm: the fallback card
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
  // Its row on AI › Payloads: the core's note, with the card's label as its speaker.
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

TEST_CASE("core own lines: the Lantern-Keeper greets: a live call, its page once it is ready, a P NpcSaid, no conversation") {
  Field f;
  std::vector<ContentFile> files = content_with_overrides();
  f.start(files);
  REQUIRE(f.core.state().level >= Level::L3);
  f.keeper = true;  // at 2 m: noticed at once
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
  f.snaps(1);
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

TEST_CASE("core own lines: a kill remarked on has just happened, also by snapshots older than their steps") {
  Field f(true);
  SUBCASE("read at the step's own time") {}
  SUBCASE("a few milliseconds old, as in game") { f.late = 5; }
  SUBCASE("read after the step's time was") { f.late = -1; }
  f.start(content_with_overrides());
  f.keeper = true;
  // Every call is answered, and its page shown.
  const auto answered = [&f] {
    std::vector<std::string> told;
    for (const proto::LlmRequest& r : std::exchange(f.requests, {})) {
      const auto* chat = std::get_if<proto::ChatRequest>(&r.body);
      if (chat != nullptr && chat->slot == proto::kDialogue) {
        std::string& all = told.emplace_back();
        for (const auto& m : chat->messages) all += m.joined() + "\n";
      }
      proto::LlmEvent d;
      d.kind = proto::EventKind::Delta;
      d.id = r.id;
      d.text = "Rest a while by the lamp.";
      (void)f.feed(CoreInput{d});
      proto::LlmEvent e;
      e.kind = proto::EventKind::Ended;
      e.id = r.id;
      e.chat = proto::ChatResult{};
      (void)f.feed(CoreInput{e});
      f.snaps(1);
      if (f.page) (void)f.feed(CoreInput{proto::UiEvent{proto::UiEvent::PageShown{f.page->id, f.t}}});
    }
    return told;
  };
  f.snaps(8);
  (void)answered();  // the greeting
  f.snaps(60);
  (void)answered();
  f.chars.assign(1, soldier(kSoldier, {4, 0, 0}, 500));
  f.snaps(2);
  f.strike(kSoldier, 100);
  f.snaps(2);
  (void)answered();
  f.snaps(4);  // the soldier's own line is up by now: nothing but snapshots comes around the kill
  f.strike(kSoldier, 400);
  f.chars[0].dead = true;
  std::vector<std::string> told;
  for (int i = 0; i < 20 && told.empty(); ++i) {
    f.snaps(1);
    told = answered();
  }
  REQUIRE(told.size() == 1);
  CHECK(told[0].find("Just now: the Tarnished just killed") != std::string::npos);
  CHECK(told[0].find("a moment ago") == std::string::npos);
}

TEST_CASE("core own lines: with no word on a line of the game's own there, a greeting lets the game speak first") {
  // The Lantern-Keeper as the shipped characters are: no record of whether the game speaks when the Tarnished comes.
  std::vector<ContentFile> files = content_with_overrides();
  files.push_back(over("personas/lantern_keeper.toml", with_replaced(shipped_text("personas/lantern_keeper.toml"),
                                                                     "approach = \"none\"", "approach = \"unknown\"")));
  Field f;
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
  e.id = f.requests[0].id;
  e.chat = proto::ChatResult{};
  (void)f.feed(CoreInput{e});
  f.snaps(6);  // CameNear has fired: another would have greeted by now
  CHECK_FALSE(f.page);
  SUBCASE("nothing is said: the greeting comes") {
    f.snaps(static_cast<int>(kGameFirstMs / 250) - 6);
    REQUIRE(f.page);
    CHECK(f.page->text == "Rest a while by the lamp.");
  }
  SUBCASE("the game speaks: the greeting goes") {
    f.speaks = proto::ChrHandle{0x500};
    f.snaps(4);
    f.speaks.reset();
    f.snaps(static_cast<int>(2 * kGameFirstMs / 250));
    CHECK_FALSE(f.page);
  }
}

TEST_CASE("core own lines: one who may be asleep by a flag nobody has settled is held while it is set or unread") {
  // The merchant as shipped: `sleep_leads` names a flag of his block.
  const auto asks = [](std::optional<std::vector<std::string>> flags) {
    Field f;
    f.flags = std::move(flags);
    f.start(builtin_content());
    proto::Chr merchant = soldier(0x600, {5, 0, 0}, 100);
    merchant.param = 32000000;
    merchant.team = kFriendly;
    f.chars.push_back(merchant);
    f.snaps(8);
    return f.requests.size();
  };
  CHECK(asks(std::vector<std::string>{}) == 1);  // read clear: his greeting is asked for as anybody's
  CHECK(asks(std::vector<std::string>{"kale.asleep"}) == 0);
  CHECK(asks(std::nullopt) == 0);
}

TEST_CASE("core own lines: the Tarnished answers the Lantern-Keeper's greeting within 10 s: opened_by = Npc(line)") {
  Field f;
  std::vector<ContentFile> files = content_with_overrides();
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
  Behaviour ahead = f.core.behaviour();
  ahead.pools.max_jobs_per_session = 60;  // the player has lines written ahead (O262)
  REQUIRE_FALSE(f.core.set_behaviour(ahead).has_value());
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
  // The Combat lines card (part d2): waiting for a minute of calm; every card that may speak listed, the one met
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
  // Its row on AI › Payloads (part d): the core's note, the card's label as its speaker.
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
  // The Lantern-Keeper's own lines, which nothing here answers, are let go by themselves.
  const proto::RequestId batch = calls()[1].id;
  const auto let_go = [&] { return std::count(f.cancels.begin(), f.cancels.end(), batch); };
  CHECK(let_go() == 0);  // no conversation yet
  (void)f.feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}});
  REQUIRE(f.core.conversation().state() != proto::ConvState::Closed);
  f.snaps(1);
  CHECK(let_go() == 1);
  CHECK(f.core.pools().running().empty());
  CHECK(f.core.pools_view().state == proto::PoolState::Talk);
  for (int i = 0; i < 70; ++i) f.snaps(1);
  CHECK(calls().size() == 2);  // the conversation is still open: nothing new
}

TEST_CASE("core barks: a batch on a local model gives way to a line somebody means to say (WHY§1841)") {
  for (const bool local : {true, false}) {
    CAPTURE(local);
    TempDir dir;
    store::StoreCore st(pools_config(dir.path()));
    Field f;
    f.store = &st;
    (void)f.feed(CoreInput{CoreInput::Account{0, "none", true}});
    f.start(awake_content());
    Behaviour ahead = f.core.behaviour();
    ahead.pools.max_jobs_per_session = 60;  // the player has lines written ahead (O262)
    REQUIRE_FALSE(f.core.set_behaviour(ahead).has_value());
    (void)f.feed(CoreInput{proto::NetHealth{true, false, 0, local}});
    f.chars.push_back(idler({18, 0, 0}));
    const auto batches = [&] {
      std::vector<proto::RequestId> out;
      for (const proto::LlmRequest& r : f.requests) {
        if (r.id >= kPoolRequests) out.push_back(r.id);
      }
      return out;
    };
    const Mono t0 = f.t;
    while (batches().empty() && f.t < t0 + 70000) f.snaps(1);
    REQUIRE(batches().size() == 1);
    f.keeper = true;  // the Lantern-Keeper comes near, and means to greet
    f.snaps(1);
    REQUIRE(f.core.barks().own().busy());
    CHECK(std::count(f.cancels.begin(), f.cancels.end(), batches()[0]) == (local ? 1 : 0));
    CHECK(f.core.pools().running().empty() == local);
  }
}

TEST_CASE("core barks: Write lines now: every variant read, its batches at rest without the minute's hold") {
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
  CHECK(f.core.pools_view().state == proto::PoolState::Off);  // none in quiet moments (O262); asked for, they come
  // Under Pause AI the core refuses it, as the space does.
  (void)f.feed(CoreInput{CoreInput::Pause{true}});
  (void)f.feed(CoreInput{CoreInput::Prebake{}});
  CHECK_FALSE(f.core.pools().prebaking());
  CHECK(f.core.pools_view().state == proto::PoolState::Off);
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

namespace {

// A sentry 14 m ahead and the talk key (NPC §9.7): the call-out's box, its one call and what the soldier says back.
struct Sentry : Field {
  explicit Sentry(bool keeper_near = false, bool friendly = false, std::optional<std::uint32_t> row = {},
                  const std::vector<ContentFile>& content = camp_content())
      : Field(true) {  // the real clean-up of an answer
    keeper = keeper_near;
    start(content);
    proto::Chr c = soldier(kSoldier, {14, 0, 0}, 500);
    if (row) c.param = *row;  // someone else in the soldier's place
    c.bearing_deg = 5.0f;
    if (friendly) c.team = kFriendly;
    chars.push_back(c);
    ui = proto::UiModel{};
    go(3);  // the hint's 500 ms lead
  }
  proto::UiModel ui;

  void go(int n) {
    for (int i = 0; i < n; ++i) {
      snaps(1);
      ui = last;
    }
  }
  Outputs tell(proto::UiEvent e) {
    Outputs o = feed(CoreInput{std::move(e)});
    ui = o.ui;
    return o;
  }
  Outputs key() { return tell(proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}); }
  Outputs submit(std::string line) { return tell(proto::UiEvent{proto::UiEvent::Submit{std::move(line)}}); }
  Outputs close(proto::CloseReason why, std::string draft = {}) {
    return tell(proto::UiEvent{proto::UiEvent::Close{why, std::move(draft), {}}});
  }
  // The call-outs' own requests.
  [[nodiscard]] std::vector<proto::LlmRequest> asked() const {
    std::vector<proto::LlmRequest> out;
    for (const proto::LlmRequest& r : requests) {
      if (r.id >= kCalloutRequests && r.id < kMemoryRequests) out.push_back(r);
    }
    return out;
  }
  void answer(std::string text, proto::ErrorClass error = proto::ErrorClass::None) {
    proto::LlmEvent e;
    e.kind = proto::EventKind::Ended;
    e.id = asked().back().id;
    e.chat.emplace();
    e.chat->text = std::move(text);
    e.chat->error = error;
    (void)feed(CoreInput{e});
  }
  [[nodiscard]] std::vector<std::string> shown() const {
    std::vector<std::string> out;
    for (const BarkNote& n : notes) {
      if (n.what == BarkNote::What::Shown && n.trigger == kAddressed) out.push_back(n.text);
    }
    return out;
  }
  [[nodiscard]] bool seed(const std::string& line) const {
    const auto& seeds = core.identity().cards().find("godrick_soldier")->seed.at("addressed");
    return std::find(seeds.begin(), seeds.end(), line) != seeds.end();
  }
  [[nodiscard]] bool toasted(std::string_view text) const {
    return std::any_of(ui.toasts.begin(), ui.toasts.end(), [&](const proto::Toast& x) { return x.text == text; });
  }
  template <typename K>
  [[nodiscard]] std::size_t said() const {
    return static_cast<std::size_t>(std::count_if(events.begin(), events.end(), [](const augur::Event& e) {
      return std::holds_alternative<K>(e.kind);
    }));
  }
};

}  // namespace

TEST_CASE("core call-out: the hint, the box, one call on bark_live, and the soldier's line back") {
  Sentry f;
  REQUIRE(f.ui.hint);
  CHECK(f.ui.hint->verb == proto::HintVerb::CallOut);
  CHECK(f.ui.hint->name == "Castle soldier");
  CHECK(f.ui.hint->target == proto::ChrHandle{kSoldier});
  const std::uint64_t epoch = f.core.conversation().epoch();
  (void)f.key();
  CHECK(f.ui.chat.view == proto::BoxView::Open);
  CHECK(f.ui.chat.callout);
  CHECK(f.ui.chat.partner == "Castle soldier");
  CHECK(f.ui.chat.max_chars == 80);
  CHECK(f.ui.chat.conv >= kCalloutBoxes);
  CHECK(f.ui.chat.history.empty());
  CHECK_FALSE(f.ui.hint);
  CHECK(f.core.conversation().epoch() == epoch + 1);
  CHECK(f.core.conversation().state() == proto::ConvState::Closed);  // no conversation: nothing of it is kept
  f.go(2);
  CHECK(f.ui.chat.view == proto::BoxView::Open);
  const Outputs sent = f.submit("  Who holds\tthis gate? ");
  CHECK(sent.commits.empty());
  CHECK(f.ui.chat.view == proto::BoxView::Closed);
  (void)f.close(proto::CloseReason::Shut);
  REQUIRE(f.asked().size() == 1);
  const proto::ChatRequest chat = std::get<proto::ChatRequest>(f.asked()[0].body);
  CHECK(chat.slot == proto::kBarkLive);
  CHECK(chat.purpose == proto::Purpose::Reply);
  CHECK(chat.max_tokens == 32);
  CHECK(chat.temperature == 0.9);
  std::string prompt;
  for (const proto::Message& m : chat.messages) {
    for (const proto::Part& p : m.parts) prompt += p.text;
  }
  CHECK(prompt.find("calls out to the speaker: \"Who holds this gate?\"") != std::string::npos);
  CHECK(prompt.find("it may be \"Tarnished\"") != std::string::npos);  // the first of three calls
  CHECK(prompt.find("The Tarnished is the speaker's foe") != std::string::npos);
  CHECK(prompt.find("of at most 12 words") != std::string::npos);
  CHECK(prompt.find("{{") == std::string::npos);
  CHECK(std::any_of(f.calls.begin(), f.calls.end(), [&](const CallNote& n) {
    return n.what == CallNote::What::CallOut && n.request == f.asked()[0].id && n.speaker == "Castle soldier";
  }));
  f.go(1);
  CHECK_FALSE(f.ui.hint);  // while the reply is awaited
  f.answer("\"No gate opens for you, Tarnished.\"");
  f.go(2);
  REQUIRE(f.shown().size() == 1);
  CHECK(f.shown()[0] == "No gate opens for you, Tarnished.");
  CHECK(f.said<augur::CalloutSent>() == 1);
  CHECK(f.said<augur::CalloutReplied>() == 1);
  const auto said = std::find_if(f.events.begin(), f.events.end(), [](const augur::Event& e) {
    return std::holds_alternative<augur::NpcSaid>(e.kind);
  });
  REQUIRE(said != f.events.end());
  CHECK(std::get<augur::NpcSaid>(said->kind).motive == augur::Motive::Reply);
  CHECK(std::get<augur::NpcSaid>(said->kind).to == augur::ActorRef::player());
  CHECK(std::any_of(f.calls.begin(), f.calls.end(), [&](const CallNote& n) {
    return n.what == CallNote::What::Shown && n.request == f.asked()[0].id &&
           n.text == "No gate opens for you, Tarnished.";
  }));
  // Again: the player may call out as often as they like, and its last line is told as said.
  CHECK(f.ui.hint);
  (void)f.key();
  REQUIRE(f.ui.chat.view == proto::BoxView::Open);
  (void)f.submit("Open it all the same.");
  REQUIRE(f.asked().size() == 2);
  std::string again;
  const proto::ChatRequest second = std::get<proto::ChatRequest>(f.asked()[1].body);
  for (const proto::Message& m : second.messages) {
    for (const proto::Part& p : m.parts) again += p.text;
  }
  CHECK(again.find("- \"No gate opens for you, Tarnished.\"") != std::string::npos);
  CHECK(again.find("The speaker says \"you\" to them.") != std::string::npos);
  CHECK(again.find("it may be \"Tarnished\"") == std::string::npos);
}

TEST_CASE("core call-out: two soldiers never give the same answer word for word") {
  Sentry f;
  const auto ask = [&](std::string line, std::string reply) {
    (void)f.key();
    REQUIRE(f.ui.chat.view == proto::BoxView::Open);
    (void)f.submit(std::move(line));
    f.answer(std::move(reply));
    f.go(2);
    return f.shown().back();
  };
  CHECK(ask("Who holds this gate?", "Long enough to know you will not pass.") ==
        "Long enough to know you will not pass.");
  // Another stands there now, who never said it.
  f.chars.back() = soldier(kOther, {14, 0, 0}, 500);
  f.chars.back().bearing_deg = 5.0f;
  f.go(16);
  REQUIRE(f.ui.hint);
  CHECK(f.ui.hint->target == proto::ChrHandle{kOther});
  CHECK(f.seed(ask("And you, how long?", "Long enough to know you will not pass!")));
  CHECK(ask("How long, I said?", "Since my hair was dark.") == "Since my hair was dark.");
}

TEST_CASE("core call-out: silence, a failure, a refused line, a late one and no model give a written line") {
  const auto replied = [](auto end) {
    Sentry f;
    (void)f.key();
    (void)f.submit("Who holds this gate?");
    REQUIRE(f.asked().size() == 1);
    end(f);
    f.go(2);
    REQUIRE(f.shown().size() == 1);
    CHECK(f.seed(f.shown()[0]));
    CHECK(std::any_of(f.events.begin(), f.events.end(), [](const augur::Event& e) {
      const auto* r = std::get_if<augur::CalloutReplied>(&e.kind);
      return r != nullptr && r->from_seed;
    }));
    return std::any_of(f.calls.begin(), f.calls.end(),
                       [](const CallNote& n) { return n.what == CallNote::What::Withheld; });
  };
  CHECK_FALSE(replied([](Sentry& f) { f.answer("."); }));
  CHECK_FALSE(replied([](Sentry& f) { f.answer(""); }));
  CHECK_FALSE(replied([](Sentry& f) { f.answer("", proto::ErrorClass::TotalTimeout); }));
  CHECK(replied([](Sentry& f) {
    f.answer("One two three four five six seven eight nine ten eleven twelve thirteen.");
  }));
  CHECK(replied([](Sentry& f) { f.answer("As an AI, I cannot say."); }));
  CHECK_FALSE(replied([](Sentry& f) {
    f.go(15);  // 3.75 s: past the call's bound
    CHECK(std::find(f.cancels.begin(), f.cancels.end(), f.asked()[0].id) != f.cancels.end());
  }));
}

TEST_CASE("core call-out: no other line within 3 s of the answer, as after a conversation") {
  const auto engaged = [](int steps) {
    Sentry f;
    (void)f.key();
    (void)f.submit("Who holds this gate?");
    f.answer("None that you may pass.");
    f.go(steps);
    REQUIRE(f.shown().size() == 1);
    f.strike(kSoldier, 40);
    f.go(1);
    return std::any_of(f.notes.begin(), f.notes.end(), [](const BarkNote& n) {
      return n.what == BarkNote::What::Admitted && n.trigger == "engaged";
    });
  };
  CHECK_FALSE(engaged(2));
  CHECK(engaged(14));
}

TEST_CASE("core call-out: danger closes the box and keeps the line for the next; the key in danger says so") {
  Sentry f;
  SUBCASE("by a snapshot of the step's own time") {}
  SUBCASE("by one read after the step's time was: the box's end, in that step, still keeps it") { f.late = -1; }
  (void)f.key();
  REQUIRE(f.ui.chat.view == proto::BoxView::Open);
  f.chars[0].pos = {9, 0, 0};  // it has come within 10 m, unaware as it is
  f.chars[0].dist_m = 9;
  f.go(1);
  CHECK(f.ui.chat.view == proto::BoxView::Closed);
  (void)f.close(proto::CloseReason::Shut, "Who holds");
  CHECK(f.ui.toasts.empty());
  f.go(1);
  CHECK_FALSE(f.ui.hint);
  (void)f.key();
  f.go(1);
  CHECK(f.ui.chat.view == proto::BoxView::Closed);
  CHECK(f.toasted(kDangerNear));
  f.chars[0].pos = {14, 0, 0};
  f.chars[0].dist_m = 14;
  f.go(1);
  (void)f.key();
  CHECK(f.ui.chat.view == proto::BoxView::Open);
  CHECK(f.ui.chat.draft == "Who holds");
  // Escape keeps it too; a line sent forgets it.
  (void)f.close(proto::CloseReason::Escape, "Who holds this");
  CHECK(f.ui.chat.view == proto::BoxView::Closed);
  (void)f.key();
  CHECK(f.ui.chat.draft == "Who holds this");
  (void)f.submit("Who holds this gate?");
  (void)f.close(proto::CloseReason::Shut);
  (void)f.key();
  CHECK(f.ui.chat.draft.empty());
  CHECK(f.cancels.size() == 1);  // called again before the answer: that call goes
  CHECK(f.asked().size() == 1);
}

TEST_CASE("core call-out: a lock-on is a fight to come: no hint, and the key says why (as built; NPC §5.2 rule 6)") {
  Sentry f;
  REQUIRE(f.ui.hint);
  f.locked = proto::ChrHandle{kSoldier};
  f.go(4);
  CHECK_FALSE(f.ui.hint);
  (void)f.key();
  f.go(1);
  CHECK(f.ui.chat.view == proto::BoxView::Closed);
  CHECK(f.toasted(kDangerNear));
}

TEST_CASE("core call-out: who may be called out to, and when") {
  const auto hinted = [](auto change, bool friendly = false) {
    Sentry f(false, friendly);
    change(f);
    f.go(3);
    return f.ui.hint.has_value() && f.ui.hint->verb == proto::HintVerb::CallOut;
  };
  CHECK(hinted([](Sentry&) {}));
  CHECK(hinted([](Sentry& f) { f.chars[0].dist_m = 5; f.chars[0].pos = {5, 0, 0}; }, true));  // no foe: any distance
  CHECK_FALSE(hinted([](Sentry& f) { f.chars[0].dist_m = 21; }));
  CHECK_FALSE(hinted([](Sentry& f) { f.chars[0].bearing_deg = 40; }));
  CHECK_FALSE(hinted([](Sentry& f) { f.chars[0].dead = true; }));
  CHECK_FALSE(hinted([](Sentry& f) { f.chars[0].asleep = true; }));
  CHECK_FALSE(hinted([](Sentry& f) {
    Behaviour b = f.core.behaviour();
    b.features.callout = false;
    f.core.set_behaviour(b);
  }));
  CHECK_FALSE(hinted([](Sentry& f) { f.strike(kSoldier, 40); }));  // a fight
  CHECK(hinted([](Sentry& f) {  // the switch for named characters leaves the call-out alone
    Behaviour b = f.core.behaviour();
    b.features.chat = false;
    f.core.set_behaviour(b);
  }));
  CHECK_FALSE(hinted([](Sentry& f) { (void)f.feed(CoreInput{CoreInput::Pause{true}}); }));  // AI paused
}

TEST_CASE("core call-out: none to a character with a profile, a boss among them (NPC §5.2)") {
  // The invented toll-warden (roster-overrides), where the soldier stood who is called out to.
  std::vector<ContentFile> files = camp_content();
  for (ContentFile& f : files_under("tests/scenarios/talk/roster-overrides/", ContentOrigin::Override)) {
    files.push_back(std::move(f));
  }
  constexpr std::uint32_t kWarden = 99000100;
  for (const bool friendly : {false, true}) {
    {
      Sentry f(false, friendly, std::nullopt, files);
      REQUIRE(f.ui.hint.has_value());
      REQUIRE(f.ui.hint->verb == proto::HintVerb::CallOut);
    }
    Sentry f(false, friendly, kWarden, files);
    const auto who = f.core.directory().index().resolve(f.chars[0]);
    REQUIRE(who.has_value());
    REQUIRE(f.core.directory().persona(who->persona).id == "test_tollwarden");
    f.chars[0].dist_m = 5;
    f.chars[0].pos = {5, 0, 0};
    f.go(4);
    CHECK_FALSE((f.ui.hint && f.ui.hint->verb == proto::HintVerb::CallOut));
    (void)f.key();
    f.go(1);
    CHECK_FALSE(f.ui.chat.callout);
    CHECK(f.asked().empty());
  }
}

TEST_CASE("core call-out: a named character at hand is spoken to instead, and holds call-outs near before S3") {
  Sentry f(true);
  REQUIRE(f.ui.hint);
  CHECK(f.ui.hint->verb != proto::HintVerb::CallOut);
  (void)f.key();
  CHECK(f.ui.chat.view == proto::BoxView::Open);
  CHECK_FALSE(f.ui.chat.callout);
  CHECK(f.core.conversation().state() != proto::ConvState::Closed);
}
