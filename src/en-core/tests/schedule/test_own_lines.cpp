// A persona's own lines (own_lines.hpp, through the bark scheduler; NPC §5.9, §7.8, §9.4; DESIGN §8.9; v0.4 slice 4):
// the prepare ring's edge and CameNear; the seed fallback below L3; a live line on the dialogue slot, its answer
// sanitized and paged, a lone "." silence; quest business before a greeting; the 30 s validity and the discard that
// blocks ring entry until a line shows; autonomy as a label; the answer window; the gates (S3, the stage, hostile, a
// fight); spoke_pt's cooldown; cancellation by a new epoch; the next-speaker decision among greeters (NPC §9.2). Invented
// personas and invented lines; the stub speech.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "../identity/who_rig.hpp"
#include "en/core/barks.hpp"
#include "en/core/core.hpp"  // builtin_content
#include "en/core/next_speaker.hpp"
#include "en/core/stubs.hpp"

using namespace en;
using namespace en::core;
using namespace en::core::test;

namespace {

constexpr std::uint64_t kKeeper = 0x500;
constexpr std::uint64_t kWarden = 0x600;  // the second persona, present only where a case asks for it

struct Road {
  Identity id = loaded(shipped_with());
  Triggers triggers = *Triggers::from(pack_of(shipped_with()).others);
  Predicates predicates;
  Directory personas;
  Behaviour behaviour;
  ChecksRecord checks;
  BarkContext ctx;
  Barks barks;
  stubs::StubSpeech speech;
  SpeechParts parts = speech.parts();
  Mono now = 1000;
  std::uint64_t epoch = 0;
  float dist = 40.0f;  // the persona from the Tarnished, along x
  bool second = false;  // the warden present too
  float dist2 = 40.0f;  // the warden from the Tarnished, along y
  bool decisions = false;  // the `decisions` slot usable
  Mono decisions_bound = 1500;
  bool hostile = false;
  bool engaged = false;
  bool live = false;  // a call may go (L3 or above)
  bool conversation_open = false;
  bool native_talk = false;
  StageHold hold = StageHold::None;
  std::optional<Beckon> beckon;
  std::size_t stage = 0;  // the persona's active stage, as the core answers it
  std::map<std::string, PlayMs> spoke;
  std::vector<proto::LlmRequest> requests;
  std::vector<proto::RequestId> cancels;
  std::vector<proto::DecisionPick> decided;
  std::vector<BarkNote> notes;
  std::vector<OwnSaid> said;
  std::optional<proto::PageView> page;
  std::vector<proto::BarkView> views;

  Road() {
    ContentPack pack;
    Persona p;
    p.id = "keeper_test";
    p.hash = "0badc0de";
    p.display_name_fallback = "Keeper";
    p.reply_words_max = 30;
    p.stages.push_back(PersonaStage{});
    p.stages.back().id = "base";
    p.stages.back().when = "true";
    p.record = nlohmann::json{
        {"seed",
         {{"greet", {"Well met, traveller.", "The lamp is lit.", "Mind the road."}},
          {"beckon", {"A word, traveller.", "Come here a moment.", "Stay a breath."}}}},
        {"subjects", {"the oil a lamp drinks", "roads and who walks them"}},
        {"stages",
         {{{"id", "base"}},
          {{"id", "bereft"}, {"seed", {{"greet", {"Oh. It is you.", "The lamp is out.", "Not today."}}}}},
          {{"id", "after"}}}}};
    p.record["public"] = {{"summary", "A lamp keeper on the road."}};
    p.record["stirs"] = {"a lamp gone out", "travellers' news"};
    pack.personas.push_back(std::move(p));
    Persona q;
    q.id = "warden_test";
    q.hash = "0badf00d";
    q.display_name_fallback = "Warden";
    q.reply_words_max = 30;
    q.stages.push_back(PersonaStage{});
    q.stages.back().id = "base";
    q.stages.back().when = "true";
    q.record = nlohmann::json{{"seed", {{"greet", {"Halt.", "Who goes?", "State your business."}}}},
                              {"public", {{"summary", "A gate warden who trusts no one."}}},
                              {"stirs", {"a stranger at the gate"}},
                              {"stages", {{{"id", "base"}}}}};
    pack.personas.push_back(std::move(q));
    personas = Directory::build(std::move(pack), Realm::Eval, predicates);
    barks.set_content(&triggers, &personas);
    checks.s3_observer = Verification{true, true};
    ctx.behaviour = &behaviour;
    ctx.types = &id.types();
    ctx.checks = &checks;
    ctx.realm = Realm::Eval;
    ctx.limits = triggers.limits();
  }

  BarkWorld world() const {
    BarkWorld w;
    w.now = PaceClock{now, static_cast<PlayMs>(now)};
    w.active = true;
    w.player_pos = std::array<float, 3>{0, 0, 0};
    w.epoch = epoch;
    w.conversation_open = conversation_open;
    w.native_talk = native_talk;
    w.player_engaged = engaged;
    BarkActor a;
    a.handle = proto::ChrHandle{kKeeper};
    a.ref = augur::ActorRef{augur::ActorRef::Kind::Persona, a.handle, 0, 0};
    a.pos = {dist, 0, 0};
    a.dist_m = dist;
    a.on_screen = true;
    a.hostile = hostile;
    a.voice = true;
    a.slots.profile = a.slots.type = "persona:keeper_test";
    a.slots.kind = NpcKind::Named;
    a.kind_key = "persona:keeper_test";
    a.persona = 0;
    a.name = "Keeper";
    a.stage_hold = hold;
    w.actors.push_back(a);
    if (second) {
      BarkActor b = a;
      b.handle = proto::ChrHandle{kWarden};
      b.ref = augur::ActorRef{augur::ActorRef::Kind::Persona, b.handle, 1, 0};
      b.pos = {0, dist2, 0};
      b.dist_m = dist2;
      b.slots.profile = b.slots.type = "persona:warden_test";
      b.kind_key = "persona:warden_test";
      b.persona = 1;
      b.name = "Warden";
      w.actors.push_back(b);
    }
    return w;
  }
  augur::Event came_near() const {
    augur::Event e;
    e.kind = augur::CameNear{augur::ActorRef{augur::ActorRef::Kind::Persona, proto::ChrHandle{kKeeper}, 0, 0},
                             augur::ActorRef::player()};
    e.t_mono_ms = now;
    return e;
  }
  augur::Event tick() const {
    augur::Event e;
    e.kind = augur::AutonomyTick{augur::ActorRef{augur::ActorRef::Kind::Persona, proto::ChrHandle{kKeeper}, 0, 0}};
    e.t_mono_ms = now;
    return e;
  }
  OwnHost host() {
    OwnHost h;
    h.beckon = [this](std::size_t) { return beckon; };
    h.stage = [this](std::size_t) { return stage; };
    h.spoke = [this](std::size_t, std::string_view key) -> std::optional<PlayMs> {
      const auto it = spoke.find(std::string(key));
      if (it == spoke.end()) return std::nullopt;
      return it->second;
    };
    h.prompt = [](std::size_t, proto::ChrHandle, const UnaskedTask& task) -> std::optional<RenderedPrompt> {
      RenderedPrompt p;
      p.messages = {proto::Message::user(task.motive_line)};
      return p;
    };
    return h;
  }
  void step(std::vector<augur::Event> events = {}, const proto::UiEvent* ui = nullptr,
            const proto::LlmEvent* llm = nullptr) {
    BarksIn in;
    in.events = &events;
    in.world = world();
    in.ui = ui;
    in.own.ui = ui;
    in.own.llm = llm;
    in.own.speech = live;
    in.own.page_free = true;
    in.own.parts = &parts;
    in.own.host = host();
    in.own.decisions = decisions;
    in.own.decisions_bound_ms = decisions_bound;
    BarksOut out = barks.step(std::move(in), ctx);
    for (proto::DecisionPick& d : out.own.decided) decided.push_back(std::move(d));
    for (proto::LlmRequest& r : out.own.requests) requests.push_back(std::move(r));
    for (const proto::RequestId c : out.own.cancels) cancels.push_back(c);
    for (BarkNote& n : out.own.notes) notes.push_back(std::move(n));
    for (OwnSaid& s : out.own.said) {
      spoke[s.key] = static_cast<PlayMs>(now);  // as the core records it
      said.push_back(std::move(s));
    }
    page = out.own.page;
    views = out.own.views;
  }
  void at(Mono t, std::vector<augur::Event> events = {}) {
    now = t;
    step(std::move(events));
  }
  void ack_page() {
    REQUIRE(page);
    proto::UiEvent ui{proto::UiEvent::PageShown{page->id, static_cast<std::uint64_t>(now)}};
    step({}, &ui);
  }
  void ack_view() {
    REQUIRE(views.size() == 1);
    proto::UiEvent ui{proto::UiEvent::BarkShown{views[0].id, now}};
    step({}, &ui);
  }
  void answer(std::string text) {
    REQUIRE_FALSE(requests.empty());
    proto::LlmEvent d;
    d.kind = proto::EventKind::Delta;
    d.id = requests.back().id;
    d.text = std::move(text);
    step({}, nullptr, &d);
    proto::LlmEvent e;
    e.kind = proto::EventKind::Ended;
    e.id = requests.back().id;
    e.chat = proto::ChatResult{};
    step({}, nullptr, &e);
  }
  // The decision call's end, with the model's pick (or none: the rules').
  void pick(const std::string& key, proto::RequestId id) {
    proto::LlmEvent e;
    e.kind = proto::EventKind::Ended;
    e.id = id;
    proto::DecisionPick p;
    p.key = key;
    p.by = proto::DecidedBy::Model;
    p.task = "next_speaker";
    e.pick = p;
    step({}, nullptr, &e);
  }
  [[nodiscard]] std::size_t count(BarkNote::What w, std::string_view why = {}) const {
    return static_cast<std::size_t>(std::count_if(notes.begin(), notes.end(), [&](const BarkNote& n) {
      return n.what == w && (why.empty() || n.why == why);
    }));
  }
};

}  // namespace

TEST_CASE("own lines: below L3 a greeting is a seed, prepared at the ring's edge and shown on CameNear as a page") {
  Road r;
  r.at(1000);
  CHECK(r.notes.empty());  // 40 m: outside the prepare ring (talk_m 8 + 12)
  r.dist = 15.0f;
  r.at(1100);  // the ring's edge: a greeting is prepared, here its seed at once
  REQUIRE(r.count(BarkNote::What::Admitted) == 1);
  CHECK(r.notes[0].trigger == "greet_player");
  CHECK(r.notes[0].cls == LineClass::Autonomous);
  CHECK(r.requests.empty());  // no call below L3
  CHECK_FALSE(r.page);        // not shown until the Tarnished comes near
  r.dist = 7.0f;
  r.at(1200, {r.came_near()});
  REQUIRE(r.page);
  CHECK(r.page->id.conv == 0);
  CHECK(r.page->surface == proto::Surface::LowerThird);
  CHECK(r.page->speaker == "Keeper");
  CHECK(r.page->text == "Well met, traveller.");  // the first seed of `greet`
  CHECK(r.said.empty());
  r.ack_page();
  REQUIRE(r.said.size() == 1);
  CHECK(r.said[0].key == "greet_player");
  CHECK(r.said[0].motive == augur::Motive::GreetPlayer);
  CHECK(r.said[0].to_tarnished);
  CHECK(r.said[0].seed);
  // Shown: it may be answered for 10 s (target rule 0).
  REQUIRE(r.barks.own().answer());
  CHECK(r.barks.own().answer()->text == "Well met, traveller.");
  CHECK(r.barks.own().answer()->until == 1200 + kAnswerMs);
  r.at(1200 + kAnswerMs);
  CHECK_FALSE(r.barks.own().answer());
  // Its cooldown (greet_player, 600 s) holds the next approach.
  r.dist = 40.0f;
  r.at(20000);
  r.dist = 15.0f;
  r.at(20100);
  CHECK(r.count(BarkNote::What::Admitted) == 1);
}

TEST_CASE("own lines: a live greeting on the dialogue slot; its answer paged to one line; a lone full stop is silence") {
  Road r;
  r.live = true;
  r.dist = 15.0f;
  r.at(1000);
  REQUIRE(r.requests.size() == 1);
  CHECK(r.requests[0].id >= kOwnLineRequests);
  CHECK(r.requests[0].id < kOwnLineRequests * 2);
  const auto& chat = std::get<proto::ChatRequest>(r.requests[0].body);
  CHECK(chat.slot == proto::kDialogue);
  CHECK(chat.messages.back().joined() == "The Tarnished has just come near.");
  r.answer("Ah, a traveller at last. Sit, if you will.");
  CHECK_FALSE(r.page);
  r.dist = 6.0f;
  r.at(2000, {r.came_near()});
  REQUIRE(r.page);
  CHECK(r.page->text.find("Ah, a traveller at last.") == 0);
  r.ack_page();
  REQUIRE(r.said.size() == 1);
  CHECK_FALSE(r.said[0].seed);

  // Silence: no line, and the key is free for the next edge (its slot spent).
  Road s;
  s.live = true;
  s.dist = 15.0f;
  s.at(1000);
  s.answer(" . ");
  CHECK(s.count(BarkNote::What::Dropped, "silence") == 1);
  CHECK_FALSE(s.page);
  CHECK(s.barks.pacer().key_free("greet_player|p:keeper_test", 1000));
}

TEST_CASE("own lines: quest business before a greeting, under its stage's key, its seed `beckon` the fallback") {
  Road r;
  r.beckon = Beckon{"base", "you would like a word about the oil"};
  r.live = true;
  r.dist = 15.0f;
  r.at(1000);
  REQUIRE(r.requests.size() == 1);
  CHECK(r.notes[0].trigger == "stage_talk");
  const auto& chat = std::get<proto::ChatRequest>(r.requests[0].body);
  CHECK(chat.messages.back().joined().find("you would like a word about the oil") != std::string::npos);
  // The provider fails: the seed of `beckon`.
  proto::LlmEvent e;
  e.kind = proto::EventKind::Ended;
  e.id = r.requests[0].id;
  e.chat = proto::ChatResult{};
  e.chat->error = proto::ErrorClass::Server;
  r.step({}, nullptr, &e);
  r.dist = 7.0f;
  r.at(1500, {r.came_near()});
  REQUIRE(r.page);
  CHECK(r.page->text == "A word, traveller.");
  r.ack_page();
  REQUIRE(r.said.size() == 1);
  CHECK(r.said[0].key == "stage_talk:base");
  CHECK(r.said[0].motive == augur::Motive::StageTalk);
}

TEST_CASE("own lines: a stage's own greeting is the fallback from that stage on; its beckon still the persona's") {
  // P21 §3: `bereft` sets its own `greet`, which `after` keeps; neither sets `beckon`.
  Road r;
  r.stage = 2;
  r.dist = 15.0f;
  r.at(1000);  // below L3: the seed at once
  r.dist = 7.0f;
  r.at(1100, {r.came_near()});
  REQUIRE(r.page);
  CHECK(r.page->text == "Oh. It is you.");
  r.ack_page();
  REQUIRE(r.said.size() == 1);
  CHECK(r.said[0].seed);
  Road b;
  b.stage = 2;
  b.beckon = Beckon{"after", "you would like a word about the oil"};
  b.dist = 15.0f;
  b.at(1000);
  b.dist = 7.0f;
  b.at(1100, {b.came_near()});
  REQUIRE(b.page);
  CHECK(b.page->text == "A word, traveller.");
}

TEST_CASE("own lines: a prepared line lives 30 s; unshown, ring entry asks nothing more until a line shows") {
  Road r;
  r.dist = 15.0f;
  r.at(1000);
  REQUIRE(r.count(BarkNote::What::Admitted) == 1);
  r.at(1000 + kOwnReadyMs + 100);
  CHECK(r.count(BarkNote::What::Dropped, "expired") == 1);
  CHECK(r.barks.own().blocked("greet_player|p:keeper_test"));
  for (int i = 0; i < 5; ++i) {  // in and out of the ring five times
    r.dist = 25.0f;
    r.at(40000 + i * 2000);
    r.dist = 15.0f;
    r.at(41000 + i * 2000);
  }
  CHECK(r.count(BarkNote::What::Admitted) == 1);
  // CameNear is an edge of its own: a line is prepared, shows, and the block lifts.
  r.dist = 7.0f;
  r.at(60000, {r.came_near()});
  CHECK(r.count(BarkNote::What::Admitted) == 2);
  r.at(60100, {r.came_near()});
  REQUIRE(r.page);
  r.ack_page();
  CHECK_FALSE(r.barks.own().blocked("greet_player|p:keeper_test"));
}

TEST_CASE("own lines: an autonomy remark on the tick within talk_m, a label and a feed line, with its subject") {
  Road r;
  r.live = true;
  r.dist = 15.0f;
  r.spoke["greet_player"] = 900;  // greeted already: cooling
  r.at(1000, {r.tick()});
  CHECK(r.requests.empty());  // beyond talk_m
  r.dist = 6.0f;
  r.at(2000, {r.tick()});
  REQUIRE(r.requests.size() == 1);
  CHECK(r.notes.back().trigger == "autonomy");
  const auto& chat = std::get<proto::ChatRequest>(r.requests[0].body);
  const std::string task = chat.messages.back().joined();
  CHECK(task.rfind("A moment passes, and your thoughts may turn to ", 0) == 0);
  r.answer("The oil runs low again.");
  REQUIRE(r.views.size() == 1);
  CHECK(r.views[0].id >= kOwnViewIds);
  CHECK(r.views[0].surface == proto::BarkSurface::Label);
  CHECK_FALSE(r.page);
  r.ack_view();
  REQUIRE(r.said.size() == 1);
  CHECK(r.said[0].motive == augur::Motive::Autonomy);
  CHECK_FALSE(r.said[0].to_tarnished);
  CHECK_FALSE(r.barks.own().answer());  // a remark, not addressed: nothing to answer
  // Below L3 autonomy has no seed: silence, its slot spent.
  Road q;
  q.dist = 6.0f;
  q.spoke["greet_player"] = 900;
  q.at(1000, {q.tick()});
  CHECK(q.count(BarkNote::What::Dropped, "failed") == 1);
  CHECK(q.views.empty());
}

TEST_CASE("own lines: the gates: S3, the stage's hold, hostile, a fight, speak_up and the allowance, spoke_pt") {
  const auto asks = [](auto&& set) {
    Road r;
    set(r);
    r.dist = 15.0f;
    r.at(1000);
    return r.count(BarkNote::What::Admitted);
  };
  CHECK(asks([](Road&) {}) == 1);
  CHECK(asks([](Road& r) { r.checks.s3_observer = Verification{}; }) == 0);
  CHECK(asks([](Road& r) { r.hold = StageHold::State; }) == 0);
  CHECK(asks([](Road& r) { r.hold = StageHold::Approach; }) == 0);
  CHECK(asks([](Road& r) { r.hold = StageHold::SleepLead; }) == 0);
  CHECK(asks([](Road& r) { r.hostile = true; }) == 0);
  CHECK(asks([](Road& r) { r.engaged = true; }) == 0);
  CHECK(asks([](Road& r) { r.behaviour.features.speak_up = false; }) == 0);
  CHECK(asks([](Road& r) { r.behaviour.reactions.at(Reaction::GreetPlayer).on = false; }) == 0);
  CHECK(asks([](Road& r) { r.spoke["greet_player"] = 0; }) == 0);  // within 600 s: kept across a reload
  CHECK(asks([](Road& r) { r.spoke["greet_player"] = -700000; }) == 1);
  CHECK(asks([](Road& r) { r.conversation_open = true; }) == 0);
  // A ready line is checked again at display.
  Road r;
  r.dist = 15.0f;
  r.at(1000);
  r.hold = StageHold::State;
  r.dist = 7.0f;
  r.at(1200, {r.came_near()});
  CHECK_FALSE(r.page);
  CHECK(r.count(BarkNote::What::Dropped, "gate:stage") == 1);
}

TEST_CASE("own lines: a new input epoch cancels the call and discards the line; the reservation keeps its slot") {
  Road r;
  r.live = true;
  r.dist = 15.0f;
  r.at(1000);
  REQUIRE(r.requests.size() == 1);
  r.epoch = 1;  // the chat box opened
  r.at(1100);
  REQUIRE(r.cancels.size() == 1);
  CHECK(r.cancels[0] == r.requests[0].id);
  CHECK(r.count(BarkNote::What::Dropped, "epoch") == 1);
  CHECK(r.barks.pacer().in_window(LineClass::Autonomous, 1100) == 1);
  CHECK(r.barks.pacer().key_free("greet_player|p:keeper_test", 1100));
}

TEST_CASE("own lines: a conversation opening or native talk nearby discards a prepared line, and frees its key") {
  for (const bool talk : {false, true}) {
    CAPTURE(talk);
    Road r;
    r.dist = 15.0f;
    r.at(1000);  // ring entry: the seed greeting, ready
    REQUIRE(r.count(BarkNote::What::Admitted) == 1);
    if (talk) {
      r.native_talk = true;  // within 20 m of the speaker
    } else {
      r.conversation_open = true;
    }
    r.at(1250);
    CHECK(r.count(BarkNote::What::Dropped, talk ? "native_talk" : "conversation") == 1);
    CHECK(r.said.empty());
    CHECK(r.barks.pacer().key_free("greet_player|p:keeper_test", 1250));
    CHECK(r.barks.pacer().in_window(LineClass::Autonomous, 1250) == 1);  // the slot stays spent
  }
}

namespace {

const proto::DecisionCall* decision_of(const proto::LlmRequest& r) { return std::get_if<proto::DecisionCall>(&r.body); }

}  // namespace

TEST_CASE("own lines: two greeters at one step: the next-speaker decision, each with the Tarnished, silence offered") {
  Road r;
  r.live = true;
  r.decisions = true;
  r.second = true;
  r.dist = 15.0f;
  r.dist2 = 16.0f;
  r.at(1000);
  REQUIRE(r.requests.size() == 1);
  const proto::DecisionCall* call = decision_of(r.requests[0]);
  REQUIRE(call != nullptr);
  CHECK(r.requests[0].id >= kOwnLineRequests);
  CHECK(r.requests[0].epoch == std::optional<proto::Epoch>(0));  // own-initiative work, cancelled by a box opening
  CHECK(call->task == "next_speaker");
  CHECK(call->question == "Who here would speak up now, and to whom, if anyone?");
  CHECK(call->slot == "decisions");
  REQUIRE(call->options.size() == 3);
  CHECK(call->options[0].key == "A");
  CHECK(call->options[0].text == "A, to the Tarnished");  // the nearest, the keeper
  CHECK(call->options[1].key == "B");
  CHECK(call->options[1].text == "B, to the Tarnished");
  CHECK(call->options[2].key == "none");
  CHECK(call->rule == "A");
  REQUIRE(call->state.size() == 3);
  CHECK(call->state[0].text == "The Tarnished has just come near.");
  CHECK(call->state[1].name == "A");
  CHECK(call->state[1].text == "A lamp keeper on the road. Stirred by: a lamp gone out; travellers' news.");
  CHECK(call->state[2].text == "A gate warden who trusts no one. Stirred by: a stranger at the gate.");
  for (const auto& s : call->state) CHECK(s.text.find("Keeper") == std::string::npos);
  CHECK(r.barks.own().deciding());
  CHECK(r.count(BarkNote::What::Admitted) == 0);  // no reservation while it runs
  // Nothing starts while it runs.
  r.at(1100);
  CHECK(r.requests.size() == 1);
  // The warden picked: the warden's greeting goes, on the dialogue slot.
  const proto::RequestId id = r.requests[0].id;
  r.at(1200);
  r.pick("B", id);
  CHECK_FALSE(r.barks.own().deciding());
  REQUIRE(r.decided.size() == 1);
  CHECK(r.decided[0].key == "B");
  REQUIRE(r.requests.size() == 2);
  const auto* chat = std::get_if<proto::ChatRequest>(&r.requests[1].body);
  REQUIRE(chat != nullptr);
  CHECK(chat->slot == proto::kDialogue);
  CHECK(r.count(BarkNote::What::Admitted) == 1);
  CHECK(r.notes.back().speaker == proto::ChrHandle{kWarden});
  CHECK_FALSE(r.barks.pacer().key_free("greet_player|p:warden_test", 1200));
  CHECK(r.barks.pacer().key_free("greet_player|p:keeper_test", 1200));
}

TEST_CASE("own lines: the next speaker: silence ends the moment with no line; late, the nearest greets; a box ends it") {
  SUBCASE("silence") {
    Road r;
    r.live = r.decisions = r.second = true;
    r.dist = 15.0f;
    r.dist2 = 16.0f;
    r.at(1000);
    REQUIRE(r.requests.size() == 1);
    r.pick("none", r.requests[0].id);
    CHECK(r.requests.size() == 1);
    CHECK(r.count(BarkNote::What::Dropped, "decided:silence") == 1);
    CHECK(r.count(BarkNote::What::Admitted) == 0);
    CHECK(r.barks.pacer().key_free("greet_player|p:keeper_test", 1000));
    CHECK(r.barks.pacer().key_free("greet_player|p:warden_test", 1000));
    REQUIRE(r.decided.size() == 1);
    // The next edge is a moment of its own: CameNear asks again.
    r.dist = 7.0f;
    r.at(2000, {r.came_near()});
    REQUIRE(r.requests.size() == 2);  // the keeper alone has an edge: the rules, a greeting at once
    CHECK(std::holds_alternative<proto::ChatRequest>(r.requests[1].body));
    CHECK(r.count(BarkNote::What::Admitted) == 1);
  }
  SUBCASE("late: past its bound the call is let go and the rule's pick greets; its end still makes its row") {
    Road r;
    r.live = r.decisions = r.second = true;
    r.dist = 15.0f;
    r.dist2 = 16.0f;
    r.at(1000);
    const proto::RequestId id = r.requests[0].id;
    r.at(2400);
    CHECK(r.barks.own().deciding());
    r.at(2500);  // 1000 + 1500
    CHECK(std::find(r.cancels.begin(), r.cancels.end(), id) != r.cancels.end());
    REQUIRE(r.requests.size() == 2);
    CHECK(std::holds_alternative<proto::ChatRequest>(r.requests[1].body));
    CHECK(r.notes.back().speaker == proto::ChrHandle{kKeeper});
    r.pick("B", id);  // the cancelled call's end
    REQUIRE(r.decided.size() == 1);
    CHECK(r.requests.size() == 2);
  }
  SUBCASE("a box opening while it runs: the call cancelled, no line") {
    Road r;
    r.live = r.decisions = r.second = true;
    r.dist = 15.0f;
    r.dist2 = 16.0f;
    r.at(1000);
    const proto::RequestId id = r.requests[0].id;
    r.epoch = 1;
    r.at(1100);
    CHECK(std::find(r.cancels.begin(), r.cancels.end(), id) != r.cancels.end());
    CHECK_FALSE(r.barks.own().deciding());
    CHECK(r.requests.size() == 1);
  }
}

TEST_CASE("own lines: no next-speaker call with one greeter, no slot, no live line, or quest business; the rules pick") {
  SUBCASE("no decisions slot: the nearest greets at once") {
    Road r;
    r.live = r.second = true;
    r.dist = 16.0f;
    r.dist2 = 15.0f;
    r.at(1000);
    REQUIRE(r.requests.size() == 1);
    CHECK(std::holds_alternative<proto::ChatRequest>(r.requests[0].body));
    CHECK(r.notes.back().speaker == proto::ChrHandle{kWarden});
  }
  SUBCASE("one greeter") {
    Road r;
    r.live = r.decisions = true;
    r.dist = 15.0f;
    r.at(1000);
    REQUIRE(r.requests.size() == 1);
    CHECK(std::holds_alternative<proto::ChatRequest>(r.requests[0].body));
  }
  SUBCASE("one greeter in reach, the other outside the prepare ring") {
    Road r;
    r.live = r.decisions = r.second = true;
    r.dist = 15.0f;
    r.dist2 = 30.0f;
    r.at(1000);
    REQUIRE(r.requests.size() == 1);
    CHECK(std::holds_alternative<proto::ChatRequest>(r.requests[0].body));
  }
  SUBCASE("below L3: seeds, and no call") {
    Road r;
    r.decisions = r.second = true;
    r.dist = 15.0f;
    r.dist2 = 16.0f;
    r.at(1000);
    CHECK(r.requests.empty());
    CHECK(r.count(BarkNote::What::Admitted) == 1);
  }
  SUBCASE("quest business keeps its priority: the rules, its stage's key") {
    Road r;
    r.live = r.decisions = r.second = true;
    r.beckon = Beckon{"after", "the lamp's oil"};
    r.dist = 15.0f;
    r.dist2 = 16.0f;
    r.at(1000);
    REQUIRE(r.requests.size() == 1);
    CHECK(std::holds_alternative<proto::ChatRequest>(r.requests[0].body));
    CHECK(r.notes.back().trigger == "stage_talk");
  }
}

TEST_CASE("next_speaker_call: pairs and silence, the rule; the shipped template renders with no name in it") {
  NextSpeakerInput in;
  in.moment = "The Tarnished has just come near.";
  in.speakers = {{"A", "A ferryman past his prime.", {"high water"}}, {"B", "", {}}};
  in.pairs = {{"A", "A", "the Tarnished"}, {"B", "B", ""}};
  in.rule = "A";
  const proto::DecisionCall call = next_speaker_call(in, {});
  CHECK(call.task == "next_speaker");
  CHECK(call.kind == proto::DecisionKind::Choice);
  CHECK(call.rule == "A");
  REQUIRE(call.options.size() == 3);
  CHECK(call.options[1].text == "B, to no one");
  CHECK(call.options[2].key == "none");
  REQUIRE(call.state.size() == 3);
  CHECK(call.state[1].text == "A ferryman past his prime. Stirred by: high water.");
  CHECK(call.state[2].text == "(no summary)");
  CHECK(call.messages.empty());  // no template: the built-in layout
  const std::vector<ContentFile> broken = {ContentFile{"prompts/decisions/10_next_speaker.j2", "{{ nowhere( }}"}};
  CHECK(next_speaker_call(in, broken).messages.empty());
  const std::vector<ContentFile> files = builtin_content();
  REQUIRE(std::any_of(files.begin(), files.end(), [](const ContentFile& f) { return f.path == kNextSpeakerTemplate; }));
  const proto::DecisionCall t = next_speaker_call(in, files);
  REQUIRE(t.messages.size() == 2);
  CHECK(t.messages[0].role == proto::Role::System);
  std::string user;
  for (const proto::Part& p : t.messages[1].parts) user += p.text;
  CHECK(user.find("The moment: \"The Tarnished has just come near.\"") != std::string::npos);
  CHECK(user.find("A: \"A ferryman past his prime.\" Stirred by: high water.") != std::string::npos);
  CHECK(user.find("A: A, to the Tarnished") != std::string::npos);
  CHECK(user.find("none: no one speaks up") != std::string::npos);
  CHECK(user.find("Answer with one key: A, B, none.") != std::string::npos);
  CHECK(user.find("{{") == std::string::npos);
}
