// The visits of one who later travels with the Tarnished with no body (visits.hpp; O245, proposal 0016 §12): what brings
// her and in what order, how long a moment lasts, the gaps of play, what keeps her away, how long she stays and what ends
// it. Then through the core, with an invented rule in the shipped persona's place: her line in the strip with nobody
// there before it, the talk key that answers it and calls nobody else's, the prompt that says where she is, the talk that
// goes on past the answer's window, and what sends her off. Invented rows, flags and words.
#include <doctest.h>

#include <algorithm>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "../snapshots.hpp"
#include "../test_files.hpp"
#include "en/core/companions.hpp"
#include "en/core/core.hpp"
#include "en/core/visits.hpp"
#include "en/store/store.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

constexpr std::size_t kShade = 1;

VisitMoment on(VisitMoment::On what, std::string is, std::string words) {
  VisitMoment m;
  m.on = what;
  m.is = std::move(is);
  m.words = std::move(words);
  return m;
}

// Two rows: one with a body, and a shade that visits at the stage `tower` and travels along at the stage `with`.
struct Shades {
  Predicates predicates;
  Directory of;
  Shades() {
    ContentPack pack;
    for (const char* id : {"wren", "shade"}) {
      Persona p;
      p.id = id;
      p.hash = "0badc0de";
      p.display_name_fallback = id;
      for (const char* st : {"base", "tower", "asleep", "with"}) {
        p.stages.push_back(PersonaStage{});
        p.stages.back().id = st;
        p.stages.back().when = "true";
      }
      p.record = nlohmann::json{{"stages", {{{"id", "base"}}, {{"id", "tower"}}, {{"id", "asleep"}}, {{"id", "with"}}}}};
      if (p.id == "shade") {
        p.presence = Presence{};
        p.presence->by = Presence::By::Tarnished;
        p.presence->stages = {"with"};
        Visits v;
        v.stages = {"tower"};
        v.not_in = {"hold"};
        v.where = "You show yourself to them.";
        v.moments = {on(VisitMoment::On::World, "star", "A star fell."), on(VisitMoment::On::Land, "", "They came into {}."),
                     on(VisitMoment::On::Foe, "", "A great foe fell."), on(VisitMoment::On::Quiet, "", "It is quiet.")};
        p.presence->visits = std::move(v);
      }
      pack.personas.push_back(std::move(p));
    }
    of = Directory::build(std::move(pack), Realm::Eval, predicates);
  }
};

struct Run {
  Shades cast;
  VisitRun run;
  VisitRun::In in;
  std::size_t stage = 1;
  std::vector<std::size_t> unread;
  std::string region = "moor";
  std::optional<PlayMs> last;
  bool body = false;
  bool wronged = false;

  Run() {
    in.cast = &cast.of;
    in.stage_of = [this](std::size_t) { return stage; };
    in.unread = [this](std::size_t) { return std::span<const std::size_t>(unread); };
    in.last = [this](std::size_t) { return last; };
    in.bodied = [this](std::size_t) { return body; };
    in.wronged = [this](std::size_t) { return wronged; };
    in.on = in.calm = true;
    in.period_ms = 60'000;
  }
  void at(Mono t) {
    in.now = t;
    in.play = static_cast<PlayMs>(t);
    in.region = region;
    run.step(in);
  }
  void land(Mono t, std::string key = "fen", std::string name = "the Fen") {
    run.moment({VisitMoment::On::Land, std::move(key), std::move(name), t});
  }
  bool here() const { return run.here().has_value(); }
};

}  // namespace

TEST_CASE("visits: a moment brings her with its words, once, and one of the four before the next in the file's order") {
  Run r;
  r.at(1000);
  CHECK_FALSE(r.here());  // nothing has happened, and no quiet has passed
  r.land(2000);
  r.at(2000);
  REQUIRE(r.here());
  CHECK(r.run.here()->persona == kShade);
  CHECK(r.run.visiting(kShade));
  CHECK_FALSE(r.run.visiting(0));
  CHECK(r.run.here()->words == "They came into the Fen.");
  Run two;
  two.at(1000);
  two.run.moment({VisitMoment::On::Foe, {}, {}, 1500});
  two.land(1600);
  two.run.moment({VisitMoment::On::World, "comet", {}, 1700});  // not the one she comes for
  two.at(2000);
  REQUIRE(two.here());
  CHECK(two.run.here()->words == "They came into the Fen.");
  Run three;
  three.at(1000);
  three.land(1600);
  three.run.moment({VisitMoment::On::World, "star", {}, 1700});
  three.at(2000);
  REQUIRE(three.here());
  CHECK(three.run.here()->words == "A star fell.");
}

TEST_CASE("visits: a moment waits for her two minutes, and is past then") {
  Run r;
  r.at(1000);
  r.in.calm = false;
  r.land(2000);
  r.at(2000);
  CHECK_FALSE(r.here());
  SUBCASE("in time") {
    r.in.calm = true;
    r.at(2000 + VisitTimes::kMomentMs - 1);
    CHECK(r.here());
  }
  SUBCASE("too late") {
    r.in.calm = true;
    r.at(2000 + VisitTimes::kMomentMs);
    CHECK_FALSE(r.here());
  }
}

TEST_CASE("visits: the gap since the two last spoke, and the longer one for a quiet stretch") {
  Run r;
  r.at(0);
  r.last = 100'000;
  const Mono gap = 100'000 + VisitTimes::kGap * 60'000;
  r.land(gap - 1);
  r.at(gap - 1);
  CHECK_FALSE(r.here());
  r.at(gap);
  CHECK(r.here());
  // Quiet: from the last word, and never from before this run of the game.
  Run q;
  q.at(5000);
  const Mono quiet = 5000 + VisitTimes::kQuiet * 60'000;
  q.at(quiet - 1);
  CHECK_FALSE(q.here());
  q.at(quiet);
  REQUIRE(q.here());
  CHECK(q.run.here()->words == "It is quiet.");
  Run s;
  s.at(5000);
  s.last = 400'000;
  s.at(quiet);
  CHECK_FALSE(s.here());
  s.at(400'000 + VisitTimes::kQuiet * 60'000);
  CHECK(s.here());
}

TEST_CASE("visits: what keeps her away") {
  Run r;
  r.at(1000);
  SUBCASE("another stage") { r.stage = 0; }
  SUBCASE("the stage at which she travels along") { r.stage = 3; }
  SUBCASE("a later stage that can't be read, which may be the true one") { r.unread = {2}; }
  SUBCASE("a region she never comes to") { r.region = "hold"; }
  SUBCASE("no region read") { r.region.clear(); }
  SUBCASE("her switch") { r.in.on = false; }
  SUBCASE("her own body there") { r.body = true; }
  SUBCASE("an attack on her") { r.wronged = true; }
  SUBCASE("no calm") { r.in.calm = false; }
  r.land(2000);
  r.at(2000);
  CHECK_FALSE(r.here());
}

TEST_CASE("visits: a stage at which she travels along keeps her from nothing while it can't be read") {
  Run r;
  r.unread = {3};
  r.at(1000);
  r.land(2000);
  r.at(2000);
  CHECK(r.here());
}

TEST_CASE("visits: a coming with no line leaves no trace, and is not tried again for a period") {
  Run r;
  r.at(1000);
  r.land(2000);
  r.at(2000);
  REQUIRE(r.here());
  SUBCASE("the time for it over") {
    r.at(2000 + VisitTimes::kComeMs - 1);
    REQUIRE(r.here());
    r.at(2000 + VisitTimes::kComeMs);
    CHECK_FALSE(r.here());
    r.land(48'000);
    r.at(48'000);
    CHECK_FALSE(r.here());
    r.at(2000 + VisitTimes::kComeMs + 60'000);
    CHECK(r.here());
  }
  SUBCASE("a fight") {
    r.in.fight = true;
    r.at(3000);
    CHECK_FALSE(r.here());
  }
  SUBCASE("a talk with somebody else") {
    r.in.talking = 0;
    r.at(3000);
    CHECK_FALSE(r.here());
  }
  SUBCASE("a talk of the game's own, or the call-out") {
    r.in.other = true;
    r.at(3000);
    CHECK_FALSE(r.here());
  }
}

TEST_CASE("visits: she stays two minutes from her line, or for the talk it opens, and goes with it") {
  Run r;
  r.at(1000);
  r.land(2000);
  r.run.moment({VisitMoment::On::Foe, {}, {}, 2000});
  r.at(2000);
  REQUIRE(r.here());
  r.run.said(0, "Not hers.", std::nullopt, 9000);
  CHECK_FALSE(r.run.here()->said.has_value());
  r.run.said(kShade, "So this is the Fen.", proto::Clock{21, 40}, 10'000);
  REQUIRE(r.run.here()->said == std::optional<Mono>{10'000});
  CHECK(r.run.here()->line == "So this is the Fen.");
  r.last = 10'000;
  SUBCASE("no answer") {
    r.at(10'000 + VisitTimes::kStayMs - 1);
    CHECK(r.here());
    r.at(10'000 + VisitTimes::kStayMs);
    CHECK_FALSE(r.here());
    r.last.reset();
    r.at(10'000 + VisitTimes::kStayMs + 250);
    CHECK_FALSE(r.here());  // what else had happened then is past with her line
  }
  SUBCASE("a talk with her, as long as it lasts") {
    r.in.talking = kShade;
    r.at(12'000);
    r.at(10'000 + 5 * VisitTimes::kStayMs);
    CHECK(r.here());
    r.in.fight = true;  // the talk ends by its own rule
    r.at(10'000 + 5 * VisitTimes::kStayMs + 250);
    CHECK(r.here());
    r.in.talking.reset();
    r.at(10'000 + 5 * VisitTimes::kStayMs + 500);
    CHECK_FALSE(r.here());
  }
  SUBCASE("a fight") {
    r.in.fight = true;
    r.at(11'000);
    CHECK_FALSE(r.here());
  }
  SUBCASE("a talk with somebody else") {
    r.in.talking = 0;
    r.at(11'000);
    CHECK_FALSE(r.here());
  }
  SUBCASE("a region she never comes to") {
    r.region = "hold";
    r.at(11'000);
    CHECK_FALSE(r.here());
  }
  SUBCASE("a load of the game's: gone, and an earlier save starts the quiet anew") {
    r.run.leave();
    CHECK_FALSE(r.here());
    r.last.reset();
    r.at(500);
    r.at(500 + VisitTimes::kQuiet * 60'000 - 1);
    CHECK_FALSE(r.here());
    r.at(500 + VisitTimes::kQuiet * 60'000);
    CHECK(r.here());
  }
}

namespace {

constexpr const char* kShe = "ranni";
constexpr const char* kWhere =
    "You show yourself to this Tarnished, who alone sees and hears you, while you stay in your tower among the Three "
    "Sisters.";

// The core with the shipped content and the tests' invented rows, in play at the stage of her tower.
struct Journey {
  Core core;
  Mono t = 0;
  Outputs last;
  std::optional<proto::GameCommand::SetWatchFlags> watch;
  std::map<std::string, bool> flags = {{"ranni.met_in_tower", true}};
  std::string region = "limgrave";
  bool person = false;  // the pilot, 2 m off
  bool body = false;    // her own body, there
  std::uint32_t health = 100;  // hers there; what it lacks, the Tarnished's blows took
  std::vector<proto::LlmRequest> requests;
  std::vector<augur::Event> events;
  std::unique_ptr<store::StoreCore> store;  // with one, the core's requests to it are answered at once

  explicit Journey(const std::filesystem::path& saves = {}) {
    std::vector<ContentFile> files = builtin_content();
    for (ContentFile& f : files_under("tests/scenarios/talk/pilot-overrides/", ContentOrigin::Override)) {
      files.push_back(std::move(f));
    }
    for (std::size_t i = 0; i < files.size(); ++i) {  // no persona speaks unasked before the observer is proved (S3)
      if (files[i].path != "checks/2.7.2.0-ww.toml") continue;
      ContentFile f = files[i];
      f.origin = ContentOrigin::Override;
      const std::string was = "observer = { verified = false, evidence = [] }";
      const auto at = f.text.find(was);
      REQUIRE(at != std::string::npos);
      f.text.replace(at, was.size(), "observer = { verified = true, evidence = [\"ci: a fixture's own\"] }");
      files.push_back(std::move(f));
      break;
    }
    const std::vector<ContentError> errors = core.load_content(files, Realm::Eval);
    for (const ContentError& e : errors) MESSAGE(describe(e));
    REQUIRE(errors.empty());
    core.set_game_build("2.7.2.0-ww");  // whose checks these are
    if (!saves.empty()) {
      store::StoreCfg c;
      c.saves = saves;
      c.build = "test-build";
      c.wall = [] { return std::int64_t{1764201600}; };
      c.mono_ms = [] { return std::uint64_t{0}; };
      c.free_bytes = [](const std::filesystem::path&) -> std::optional<std::uint64_t> { return 10ull << 30; };
      store = std::make_unique<store::StoreCore>(std::move(c));
      (void)feed(CoreInput{CoreInput::Account{76561190000000003ull, "newest"}});  // invented
    }
    (void)feed(in(data_ready()));
    (void)feed(CoreInput{proto::NetHealth{true}});
    (void)feed(in(playthrough_ready()));
  }
  Outputs feed(CoreInput i) {
    last = core.step(std::move(i), t);
    for (const proto::GameCommand& c : last.game) {
      if (const auto* w = std::get_if<proto::GameCommand::SetWatchFlags>(&c.payload)) watch = *w;
    }
    for (const proto::LlmRequest& r : last.requests) requests.push_back(r);
    for (const augur::Event& e : last.events) events.push_back(e);
    if (store) {
      const Outputs mine = last;  // the store's answers are steps of their own, and not what the caller asked for
      for (const proto::DbRequest& r : mine.db) (void)feed(CoreInput{store->handle(r)});
      last = mine;
    }
    return last;
  }
  std::size_t her() const { return core.directory().find(kShe).value(); }
  proto::WorldSnapshot snapshot() const {
    proto::WorldSnapshot s = test::world(t);
    s.player->handle = proto::ChrHandle{1};
    s.player->hp = proto::Meter{400, 400};
    s.ui.hud = proto::HudState::Default;
    s.ui.subtitles_on = true;
    s.place = proto::Place{};
    s.place->region = proto::RegionKey::from(region).value();
    const auto put = [&](std::uint64_t handle, std::uint32_t param, float m, std::uint32_t hp = 100) {
      proto::Chr c;
      c.handle = proto::ChrHandle{handle};
      c.param = param;
      c.dist_m = m;
      c.pos = {m, 0, 0};
      c.bearing_deg = 3.0f;
      c.hp = proto::Meter{hp, 100};
      if (hp < 100) c.last_hit_by = s.player->handle;
      (void)s.chars.try_push_back(c);
    };
    if (person) put(0x600, 81200, 2.0f);
    if (body) put(0x700, 81420, 3.0f, health);
    if (watch && watch->ids) {
      proto::FlagFrame f;
      f.watch_version = watch->version;
      f.valid.set();
      const Catalogue& cat = core.knowledge().catalogue();
      for (std::size_t b = 0; b < watch->ids->size(); ++b) {
        for (const CatalogueFlag& x : cat.flags) {
          if (x.id == (*watch->ids)[b]) f.bits[b] = flags.contains(x.alias) && flags.at(x.alias);
        }
      }
      s.flags = f;
    }
    return s;
  }
  void world(int n) {
    for (int i = 0; i < n; ++i) {
      t += 250;
      (void)feed(in(snapshot()));
    }
  }
  bool there() const {  // she is among those near, with no body
    const auto& chars = core.snapshot()->chars;
    return std::any_of(chars.begin(), chars.end(), [&](const proto::Chr& c) { return companion_of(c.handle) == her(); });
  }
  // The request of the line a visit asks for, or none within `n` steps.
  const proto::LlmRequest* asked(int n = 40) {
    for (int i = 0; i < n && requests.empty(); ++i) world(1);
    return requests.empty() ? nullptr : &requests.back();
  }
  static std::string text_of(const proto::LlmRequest& r) {
    std::string out;
    for (const proto::Message& m : std::get<proto::ChatRequest>(r.body).messages) out += m.joined() + "\n";
    return out;
  }
  void reply(const std::string& words) {
    REQUIRE_FALSE(requests.empty());
    const proto::RequestId id = requests.back().id;
    requests.clear();
    proto::LlmEvent d;
    d.kind = proto::EventKind::Delta;
    d.id = id;
    d.text = words;
    (void)feed(CoreInput{d});
    proto::LlmEvent e;
    e.kind = proto::EventKind::Ended;
    e.id = id;
    e.chat = proto::ChatResult{};
    (void)feed(CoreInput{e});
  }
  // Her page on the screen, acknowledged.
  void show() {
    for (int i = 0; i < 20 && !last.ui.page; ++i) world(1);
    REQUIRE(last.ui.page.has_value());
    const proto::PageId id = last.ui.page->id;
    t += 10;
    (void)feed(CoreInput{proto::UiEvent{proto::UiEvent::PageShown{id, t}}});
  }
  // In play a while, then in a land new to the journey: she comes, and her line stands.
  void visit(const std::string& words = "So thou art come into the lake country.") {
    world(30);
    region = "liurnia";
    REQUIRE(asked() != nullptr);
    reply(words);
    show();
  }
  Outputs key() { return feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}}); }
  void close() { (void)feed(CoreInput{proto::UiEvent{proto::UiEvent::Close{}}}); }
};

}  // namespace

TEST_CASE("visits through the core: she comes for a new land, unannounced, and her line stands in the strip") {
  Journey j;
  j.world(30);
  REQUIRE(j.core.state().phase == Phase::InWorld);
  CHECK_FALSE(j.there());
  j.region = "liurnia";
  j.world(1);
  REQUIRE(j.there());
  // Nobody can tell yet: no hint, no box, and the key calls her no more than before.
  CHECK_FALSE(j.last.ui.hint.has_value());
  CHECK(j.last.ui.chat.view == proto::BoxView::Closed);
  const proto::LlmRequest* asked = j.asked();
  REQUIRE(asked != nullptr);
  const std::string prompt = Journey::text_of(*asked);
  CHECK(prompt.find(kWhere) != std::string::npos);
  CHECK(prompt.find("This Tarnished has come into Liurnia") != std::string::npos);
  CHECK(prompt.find("You have chosen to show yourself, and may remark on it.") != std::string::npos);
  CHECK(prompt.find("You are Ranni.") != std::string::npos);
  CHECK(prompt.find("You are in your tower") == std::string::npos);  // one place alone, the visit's
  j.reply("So thou art come into the lake country.");
  j.show();
  CHECK(j.last.ui.chat.view == proto::BoxView::Strip);
  CHECK(j.last.ui.chat.partner == "Ranni");
  REQUIRE(j.last.ui.page.has_value());
  CHECK(j.last.ui.page->surface == proto::Surface::HistoryStrip);
  CHECK(j.last.ui.chat.history.empty());  // the page says it
  const auto said = std::find_if(j.events.begin(), j.events.end(), [](const augur::Event& e) {
    const auto* s = std::get_if<augur::NpcSaid>(&e.kind);
    return s != nullptr && s->motive == augur::Motive::Visit;
  });
  CHECK(said != j.events.end());
  // Its page over, the line stays as the strip's own while she does.
  for (int i = 0; i < 80 && j.last.ui.page; ++i) j.world(1);
  REQUIRE_FALSE(j.last.ui.page.has_value());
  CHECK(j.last.ui.chat.view == proto::BoxView::Strip);
  REQUIRE(j.last.ui.chat.history.size() == 1);
  CHECK(j.last.ui.chat.history[0].text == "So thou art come into the lake country.");
  CHECK(j.last.ui.chat.history[0].speaker == "Ranni");
  REQUIRE(j.last.ui.hint.has_value());
  // Two minutes with no answer: gone, and the box with her.
  j.world(4 * 125);
  CHECK_FALSE(j.there());
  CHECK(j.last.ui.chat.view == proto::BoxView::Closed);
  CHECK_FALSE(j.last.ui.hint.has_value());
  CHECK(j.requests.empty());
}

TEST_CASE("visits through the core: the key answers her line for as long as she stays, and the talk goes on") {
  Journey j;
  j.visit();
  j.world(4 * 60);  // well past the ten seconds any other line may be answered in
  (void)j.key();
  REQUIRE(j.last.ui.chat.view == proto::BoxView::Open);
  CHECK(j.core.conversation().partner() == std::optional<std::string>{kShe});
  const auto& h = j.last.ui.chat.history;
  CHECK(std::any_of(h.begin(), h.end(), [](const proto::HistoryLine& l) {
    return l.text == "So thou art come into the lake country.";
  }));
  (void)j.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"Is it always so wet?"}}});
  const proto::LlmRequest* asked = j.asked();
  REQUIRE(asked != nullptr);
  CHECK(Journey::text_of(*asked).find(kWhere) != std::string::npos);
  j.reply("It is a lake.");
  j.world(4 * 80);
  CHECK(j.there());  // the talk keeps her
  j.close();
  j.world(2);
  CHECK_FALSE(j.there());
  CHECK(j.last.ui.chat.view == proto::BoxView::Closed);
  (void)j.key();  // and nobody is there to call
  CHECK(j.last.ui.chat.view != proto::BoxView::Open);
}

TEST_CASE("visits through the core: before her line the key passes her by, and a person first") {
  Journey j;
  j.person = true;
  j.world(30);
  j.flags["boss.radahn"] = true;  // the star's fall, and the pilot where he belongs (O219)
  j.flags["story.star_fell"] = true;
  for (int i = 0; i < 20 && !j.there(); ++i) j.world(1);
  REQUIRE(j.there());
  (void)j.key();
  REQUIRE(j.last.ui.chat.view == proto::BoxView::Open);
  CHECK(j.core.conversation().partner() != std::optional<std::string>{kShe});
  j.world(1);
  CHECK_FALSE(j.there());  // a talk with somebody else: she was never there
}

TEST_CASE("visits through the core: a star's fall brings her with the words for it") {
  Journey j;
  j.world(30);
  const auto world_stage = [&](const char* id) {
    const auto& stages = j.core.knowledge().stages();
    const auto it = std::find_if(stages.begin(), stages.end(), [&](const auto& s) { return s.id == id; });
    REQUIRE(it != stages.end());
    return static_cast<std::size_t>(it - stages.begin());
  };
  (void)world_stage("star_fallen");
  j.flags["boss.radahn"] = true;
  j.flags["story.star_fell"] = true;
  j.world(8);
  const proto::LlmRequest* asked = j.asked();
  REQUIRE(asked != nullptr);
  CHECK(Journey::text_of(*asked).find("A star has struck the land since you last spoke.") != std::string::npos);
}

TEST_CASE("visits through the core: what sends her off, and where she never comes") {
  Journey j;
  SUBCASE("before her first meeting") {
    j.flags.clear();
    j.world(30);
    j.region = "liurnia";
    j.world(20);
    CHECK_FALSE(j.there());
    CHECK(j.requests.empty());
  }
  SUBCASE("her switch, and autonomy's") {
    Behaviour b = j.core.behaviour();
    SUBCASE("hers") { b.features.in_doll = false; }
    SUBCASE("autonomy's") { b.autonomy.enabled = false; }
    j.core.set_behaviour(b);
    j.world(30);
    j.region = "liurnia";
    j.world(20);
    CHECK_FALSE(j.there());
    CHECK(j.requests.empty());
  }
  SUBCASE("asleep, or having sent them away") {
    j.flags["ranni.asleep"] = true;
    j.world(30);
    j.region = "liurnia";
    j.world(20);
    CHECK_FALSE(j.there());
  }
  SUBCASE("the hold") {
    j.world(30);
    j.region = "roundtable";
    j.world(20);
    CHECK_FALSE(j.there());
  }
  SUBCASE("her own body near") {
    j.body = true;
    j.world(30);
    j.region = "liurnia";
    j.world(20);
    CHECK_FALSE(j.there());
  }
  SUBCASE("her line said, the hold entered") {
    j.visit();
    CHECK(j.there());
    j.region = "roundtable";
    j.world(2);
    CHECK_FALSE(j.there());
    CHECK(j.last.ui.chat.view == proto::BoxView::Closed);
  }
  SUBCASE("no line within its time: never there") {
    j.world(30);
    j.region = "liurnia";
    j.world(4 * 46);
    CHECK_FALSE(j.there());
    CHECK(j.last.ui.chat.view == proto::BoxView::Closed);
  }
}

TEST_CASE("visits through the core: struck by the Tarnished, she stays away until the two have spoken since") {
  struct Folder {  // removed with everything in it
    std::filesystem::path path =
        std::filesystem::temp_directory_path() / ("en-core-visits-" + std::to_string(std::random_device{}()));
    ~Folder() {
      std::error_code ec;
      std::filesystem::remove_all(path, ec);
    }
  } folder;
  Journey j(folder.path / "saves");
  bool struck = false;
  SUBCASE("struck") { struck = true; }
  SUBCASE("met and left in peace") {}
  j.body = true;
  j.world(30);
  REQUIRE(j.core.store().mode() == StorePath::Mode::Open);
  if (struck) j.health = 60;
  j.world(8);
  const auto hit = [](const augur::Event& e) { return std::holds_alternative<augur::PersonaAttacked>(e.kind); };
  CHECK(std::any_of(j.events.begin(), j.events.end(), hit) == struck);
  j.body = false;
  j.world(4 * 60);  // the fight, and what follows it, over
  j.requests.clear();
  j.region = "liurnia";
  j.world(8);
  CHECK(j.there() == !struck);
}
