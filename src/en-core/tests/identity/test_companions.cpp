// The companions with no body (companions.hpp; O242, proposal 0016): the handle no game object has; who travels with the
// Tarnished, by the stage, the switch and the regions a rule leaves out; where each is put in the snapshot; never beside
// a body of its own. Then through the core with the shipped two, in the tests' realm: silent until her step is read, the
// talk key at a grace, a person first, the one who travels along last and after the call-out, a deed and a place that
// reach her, the two switches. Invented rows and flags (tests/scenarios/talk/pilot-overrides).
#include <doctest.h>

#include <algorithm>
#include <cmath>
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
#include "en/store/store.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

Persona someone(std::string id, std::optional<Presence::By> by) {
  Persona p;
  p.id = std::move(id);
  p.hash = "0badc0de";
  p.display_name_fallback = p.id;
  for (const char* st : {"base", "near", "gone"}) {
    p.stages.push_back(PersonaStage{});
    p.stages.back().id = st;
    p.stages.back().when = "true";
  }
  p.record = nlohmann::json{{"stages", {{{"id", "base"}}, {{"id", "near"}}, {{"id", "gone"}}}}};
  if (by) {
    p.presence = Presence{};
    p.presence->by = *by;
    p.presence->off_by = *by == Presence::By::Grace ? Presence::Switch::AtGraces : Presence::Switch::InDoll;
    p.presence->stages = {"near"};
    p.presence->not_in = {"roundtable"};
  }
  return p;
}

struct Cast {
  Predicates predicates;
  Directory of;
  Cast() {
    ContentPack pack;
    pack.personas.push_back(someone("wren", std::nullopt));
    pack.personas.push_back(someone("shade", Presence::By::Grace));
    pack.personas.push_back(someone("puppet", Presence::By::Tarnished));
    of = Directory::build(std::move(pack), Realm::Eval, predicates);
  }
};

std::vector<std::uint32_t> ids(const std::vector<augur::PersonaId>& v) {
  std::vector<std::uint32_t> out;
  for (const augur::PersonaId p : v) out.push_back(p.index);
  return out;
}

}  // namespace

TEST_CASE("companions: a handle of their own, by the persona, that no other character's reads as") {
  CHECK(companion_of(companion_handle(0)) == std::optional<std::size_t>{0});
  CHECK(companion_of(companion_handle(41)) == std::optional<std::size_t>{41});
  CHECK_FALSE(companion_of(proto::ChrHandle{}));
  CHECK_FALSE(companion_of(proto::ChrHandle{0x500}));
  CHECK_FALSE(companion_of(proto::ChrHandle{0x0A000000'10000001ull}));
  CHECK_FALSE(companion_of(proto::ChrHandle{0x3C2C2300'10000001ull}));
}

TEST_CASE("companions: with the Tarnished at the stages of the rule alone, switched on, outside its regions") {
  const Cast c;
  Features f;
  const auto at = [](std::size_t stage) { return [stage](std::size_t) { return stage; }; };
  CHECK(ids(travelling(c.of, at(0), "limgrave", f)).empty());
  CHECK(ids(travelling(c.of, at(1), "limgrave", f)) == std::vector<std::uint32_t>{1, 2});
  CHECK(ids(travelling(c.of, at(1), "", f)) == std::vector<std::uint32_t>{1, 2});  // no region read: none to leave out
  CHECK(ids(travelling(c.of, at(1), "roundtable", f)).empty());
  CHECK(ids(travelling(c.of, at(2), "limgrave", f)).empty());
  f.at_graces = false;
  CHECK(ids(travelling(c.of, at(1), "limgrave", f)) == std::vector<std::uint32_t>{2});
  f.in_doll = false;
  CHECK(ids(travelling(c.of, at(1), "limgrave", f)).empty());
}

TEST_CASE("companions: put where they are, after everyone the game has, and never beside their own body") {
  const Cast c;
  const std::vector<augur::PersonaId> with{augur::PersonaId{1}, augur::PersonaId{2}};
  proto::WorldSnapshot s = test::world(1000);
  s.player->pos = {10.0f, 0.0f, 20.0f};
  SUBCASE("no lit grace read near: the one who travels along alone, where the Tarnished stands") {
    place_companions(s, c.of, with);
    REQUIRE(s.chars.size() == 1);
    CHECK(s.chars[0].handle == companion_handle(2));
    CHECK(s.chars[0].pos == s.player->pos);
    CHECK(s.chars[0].dist_m == 0.0f);
    CHECK(std::isnan(s.chars[0].bearing_deg));
    CHECK_FALSE(s.chars[0].on_screen);
    const auto b = c.of.index().resolve(s.chars[0]);
    REQUIRE(b.has_value());
    CHECK(b->persona == 2);
  }
  SUBCASE("a lit grace near: the other there") {
    s.place = proto::Place{};
    s.place->grace = proto::NearGrace{4.0f, 12.0f, {13.0f, 0.0f, 22.0f}};
    place_companions(s, c.of, with);
    REQUIRE(s.chars.size() == 2);
    CHECK(s.chars[0].handle == companion_handle(1));
    CHECK(s.chars[0].dist_m == 4.0f);
    CHECK(s.chars[0].bearing_deg == 12.0f);
    CHECK(s.chars[0].pos == s.place->grace->pos);
  }
  SUBCASE("a full list: the farthest with a body makes room") {
    for (std::size_t i = 0; i < proto::kMaxSnapshotChars; ++i) {
      proto::Chr x;
      x.handle = proto::ChrHandle{0x100 + i};
      x.dist_m = static_cast<float>(i);
      (void)s.chars.try_push_back(x);
    }
    s.place = proto::Place{};
    s.place->grace = proto::NearGrace{4.0f, 12.0f, {}};
    place_companions(s, c.of, with);
    CHECK(s.chars.size() == proto::kMaxSnapshotChars);
    CHECK(s.chars[proto::kMaxSnapshotChars - 1].handle == companion_handle(1));
    CHECK(s.chars[proto::kMaxSnapshotChars - 2].handle == companion_handle(2));
    CHECK(s.chars[0].handle == proto::ChrHandle{0x100});
  }
  SUBCASE("the Tarnished dead, or not read: nobody") {
    s.player->dead = true;
    place_companions(s, c.of, with);
    CHECK(s.chars.size() == 0);
    s.player.reset();
    place_companions(s, c.of, with);
    CHECK(s.chars.size() == 0);
  }
}

namespace {

constexpr const char* kShe = "melina";
constexpr const char* kDoll = "ranni";

struct Travel {
  Core core;
  Mono t = 0;
  Outputs last;
  std::optional<proto::GameCommand::SetWatchFlags> watch;
  std::map<std::string, bool> flags;
  std::optional<proto::NearGrace> grace;
  std::string region = "limgrave";
  std::uint32_t place = 0;  // the game's place, none read at 0
  bool person = false;   // the pilot, 2 m off
  float person_m = 2.0f;
  float person_deg = 3.0f;    // from where the camera looks
  bool person_seen = false;   // on the screen
  bool body = false;     // the doll's own persona, there in the flesh
  std::vector<augur::Event> events;
  std::vector<proto::LlmRequest> requests;
  std::unique_ptr<store::StoreCore> store;  // with one, the core's requests to it are answered at once

  explicit Travel(const std::filesystem::path& saves = {}) {
    std::vector<ContentFile> files = builtin_content();
    for (ContentFile& f : files_under("tests/scenarios/talk/pilot-overrides/", ContentOrigin::Override)) {
      files.push_back(std::move(f));
    }
    const std::vector<ContentError> errors = core.load_content(files, Realm::Eval);
    for (const ContentError& e : errors) MESSAGE(describe(e));
    REQUIRE(errors.empty());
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
    for (const augur::Event& e : last.events) events.push_back(e);
    for (const proto::LlmRequest& r : last.requests) requests.push_back(r);
    if (store) {
      const std::vector<proto::DbRequest> asked = last.db;
      for (const proto::DbRequest& r : asked) (void)feed(CoreInput{store->handle(r)});
    }
    return last;
  }
  std::size_t of(const char* id) const { return core.directory().find(id).value(); }
  proto::WorldSnapshot snapshot() const {
    proto::WorldSnapshot s = test::world(t);
    s.player->handle = proto::ChrHandle{1};
    s.player->hp = proto::Meter{400, 400};
    s.ui.hud = proto::HudState::Default;
    s.ui.subtitles_on = true;
    s.place = proto::Place{};
    s.place->region = proto::RegionKey::from(region).value();
    s.place->grace = grace;
    if (place != 0) s.place->place_id = place;
    const auto put = [&](std::uint64_t handle, std::uint32_t param, float m) {
      proto::Chr c;
      c.handle = proto::ChrHandle{handle};
      c.param = param;
      c.dist_m = m;
      c.pos = {m, 0, 0};
      c.bearing_deg = 3.0f;
      c.hp = proto::Meter{100, 100};
      (void)s.chars.try_push_back(c);
    };
    if (person) {
      put(0x600, 81200, person_m);
      s.chars[s.chars.size() - 1].bearing_deg = person_deg;
      s.chars[s.chars.size() - 1].on_screen = person_seen;
    }
    if (body) put(0x700, 81420, 3.0f);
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
  Outputs key() { return feed(CoreInput{proto::UiEvent{proto::UiEvent::OpenChat{proto::OpenVia::TalkKey}}}); }
  void close() { (void)feed(CoreInput{proto::UiEvent{proto::UiEvent::Close{}}}); }
  std::string partner() const { return core.conversation().partner().value_or(""); }
};

const std::map<std::string, bool> kMetAtGrace = {{"melina.accord", true}};
const std::map<std::string, bool> kDollAnswered = {{"ranni.met_in_tower", true},
                                                   {"ranni.in_service", true},
                                                   {"ranni.body_seen", true},
                                                   {"ranni.doll_answered", true}};

}  // namespace

TEST_CASE("companions through the core: nobody before their step, then the talk key at a lit grace") {
  Travel r;
  r.grace = proto::NearGrace{3.0f, 5.0f, {3, 0, 0}};
  r.world(30);
  REQUIRE(r.core.state().phase == Phase::InWorld);
  CHECK_FALSE(r.last.ui.hint.has_value());  // her step not taken: no one is there
  (void)r.key();
  CHECK(r.partner().empty());  // the box with nobody in it (O255)
  r.close();
  r.flags = kMetAtGrace;
  r.world(20);  // the flags' frame, then the three seconds a greeting of the game's may take
  REQUIRE(r.last.ui.hint.has_value());
  (void)r.key();
  CHECK(r.last.ui.chat.view == proto::BoxView::Open);
  CHECK(r.partner() == kShe);
  r.close();
  r.world(20);
  r.region = "roundtable";  // the hold is out of her rule
  r.world(8);
  CHECK_FALSE(r.last.ui.hint.has_value());
  r.region = "limgrave";
  r.grace.reset();  // away from any lit grace
  r.world(8);
  CHECK_FALSE(r.last.ui.hint.has_value());
}

TEST_CASE("companions through the core: a person who stands there goes first") {
  Travel r;
  r.flags = kMetAtGrace;
  r.grace = proto::NearGrace{1.0f, 0.0f, {1, 0, 0}};  // nearer than the person
  r.person = true;
  r.world(30);
  (void)r.key();
  REQUIRE(r.last.ui.chat.view == proto::BoxView::Open);
  CHECK(r.partner() != kShe);
}

TEST_CASE("companions through the core: who travels along is spoken to with nobody near, and shows no hint") {
  Travel r;
  r.flags = kDollAnswered;
  r.world(30);
  CHECK_FALSE(r.last.ui.hint.has_value());
  (void)r.key();
  REQUIRE(r.last.ui.chat.view == proto::BoxView::Open);
  CHECK(r.partner() == kDoll);
  r.close();
  r.world(20);
  SUBCASE("not while she stands there herself") {
    r.body = true;
    r.world(8);
    const auto& chars = r.core.snapshot()->chars;
    for (std::size_t i = 0; i < chars.size(); ++i) CHECK_FALSE(companion_of(chars[i].handle));
  }
  SUBCASE("not with her switch off") {
    Behaviour b = r.core.behaviour();
    b.features.in_doll = false;
    r.core.set_behaviour(b);
    r.world(8);
    (void)r.key();
    CHECK(r.partner().empty());
  }
  SUBCASE("a companion at a grace goes before her") {
    r.flags.insert(kMetAtGrace.begin(), kMetAtGrace.end());
    r.grace = proto::NearGrace{3.0f, 5.0f, {3, 0, 0}};
    r.world(20);
    (void)r.key();
    REQUIRE(r.last.ui.chat.view == proto::BoxView::Open);
    CHECK(r.partner() == kShe);
  }
}

TEST_CASE("companions through the core: one looked at from afar goes before who travels along (the owner, 2026-12-26)") {
  Travel r;
  r.flags = kDollAnswered;
  r.person = true;
  r.person_m = 19.0f;
  r.person_seen = true;
  r.world(30);
  CHECK_FALSE(r.last.ui.hint.has_value());  // no hint for somebody so far off
  SUBCASE("in view and within the talking range: the box is for them") {  // the pilot, by this world's overrides
    (void)r.key();
    REQUIRE(r.last.ui.chat.view == proto::BoxView::Open);
    CHECK(r.partner() == "kale");
    r.world(12);  // and it is no walking away to stand where they were spoken to
    CHECK(r.partner() == "kale");
  }
  SUBCASE("the Tarnished looks elsewhere: the companion") {
    r.person_deg = 60.0f;
    r.world(8);
    (void)r.key();
    CHECK(r.partner() == kDoll);
  }
  SUBCASE("off the screen: the companion") {
    r.person_seen = false;
    r.world(8);
    (void)r.key();
    CHECK(r.partner() == kDoll);
  }
  SUBCASE("farther off than the talking range: the companion") {
    r.person_m = 31.0f;
    r.world(8);
    (void)r.key();
    CHECK(r.partner() == kDoll);
  }
}

TEST_CASE("companions through the core: a talk with somebody else, just over, is a moment with its last words") {
  Travel r;
  r.flags = kDollAnswered;
  r.person = true;
  r.world(30);
  (void)r.key();
  REQUIRE(r.last.ui.chat.view == proto::BoxView::Open);
  const auto say = [&](const char* line, const char* reply) {
    r.requests.clear();
    (void)r.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{line}}});
    for (int i = 0; i < 40 && r.requests.empty(); ++i) r.world(1);
    if (reply == nullptr) return;
    REQUIRE_FALSE(r.requests.empty());
    proto::LlmEvent d;
    d.kind = proto::EventKind::Delta;
    d.id = r.requests.back().id;
    d.text = reply;
    (void)r.feed(CoreInput{d});
    proto::LlmEvent e;
    e.kind = proto::EventKind::Ended;
    e.id = d.id;
    e.chat = proto::ChatResult{};
    (void)r.feed(CoreInput{e});
    for (int i = 0; i < 12; ++i) {
      r.t += 250;
      const Outputs o = r.feed(in(r.snapshot()));
      if (o.ui.page && o.ui.page->kind == proto::PageKind::Speech) {
        r.t += 10;
        (void)r.feed(CoreInput{proto::UiEvent{proto::UiEvent::PageShown{o.ui.page->id, r.t}}});
      }
    }
  };
  SUBCASE("answered") {
    say("Is the bridge still down?", "It is, and it will stay so.");
    r.close();
    r.world(2);
    REQUIRE(r.core.deeds().deeds().size() == 1);
    const Deed& d = r.core.deeds().deeds()[0];
    CHECK(std::holds_alternative<augur::ConversationEnded>(d.ev.kind));
    CHECK(d.line.find("the Tarnished: \"Is the bridge still down?\"") != std::string::npos);
    CHECK(d.line.find("It is, and it will stay so") != std::string::npos);
    REQUIRE(d.ev.audience.size() == 1);
    CHECK(d.ev.audience[0].persona.index == r.of(kDoll));
  }
  SUBCASE("nobody answered: no moment, since there is nothing to remark on") {
    say("Is the bridge still down?", nullptr);
    r.close();
    r.world(2);
    CHECK(r.core.deeds().deeds().empty());
  }
}

TEST_CASE("companions through the core: she speaks under the name her stage gives her, in the box and in her prompts") {
  Travel r;
  r.flags = kDollAnswered;
  r.world(30);
  (void)r.key();
  REQUIRE(r.last.ui.chat.view == proto::BoxView::Open);
  REQUIRE(r.partner() == kDoll);
  CHECK(r.last.ui.chat.partner == "Ranni");  // the game names no one there: her record does
  r.requests.clear();
  (void)r.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"Is the night long?"}}});
  for (int i = 0; i < 40 && r.requests.empty(); ++i) r.world(1);
  REQUIRE_FALSE(r.requests.empty());
  std::string prompt;
  for (const proto::Message& m : std::get<proto::ChatRequest>(r.requests.back().body).messages) prompt += m.joined() + "\n";
  CHECK(prompt.find("You are Ranni.") != std::string::npos);
  CHECK(prompt.find("Renna") == std::string::npos);  // the name of the first meeting, no longer hers
  const Persona& p = r.core.directory().persona(r.of(kDoll));
  CHECK(p.name_at(0) == "Renna");
  CHECK(p.name_at(1) == "Ranni");
  CHECK(p.name_at(p.stages.size() - 1) == "Ranni");  // kept by the later stages
}

TEST_CASE("companions through the core: her words have no head to stand over, so her page says so (O257)") {
  Travel r;
  r.flags = kDollAnswered;
  r.world(30);
  (void)r.key();
  REQUIRE(r.last.ui.chat.view == proto::BoxView::Open);
  r.requests.clear();
  (void)r.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{"Is the night long?"}}});
  for (int i = 0; i < 40 && r.requests.empty(); ++i) r.world(1);
  REQUIRE_FALSE(r.requests.empty());
  proto::LlmEvent d;
  d.kind = proto::EventKind::Delta;
  d.id = r.requests.back().id;
  d.text = "Long enough. Speak on. ";
  Outputs o = r.feed(CoreInput{d});
  int pages = 0;
  for (int i = 0; i < 20; ++i) {
    if (o.ui.page) {
      ++pages;
      CHECK(o.ui.page->body.raw == 0);
    }
    for (const proto::GameCommand& c : o.game) {
      if (const auto* t = std::get_if<proto::GameCommand::SetTracked>(&c.payload)) CHECK(t->handles.size() == 0);
    }
    r.world(1);
    o = r.last;
  }
  CHECK(pages > 0);
}

TEST_CASE("companions through the core: a land new to the journey is a moment of hers, and no first land is") {
  Travel r;
  r.flags = kDollAnswered;
  r.world(30);
  CHECK(r.core.deeds().deeds().empty());  // where the session began
  r.region = "liurnia";
  r.world(2);
  REQUIRE(r.core.deeds().deeds().size() == 1);
  const Deed& d = r.core.deeds().deeds()[0];
  CHECK(std::holds_alternative<augur::PlaceEntered>(d.ev.kind));
  CHECK(d.line.rfind("you just came with the Tarnished into ", 0) == 0);
  REQUIRE(d.ev.audience.size() == 1);
  CHECK(d.ev.audience[0].persona.index == r.of(kDoll));
  r.region = "limgrave";
  r.world(4);
  r.region = "liurnia";
  r.world(4);
  CHECK(r.core.deeds().deeds().size() == 1);  // known already
}

TEST_CASE("companions through the core: who comes at the graces alone keeps a new land for the next one, until told") {
  struct Folder {  // removed with everything in it
    std::filesystem::path path =
        std::filesystem::temp_directory_path() / ("en-core-kept-" + std::to_string(std::random_device{}()));
    ~Folder() {
      std::error_code ec;
      std::filesystem::remove_all(path, ec);
    }
  } folder;
  Travel r(folder.path / "saves");
  r.flags = kMetAtGrace;
  r.world(30);
  REQUIRE(r.core.store().mode() == StorePath::Mode::Open);  // nothing can be forgotten without one
  CHECK(r.core.deeds().deeds().empty());
  r.region = "liurnia";
  r.world(40);
  CHECK(r.core.deeds().deeds().empty());  // no grace near: nobody there to say it
  const auto late = [&] {
    std::vector<const Deed*> out;
    for (const Deed& d : r.core.deeds().deeds()) {
      if (d.late) out.push_back(&d);
    }
    return out;
  };
  r.grace = proto::NearGrace{3.0f, 5.0f, {3, 0, 0}};
  r.world(1);
  REQUIRE(late().size() == 1);
  const Deed& d = *late()[0];
  CHECK(std::holds_alternative<augur::PlaceEntered>(d.ev.kind));
  CHECK(d.line.rfind("since you last stood beside them, the Tarnished has come into ", 0) == 0);
  CHECK(d.line.find("just") == std::string::npos);
  REQUIRE(d.ev.audience.size() == 1);
  CHECK(d.ev.audience[0].persona.index == r.of(kShe));
  const augur::EventId first = d.ev.id;
  r.world(8);
  CHECK(late().size() == 1);  // once for each time she comes
  SUBCASE("no line of hers told it: told again at the next grace, as a moment of its own") {
    r.grace.reset();
    r.world(4);
    r.grace = proto::NearGrace{3.0f, 5.0f, {3, 0, 0}};
    r.world(1);
    REQUIRE(late().size() == 2);
    CHECK(late()[1]->ev.id != first);
  }
  SUBCASE("made to forget: she has nothing to tell") {
    const Outputs o = r.feed(CoreInput{CoreInput::Forget{1, kShe}});
    REQUIRE(o.forgot.size() == 1);
    REQUIRE(o.forgot[0].end == Outputs::Forgot::End::Done);
    r.grace.reset();
    r.world(4);
    r.grace = proto::NearGrace{3.0f, 5.0f, {3, 0, 0}};
    r.world(1);
    for (const Deed* x : late()) CHECK(x->ev.audience.empty());
  }
}

TEST_CASE("companions through the core: she knows a place only when it was reached with her") {
  Travel r;
  r.place = 6100;
  r.world(8);
  // Whether the place's own event, if there was one, has her in its audience.
  const auto reach = [&](std::uint32_t place) -> std::optional<bool> {
    r.events.clear();
    r.place = place;
    r.world(12);
    const augur::PersonaId her{static_cast<std::uint32_t>(r.of(kDoll))};
    for (const augur::Event& e : r.events) {
      const auto* p = std::get_if<augur::PlaceEntered>(&e.kind);
      if (p != nullptr && p->place_id == place) return augur::seen_by(e, her);
    }
    return std::nullopt;
  };
  CHECK(reach(6101) == false);  // before she has ever answered from the doll
  r.flags = kDollAnswered;
  r.world(30);
  CHECK(reach(6102) == true);
  r.flags["ranni.shadow_dead"] = true;  // the stage at which she is not with the Tarnished
  r.world(30);
  CHECK(reach(6103) == false);
  r.flags["ranni.pledged"] = true;
  r.world(30);
  CHECK(reach(6104) == true);
}

TEST_CASE("companions through the core: the box names the portrait this journey holds of one without a body (O243)") {
  struct Folder {  // removed with everything in it
    std::filesystem::path path =
        std::filesystem::temp_directory_path() / ("en-core-portrait-" + std::to_string(std::random_device{}()));
    ~Folder() {
      std::error_code ec;
      std::filesystem::remove_all(path, ec);
    }
  } folder;
  Travel r(folder.path / "saves");
  r.flags = kDollAnswered;
  r.world(30);
  REQUIRE(r.core.store().mode() == StorePath::Mode::Open);
  const auto portrait = [&] {
    (void)r.key();
    REQUIRE(r.last.ui.chat.view == proto::BoxView::Open);
    const std::string named = r.last.ui.chat.portrait;
    r.close();
    r.world(20);
    return named;
  };
  REQUIRE(r.partner().empty());
  CHECK(portrait().empty());  // none was taken yet
  (void)r.feed(CoreInput{CoreInput::PortraitTaken{1, kDoll}});
  CHECK(portrait() == kDoll);
  (void)r.key();
  CHECK(r.last.ui.chat.portrait_journey == 1);
  r.close();
  r.world(20);
  CHECK(r.last.ui.chat.portrait.empty());  // no box, no portrait
  // One who stands there themselves needs none, and has no portrait of their own.
  r.person = true;
  r.world(30);
  CHECK(portrait().empty());
  r.person = false;
  r.world(8);
  // The journey forgotten: its pictures go, and the note with them, for good.
  (void)r.feed(CoreInput{CoreInput::Forget{1, ""}});
  r.world(8);
  CHECK(portrait().empty());
  const std::vector<std::string>& kept = r.core.store().reached();
  CHECK(std::none_of(kept.begin(), kept.end(), [](const std::string& k) { return k.starts_with("pic_"); }));
}

namespace {
constexpr const char* kAshes = "latenna";
constexpr const char* kStone = "sellen";

std::string prompt_of(const proto::LlmRequest& r) {
  std::string out;
  for (const proto::Message& m : std::get<proto::ChatRequest>(r.body).messages) out += m.joined() + "\n";
  return out;
}

// A line of the Tarnished's to whoever the open box is for, and the prompt it makes.
std::string asked(Travel& r, const char* line) {
  r.requests.clear();
  (void)r.feed(CoreInput{proto::UiEvent{proto::UiEvent::Submit{line}}});
  for (int i = 0; i < 40 && r.requests.empty(); ++i) r.world(1);
  REQUIRE_FALSE(r.requests.empty());
  return prompt_of(r.requests.back());
}

// The model's answer to it, whole, and its pages shown.
void answered(Travel& r, const char* line) {
  proto::LlmEvent d;
  d.kind = proto::EventKind::Delta;
  d.id = r.requests.back().id;
  d.text = line;
  (void)r.feed(CoreInput{d});
  proto::LlmEvent e;
  e.kind = proto::EventKind::Ended;
  e.id = d.id;
  e.chat = proto::ChatResult{};
  (void)r.feed(CoreInput{e});
  for (int i = 0; i < 12; ++i) {
    r.t += 250;
    const Outputs o = r.feed(in(r.snapshot()));
    if (!o.ui.page || o.ui.page->kind != proto::PageKind::Speech) continue;
    r.t += 10;
    (void)r.feed(CoreInput{proto::UiEvent{proto::UiEvent::PageShown{o.ui.page->id, r.t}}});
  }
}
}  // namespace

TEST_CASE("companions through the core: with several who travel along, the key comes to the latest, then to the last spoken with") {
  Travel r;
  r.flags = kDollAnswered;
  r.world(30);
  const auto open = [&] {
    (void)r.key();
    REQUIRE(r.last.ui.chat.view == proto::BoxView::Open);
    return r.partner();
  };
  CHECK(open() == kDoll);
  r.close();
  r.world(40);
  r.flags["latenna.trusting"] = true;
  r.world(20);
  const std::string second = open();
  r.close();
  r.world(40);
  r.flags["sellen.stone_given"] = true;
  r.world(20);
  // Nobody has had a talk with a line said yet: the one whose stage began last.
  CHECK(second == kAshes);
  CHECK(open() == kStone);
  r.close();
  r.world(8);
  const auto& chars = r.core.snapshot()->chars;
  std::size_t with = 0;
  for (std::size_t i = 0; i < chars.size(); ++i) with += companion_of(chars[i].handle).has_value() ? 1 : 0;
  CHECK(with == 3);
  // Each by her own switch.
  Behaviour b = r.core.behaviour();
  b.features.in_stone = false;
  r.core.set_behaviour(b);
  r.world(40);
  CHECK(open() == kAshes);
  r.close();
  b.features.in_ashes = false;
  r.core.set_behaviour(b);
  r.world(40);
  CHECK(open() == kDoll);
}

TEST_CASE("companions through the core: in her ashes she is in her ashes, whatever her stage says of her body") {
  Travel r;
  r.flags = {{"latenna.trusting", true}};
  r.world(30);
  (void)r.key();
  REQUIRE(r.last.ui.chat.view == proto::BoxView::Open);
  REQUIRE(r.partner() == kAshes);
  const std::string prompt = asked(r, "Are you there?");
  CHECK(prompt.find("You are in the ashes that this Tarnished carries") != std::string::npos);
  CHECK(prompt.find("called up as a spirit beside this Tarnished") == std::string::npos);
  CHECK(prompt.find("Limgrave") != std::string::npos);  // she knows the land they are in
}

TEST_CASE("companions through the core: one shut in is told nothing of the way: no land, no hour, nobody near, no deed") {
  Travel r;
  r.flags = {{"sellen.stone_given", true}};
  r.world(30);
  r.region = "liurnia";
  r.world(8);
  CHECK(r.core.deeds().deeds().empty());  // a land new to the journey is no moment of hers
  (void)r.key();
  REQUIRE(r.last.ui.chat.view == proto::BoxView::Open);
  REQUIRE(r.partner() == kStone);
  const std::string prompt = asked(r, "Where are we now?");
  CHECK(prompt.find("You are in a glintstone in this Tarnished's keeping") != std::string::npos);
  const std::size_t now = prompt.rfind("Where are we now?");
  REQUIRE(now != std::string::npos);
  const std::size_t since = prompt.find("You are in a glintstone in this Tarnished's keeping");
  CHECK(prompt.find("Liurnia", since) == std::string::npos);
  CHECK(prompt.find("Sorceries taught here") == std::string::npos);
  for (const augur::Event& e : r.events) {
    for (const augur::AudienceEntry& a : e.audience) {
      if (a.persona.index != r.of(kStone)) continue;
      CHECK_FALSE(std::holds_alternative<augur::PlaceEntered>(e.kind));
    }
  }
}

TEST_CASE("companions through the core: a line she says unasked names her portrait while it is up (O243)") {
  struct Folder {  // removed with everything in it
    std::filesystem::path path =
        std::filesystem::temp_directory_path() / ("en-core-own-portrait-" + std::to_string(std::random_device{}()));
    ~Folder() {
      std::error_code ec;
      std::filesystem::remove_all(path, ec);
    }
  } folder;
  Travel r(folder.path / "saves");
  r.core.set_game_build("2.7.2.0-ww");  // whose checks these are
  r.flags = kDollAnswered;
  r.world(30);
  REQUIRE(r.core.store().mode() == StorePath::Mode::Open);
  bool kept = false;
  SUBCASE("none taken yet") {}
  SUBCASE("taken") { kept = true; }
  if (kept) (void)r.feed(CoreInput{CoreInput::PortraitTaken{1, kDoll}});
  r.world(200);
  r.requests.clear();
  r.region = "liurnia";  // a land new to the journey, reached with her: hers to remark on
  std::optional<proto::PageView> page;
  proto::ChatBox box;
  for (int i = 0; i < 400 && !page; ++i) {
    r.world(1);
    for (const proto::LlmRequest& q : std::vector<proto::LlmRequest>(r.requests)) {
      if (q.id < kOwnLineRequests || !std::holds_alternative<proto::ChatRequest>(q.body)) continue;
      proto::LlmEvent d;
      d.kind = proto::EventKind::Delta;
      d.id = q.id;
      d.text = "So the bridge stays down.";
      (void)r.feed(CoreInput{d});
      proto::LlmEvent e;
      e.kind = proto::EventKind::Ended;
      e.id = q.id;
      e.chat = proto::ChatResult{};
      (void)r.feed(CoreInput{e});
    }
    r.requests.clear();
    if (r.last.ui.page && r.last.ui.page->id.conv == 0) {
      page = r.last.ui.page;
      box = r.last.ui.chat;
    }
  }
  REQUIRE(page);
  CHECK(page->body.raw == 0);  // over no one's head
  CHECK(box.view == proto::BoxView::Closed);
  CHECK(box.portrait == (kept ? kDoll : ""));
  CHECK(box.partner == (kept ? page->speaker : ""));
  r.world(80);
  CHECK(r.last.ui.chat.portrait.empty());  // gone with the line
}

TEST_CASE("companions through the core: one shut in hears nothing that is said to somebody else") {
  Travel r;
  r.flags = kDollAnswered;
  r.flags["sellen.stone_given"] = true;
  r.person = true;
  r.world(30);
  (void)r.key();
  REQUIRE(r.last.ui.chat.view == proto::BoxView::Open);
  REQUIRE(r.partner() != kStone);
  REQUIRE(r.partner() != kDoll);
  (void)asked(r, "Where does the old road lead?");
  std::size_t said = 0, doll = 0;
  for (const augur::Event& e : r.events) {
    const bool line = std::holds_alternative<augur::PlayerSaid>(e.kind);
    said += line ? 1 : 0;
    for (const augur::AudienceEntry& a : e.audience) {
      CHECK(a.persona.index != r.of(kStone));
      doll += line && a.persona.index == r.of(kDoll) ? 1 : 0;
    }
  }
  CHECK(said == 1);
  CHECK(doll == 1);  // who travels along awake hears it
}

TEST_CASE("companions through the core: one shut in has learned nothing since the last talk but what the Tarnished told") {
  struct Folder {  // removed with everything in it
    std::filesystem::path path =
        std::filesystem::temp_directory_path() / ("en-core-shut-in-" + std::to_string(std::random_device{}()));
    ~Folder() {
      std::error_code ec;
      std::filesystem::remove_all(path, ec);
    }
  } folder;
  Travel r(folder.path / "saves");
  r.flags["sellen.stone_given"] = true;
  r.world(30);
  REQUIRE(r.core.store().mode() == StorePath::Mode::Open);
  (void)r.key();
  REQUIRE(r.partner() == kStone);
  (void)asked(r, "Are you there?");
  answered(r, "Yes, I am listening.");
  r.close();
  r.world(40);
  for (const CatalogueFlag& f : r.core.knowledge().catalogue().flags) {  // every great foe falls meanwhile
    if (f.alias.starts_with("boss.") || f.alias.starts_with("runes.ge")) r.flags[f.alias] = true;
  }
  r.world(40);
  (void)r.key();
  REQUIRE(r.partner() == kStone);
  const std::string prompt = asked(r, "What do you say?");
  CHECK(prompt.find("\"Yes, I am listening.\"") != std::string::npos);  // she remembers the talk
  CHECK(prompt.find("Since you last spoke with the Tarnished, you have learned") == std::string::npos);
  CHECK(prompt.find("In the land, you have heard") == std::string::npos);
  CHECK(prompt.find("is dead") == std::string::npos);  // nor in what she knows of the lore
}
