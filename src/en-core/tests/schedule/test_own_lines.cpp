// A persona's own lines (own_lines.hpp, through the bark scheduler; NPC §5.9, §7.8, §9.4; DESIGN §8.9; v0.4 slice 4):
// the edges, noticing the Tarnished and CameNear; the seed fallback below L3; a live line on the dialogue slot, its answer
// sanitized and paged, a lone "." silence; quest business before a greeting; the 30 s validity and the discard that
// blocks ring entry until a line shows; autonomy as a label; the answer window; the gates (S3, the stage, hostile, a
// fight); spoke_pt's cooldown; cancellation by a new epoch; the next-speaker decision among greeters (NPC §9.2); the
// answer to a heard line (NPC §9.8): who may answer, its pairs and their decision, its display, the chain's end; a
// greeting between two personas that came near each other (NPC §9.8's greet_npc): who greets whom, the pair's
// cooldown either way round, its gates and its 8 s; a remark on a kill or a great foe's fall seen (NPC §9.2): who may
// make it, to no one by its rule, its pairs and their decision, once a deed, its life. Invented personas and invented
// lines; the stub speech.
#include <doctest.h>

#include <algorithm>
#include <string>
#include <vector>

#include "../identity/who_rig.hpp"
#include "../conversation/fake_voice.hpp"
#include "en/core/barks.hpp"
#include "en/core/core.hpp"  // builtin_content
#include "en/core/next_speaker.hpp"
#include "en/core/stubs.hpp"
#include "en/core/visits.hpp"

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
  bool absent = false;  // the keeper out of the snapshot
  bool twice = false;   // the second one is another body of the keeper's
  float dist2 = 40.0f;  // the warden from the Tarnished, along y
  bool decisions = false;  // the `decisions` slot usable
  Mono decisions_bound = 1500;
  bool hostile = false;
  bool ambient = true;  // false: the keeper's file gives it no idle remark of its own
  augur::Subject::Body body = augur::Subject::Body::Own;  // whether the keeper is there with one (O242)
  bool visiting = false;  // or visits the Tarnished with none (O245)
  bool shut_in = false;   // or takes nothing in (O252)
  bool both_with = false;     // the warden too travels along with none
  bool engaged = false;
  bool unseen = false;  // the keeper is out of the Tarnished's view
  bool page_free = true;
  bool live = false;  // a call may go (L3 or above)
  bool conversation_open = false;
  bool native_talk = false;
  std::optional<proto::ChrHandle> native_speaker;  // whom the game's own talk record names
  Approach approach = Approach::None;  // the keeper's stage: whether the game has a line of its own there
  StageHold hold = StageHold::None;
  std::optional<StageHold> hold2;  // the warden's own, where a case gives it one
  std::optional<bool> asleep2;     // the warden read asleep or awake
  std::optional<Beckon> beckon;
  std::size_t stage = 0;  // the persona's active stage, as the core answers it
  std::map<std::string, PlayMs> spoke;
  std::vector<proto::LlmRequest> requests;
  std::vector<proto::RequestId> cancels;
  std::vector<proto::DecisionPick> decided;
  std::vector<BarkNote> notes;
  std::vector<Refused> refused;  // of the last step alone
  std::vector<OwnSaid> said;
  std::optional<proto::PageView> page;
  std::vector<proto::BarkView> views;
  Heard heard;                     // NPC §9.8: the lines of earlier steps
  Deeds deeds;                     // NPC §9.2: the deeds seen on earlier steps
  bool banner = false;             // a victory banner is up
  Mono engaged_last = 0;           // the keeper's own last fight
  std::vector<UnaskedTask> tasks;  // each live line's task, as its prompt got it
  const LightList* light = nullptr;  // the light check's keys (O224); null: off
  std::uint64_t next_event = 1;
  std::optional<Voice> voice;  // both have one, where a case gives it (O260)
  proto::SpeechNow aloud;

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
    for (const char* id : {"bereft", "after"}) {
      p.stages.push_back(PersonaStage{});
      p.stages.back().id = id;
      p.stages.back().when = "true";
    }
    p.stages.back().self.emplace().subjects = {"the new wick", "a wick well cut", "wicks"};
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
    w.native_speaker = native_speaker;
    w.player_engaged = engaged;
    if (banner) w.banner = std::uint16_t{1};
    BarkActor a;
    a.handle = proto::ChrHandle{kKeeper};
    a.ref = augur::ActorRef{augur::ActorRef::Kind::Persona, a.handle, 0, 0};
    a.pos = {dist, 0, 0};
    a.dist_m = dist;
    a.on_screen = body == augur::Subject::Body::Own && !unseen;
    a.body = body;
    a.visiting = visiting;
    a.shut_in = shut_in;
    a.hostile = hostile;
    a.ambient = ambient;
    a.voice = true;
    a.slots.profile = a.slots.type = "persona:keeper_test";
    a.slots.kind = NpcKind::Named;
    a.kind_key = "persona:keeper_test";
    a.persona = 0;
    a.name = "Keeper";
    a.stage_hold = hold;
    a.stage = stage;
    a.approach = approach;
    a.engaged_last = engaged_last;
    if (!absent) w.actors.push_back(a);
    if (second) {
      BarkActor b = a;
      b.handle = proto::ChrHandle{kWarden};
      b.ref = augur::ActorRef{augur::ActorRef::Kind::Persona, b.handle, 1, 0};
      b.pos = {0, dist2, 0};
      b.dist_m = dist2;
      b.on_screen = true;
      b.body = both_with ? augur::Subject::Body::WithTarnished : augur::Subject::Body::Own;
      b.shut_in = false;
      if (both_with) b.on_screen = false;
      b.slots.profile = b.slots.type = "persona:warden_test";
      b.kind_key = "persona:warden_test";
      b.persona = 1;
      b.name = "Warden";
      b.engaged_last = 0;
      if (hold2) b.stage_hold = *hold2;
      b.asleep = asleep2;
      if (twice) {
        b.ref.id = 0;
        b.slots = a.slots;
        b.kind_key = a.kind_key;
        b.persona = 0;
        b.name = a.name;
      }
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
    // A persona's own spoken keys (as the core keeps them), else a key a case set for every persona.
    h.spoke = [this](std::size_t persona, std::string_view key) -> std::optional<PlayMs> {
      auto it = spoke.find(std::to_string(persona) + ":" + std::string(key));
      if (it == spoke.end()) it = spoke.find(std::string(key));
      if (it == spoke.end()) return std::nullopt;
      return it->second;
    };
    h.prompt = [this](std::size_t, proto::ChrHandle, const UnaskedTask& task) -> std::optional<RenderedPrompt> {
      tasks.push_back(task);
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
    in.own.page_free = page_free;
    in.own.parts = &parts;
    in.own.host = host();
    in.own.decisions = decisions;
    in.own.decisions_bound_ms = decisions_bound;
    heard.expire(now);
    in.own.heard = &heard;
    deeds.expire(now);
    in.own.deeds = &deeds;
    in.own.light = light;
    if (voice) {
      aloud.lines = voice->states(now);
      in.own.voice = &aloud;
      in.own.voiced = [](std::size_t persona) { return std::string(persona == 0 ? "keeper_test" : "warden_test"); };
    }
    BarksOut out = barks.step(std::move(in), ctx);
    if (voice) {
      voice->take(out.own.voice, now);
    } else {
      CHECK(out.own.voice.empty());
    }
    for (proto::DecisionPick& d : out.own.decided) decided.push_back(std::move(d));
    for (proto::LlmRequest& r : out.own.requests) requests.push_back(std::move(r));
    for (const proto::RequestId c : out.own.cancels) cancels.push_back(c);
    for (BarkNote& n : out.own.notes) notes.push_back(std::move(n));
    for (OwnSaid& s : out.own.said) {
      spoke[std::to_string(s.persona) + ":" + s.key] = static_cast<PlayMs>(now);  // as the core records it
      said.push_back(std::move(s));
    }
    refused = std::move(out.own.refused);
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
  void ack_view() {  // the line's own label, the last (released labels come first)
    REQUIRE_FALSE(views.empty());
    proto::UiEvent ui{proto::UiEvent::BarkShown{views.back().id, now}};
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
  // A line heard (NPC §9.8), as the core keeps it: `speaker` (persona `index`) said `text`, to `to` if any, and the
  // personas in `audience` perceived it.
  void hear(std::uint64_t speaker, std::uint32_t index, std::optional<augur::ActorRef> to, std::string text,
            std::vector<std::uint32_t> audience, std::string name, std::string to_name = {}) {
    augur::Event e;
    e.id = augur::EventId{next_event++, 0};
    augur::NpcSaid said_;
    said_.speaker = augur::ActorRef{augur::ActorRef::Kind::Persona, proto::ChrHandle{speaker}, index, 0};
    said_.to = to;
    said_.text = std::make_shared<const std::string>(std::move(text));
    said_.motive = augur::Motive::Autonomy;
    e.kind = std::move(said_);
    e.t_mono_ms = now;
    for (const std::uint32_t p : audience) e.audience.push_back(augur::AudienceEntry{augur::PersonaId{p}});
    HeardLine l;
    l.ev = std::move(e);
    l.speaker_name = std::move(name);
    l.to_name = std::move(to_name);
    l.at = now;
    l.until = now + 6000;
    heard.add(std::move(l));
  }
  // A deed seen (NPC §9.2), as the core keeps it: a kill, its witnesses nearest it first, or a great foe's fall.
  augur::EventId deed(bool victory, std::vector<std::uint32_t> saw) {
    augur::Event e;
    e.id = augur::EventId{next_event++, 0};
    if (victory) {
      e.kind = augur::BossFightEnded{augur::BossOutcome::Victory, {}};
    } else {
      augur::KilledNear k;
      for (const std::uint32_t p : saw) k.witnesses.push_back(augur::PersonaId{p});
      e.kind = std::move(k);
    }
    e.t_mono_ms = now;
    for (const std::uint32_t p : saw) e.audience.push_back(augur::AudienceEntry{augur::PersonaId{p}});
    const augur::EventId id = e.id;
    deeds.add(Deed{std::move(e), victory ? "the Tarnished just brought down a great foe nearby"
                                         : "the Tarnished just killed a foe nearby",
                   now});
    return id;
  }
  // The two moments kept for one who travels with the Tarnished with no body (O242), as the core keeps them.
  void moment(augur::EventKind kind, std::string line, std::string about) {
    augur::Event e;
    e.id = augur::EventId{next_event++, 0};
    e.kind = std::move(kind);
    e.t_mono_ms = now;
    e.audience.push_back(augur::AudienceEntry{augur::PersonaId{0}});
    deeds.add(Deed{std::move(e), std::move(line), now, std::move(about)});
  }
  // What brings one who visits (O245), as the core keeps it.
  void visit(std::string words) {
    augur::Event e = came_near();
    e.id = augur::EventId{next_event++, 0};
    e.audience.push_back(augur::AudienceEntry{augur::PersonaId{0}});
    Deed d{std::move(e), {}, now, std::move(words)};
    d.visit = true;
    deeds.add(std::move(d));
  }
  [[nodiscard]] std::size_t count(BarkNote::What w, std::string_view why = {}) const {
    return static_cast<std::size_t>(std::count_if(notes.begin(), notes.end(), [&](const BarkNote& n) {
      return n.what == w && (why.empty() || n.why == why);
    }));
  }
};

}  // namespace

TEST_CASE("own lines: below L3 a greeting is a seed, ready as the Tarnished is noticed and said from there, a page") {
  Road r;
  r.at(1000);
  CHECK(r.notes.empty());  // 40 m: nobody notices them there (talk_m 25)
  r.dist = 15.0f;
  r.at(1100);  // noticed: a greeting is asked for, here its seed at once
  REQUIRE(r.count(BarkNote::What::Admitted) == 1);
  CHECK(r.notes[0].trigger == "greet_player");
  CHECK(r.notes[0].cls == LineClass::Autonomous);
  CHECK(r.requests.empty());  // no call below L3
  r.at(1200);                 // said from where they stand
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
  CHECK(chat.messages.back().joined() == "The Tarnished has just come into view, some way off.");  // 15 m
  r.answer("Ah, a traveller at last. Sit, if you will.");
  REQUIRE(r.page);  // as soon as it is there: at 15 m, as it was asked for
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

TEST_CASE("own lines: a live line holding a light key its prompt left live: the seed, or the line ends before it (O224)") {
  LightKeys k;
  k.words = {light_key("vexillum")->fingerprint};
  LightList list;
  list.set("keeper_test", k);
  // In the first sentence: the seed of `greet`.
  Road r;
  r.live = true;
  r.light = &list;
  r.dist = 15.0f;
  r.at(1000);
  REQUIRE(r.requests.size() == 1);
  r.answer("The vexillum burns tonight. Sit, if you will.");
  r.dist = 6.0f;
  r.at(2000, {r.came_near()});
  REQUIRE(r.page);
  CHECK(r.page->text == "Well met, traveller.");
  r.ack_page();
  REQUIRE(r.said.size() == 1);
  CHECK(r.said[0].seed);
  // In a later sentence: the line ends before it.
  Road s;
  s.live = true;
  s.light = &list;
  s.dist = 15.0f;
  s.at(1000);
  s.answer("Ah, a traveller at last. The vexillum burns tonight.");
  s.dist = 6.0f;
  s.at(2000, {s.came_near()});
  REQUIRE(s.page);
  CHECK(s.page->text == "Ah, a traveller at last.");
  // A key the prompt holds a form of is silenced: the line stands whole.
  Road t;
  t.live = true;
  t.light = &list;
  t.beckon = Beckon{"base", "you would like a word about the vexillum"};
  t.dist = 15.0f;
  t.at(1000);
  REQUIRE(t.requests.size() == 1);
  t.answer("The vexillum burns tonight.");
  t.dist = 7.0f;
  t.at(1500, {t.came_near()});
  REQUIRE(t.page);
  CHECK(t.page->text == "The vexillum burns tonight.");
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

TEST_CASE("own lines: a reply is read by the stage's own length and sayings (StageSelf), kept by the later stages") {
  Persona p;
  p.id = "keeper_test";
  p.display_name_fallback = "Keeper";
  p.reply_words_max = 18;
  p.tics = {Tic{"By the wick.", 2}};
  p.stages.resize(3);
  p.stages[1].self.emplace();
  p.stages[1].self->reply_words_max = 10;
  p.stages[1].self->tics.emplace();
  const OwnReading own = own_reading(p, 0, "Keeper");
  CHECK(own.words == 18);
  CHECK(own.tics == std::vector<std::string>{"By the wick."});
  for (std::size_t i : {1, 2}) {
    const OwnReading r = own_reading(p, i, "Keeper");
    CHECK(r.words == 10);
    CHECK(r.tics.empty());
    CHECK(r.tic_max.empty());
  }
}

TEST_CASE("own lines: a speaker out of sight for a moment keeps their line; one gone for longer loses it") {
  Road r;
  r.dist = 15.0f;
  r.at(1000);
  REQUIRE(r.count(BarkNote::What::Admitted) == 1);
  r.absent = true;
  r.at(1200);
  r.at(1200 + kOwnAwayMs - 100);
  CHECK(r.count(BarkNote::What::Dropped) == 0);
  // Back again but not in view: still theirs, and the next absence is counted from its own start. In view, it is said.
  r.absent = false;
  r.unseen = true;
  r.at(5400);
  CHECK_FALSE(r.page);
  r.absent = true;
  r.at(5600);
  r.absent = r.unseen = false;
  r.at(6000);
  REQUIRE(r.page);
  r.ack_page();
  CHECK(r.count(BarkNote::What::Admitted) == 1);

  Road gone;
  gone.dist = 15.0f;
  gone.at(1000);
  gone.absent = true;
  gone.at(1200);
  gone.at(1200 + kOwnAwayMs);
  CHECK(gone.count(BarkNote::What::Dropped, "gone") == 1);
}

TEST_CASE("own lines: a ready line lives 30 s; unsaid, being noticed asks nothing more until a line is said") {
  Road r;
  r.dist = 15.0f;
  r.at(1000);
  REQUIRE(r.count(BarkNote::What::Admitted) == 1);
  r.unseen = true;  // gone behind a corner before it could be said
  r.at(1000 + kOwnReadyMs + 100);
  r.unseen = false;
  CHECK(r.count(BarkNote::What::Dropped, "expired") == 1);
  CHECK(r.barks.own().blocked("greet_player|p:keeper_test"));
  for (int i = 0; i < 5; ++i) {  // out of their sight and back five times
    r.dist = 30.0f;
    r.at(40000 + i * 2000);
    r.dist = 15.0f;
    r.at(41000 + i * 2000);
  }
  CHECK(r.count(BarkNote::What::Admitted) == 1);
  // CameNear is an edge of its own: a line is asked for, said, and the block lifts.
  r.dist = 7.0f;
  r.at(60000, {r.came_near()});
  CHECK(r.count(BarkNote::What::Admitted) == 2);
  r.at(60100, {r.came_near()});
  REQUIRE(r.page);
  r.ack_page();
  CHECK_FALSE(r.barks.own().blocked("greet_player|p:keeper_test"));
}

TEST_CASE("own lines: nobody speaks up from afar out of the Tarnished's view; near by they do (the owner, 2026-12-26)") {
  Road r;
  r.dist = 15.0f;
  r.unseen = true;
  r.at(1000, {r.came_near()});  // near enough, and behind a wall for all anybody knows
  CHECK(r.notes.empty());
  r.unseen = false;
  r.at(1100);  // in view
  REQUIRE(r.count(BarkNote::What::Admitted) == 1);
  CHECK(r.notes[0].dist_m == 15.0f);
  // Ready, and the camera has turned away: it waits for the next look at them, and a step back doesn't lose it.
  r.unseen = true;
  r.at(1200);
  CHECK_FALSE(r.page);
  r.dist = 28.0f;
  r.at(2000);
  CHECK(r.count(BarkNote::What::Dropped) == 0);
  r.unseen = false;
  r.at(2100);
  CHECK(r.page);

  Road far;
  far.dist = 15.0f;
  far.at(1000);
  far.unseen = true;
  far.dist = 29.5f;  // beyond talk_m + 4 m
  far.at(1100);
  CHECK(far.count(BarkNote::What::Dropped, "ring") == 1);

  Road near;
  near.dist = kNearByM;
  near.unseen = true;
  near.at(1000);
  CHECK(near.count(BarkNote::What::Admitted) == 1);
  near.at(1100);
  CHECK(near.page);

  // The player's own setting is the one distance for both.
  Road set;
  set.behaviour.range.talk_m = 5.0f;
  set.dist = 7.0f;
  set.at(1000);
  CHECK(set.notes.empty());
  set.dist = 5.0f;
  set.at(1100);
  set.at(1200);
  CHECK(set.page);
}

TEST_CASE("own lines: an autonomy remark on the tick, from one who has noticed the Tarnished, a label and a feed line, with its subject") {
  Road r;
  r.live = true;
  r.dist = 26.0f;
  r.spoke["greet_player"] = 900;  // greeted already: cooling
  r.at(1000, {r.tick()});
  CHECK(r.requests.empty());  // beyond talk_m
  r.dist = 15.0f;
  r.unseen = true;
  r.at(1500, {r.tick()});
  CHECK(r.requests.empty());  // and from behind the Tarnished's back
  r.unseen = false;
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
  // From a stage that has moved its thoughts on, they turn to that (Persona::subjects_at).
  Road later;
  later.live = true;
  later.stage = 2;
  later.dist = 6.0f;
  later.spoke["greet_player"] = 900;
  later.at(1000, {later.tick()});
  REQUIRE(later.requests.size() == 1);
  CHECK(std::get<proto::ChatRequest>(later.requests[0].body).messages.back().joined().find("wick") != std::string::npos);
  CHECK(task.find("wick") == std::string::npos);
  // Below L3 autonomy has no seed: silence, its slot spent.
  Road q;
  q.dist = 6.0f;
  q.spoke["greet_player"] = 900;
  q.at(1000, {q.tick()});
  CHECK(q.count(BarkNote::What::Dropped, "failed") == 1);
  CHECK(q.views.empty());
}

// Three greetings in five began with the same two words on the owner's round of 2026-12-28 (WHY§2120).
TEST_CASE("own lines: who speaks up again is told what they opened with the last three times, and no more") {
  Road r;
  r.live = true;
  r.dist = 6.0f;
  const auto says = [&](int minutes, const std::string& line) {
    const std::size_t had = r.tasks.size();
    r.at(1000 + minutes * 60000, {r.tick()});
    REQUIRE(r.tasks.size() == had + 1);
    r.answer(line);
    if (r.page) {
      r.ack_page();
    } else if (!r.views.empty()) {
      r.ack_view();
    }
    std::string before;
    for (const std::string& b : r.tasks.back().before) before += (before.empty() ? "" : " | ") + b;
    return before;
  };
  CHECK(says(0, "The oil runs low again.").empty());
  CHECK(says(10, "Back again, are you?") == "The oil runs low again.");
  CHECK(says(20, " . ") == "The oil runs low again. | Back again, are you?");  // nothing said: none of them
  r.barks.clear();  // a loading screen: they are remembered still
  CHECK(says(30, "A cold night for it.") == "The oil runs low again. | Back again, are you?");
  CHECK(says(40, "Mind the ford.") == "The oil runs low again. | Back again, are you? | A cold night for it.");
  CHECK(says(50, "Hm.") == "Back again, are you? | A cold night for it. | Mind the ford.");
  SUBCASE("the title") { r.barks.forget_openings(); }
  SUBCASE("a Forget") { r.barks.forget(std::size_t{0}); }
  CHECK(says(60, "The wind turns.").empty());
}

TEST_CASE("own lines: what somebody opened with lately isn't said once more, word for word") {
  Road r;
  r.live = true;
  r.dist = 6.0f;
  r.spoke["greet_player"] = 900;  // greeted already: these are remarks of their own, which have no seed
  const auto says = [&](int minutes, const std::string& line) {
    const std::size_t had = r.said.size();
    r.at(1000 + minutes * 60000, {r.tick()});
    r.answer(line);
    if (r.page) {
      r.ack_page();
    } else if (!r.views.empty()) {
      r.ack_view();
    }
    return r.said.size() == had ? std::string("-") : r.said.back().text;
  };
  CHECK(says(0, "The oil runs low again tonight.") == "The oil runs low again tonight.");
  CHECK(says(10, "The oil runs low again tonight.") == "-");
  CHECK(r.count(BarkNote::What::Dropped, "again") == 1);
  // The rest of a line stands, and a manner of speaking of three words is nobody's to take.
  CHECK(says(20, "The oil runs low again tonight. Mind the ford.") == "Mind the ford.");
  CHECK(says(30, "Mind the ford.") == "Mind the ford.");
  CHECK(says(40, "The wind has turned to the east.") == "The wind has turned to the east.");
  CHECK(says(50, "The oil runs low again tonight.") == "The oil runs low again tonight.");  // three others since
}

TEST_CASE("own lines: one whose file says ambient = false starts no idle remark; it still greets (NPC §4.5)") {
  Road r;
  r.live = true;
  r.ambient = false;
  r.dist = 6.0f;
  r.spoke["greet_player"] = 900;  // greeted already: cooling
  r.at(1000, {r.tick()});
  CHECK(r.requests.empty());
  Road q;
  q.ambient = false;
  q.dist = 15.0f;
  q.at(1000);
  CHECK(q.count(BarkNote::What::Admitted) == 1);
  q.dist = 7.0f;
  q.at(1200, {q.came_near()});
  CHECK(q.page);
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
  CHECK(asks([](Road& r) { r.approach = Approach::Unknown; }) == 1);  // asked for, and shown once the game had its say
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

TEST_CASE("own lines: a greeting not made tells the rule that held it back (the event monitor)") {
  const auto why = [](auto&& set) -> std::string {
    Road r;
    set(r);
    r.dist = 15.0f;
    r.at(1000);
    REQUIRE(r.count(BarkNote::What::Admitted) == 0);
    for (const Refused& x : r.refused) {
      if (x.trigger == "greet_player") return x.why;
    }
    return "";
  };
  CHECK(why([](Road& r) { r.hold = StageHold::State; }) == "gate:stage");
  CHECK(why([](Road& r) { r.hostile = true; }) == "gate:hostile");
  CHECK(why([](Road& r) { r.engaged = true; }) == "gate:fight");
  CHECK(why([](Road& r) { r.behaviour.features.speak_up = false; }) == "gate:allowed");
  CHECK(why([](Road& r) { r.conversation_open = true; }) == "gate:conversation");
  Road r;
  r.spoke["greet_player"] = 0;
  r.dist = 15.0f;
  r.at(1000);
  REQUIRE(r.refused.size() == 1);
  CHECK(r.refused[0].why == "pace:cooldown");
  CHECK(r.refused[0].until == 600000);
  CHECK(r.refused[0].speaker == proto::ChrHandle{kKeeper});
  // One that is made tells nothing, and its note says who.
  Road ok;
  ok.dist = 15.0f;
  ok.at(1000);
  CHECK(ok.refused.empty());
  REQUIRE_FALSE(ok.notes.empty());
  CHECK(ok.notes.front().who.kind == augur::ActorRef::Kind::Persona);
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

TEST_CASE("own lines: a Forget lets go the line its persona was asked for, its call cancelled, and nobody else's") {
  Road r;
  r.live = true;
  r.dist = 15.0f;
  r.at(1000);
  REQUIRE(r.requests.size() == 1);
  r.barks.forget(std::size_t{99});  // another
  r.at(1100);
  CHECK(r.cancels.empty());
  SUBCASE("this one") { r.barks.forget(std::size_t{0}); }
  SUBCASE("everybody") { r.barks.forget(std::nullopt); }
  r.at(1200);
  REQUIRE(r.cancels.size() == 1);
  CHECK(r.cancels[0] == r.requests[0].id);
  r.answer("Ah, a traveller at last. Sit, if you will.");  // on its way as the cancel went
  r.dist = 6.0f;
  r.at(2000, {r.came_near()});
  CHECK(std::none_of(r.said.begin(), r.said.end(),
                     [](const auto& s) { return s.text.find("Ah, a traveller at last.") != std::string::npos; }));
  CHECK((!r.page || r.page->text.find("Ah, a traveller at last.") == std::string::npos));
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

TEST_CASE("own lines: the game speaks first: a greeting waits by the Tarnished until nothing was said for 5 s") {
  Road r;
  r.approach = Approach::Unknown;
  r.dist = 9.0f;
  r.at(1000);
  REQUIRE(r.count(BarkNote::What::Admitted) == 1);  // asked for meanwhile
  r.dist = 7.0f;
  r.at(2000, {r.came_near()});  // from here on the game may greet them
  CHECK_FALSE(r.page);
  r.at(2000 + kGameFirstMs - 1);
  CHECK_FALSE(r.page);
  CHECK(r.count(BarkNote::What::Dropped) == 0);
  r.at(2000 + kGameFirstMs);
  REQUIRE(r.page);
  CHECK(r.page->text == "Well met, traveller.");
}

TEST_CASE("own lines: the game speaks first: near by alone; from afar the greeting comes as soon as it is ready") {
  Road r;
  r.approach = Approach::Unknown;
  r.live = true;
  r.dist = 24.0f;
  r.at(1000);
  REQUIRE(r.requests.size() == 1);
  r.dist = 14.0f;
  r.at(3000);
  CHECK_FALSE(r.page);
  r.answer("There you are.");
  r.step();
  REQUIRE(r.page);
  CHECK(r.page->text == "There you are.");
}

TEST_CASE("own lines: the game speaks first: its line lets the prepared one go, and a later remark comes after it") {
  Road r;
  r.approach = Approach::Unknown;
  r.dist = 9.0f;
  r.at(1000);
  r.dist = 7.0f;
  r.at(2000, {r.came_near()});
  r.native_talk = true;
  r.native_speaker = proto::ChrHandle{kKeeper};
  r.at(3000);
  CHECK_FALSE(r.page);
  CHECK(r.count(BarkNote::What::Dropped, "native_talk") == 1);
  r.native_talk = false;
  r.native_speaker.reset();
  r.at(6000);  // the game's line has ended: 3 s more, and no wait of 5 s besides
  r.at(6000 + kPersonaTalkAfterMs - 1, {r.tick()});
  CHECK(r.count(BarkNote::What::Admitted) == 1);
  r.live = true;
  r.at(6000 + kPersonaTalkAfterMs + 1, {r.tick()});
  REQUIRE(r.requests.size() == 1);
  r.answer("The oil runs low again.");
  r.step();
  CHECK_FALSE((r.views.empty() && !r.page));
}

TEST_CASE("own lines: the game speaks first: a line the record knows of is waited for, however long it takes") {
  Road r;
  r.approach = Approach::Native;
  r.dist = 15.0f;
  r.at(1000);
  r.dist = 7.0f;
  r.at(2000, {r.came_near()});
  r.at(2000 + 2 * kGameFirstMs);
  CHECK_FALSE(r.page);
  r.at(1000 + kOwnReadyMs + 1);
  CHECK_FALSE(r.page);
  CHECK(r.count(BarkNote::What::Dropped, "expired") == 1);
}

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
  CHECK(call->state[0].text == "The Tarnished has just come into view, some way off.");  // the nearest is at 15 m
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
  SUBCASE("one greeter in reach, the other too far off") {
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

namespace {

augur::ActorRef warden_ref() {
  return augur::ActorRef{augur::ActorRef::Kind::Persona, proto::ChrHandle{kWarden}, 1, 0};
}
augur::ActorRef keeper_ref() {
  return augur::ActorRef{augur::ActorRef::Kind::Persona, proto::ChrHandle{kKeeper}, 0, 0};
}

// Two personas 7 m apart, each 5 m from the Tarnished, greeted already (their greetings cooling), live lines.
Road pair_road() {
  Road r;
  r.live = r.second = true;
  r.dist = r.dist2 = 5.0f;
  r.spoke["greet_player"] = 0;
  r.at(1000);
  REQUIRE(r.requests.empty());
  return r;
}

}  // namespace

TEST_CASE("own lines: an answer to a remark heard, to its speaker, as a label; the addressee alone answers back") {
  Road r = pair_road();
  r.hear(kWarden, 1, std::nullopt, "The road is quiet tonight.", {0}, "Warden");
  r.at(1100);
  // No decisions slot: the rules' pair, the keeper to the warden, though the Tarnished was legal too.
  REQUIRE(r.requests.size() == 1);
  CHECK(std::holds_alternative<proto::ChatRequest>(r.requests[0].body));
  REQUIRE(r.tasks.size() == 1);
  CHECK(r.tasks[0].motive_line == "Warden has just said something you heard.");
  CHECK(r.tasks[0].to_whom == " to Warden");
  CHECK(r.notes.back().trigger == "answer");
  CHECK(r.notes.back().speaker == proto::ChrHandle{kKeeper});
  r.at(1200);
  CHECK(r.requests.size() == 1);  // the line is a moment once
  r.answer("Quiet roads make me uneasy.");
  // Shown at once within hear_m: a label and a feed line, not a page.
  CHECK_FALSE(r.page);
  REQUIRE(r.views.size() == 1);
  CHECK(r.views[0].text == "Quiet roads make me uneasy.");
  CHECK(r.views[0].speaker == proto::ChrHandle{kKeeper});
  r.ack_view();
  REQUIRE(r.said.size() == 1);
  CHECK(r.said[0].motive == augur::Motive::Answer);
  CHECK(r.said[0].key == "answer");
  CHECK_FALSE(r.said[0].to_tarnished);
  REQUIRE(r.said[0].to_npc);
  CHECK(r.said[0].to_npc->handle == proto::ChrHandle{kWarden});
  CHECK_FALSE(r.barks.own().answer());  // not to the Tarnished: nothing for it to answer
  CHECK_FALSE(r.barks.own().busy());    // a label line is let go once shown...
  CHECK(r.views.size() == 1);           // ...its label kept to the feed's 4 s
  const Mono shown = r.now;
  CHECK_FALSE(r.barks.pacer().key_free("answer|p:keeper_test", static_cast<PlayMs>(shown)));
  // The keeper's line, to the warden: the warden alone may answer it, once the gap allows.
  r.hear(kKeeper, 0, warden_ref(), "Quiet roads make me uneasy.", {1}, "Keeper", "Warden");
  r.at(shown + 100);
  CHECK(r.requests.size() == 1);  // the gap (2.5 s): the line waits while it lives
  r.at(shown + 2500);
  REQUIRE(r.requests.size() == 2);
  CHECK(r.tasks.back().motive_line == "Keeper has just said something you heard.");
  CHECK(r.tasks.back().to_whom == " to Keeper");
  CHECK(r.notes.back().speaker == proto::ChrHandle{kWarden});
  r.answer("Then keep your lamp lit.");
  r.ack_view();
  REQUIRE(r.said.size() == 2);
  CHECK(r.said[1].to_npc->handle == proto::ChrHandle{kKeeper});
  // The warden's line, to the keeper, whose answer key is cooling (20 s): no one answers, and the chain ends.
  const Mono back = r.now;
  r.hear(kWarden, 1, keeper_ref(), "Then keep your lamp lit.", {0}, "Warden", "Keeper");
  for (const Mono t : {back + 100, back + 2600, back + 5900, back + 6100}) r.at(t);
  CHECK(r.requests.size() == 2);
}

TEST_CASE("own lines: who may answer: no NPC a line to the Tarnished; only its addressee; the hearers near the speaker") {
  SUBCASE("a line to the Tarnished") {
    Road r = pair_road();
    r.hear(kWarden, 1, augur::ActorRef::player(), "Who goes there?", {0}, "Warden", "the Tarnished");
    r.at(1100);
    CHECK(r.requests.empty());
  }
  SUBCASE("a line to a card: its pools', never a persona's") {
    Road r = pair_road();
    r.hear(kWarden, 1, augur::ActorRef{augur::ActorRef::Kind::Card, proto::ChrHandle{0x700}, 0, 0}, "Stand fast.",
           {0}, "Warden", "a castle soldier");
    r.at(1100);
    CHECK(r.requests.empty());
  }
  SUBCASE("a persona that did not perceive it") {
    Road r = pair_road();
    r.hear(kWarden, 1, std::nullopt, "The road is quiet tonight.", {}, "Warden");
    r.at(1100);
    CHECK(r.requests.empty());
  }
  SUBCASE("beyond the speech radius of its speaker") {
    Road r = pair_road();
    r.dist = 18.0f;  // the keeper 18.7 m from the warden, still within hear_m of the Tarnished
    r.hear(kWarden, 1, std::nullopt, "The road is quiet tonight.", {0}, "Warden");
    r.at(1100);
    CHECK(r.requests.empty());
  }
  SUBCASE("npc_to_npc off") {
    Road r = pair_road();
    r.behaviour.features.npc_to_npc = false;
    r.hear(kWarden, 1, std::nullopt, "The road is quiet tonight.", {0}, "Warden");
    r.at(1100);
    CHECK(r.requests.empty());
  }
  SUBCASE("the answer reaction off") {
    Road r = pair_road();
    r.behaviour.reactions.at(Reaction::Answer).on = false;
    r.hear(kWarden, 1, std::nullopt, "The road is quiet tonight.", {0}, "Warden");
    r.at(1100);
    CHECK(r.requests.empty());
  }
}

TEST_CASE("own lines: an answer with two legal pairs is the next-speaker decision; the pick's addressee is the line's") {
  Road r = pair_road();
  r.decisions = true;
  r.hear(kWarden, 1, std::nullopt, "The road is quiet tonight.", {0}, "Warden");
  r.at(1100);
  REQUIRE(r.requests.size() == 1);
  const proto::DecisionCall* call = decision_of(r.requests[0]);
  REQUIRE(call != nullptr);
  // One speaker with two pairs: keys by number; the heard speaker an addressee that may not speak.
  REQUIRE(call->options.size() == 3);
  CHECK(call->options[0].key == "1");
  CHECK(call->options[0].text == "A, to B");
  CHECK(call->options[1].key == "2");
  CHECK(call->options[1].text == "A, to the Tarnished");
  CHECK(call->options[2].key == "none");
  CHECK(call->rule == "1");
  REQUIRE(call->state.size() == 3);
  CHECK(call->state[0].text == "B just called out: \"The road is quiet tonight\"");
  CHECK(call->state[1].name == "A");
  CHECK(call->state[2].name == "B");
  CHECK(call->state[2].text == "A gate warden who trusts no one.");  // no stirs for one that may not speak
  for (const auto& st : call->state) {
    CHECK(st.text.find("Keeper") == std::string::npos);
    CHECK(st.text.find("Warden") == std::string::npos);
  }
  // The Tarnished picked: the keeper's answer goes to it, a page it may answer.
  r.pick("2", r.requests[0].id);
  REQUIRE(r.requests.size() == 2);
  CHECK(r.tasks.back().to_whom == " to the Tarnished");
  CHECK(r.tasks.back().motive_line == "Warden has just said something you heard.");
  r.answer("Too quiet for my liking.");
  REQUIRE(r.page);
  CHECK(r.views.empty());
  r.ack_page();
  REQUIRE(r.said.size() == 1);
  CHECK(r.said[0].to_tarnished);
  CHECK_FALSE(r.said[0].to_npc);
  REQUIRE(r.barks.own().answer());
  CHECK(r.barks.own().answer()->text == "Too quiet for my liking.");
}

TEST_CASE("own lines: an answer is dropped 8 s after the line it answers; it has no seed") {
  SUBCASE("no reply in time") {
    Road r = pair_road();
    r.hear(kWarden, 1, std::nullopt, "The road is quiet tonight.", {0}, "Warden");
    r.at(1100);
    REQUIRE(r.requests.size() == 1);
    r.at(1000 + 7900);  // heard at 1000
    CHECK(r.cancels.empty());
    r.at(1000 + kAnswerExpiryMs);
    REQUIRE(r.cancels.size() == 1);
    CHECK(r.cancels[0] == r.requests[0].id);
    CHECK(r.count(BarkNote::What::Dropped, "expired") == 1);
    CHECK_FALSE(r.barks.own().busy());
  }
  SUBCASE("below L3: silence, not a seed") {
    Road r = pair_road();
    r.live = false;
    r.hear(kWarden, 1, std::nullopt, "The road is quiet tonight.", {0}, "Warden");
    r.at(1100);
    CHECK(r.requests.empty());
    CHECK(r.count(BarkNote::What::Admitted) == 1);
    CHECK(r.count(BarkNote::What::Dropped, "failed") == 1);
    CHECK(r.views.empty());
    CHECK(r.said.empty());
  }
}

TEST_CASE("next_speaker_call: addressees that may not speak are listed apart, with their summaries") {
  NextSpeakerInput in;
  in.moment = "B just called out: 'Rain soon.'";
  in.speakers = {{"A", "A ferryman past his prime.", {"high water"}}};
  in.others = {{"B", "a castle soldier", {}}};
  in.pairs = {{"1", "A", "B"}, {"2", "A", "the Tarnished"}};
  in.rule = "1";
  const proto::DecisionCall call = next_speaker_call(in, builtin_content());
  REQUIRE(call.state.size() == 3);
  CHECK(call.state[2].name == "B");
  CHECK(call.state[2].text == "a castle soldier");
  REQUIRE(call.messages.size() == 2);
  std::string user;
  for (const proto::Part& p : call.messages[1].parts) user += p.text;
  CHECK(user.find("Also here, not free to speak:\nB: \"a castle soldier\"") != std::string::npos);
  CHECK(user.find("1: A, to B") != std::string::npos);
  CHECK(user.find("Answer with one key: 1, 2, none.") != std::string::npos);
  in.others.clear();
  const proto::DecisionCall bare = next_speaker_call(in, builtin_content());
  std::string plain;
  for (const proto::Part& p : bare.messages[1].parts) plain += p.text;
  CHECK(plain.find("Also here") == std::string::npos);
}

namespace {

// The keeper 3 m from the Tarnished, the warden 30 m off (on y), seen apart; then the warden walks to 4 m, 5 m from the
// keeper, from 1100: the two came near at 2100.
Road meeting_road() {
  Road r;
  r.live = r.second = true;
  r.dist = 3.0f;
  r.dist2 = 30.0f;
  r.spoke["greet_player"] = 0;  // the greetings to the Tarnished cooling
  r.at(1000);
  r.dist2 = 4.0f;
  r.at(1100);
  r.at(2000);
  REQUIRE(r.requests.empty());
  return r;
}

}  // namespace

TEST_CASE("own lines: two personas come near each other: the nearer greets the other, as a label; it may answer") {
  Road r = meeting_road();
  r.at(2100);
  REQUIRE(r.requests.size() == 1);
  REQUIRE(r.tasks.size() == 1);
  CHECK(r.tasks[0].motive_line == "Warden is near you.");
  CHECK(r.tasks[0].to_whom == " to Warden");
  CHECK(r.notes.back().trigger == "greet_npc");
  CHECK(r.notes.back().speaker == proto::ChrHandle{kKeeper});
  r.at(2200);
  CHECK(r.requests.size() == 1);  // the arrival is greeted once
  r.answer("Evening, warden.");
  CHECK_FALSE(r.page);
  REQUIRE(r.views.size() == 1);
  CHECK(r.views[0].speaker == proto::ChrHandle{kKeeper});
  r.ack_view();
  REQUIRE(r.said.size() == 1);
  CHECK(r.said[0].motive == augur::Motive::GreetNpc);
  CHECK(r.said[0].key == "greet_npc:warden_test");
  CHECK_FALSE(r.said[0].to_tarnished);
  REQUIRE(r.said[0].to_npc);
  CHECK(r.said[0].to_npc->handle == proto::ChrHandle{kWarden});
  CHECK_FALSE(r.barks.own().busy());
  const Mono shown = r.now;
  CHECK_FALSE(r.barks.pacer().key_free("greet_npc|pair:keeper_test/warden_test", static_cast<PlayMs>(shown)));
  // The greeting, to the warden, heard: the warden alone may answer it, once the gap allows. The exchange.
  r.hear(kKeeper, 0, warden_ref(), "Evening, warden.", {1}, "Keeper", "Warden");
  r.at(shown + 2500);
  REQUIRE(r.requests.size() == 2);
  CHECK(r.tasks.back().motive_line == "Keeper has just said something you heard.");
  CHECK(r.tasks.back().to_whom == " to Keeper");
  CHECK(r.notes.back().speaker == proto::ChrHandle{kWarden});
}

TEST_CASE("own lines: two bodies of one person neither greet, nor hear, nor both speak") {
  SUBCASE("they come near each other: no greeting") {
    Road r;
    r.live = r.second = r.twice = true;
    r.dist = 3.0f;
    r.dist2 = 30.0f;
    r.spoke["greet_player"] = 0;
    r.at(1000);
    r.dist2 = 4.0f;
    for (Mono t = 1100; t <= 4100; t += 100) r.at(t);
    CHECK(r.requests.empty());
  }
  SUBCASE("a line of one is not the other's to answer; a line to no one neither") {
    Road r;
    r.live = r.second = r.twice = true;
    r.dist = 3.0f;
    r.dist2 = 4.0f;
    r.spoke["greet_player"] = 0;
    r.at(1000);
    r.hear(kKeeper, 0, std::nullopt, "Quiet roads make me uneasy.", {0}, "Keeper", "");
    for (Mono t = 1100; t <= 6100; t += 500) r.at(t);
    CHECK(r.requests.empty());
  }
}

TEST_CASE("own lines: a greeting between personas: who greets whom, the pair's cooldown either way, its gates, its 8 s") {
  SUBCASE("the nearer may not speak: the other greets it") {
    Road r;
    r.hold = StageHold::Chat;
    r.hold2 = StageHold::None;
    r.live = r.second = true;
    r.dist = 3.0f;
    r.dist2 = 30.0f;
    r.spoke["greet_player"] = 0;
    r.at(1000);
    r.dist2 = 4.0f;
    r.at(1100);
    r.at(2100);
    REQUIRE(r.requests.size() == 1);
    CHECK(r.tasks.back().motive_line == "Keeper is near you.");
    CHECK(r.tasks.back().to_whom == " to Keeper");
    CHECK(r.notes.back().speaker == proto::ChrHandle{kWarden});
  }
  SUBCASE("the pair's cooldown either way round, by the spoken keys") {
    Road r;
    r.spoke["0:greet_npc:warden_test"] = 500;  // the keeper greeted the warden 1.6 s before the arrival
    r.live = r.second = true;
    r.dist = 3.0f;
    r.dist2 = 30.0f;
    r.spoke["greet_player"] = 0;
    r.at(1000);
    r.dist2 = 4.0f;
    r.at(1100);
    for (const Mono t : {2100, 4700, 9200}) r.at(t);
    CHECK(r.requests.empty());  // neither the keeper again nor the warden back
    CHECK(r.tasks.empty());
  }
  SUBCASE("npc_to_npc off") {
    Road r;
    r.behaviour.features.npc_to_npc = false;
    r.live = r.second = true;
    r.dist = 3.0f;
    r.dist2 = 30.0f;
    r.spoke["greet_player"] = 0;
    r.at(1000);
    r.dist2 = 4.0f;
    r.at(1100);
    r.at(2100);
    CHECK(r.requests.empty());
  }
  SUBCASE("one read asleep is neither greeted nor greets") {
    Road r;
    r.asleep2 = true;
    r.live = r.second = true;
    r.dist = 3.0f;
    r.dist2 = 30.0f;
    r.spoke["greet_player"] = 0;
    r.at(1000);
    r.dist2 = 4.0f;
    r.at(1100);
    r.at(2100);
    CHECK(r.requests.empty());
  }
  SUBCASE("a pair that stands together from the first never greets") {
    Road r;
    r.live = r.second = true;
    r.dist = 3.0f;
    r.dist2 = 4.0f;
    r.spoke["greet_player"] = 0;
    for (const Mono t : {1000, 2100, 5000}) r.at(t);
    CHECK(r.requests.empty());
  }
  SUBCASE("an arrival waits while the gates hold, and goes when they open within 8 s") {
    Road r = meeting_road();
    r.conversation_open = true;
    r.at(2100);
    r.at(5000);
    CHECK(r.requests.empty());
    r.conversation_open = false;
    r.at(9000);
    CHECK(r.requests.size() == 1);
  }
  SUBCASE("and is dropped 8 s after it came") {
    Road r = meeting_road();
    r.conversation_open = true;
    r.at(2100);
    r.at(10100);
    r.conversation_open = false;
    r.at(10200);
    CHECK(r.requests.empty());
  }
}

TEST_CASE("own lines: a remark on a kill seen, to no one, as a label that may be answered; once a kill, then 60 s") {
  Road r = pair_road();
  // No decisions slot: the rules' pair, the witness nearest the kill, to no one.
  const augur::EventId kill = r.deed(false, {1, 0});
  r.at(1100);
  REQUIRE(r.requests.size() == 1);
  CHECK(r.notes.back().trigger == "saw_kill");
  CHECK(r.notes.back().cls == LineClass::Autonomous);
  CHECK(r.tasks.back().motive_line == "Something has just happened near you, and you may remark on it.");
  CHECK(r.tasks.back().to_whom.empty());
  CHECK(r.tasks.back().moment == kill);  // its line leads block 9's "just now"
  r.answer("One fewer on the road.");
  CHECK_FALSE(r.page);
  REQUIRE(r.views.size() == 1);
  CHECK(r.views[0].speaker == proto::ChrHandle{kWarden});
  r.ack_view();
  REQUIRE(r.said.size() == 1);
  CHECK(r.said[0].persona == 1);
  CHECK(r.said[0].key == "saw_kill");
  CHECK(r.said[0].motive == augur::Motive::SawKill);
  CHECK_FALSE(r.said[0].to_tarnished);
  CHECK_FALSE(r.said[0].to_npc);
  CHECK_FALSE(r.said[0].seed);
  // The kill was told: nobody else remarks on it.
  r.at(5000);
  r.at(8000);
  CHECK(r.requests.size() == 1);
  // The next kill: the warden is cooling down, so the keeper's turn; then both are.
  r.now = 20000;
  r.deed(false, {1, 0});
  r.at(20100);
  REQUIRE(r.requests.size() == 2);
  r.answer("Quick work.");
  r.ack_view();
  CHECK(r.said.back().persona == 0);
  r.now = 40000;
  r.deed(false, {1, 0});
  r.at(40100);
  CHECK(r.requests.size() == 2);
  REQUIRE(r.refused.size() == 1);
  CHECK(r.refused[0].why == "pace:cooldown");
}

TEST_CASE("own lines: who remarks on a deed: one that saw it, at rest, in earshot; a kill's own fighters never") {
  SUBCASE("one that did not see it says nothing") {
    Road r = pair_road();
    r.deed(false, {1});
    r.at(1100);
    REQUIRE(r.requests.size() == 1);
    r.answer("Hm.");
    REQUIRE(r.views.size() == 1);
    CHECK(r.views[0].speaker == proto::ChrHandle{kWarden});
  }
  SUBCASE("one that fought in the last 30 s leaves a kill to its combat lines, and speaks of a victory") {
    Road r = pair_road();
    r.second = false;
    r.now = 50000;
    r.engaged_last = 30000;
    r.deed(false, {0});
    r.at(50100);
    CHECK(r.requests.empty());
    CHECK(r.refused.empty());
    r.deed(true, {0});
    r.at(50200);
    REQUIRE(r.requests.size() == 1);
    CHECK(r.notes.back().trigger == "saw_victory");
  }
  SUBCASE("a fight still on holds the kill, which waits its 8 s and no longer") {
    Road r = pair_road();
    r.engaged = true;
    r.deed(false, {0});  // at 1000
    r.at(1100);
    CHECK(r.requests.empty());
    REQUIRE(r.refused.size() == 1);
    CHECK(r.refused[0].why == "gate:fight");
    r.engaged = false;
    SUBCASE("over in time") {
      r.at(6000);
      CHECK(r.requests.size() == 1);
    }
    SUBCASE("too late") {
      r.at(9000);
      CHECK(r.requests.empty());
      CHECK(r.refused.empty());
    }
  }
  SUBCASE("to the Tarnished from as far as they notice them: in view, and no farther than talk_m") {
    Road r = pair_road();
    r.second = false;
    r.dist = r.behaviour.range.talk_m - 1.0f;
    std::size_t asked = 0;
    SUBCASE("in view") { asked = 1; }
    SUBCASE("out of it") { r.unseen = true; }
    SUBCASE("beyond it") { r.dist += 2.0f; }
    r.deed(false, {0});
    r.at(1100);
    CHECK(r.requests.size() == asked);
  }
  SUBCASE("the reaction off") {
    Road r = pair_road();
    r.behaviour.reactions.at(Reaction::SawKill).on = false;
    r.deed(false, {0, 1});
    r.at(1100);
    CHECK(r.requests.empty());
  }
}

TEST_CASE("own lines: one with no body at a grace greets the Tarnished there, on a page, and a person goes first") {
  Road r;
  r.live = true;
  r.body = augur::Subject::Body::AtGrace;
  r.dist = 40.0f;
  r.at(1000);
  r.dist = 6.0f;  // the Tarnished comes to the grace
  r.at(1200, {r.came_near()});
  REQUIRE(r.requests.size() == 1);
  CHECK(r.notes.back().trigger == "greet_player");
  r.answer("So, you have stopped to rest.");
  REQUIRE(r.page);
  CHECK(r.views.empty());  // never a label: there is no head to put it over
  r.ack_page();
  REQUIRE(r.said.size() == 1);
  CHECK(r.said[0].to_tarnished);
  // With a person there who would greet too, she waits: theirs is the line.
  Road two;
  two.live = true;
  two.second = true;
  two.body = augur::Subject::Body::AtGrace;
  two.at(1000);
  two.dist = 6.0f;
  two.dist2 = 6.0f;
  augur::Event warden = two.came_near();
  std::get<augur::CameNear>(warden.kind).subject =
      augur::ActorRef{augur::ActorRef::Kind::Persona, proto::ChrHandle{kWarden}, 1, 0};
  two.at(1200, {two.came_near(), warden});
  REQUIRE(two.requests.size() == 1);
  CHECK(two.count(BarkNote::What::Admitted) == 1);
  two.answer("Halt.");
  if (two.page) two.ack_page();
  REQUIRE(two.said.size() == 1);
  CHECK(two.said[0].persona == 1);
}

TEST_CASE("own lines: one with no body says its thoughts to the Tarnished, in the lower third") {
  Road r;
  r.live = true;
  r.body = augur::Subject::Body::WithTarnished;
  r.dist = 0.0f;
  r.at(1000, {r.came_near()});  // always there: nobody has come near
  CHECK(r.requests.empty());
  r.at(2000, {r.tick()});
  REQUIRE(r.requests.size() == 1);
  CHECK(r.tasks.back().to_whom == " to the Tarnished");
  r.answer("The roads are long, are they not?");
  REQUIRE(r.page);
  CHECK(r.views.empty());
  r.ack_page();
  REQUIRE(r.said.size() == 1);
  CHECK(r.said[0].to_tarnished);
  CHECK(r.said[0].motive == augur::Motive::Autonomy);
}

TEST_CASE("own lines: one with no body is silent in a fight and while another talk is open, and speaks once it is over") {
  Road r;
  r.live = true;
  r.body = augur::Subject::Body::WithTarnished;
  r.dist = 0.0f;
  SUBCASE("a fight of the Tarnished's") { r.engaged = true; }
  SUBCASE("a talk with someone else") { r.conversation_open = true; }
  SUBCASE("a talk of the game's own") { r.native_talk = true; }
  r.moment(augur::PlaceEntered{7, {}}, "you just came with the Tarnished into Liurnia", "Liurnia");
  r.at(1100, {r.tick()});  // a moment of hers and a thought alike
  r.at(2000, {r.tick()});
  CHECK(r.requests.empty());
  r.engaged = r.conversation_open = r.native_talk = false;
  r.at(2100);  // over
  r.at(9000);  // and past the quiet after a talk
  r.moment(augur::PlaceEntered{8, {}}, "you just came with the Tarnished into Caelid", "Caelid");
  r.at(9100);
  CHECK(r.requests.size() == 1);
}

TEST_CASE("own lines: one who travels with the Tarnished remarks on a new land and on a talk just over") {
  const auto land = [](Road& r) {
    r.moment(augur::PlaceEntered{7, {}}, "you just came with the Tarnished into Liurnia", "Liurnia");
  };
  const auto talk = [](Road& r) {
    r.moment(augur::ConversationEnded{}, "the Tarnished just finished speaking with Warden", "Warden");
  };
  SUBCASE("a new land") {
    Road r;
    r.live = true;
    r.body = augur::Subject::Body::WithTarnished;
    r.dist = 0.0f;
    land(r);
    r.at(1100);
    REQUIRE(r.requests.size() == 1);
    CHECK(r.notes.back().trigger == "new_land");
    CHECK(r.tasks.back().motive_line == "You have come with the Tarnished into a land new to this journey: Liurnia. You may remark on it.");
    CHECK(r.tasks.back().to_whom == " to the Tarnished");
    r.answer("So much water, and so little of it still.");
    REQUIRE(r.page);
    r.ack_page();
    CHECK(r.said.back().motive == augur::Motive::NewLand);
    // Its own period holds the next, as autonomy's holds a thought.
    r.now = 30000;
    land(r);
    r.at(30100);
    CHECK(r.requests.size() == 1);
  }
  SUBCASE("a talk just over") {
    Road r;
    r.live = true;
    r.body = augur::Subject::Body::WithTarnished;
    r.dist = 0.0f;
    talk(r);
    r.at(1100);
    REQUIRE(r.requests.size() == 1);
    CHECK(r.notes.back().trigger == "talk_ended");
    CHECK(r.tasks.back().motive_line.find("Warden") != std::string::npos);
  }
  SUBCASE("autonomy off: neither") {
    Road r;
    r.live = true;
    r.body = augur::Subject::Body::WithTarnished;
    r.dist = 0.0f;
    r.behaviour.autonomy.enabled = false;
    land(r);
    talk(r);
    r.at(1100);
    CHECK(r.requests.empty());
  }
  SUBCASE("a person: neither; one at a grace: a land she is told of there, and never a talk") {
    for (const auto body : {augur::Subject::Body::Own, augur::Subject::Body::AtGrace}) {
      Road r;
      r.live = true;
      r.body = body;
      r.dist = 3.0f;
      r.at(900);
      REQUIRE(r.requests.size() == 1);  // a greeting comes first, for the Tarnished has just come to them
      CHECK(r.notes.back().trigger == "greet_player");
      r.answer("There you are.");
      r.at(1100, {r.came_near()});
      REQUIRE(r.page);
      r.ack_page();
      r.now = 30000;
      land(r);
      talk(r);
      r.at(30100);
      bool told = false;
      for (const BarkNote& n : r.notes) {
        told = told || n.trigger == "new_land";
        CHECK(n.trigger != "talk_ended");
      }
      CHECK(told == (body == augur::Subject::Body::AtGrace));
    }
  }
}

TEST_CASE("own lines: one who takes nothing in begins with a thought of her own, and with nothing that happens (O252)") {
  Road r;
  r.live = true;
  r.body = augur::Subject::Body::WithTarnished;
  r.shut_in = true;
  r.dist = 0.0f;
  r.beckon = Beckon{"base", "a word about the lamp"};
  r.moment(augur::PlaceEntered{7, {}}, "you just came with the Tarnished into Liurnia", "Liurnia");
  r.at(1100, {r.came_near()});
  r.deed(true, {0});
  r.at(2000);
  r.at(3000);
  CHECK(r.requests.empty());
  CHECK(r.page == std::nullopt);
  r.at(4000, {r.tick()});
  REQUIRE(r.requests.size() == 1);
  CHECK(r.notes.back().trigger == "autonomy");
}

TEST_CASE("own lines: two who travel along don't think aloud one upon the other (O252)") {
  Road r;
  r.live = true;
  r.body = augur::Subject::Body::WithTarnished;
  r.dist = r.dist2 = 0.0f;
  r.second = r.both_with = true;
  const auto theirs = [&] {
    augur::Event e = r.tick();
    std::get<augur::AutonomyTick>(e.kind).subject =
        augur::ActorRef{augur::ActorRef::Kind::Persona, proto::ChrHandle{kWarden}, 1, 0};
    return e;
  };
  r.at(1000);
  r.at(2000, {r.tick()});
  REQUIRE(r.requests.size() == 1);
  r.answer("The roads are long, are they not?");
  REQUIRE(r.page);
  r.ack_page();
  REQUIRE(r.said.size() == 1);
  const Mono said = r.now;
  r.at(said + 60'000, {theirs()});
  CHECK(r.requests.size() == 1);
  r.at(said + 119'000, {theirs()});
  CHECK(r.requests.size() == 1);
  r.at(said + 121'000, {theirs()});
  CHECK(r.requests.size() == 2);
}

TEST_CASE("own lines: one who visits says what brought it, to the Tarnished, and nothing else unasked") {
  Road r;
  r.live = true;
  r.body = augur::Subject::Body::WithTarnished;
  r.visiting = true;
  r.dist = 0.0f;
  r.beckon = Beckon{"base", "a word about the lamp"};
  SUBCASE("its line, and its answer's window as long as its stay") {
    r.visit("A star fell. You may speak of it.");
    r.at(1100);
    REQUIRE(r.requests.size() == 1);
    CHECK(r.notes.back().trigger == "visit");
    CHECK(r.tasks.back().motive_line == "A star fell. You may speak of it.");
    CHECK(r.tasks.back().to_whom == " to the Tarnished");
    r.answer("So it fell at last.");
    REQUIRE(r.page);
    r.ack_page();
    REQUIRE(r.said.size() == 1);
    CHECK(r.said[0].motive == augur::Motive::Visit);
    CHECK(r.said[0].to_tarnished);
    const Mono shown = r.now;
    r.at(shown + VisitTimes::kStayMs - 1);
    CHECK(r.barks.own().answer().has_value());
    r.at(shown + VisitTimes::kStayMs + 1);
    CHECK_FALSE(r.barks.own().answer().has_value());
  }
  SUBCASE("neither a thought, a greeting nor a remark on what it did not come for") {
    r.at(900, {r.came_near(), r.tick()});
    r.moment(augur::PlaceEntered{7, {}}, "you just came with the Tarnished into Liurnia", "Liurnia");
    r.deed(true, {0});
    r.at(1100, {r.tick()});
    CHECK(r.requests.empty());
  }
  SUBCASE("the line of a visit is no one's who does not visit") {
    r.visiting = false;
    r.visit("A star fell.");
    r.at(1100);
    CHECK(r.requests.empty());
  }
  SUBCASE("autonomy off: none") {
    r.behaviour.autonomy.enabled = false;
    r.visit("A star fell.");
    r.at(1100);
    CHECK(r.requests.empty());
  }
}

TEST_CASE("own lines: no one answers one with no body, greets it or remarks to it, nor it them") {
  Road r;
  r.live = true;
  r.second = true;
  r.body = augur::Subject::Body::AtGrace;
  r.dist = 4.0f;
  r.dist2 = 5.0f;
  r.spoke["greet_player"] = 900;  // greeted already: cooling
  r.at(1000);
  // Heard by it: no answer of its own.
  r.hear(kWarden, 1, std::nullopt, "A cold night.", {0}, "Warden");
  r.at(1100);
  CHECK(r.requests.empty());
  // A kill it saw is no matter for a remark; a great foe's fall is, to the Tarnished.
  r.deed(false, {0});
  r.at(1200);
  CHECK(r.requests.empty());
  r.deed(true, {0});
  r.at(1300);
  REQUIRE(r.requests.size() == 1);
  CHECK(r.tasks.back().to_whom == " to the Tarnished");
  // Seen by a person too, it is theirs: no pair and no decision holds the one with no body, however near.
  Road two;
  two.live = true;
  two.second = true;
  two.decisions = true;
  two.body = augur::Subject::Body::AtGrace;
  two.dist = 1.0f;
  two.dist2 = 5.0f;
  two.deed(true, {0, 1});
  two.at(1100);
  REQUIRE(two.requests.size() == 1);
  if (const proto::DecisionCall* call = decision_of(two.requests[0]); call != nullptr) {
    for (const auto& o : call->options) CHECK(o.text.find("B") == std::string::npos);  // one speaker's pairs alone
  } else {
    CHECK(two.count(BarkNote::What::Admitted) == 1);
  }
}

TEST_CASE("own lines: a great foe's fall outlasts its banner, and comes before a kill") {
  Road r = pair_road();
  r.second = false;
  r.banner = true;
  r.deed(true, {0});  // at 1000
  r.at(1100);
  CHECK(r.requests.empty());
  REQUIRE(r.refused.size() == 1);
  CHECK(r.refused[0].why == "gate:banner");
  r.now = 9000;
  r.deed(false, {0});
  r.banner = false;
  r.at(9500);
  REQUIRE(r.requests.size() == 1);
  CHECK(r.notes.back().trigger == "saw_victory");
  r.answer("So it can be done.");
  r.ack_view();
  CHECK(r.said.back().key == "saw_victory");
  CHECK(r.said.back().motive == augur::Motive::SawVictory);
  r.at(16000);  // the kill went with it
  CHECK(r.requests.size() == 1);
  // Past its 20 s: nothing.
  Road late = pair_road();
  late.deed(true, {0});
  late.banner = true;
  late.at(20000);
  late.banner = false;
  late.at(21000);
  CHECK(late.requests.empty());
}

TEST_CASE("own lines: a remark with two legal pairs is the next-speaker decision; to no one, the Tarnished or another") {
  Road r = pair_road();
  r.decisions = true;
  r.deed(false, {1, 0});
  r.at(1100);
  REQUIRE(r.requests.size() == 1);
  const proto::DecisionCall* call = decision_of(r.requests[0]);
  REQUIRE(call != nullptr);
  // The rules' pair, each other speaker to no one, each to the Tarnished, then each to the other; silence last.
  std::vector<std::string> texts;
  for (const auto& o : call->options) texts.push_back(o.text);
  REQUIRE(texts.size() == 7);
  CHECK(texts[0] == "A, to no one");
  CHECK(texts[1] == "B, to no one");
  CHECK(texts[2] == "A, to the Tarnished");
  CHECK(texts[3] == "B, to the Tarnished");
  CHECK(texts[4] == "A, to B");
  CHECK(texts[5] == "B, to A");
  CHECK(call->options[6].key == "none");
  CHECK(call->rule == "1");
  CHECK(call->state[0].text == "The Tarnished just killed a foe nearby.");
  for (const auto& st : call->state) {
    CHECK(st.text.find("Keeper") == std::string::npos);
    CHECK(st.text.find("Warden") == std::string::npos);
  }
  SUBCASE("to another that saw it") {
    r.pick("5", r.requests[0].id);
    REQUIRE(r.requests.size() == 2);
    CHECK(r.tasks.back().to_whom == " to Keeper");
    r.answer("Did you see that?");
    r.ack_view();
    REQUIRE(r.said.size() == 1);
    CHECK(r.said[0].persona == 1);
    REQUIRE(r.said[0].to_npc);
    CHECK(r.said[0].to_npc->id == 0);
  }
  SUBCASE("to the Tarnished: a page it may answer") {
    r.pick("4", r.requests[0].id);
    REQUIRE(r.requests.size() == 2);
    CHECK(r.tasks.back().to_whom == " to the Tarnished");
    r.answer("Cleanly done.");
    REQUIRE(r.page);
    r.ack_page();
    CHECK(r.said[0].persona == 0);
    CHECK(r.said[0].to_tarnished);
    CHECK(r.barks.own().answer());
  }
  SUBCASE("to no one") {
    r.pick("2", r.requests[0].id);
    REQUIRE(r.requests.size() == 2);
    CHECK(r.tasks.back().to_whom.empty());
    r.answer("Another one gone.");
    r.ack_view();
    CHECK(r.said[0].persona == 0);
    CHECK_FALSE(r.said[0].to_tarnished);
    CHECK_FALSE(r.said[0].to_npc);
  }
  SUBCASE("silence, and the kill is not asked about again") {
    r.pick("none", r.requests[0].id);
    CHECK(r.requests.size() == 1);
    CHECK(r.count(BarkNote::What::Dropped, "decided:silence") == 1);
    r.at(3000);
    CHECK(r.requests.size() == 1);
  }
}

TEST_CASE("own lines: said aloud: the voice is made as the line is ready, and its page stays as long as it speaks") {
  Road r;
  r.voice.emplace();
  r.voice->ms_a_letter = 300;
  r.at(1000);
  r.dist = 15.0f;
  r.at(1100);  // prepared, and its voice with it, well before the Tarnished is near
  REQUIRE(r.voice->made == std::vector<std::string>{"Well met, traveller."});
  CHECK(r.voice->who == std::vector<std::string>{"keeper_test"});
  CHECK(r.voice->played.empty());
  r.dist = 7.0f;
  r.at(1200, {r.came_near()});
  CHECK_FALSE(r.page);  // a moment for its sound
  r.at(1300);
  REQUIRE(r.page);
  r.ack_page();
  CHECK(r.voice->played.size() == 1);
  const Mono end = r.now + 300 * solid("Well met, traveller.");
  REQUIRE(end > r.now + r.page->hold_ms);  // longer than it takes to read
  Mono t = r.now;
  for (; r.page && t < 20000; t += 50) r.at(t + 50);
  CHECK(r.now >= end + Voiced::kAfterMs - 50);  // a step's length: the last one that heard it
  CHECK(r.now <= end + Voiced::kAfterMs + 50);
  CHECK(r.voice->forgotten == 1);
  CHECK_FALSE(r.voice->cut_short);
}

TEST_CASE("own lines: said aloud: a sound that comes late or never keeps no line back") {
  for (const bool fails : {false, true}) {
    CAPTURE(fails);
    Road r;
    r.voice.emplace();
    r.voice->make_ms = 60000;
    r.voice->fails = fails;
    r.at(1000);
    r.dist = 7.0f;
    for (Mono t = 1100; !r.page && t < 40000; t += 100) r.at(t, {r.came_near()});
    CHECK(r.now == (fails ? 1200 : 1200 + kOwnVoiceMs));  // in the step after it was prepared, or when it waited enough
    REQUIRE(r.page);
    r.ack_page();
    const Mono shown = r.now;
    const std::uint32_t hold = r.page->hold_ms;
    for (Mono t = shown; r.page && t < 60000; t += 50) r.at(t + 50);
    CHECK(r.now >= shown + hold);  // read in place of heard
    CHECK(r.now <= shown + std::max<Mono>(hold, 1000 + Voiced::kWaitMs) + 100);
    CHECK(r.voice->played.empty());
  }
}

// The owner, 2026-12-27: "melina would talk to me when I am close to a grace but her voice would not reach until I talk
// to her first." Her sentence took the speech server thirteen seconds, and the line was up without it after two
// (WHY§2062).
TEST_CASE("own lines: said aloud: nobody waits for a line of their own, so it waits for its voice") {
  Road r;
  r.voice.emplace();
  r.voice->make_ms = 13000;
  r.at(1000);
  r.dist = 7.0f;
  for (Mono t = 1100; !r.page && t < 30000; t += 100) r.at(t, {r.came_near()});
  REQUIRE(r.page);
  CHECK(r.now >= 13000);
  CHECK(r.now <= 14500);
  r.ack_page();
  CHECK(r.voice->played.size() == 1);
  CHECK(r.voice->unasked == 1);  // and a server that broke down over it may be asked once more
}

TEST_CASE("own lines: said aloud: a line that had to wait before is still said, its voice made or not") {
  Road r;
  r.voice.emplace();
  r.voice->make_ms = 60000;
  r.at(1000);
  r.dist = 7.0f;
  r.page_free = false;  // the game's own text stands in the lower third
  for (Mono t = 1100; t <= 14000; t += 100) r.at(t, {r.came_near()});
  CHECK_FALSE(r.page);
  r.page_free = true;
  for (Mono t = 14100; !r.page && t < 45000; t += 100) r.at(t);
  REQUIRE(r.page);
  CHECK(r.now > 14100 + Voiced::kWaitMs);
  CHECK(r.now <= 1200 + kOwnReadyMs);
}

TEST_CASE("own lines: said aloud: a line with a time to be said by is said by then, its voice made or not") {
  Road r = pair_road();
  r.voice.emplace();
  r.voice->make_ms = 60000;
  r.hear(kWarden, 1, std::nullopt, "The road is quiet tonight.", {0}, "Warden");
  const Mono heard = r.now;
  r.at(1100);
  r.answer("Quiet roads make me uneasy.");
  for (Mono t = r.now; r.views.empty() && t < 20000; t += 100) r.at(t + 100);
  REQUIRE_FALSE(r.views.empty());
  CHECK(r.now > r.voice->make_ms / 20);
  CHECK(r.now >= heard + kAnswerExpiryMs - kOwnVoiceLeftMs);
  CHECK(r.now < heard + kAnswerExpiryMs);
}

TEST_CASE("own lines: said aloud to another: its label stays with the voice, and the answer waits until it is said") {
  Road r = pair_road();
  r.voice.emplace();
  r.voice->ms_a_letter = 300;
  r.hear(kWarden, 1, std::nullopt, "The road is quiet tonight.", {0}, "Warden");
  r.at(1100);
  r.answer("Quiet roads make me uneasy.");
  const auto shows = [&] {
    for (Mono t = r.now; r.views.size() < 1 && t < 9000; t += 100) r.at(t + 100);
    REQUIRE_FALSE(r.views.empty());
  };
  shows();
  const Mono length = 300 * solid("Quiet roads make me uneasy.");
  CHECK(r.views.back().hold_ms >= length + Voiced::kAfterMs);
  r.ack_view();
  const Mono shown = r.now;
  CHECK(r.voice->played.size() == 1);
  r.hear(kKeeper, 0, warden_ref(), "Quiet roads make me uneasy.", {1}, "Keeper", "Warden");
  r.at(shown + 2500);
  REQUIRE(r.requests.size() == 2);
  r.answer("Then keep your lamp lit.");
  const auto mine = [&](const proto::BarkView& v) { return v.text == "Then keep your lamp lit."; };
  Mono t = r.now;
  for (; std::none_of(r.views.begin(), r.views.end(), mine) && t < 20000; t += 100) r.at(t + 100);
  CHECK(r.now >= shown + length);
  CHECK(r.now <= shown + length + Voiced::kAfterMs + 300);
  CHECK_FALSE(r.voice->cut_short);
}

TEST_CASE("own lines: said aloud: a conversation lets the sentence end; the game's own talk, a scene or a load stop it") {
  for (int what = 0; what < 4; ++what) {
    CAPTURE(what);
    Road r;
    r.voice.emplace();
    r.voice->ms_a_letter = 300;
    r.at(1000);
    r.dist = 7.0f;
    r.at(1100, {r.came_near()});
    r.at(1400);
    REQUIRE(r.page);
    r.ack_page();
    const Mono end = r.now + 300 * solid("Well met, traveller.");
    r.at(2400);
    if (what == 0) r.conversation_open = true;
    if (what == 1) r.native_talk = true;
    if (what == 2) ++r.epoch;
    r.at(2500);
    if (what == 3) {  // the core let everything go
      r.barks.clear();
      r.at(2600);
    }
    if (what == 0) {
      CHECK_FALSE(r.page);
      CHECK(r.voice->forgotten == 0);
      for (Mono t = 2600; r.voice->forgotten == 0 && t < 20000; t += 100) r.at(t);
      CHECK(r.now >= end);
      CHECK_FALSE(r.voice->cut_short);
    } else {
      CHECK(r.voice->forgotten == 1);
      CHECK(r.voice->cut_short);
    }
  }
}
